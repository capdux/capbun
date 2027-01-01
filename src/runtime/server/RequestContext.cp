// Source: bun-v1.5.0 src/runtime/server/RequestContext.rs | Eco: bun-only
import bun from "bun";
import runtime_mod from "../../js_parser/runtime.zig";
import _DevErrorPageMod from "./DevErrorPage.cp";
const DevErrorPage = _DevErrorPageMod.DevErrorPage;
fn freeSlice(comptime T: type, alloc: std.mem.Allocator, s: []const T) {
    if (s.len == 0) return;
    let list = std.array_list.Managed(T).fromOwnedSlice(alloc, unsafe { @constCast(s) });
    list.deinit();
}
fn dupeBytesWith(alloc: std.mem.Allocator, s: []const u8): std.mem.Allocator.Error![]u8 {
    let list = std.array_list.Managed(u8).init(alloc);
    list.appendSlice(s)?;
    return list.toOwnedSlice();
}
pub struct DeinitGuard<T> {
    val: T,
    ~init() { _.val.deinit(); }
}
pub struct DerefGuard<T> {
    val: T,
    ~init() { _.val.deref(); }
}
pub struct CondDerefGuard<T> {
    ptr: T,
    active: bool,
    ~init() { if (_.active) _.ptr.deref(); }
}
pub struct DeinitWithAllocGuard<T> {
    val: T,
    alloc: std.mem.Allocator,
    active: bool = true,
    ~init() { if (_.active) _.val.deinit(_.alloc); }
}
pub struct DestroyGuard<T> {
    alloc: std.mem.Allocator,
    ptr: T,
    ~init() { * = _.alloc; bun.destroy(_.ptr); }
}
pub struct DetachGuard<T> {
    ptr: T,
    ~init() { _.ptr.detach(); }
}
pub struct ClearAndFreeGuard<T> {
    ptr: T,
    ~init() { _.ptr.clearAndFree(); }
}
pub struct EnsureStillAliveGuard<T> {
    val: T,
    ~init() { _.val.ensureStillAlive(); }
}
pub struct ExitGuard<T> {
    ptr: T,
    ~init() { _.ptr.exit(); }
}
pub struct SignalUnrefGuard<T> {
    signal: T,
    ~init() {
        _.signal.pendingActivityUnref();
        _.signal.unref();
    }
}
pub struct StreamFinishGuard<S, G> {
    stream: S,
    globalThis: G,
    is_cancel: bool,
    ~init() {
        if (_.is_cancel) {
            _.stream.cancel(_.globalThis);
        } else {
            _.stream.done(_.globalThis);
            _.stream.forceDetach(_.globalThis);
        }
    }
}
pub struct StreamResultDeinitGuard<T> {
    stream: *T!,
    alloc: std.mem.Allocator,
    active: bool,
    ~init() {
        if (_.active) {
            unsafe {
                switch (_.stream.*) {
                    .owned_and_done => _.stream.owned_and_done.deinit(_.alloc),
                    .owned => _.stream.owned.deinit(_.alloc),
                    else => unreachable,
                }
            }
        }
    }
}
pub struct AdditionalOnAbortCallback {
    cb: *const fn (ptr: *!),
    data: *!,
    deref_fn: *const fn (ptr: *!),
    pub fn deref() {
        _.deref_fn(_.data);
    }
}
struct RequestStreamPair<RC> {
    this: *RC!,
    stream: jsc.WebCore.ReadableStream,
}
struct RequestHeaderResponseSizePair<RC> {
    this: *RC!,
    size: usize,
}
struct RequestHeaderResponsePair<RC> {
    this: *RC!,
    response: *jsc.WebCore.Response!,
}
struct RequestPathnameFormatter<RC> {
    ctx: *RC!,
    fn format(writer: *std.Io.Writer!): ! {
        let rc = _.ctx;
        if (!rc.pathname.isEmpty()) {
            rc.pathname.format(writer)?;
            return;
        }
        if (!rc.flags.has_abort_handler) {
            if (req := rc.req) {
                writer.writeAll(req.url())?;
                return;
            }
        }
        writer.writeAll("/")?;
    }
}
const H3AppWrapper = struct { pub const Response = uws.H3.Response; };
const H2AppWrapper = struct { pub const Response = uws.H2.Response; };

pub fn NewRequestContext(comptime ssl_enabled: bool, comptime debug_mode: bool, comptime ThisServer: type, comptime http3: bool, comptime http2: bool) : type {
    return struct {
        const RequestContext = @This();
        const is_mux = http3 || http2;
        const App = if (http3) H3AppWrapper else if (http2) H2AppWrapper else uws.NewApp(ssl_enabled);
        pub const Req = if (is_mux) uws.H3.Request else uws.Request;
        pub const Resp = App.Response;
        pub const is_h3 = is_mux;
        pub const is_h2 = http2;
        const resp_kind = if (http2) uws.ResponseKind.h2 else uws.ResponseKind.from(ssl_enabled, http3);
        pub threadlocal let pool: (*RequestContext.RequestContextStackAllocator)? = null;
        pub const ResponseStream = if (http2) jsc.WebCore.HTTPServerWritableH2(ssl_enabled) else jsc.WebCore.HTTPServerWritable(ssl_enabled, http3);
        pub const RequestContextStackAllocator = bun.HiveArray(RequestContext, if (bun.heap_breakdown.enabled) 0 else 2048).Fallback;
        server: (*ThisServer)?,
        resp: (*App.Response)?,
        allocator: std.mem.Allocator,
        req: (*Req)?,
        request_weakref: Request.WeakRef = .empty,
        signal: (*jsc.WebCore.AbortSignal)? = null,
        method: HTTP.Method,
        cookies: (*jsc.WebCore.CookieMap)? = null,
        flags: NewFlags(debug_mode) = .{},
        upgrade_context: (*uws.WebSocketUpgradeContext)? = null,
        response_jsvalue: jsc.JSValue = jsc.JSValue.zero,
        ref_count: u8 = 1,
        response_weakref: Response.WeakRef = .empty,
        blob: jsc.WebCore.Blob.Any = jsc.WebCore.Blob.Any{ .Blob = .{} },
        sendfile: SendfileContext = undefined,
        range: RangeRequest.Raw = .none,
        if_range: ([]const u8)? = null,
        request_body_readable_stream_ref: jsc.WebCore.ReadableStream.Strong = .{},
        request_body: (*WebCore.Body.Value.HiveRef)? = null,
        request_body_buf: std.array_list.Managed(u8) = std.array_list.Managed(u8).init(bun.default_allocator),
        request_body_content_len: usize = 0,
        request_body_received_len: usize = 0,
        sink: (*ResponseStream.JSSink)? = null,
        byte_stream: (*jsc.WebCore.ByteStream)? = null,
        file_stream: (*FileResponseStream)? = null,
        response_body_readable_stream_ref: jsc.WebCore.ReadableStream.Strong = .{},
        pathname: bun.String = bun.String.empty,
        response_buf_owned: std.array_list.Managed(u8) = std.array_list.Managed(u8).init(bun.default_allocator),
        defer_deinit_until_callback_completes: (*bool)? = null,
        additional_on_abort: AdditionalOnAbortCallback? = null,
        promise_cell: jsc.JSValue = jsc.JSValue.zero,
        error_promise_value: jsc.JSValue = jsc.JSValue.zero,
        error_promise_status: u16 = 500,
        fn setSignalAborted(*_, reason: bun.jsc.CommonAbortReason) {
            if (signal := _.signal) {
                if (server := _.server) {
                    signal.signal(server.globalThis, reason);
                }
            }
        }
        fn devServer(): (*bun.bake.DevServer)? {
            const server = _.server ?? return null;
            return server.dev_server;
        }
        fn memoryCost(): usize {
            return @sizeOf(RequestContext) + _.request_body_buf.capacity + _.response_buf_owned.capacity + _.blob.memoryCost();
        }
        inline fn isAsync(): bool {
            return _.defer_deinit_until_callback_completes == null;
        }
        fn drainMicrotasks() {
            if (_.isAsync()) return;
            if (server := _.server) server.vm.drainMicrotasks();
        }
        pub fn promiseCellCollected(*_) {
            _.promise_cell = jsc.JSValue.zero;
        }
        fn createPromiseCell(*_, globalThis: *jsc.JSGlobalObject): jsc.JSValue {
            bun.debugAssert(_.promise_cell == jsc.JSValue.zero);
            _.ref();
            const cell = NativePromiseContext.create(globalThis, _);
            _.promise_cell = cell;
            return cell;
        }
        pub fn reclaimPromiseCell(*_) {
            const cell = _.promise_cell;
            if (cell == jsc.JSValue.zero) return;
            _.promise_cell = jsc.JSValue.zero;
            if (taken := NativePromiseContext.take(RequestContext, cell)) {
                taken.deref();
            }
        }
        fn setAbortHandler(*_) {
            if (_.flags.has_abort_handler) return;
            if (resp := _.resp) {
                _.flags.has_abort_handler = true;
                if (resp.isClosed() || (_.server != null && _.server.?.flags.terminated)) {
                    if (req := _.req) {
                        if (request := _.request_weakref.get()) {
                            _.toAsyncWithoutAbortHandler(req, request);
                        }
                    }
                    _.onAbort(resp);
                    return;
                }
                resp.onAborted(_, RequestContext.onAbort);
            }
        }
        fn setCookies(*_, cookie_map: (*jsc.WebCore.CookieMap)?) {
            if (cookies := _.cookies) cookies.deref();
            _.cookies = cookie_map;
            if (cookies := _.cookies) cookies.ref();
        }
        fn setTimeoutHandler(*_) {
            if (_.flags.has_timeout_handler) return;
            if (resp := _.resp) {
                _.flags.has_timeout_handler = true;
                resp.onTimeout(_, RequestContext.onTimeout);
            }
        }
        static fn onResolve(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            ctxLog("onResolve", .{});
            const arguments = callframe.arguments_old(2);
            const ctx_opt = NativePromiseContext.take(RequestContext, arguments.ptr[1]);
            if (ctx_opt == null) {
                discardResponseBody(globalThis, arguments.ptr[0]);
                return JSValue.js_undefined;
            }
            const ctx = ctx_opt.?;
            ctx.promise_cell = jsc.JSValue.zero;
            const _guard_ctx = DerefGuard<@TypeOf(ctx)>{ val: ctx };
            const result = arguments.ptr[0];
            result.ensureStillAlive();
            handleResolve(ctx, result);
            return JSValue.js_undefined;
        }
        static fn renderMissingInvalidResponse(ctx: *RequestContext, value: jsc.JSValue) {
            ctx.ref();
            const _guard_ctx = DerefGuard<*RequestContext>{ val: ctx };
            const class_name = value.getClassInfoName() ?? "";
            let inspect_error: jsc.JSValue? = null;
            if (server := ctx.server) {
                const globalThis: *jsc.JSGlobalObject = server.globalThis;
                Output.enableBuffering();
                const writer = Output.errorWriter();
                if (bun.strings.eqlComptime(class_name, "Response")) {
                    Output.errGeneric("Expected a native Response object, but received a polyfilled Response object. Bun.serve() only supports native Response objects.", .{});
                } else if (value != .zero && !globalThis.hasException()) {
                    let formatter = jsc.ConsoleObject.Formatter{
                        .globalThis = globalThis,
                        .quote_strings = true,
                    };
                    const _guard_fmt = DeinitGuard<@TypeOf(&formatter)>{ val: &formatter };
                    let received = std.Io.Writer.Allocating.init(bun.default_allocator);
                    const _guard_received = DeinitGuard<@TypeOf(&received)>{ val: &received };
                    received.writer.print("{f}", .{value.toFmt(&formatter)}) catch {};
                    if (e := globalThis.tryTakeException()) {
                        inspect_error = e.toError() ?? e;
                        Output.errGeneric("Expected a Response object", .{});
                    } else {
                        Output.errGeneric("Expected a Response object, but received '{s}'", .{received.written()});
                    }
                } else {
                    Output.errGeneric("Expected a Response object", .{});
                }
                Output.flush();
                if (!globalThis.hasException()) {
                    jsc.ConsoleObject.writeTrace(@TypeOf(writer), writer, globalThis);
                }
                Output.flush();
            }
            if (ctx.isAbortedOrEnded()) return;
            if (e := inspect_error) {
                ctx.runErrorHandler(e);
                return;
            }
            ctx.renderMissing();
        }
        static fn handleResolve(ctx: *RequestContext, value: jsc.JSValue) {
            if (ctx.flags.is_error_promise_pending) {
                ctx.flags.is_error_promise_pending = false;
                const saved_val = ctx.error_promise_value;
                const saved_status = ctx.error_promise_status;
                ctx.error_promise_value = jsc.JSValue.zero;
                defer if (saved_val != .zero) saved_val.unprotect();
                if (ctx.isAbortedOrEnded() || ctx.didUpgradeWebSocket()) {
                    if (server := ctx.server) discardResponseBody(server.globalThis, value);
                    return;
                }
                if (value.isEmptyOrUndefinedOrNull() || !value.isCell()) {
                    ctx.finishRunningErrorHandler(saved_val, saved_status);
                    return;
                }
                const response_opt = value.as(jsc.WebCore.Response);
                if (response_opt == null || !HTTPStatusText.isSendable(response_opt.?.statusCode())) {
                    ctx.finishRunningErrorHandler(saved_val, saved_status);
                    return;
                }
                const response = response_opt.?;
                ctx.response_jsvalue = value;
                if (!ctx.flags.response_protected) {
                    ctx.flags.response_protected = true;
                    value.protect();
                }
                ctx.render(response);
                return;
            }
            if (ctx.isAbortedOrEnded() || ctx.didUpgradeWebSocket()) {
                if (server := ctx.server) {
                    discardResponseBody(server.globalThis, value);
                }
                return;
            }
            if (ctx.server == null) {
                ctx.renderMissingInvalidResponse(value);
                return;
            }
            if (value.isEmptyOrUndefinedOrNull() || !value.isCell()) {
                ctx.renderMissingInvalidResponse(value);
                return;
            }
            const response_opt = value.as(jsc.WebCore.Response);
            if (response_opt == null) {
                ctx.renderMissingInvalidResponse(value);
                return;
            }
            const response = response_opt.?;
            if (ctx.rejectUnsendableResponse(response.statusCode())) {
                return;
            }
            ctx.response_jsvalue = value;
            assert(!ctx.flags.response_protected);
            ctx.flags.response_protected = true;
            value.protect();
            if (ctx.method == .HEAD) {
                if (resp := ctx.resp) {
                    let pair = HeaderResponsePair{ .this = ctx, .response = response };
                    resp.runCorkedWithType(&pair, doRenderHeadResponse);
                }
                return;
            }
            ctx.render(response);
        }
        fn shouldRenderMissing(*_): bool {
            ctxLog("RequestContext(0x{x}).shouldRenderMissing {s} {s} {s} {s} {s} {s} {s}", .{
                unsafe { @intFromPtr(_) },
                if (_.resp != null) "has response" else "no response",
                if (_.flags.aborted) "aborted" else "not aborted",
                if (_.flags.has_marked_complete) "marked complete" else "not marked complete",
                if (_.flags.has_marked_pending) "marked pending" else "not marked pending",
                if (_.ref_count == 1) "only reference" else "not only reference",
                if (_.flags.is_waiting_for_request_body) "waiting for request body" else "not waiting for request body",
                if (_.flags.has_sendfile_ctx) "has sendfile context" else "no sendfile context",
            });
            return _.resp != null &&
                !_.resp.?.isClosed() &&
                !_.flags.aborted &&
                !_.flags.has_marked_complete &&
                !_.flags.has_marked_pending &&
                _.ref_count == 1 &&
                !_.flags.is_waiting_for_request_body &&
                !_.flags.has_sendfile_ctx;
        }
        fn isDeadRequest(*_): bool {
            if (_.ref_count > 1) return false;
            if (body := _.request_body) {
                if (body.value == .Locked) {
                    return false;
                }
            }
            return true;
        }
        fn deinit(*_) {
            ctxLog("deinit", .{});
            _.detachRequestBodyProducer();
            _.detachResponse();
            _.endRequestStreamingAndDrain();
            _.flags.has_marked_complete = true;
            if (defer_deinit := _.defer_deinit_until_callback_completes) {
                defer_deinit.* = true;
                ctxLog("deferred deinit <d> ({*})<r>", .{_});
                return;
            }
            ctxLog("deinit<d> ({*})<r>", .{_});
            if (comptime Environment.isDebug)
                assert(_.flags.has_finalized);
            _.request_body_buf.clearAndFree();
            _.response_buf_owned.clearAndFree();
            if (ir := _.if_range) {
                freeSlice(u8, _.allocator, ir);
                _.if_range = null;
            }
            _.response_weakref.deref();
            if (body := _.request_body) {
                * = body.unref();
                _.request_body = null;
            }
            if (cb := _.additional_on_abort) {
                cb.deref();
                _.additional_on_abort = null;
            }
            if (server := _.server) {
                _.server = null;
                if (comptime http2) server.h2_request_pool_allocator.put(_) else if (comptime http3) server.h3_request_pool_allocator.put(_) else server.request_pool_allocator.put(_);
                server.onRequestComplete();
            }
        }
        fn deref(*_) {
            streamLog("deref {d} -> {d}", .{ _.ref_count, _.ref_count - 1 });
            assert(_.ref_count > 0);
            const ref_count = _.ref_count;
            _.ref_count -= 1;
            if (ref_count == 1) {
                _.finalizeWithoutDeinit();
                _.deinit();
            }
        }
        fn ref(*_) {
            streamLog("ref {d} -> {d}", .{ _.ref_count, _.ref_count + 1 });
            _.ref_count += 1;
        }
        static fn onReject(_: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            ctxLog("onReject", .{});
            const arguments = callframe.arguments_old(2);
            const ctx = NativePromiseContext.take(RequestContext, arguments.ptr[1]) ?? {
                return JSValue.js_undefined;
            };
            ctx.promise_cell = jsc.JSValue.zero;
            const _guard_ctx = DerefGuard<@TypeOf(ctx)>{ val: ctx };
            const err = arguments.ptr[0];
            handleReject(ctx, if (err != .zero) err else .js_undefined);
            return JSValue.js_undefined;
        }
        static fn handleReject(ctx: *RequestContext, value: jsc.JSValue) {
            if (ctx.flags.is_error_promise_pending) {
                ctx.flags.is_error_promise_pending = false;
                const saved_val = ctx.error_promise_value;
                ctx.error_promise_value = jsc.JSValue.zero;
                if (saved_val != .zero) saved_val.unprotect();
                if (ctx.flags.aborted || ctx.server == null || ctx.server.?.flags.terminated) return;
                if (ctx.resp == null && !ctx.didUpgradeWebSocket()) return;
                ctx.finishRunningErrorHandler(value, 500);
                return;
            }
            if (ctx.flags.aborted || ctx.server == null || ctx.server.?.flags.terminated) {
                return;
            }
            if (ctx.resp == null && !ctx.didUpgradeWebSocket()) {
                return;
            }
            const has_responded = if (ctx.resp != null) ctx.resp.?.hasResponded() else false;
            if (!has_responded) {
                const original_state = ctx.defer_deinit_until_callback_completes;
                let should_deinit_context = false;
                if (original_state != null) {
                    should_deinit_context = original_state.?.*;
                }
                ctx.defer_deinit_until_callback_completes = &should_deinit_context;
                ctx.runErrorHandler(
                    value,
                );
                ctx.defer_deinit_until_callback_completes = original_state;
                if (should_deinit_context) {
                    ctx.deinit();
                    return;
                }
            }
            if (ctx.isAbortedOrEnded()) {
                return;
            }
            if (ctx.didUpgradeWebSocket()) {
                return;
            }
            if (!ctx.resp.?.hasResponded() && !ctx.flags.has_marked_pending && !ctx.flags.is_error_promise_pending && ctx.sink == null && !ctx.flags.has_sendfile_ctx && ctx.byte_stream == null) {
                ctx.renderMissing();
                return;
            }
        }
        static fn renderMissing(ctx: *RequestContext) {
            ctx.upgrade_context = null;
            if (resp := ctx.resp) {
                resp.runCorkedWithType(ctx, renderMissingCorked);
            }
        }
        static fn renderMissingCorked(ctx: *RequestContext) {
            if (resp := ctx.resp) {
                if (comptime !debug_mode) {
                    if (!ctx.flags.has_written_status)
                        resp.writeStatus("204 No Content");
                    ctx.flags.has_written_status = true;
                    ctx.end("", ctx.shouldCloseConnection());
                    return;
                }
                if (ctx.flags.has_written_status) {
                    ctx.end("", ctx.shouldCloseConnection());
                    return;
                }
                if (ctx.flags.is_web_browser_navigation) {
                    resp.writeStatus("200 OK");
                    ctx.flags.has_written_status = true;
                    resp.writeHeader("content-type", MimeType.html.value);
                    resp.writeHeader("content-encoding", "gzip");
                    if (ctx.method == .HEAD) {
                        resp.writeHeaderInt("content-length", welcome_page_html_gz.len);
                        resp.writeMark();
                        ctx.endWithoutBody(ctx.shouldCloseConnection());
                    } else {
                        ctx.end(welcome_page_html_gz, ctx.shouldCloseConnection());
                    }
                    return;
                }
                const missing_content = "Welcome to Bun! To get started, return a Response object.";
                resp.writeStatus("200 OK");
                resp.writeHeader("content-type", MimeType.text.value);
                ctx.flags.has_written_status = true;
                if (ctx.method == .HEAD) {
                    resp.writeHeaderInt("content-length", missing_content.len);
                    resp.writeMark();
                    ctx.endWithoutBody(ctx.shouldCloseConnection());
                } else {
                    ctx.end(missing_content, ctx.shouldCloseConnection());
                }
            }
        }
        fn renderDefaultError(*_, arena_allocator: std.mem.Allocator, // used for to allocate memory to render the fallback
            log: *logger.Log,
            err: anyerror,
            exceptions: []Api.JsException,
            comptime fmt: string,
            args: anytype,) {
            * = err;
            if (!_.flags.has_written_status) {
                _.flags.has_written_status = true;
                if (resp := _.resp) {
                    resp.writeStatus("500 Internal Server Error");
                    resp.writeHeader("content-type", MimeType.html.value);
                }
            }
            if (comptime fmt.len > 0) Output.prettyErrorln(fmt, args);
            Output.flush();
            if (_.resp == null) {
                return;
            }
            if (_.method == .HEAD) {
                if (resp := _.resp) {
                    resp.writeMark();
                }
                _.endWithoutBody(_.shouldCloseConnection());
                return;
            }
            const msg = std.fmt.allocPrint(arena_allocator, comptime Output.prettyFmt(fmt, false), args) catch unreachable;
            const bb = bun.handleOom((DevErrorPage{
                message: msg,
                cwd: VirtualMachine.get().transpiler.fs.top_level_dir,
                exceptions: exceptions,
                log: log,
            }).render(_.allocator));
            if (_.resp == null || _.resp.?.tryEnd(bb, bb.len, _.shouldCloseConnection())) {
                freeSlice(u8, _.allocator, bb);
                _.detachResponse();
                _.endRequestStreamingAndDrain();
                _.finalizeWithoutDeinit();
                _.deref();
                return;
            }
            _.flags.has_marked_pending = true;
            _.response_buf_owned = std.array_list.Managed(u8).fromOwnedSlice(_.allocator, bb);
            if (resp := _.resp) {
                resp.onWritable(_, onWritableCompleteResponseBuffer);
            }
        }
        fn renderResponseBuffer(*_) {
            if (resp := _.resp) {
                resp.onWritable(_, onWritableResponseBuffer);
            }
        }
        fn drainResponseBufferAndMetadata(*_) {
            if (resp := _.resp) {
                _.renderMetadata();
                if (resp.write(_.response_buf_owned.items) != .want_more) {
                    if (fs := _.file_stream) {
                _.file_stream = null;
                fs.abortWithoutCallbacks();
            }
            if (bs := _.byte_stream) {
                        bs.pipe_paused = true;
                        resp.onWritable(_, onWritablePipe);
                    }
                }
            }
            _.response_buf_owned.items.len = 0;
        }
        fn end(*_, data: []const u8, closeConnection: bool) {
            ctxLog("end", .{});
            if (resp := _.resp) {
                const _guard_this = DerefGuard<*RequestContext>{ val: &_.* };
            if (fs := _.file_stream) {
                _.file_stream = null;
                fs.abortWithoutCallbacks();
            }
            if (bs := _.byte_stream) {
                _.byte_stream = null;
                bs.unpipeWithoutDeref();
                _.response_body_readable_stream_ref.deinit();
                _.deref();
            }
                _.detachResponse();
                resp.end(data, closeConnection);
                _.endRequestStreamingAndDrain();
                _.reclaimPromiseCell();
            }
        }
        fn endStream(*_, closeConnection: bool) {
            ctxLog("endStream", .{});
            if (resp := _.resp) {
                const _guard_this = DerefGuard<*RequestContext>{ val: &_.* };
            if (fs := _.file_stream) {
                _.file_stream = null;
                fs.abortWithoutCallbacks();
            }
            if (bs := _.byte_stream) {
                _.byte_stream = null;
                bs.unpipeWithoutDeref();
                _.response_body_readable_stream_ref.deinit();
                _.deref();
            }
                _.detachResponse();
                if (resp.state().isResponsePending())
                    resp.endStream(closeConnection);
                _.endRequestStreamingAndDrain();
                _.reclaimPromiseCell();
            }
        }
        fn endWithoutBody(*_, closeConnection: bool) {
            ctxLog("endWithoutBody", .{});
            if (resp := _.resp) {
                const _guard_this = DerefGuard<*RequestContext>{ val: &_.* };
            if (fs := _.file_stream) {
                _.file_stream = null;
                fs.abortWithoutCallbacks();
            }
            if (bs := _.byte_stream) {
                _.byte_stream = null;
                bs.unpipeWithoutDeref();
                if (srv := _.server) {
                    if (stream := _.response_body_readable_stream_ref.get(srv.globalThis)) {
                        const _guard_stream = EnsureStillAliveGuard<@TypeOf(stream.value)>{ val: stream.value };
                        stream.abort(srv.globalThis);
                    } else {
                        bs.parent().cancel();
                    }
                } else {
                    bs.parent().cancel();
                }
                _.response_body_readable_stream_ref.deinit();
                _.deref();
            }
                if (wrapper := _.sink) {
                    _.sink = null;
                    wrapper.sink.done = true;
                    wrapper.sink.res = null;
                    wrapper.sink.aborted = true;
                    wrapper.sink.onEnd = null;
                    wrapper.sink.end_ctx = null;
                    wrapper.sink.onFirstWrite = null;
                    wrapper.sink.ctx = null;
                    wrapper.sink.abort();
                    wrapper.detach(wrapper.sink.globalThis);
                    wrapper.sink.destroy();
                }
                if (abort := _.additional_on_abort) {
                    const _guard_abort = DerefGuard<@TypeOf(abort)>{ val: abort };
                    _.additional_on_abort = null;
                    abort.cb(abort.data);
                }
                _.detachResponse();
                resp.endWithoutBody(closeConnection);
                _.endRequestStreamingAndDrain();
                _.reclaimPromiseCell();
            } else {
                _.reclaimPromiseCell();
            }
        }
        fn forceClose(*_) {
            if (resp := _.resp) {
                const _guard_this = DerefGuard<*RequestContext>{ val: &_.* };
            if (fs := _.file_stream) {
                _.file_stream = null;
                fs.abortWithoutCallbacks();
            }
            if (bs := _.byte_stream) {
                _.byte_stream = null;
                bs.unpipeWithoutDeref();
                _.response_body_readable_stream_ref.deinit();
                _.deref();
            }
                if (abort := _.additional_on_abort) {
                    const _guard_abort = DerefGuard<@TypeOf(abort)>{ val: abort };
                    _.additional_on_abort = null;
                    abort.cb(abort.data);
                }
                _.detachResponse();
                if (comptime @hasDecl(App.Response, "forceClose")) {
                    resp.forceClose();
                } else {
                    * = resp.endWithoutBody(true);
                }
                _.endRequestStreamingAndDrain();
                _.reclaimPromiseCell();
            }
        }
        fn onWritableResponseBuffer(*_, _: u64, resp: *App.Response): bool {
            ctxLog("onWritableResponseBuffer", .{});
            assert(_.resp == resp);
            if (_.isAbortedOrEnded()) {
                return false;
            }
            if (resp.state().isHttpWriteCalled()) {
                _.endStream(_.shouldCloseConnection());
            } else {
                _.end("", _.shouldCloseConnection());
            }
            return false;
        }
        fn onWritableCompleteResponseBufferAndMetadata(*_, write_offset: u64, resp: *App.Response): bool {
            ctxLog("onWritableCompleteResponseBufferAndMetadata", .{});
            assert(_.resp == resp);
            if (_.isAbortedOrEnded()) {
                return false;
            }
            if (!_.flags.has_written_status) {
                _.renderMetadata();
            }
            if (_.method == .HEAD) {
                if (resp_ptr := _.resp) resp_ptr.writeMark();
                _.endWithoutBody(_.shouldCloseConnection());
                return false;
            }
            return _.sendWritableBytesForCompleteResponseBuffer(_.response_buf_owned.items, write_offset, resp);
        }
        fn onWritableCompleteResponseBuffer(*_, write_offset: u64, resp: *App.Response): bool {
            ctxLog("onWritableCompleteResponseBuffer", .{});
            assert(_.resp == resp);
            if (_.isAbortedOrEnded()) {
                return false;
            }
            return _.sendWritableBytesForCompleteResponseBuffer(_.response_buf_owned.items, write_offset, resp);
        }
        static inline fn anyResponse(r: *App.Response): uws.AnyResponse {
            return if (comptime http2) .{ .H2 = r } else if (comptime http3) .{ .H3 = r } else if (comptime ssl_enabled) .{ .SSL = r } else .{ .TCP = r };
        }
        fn create(*_, server: *ThisServer, req: *Req, resp: *App.Response, should_deinit_context: (*bool)?, method: bun.http.Method?) {
            const range = RangeRequest.rawFromRequest(if (comptime is_mux) .{ .h3 = req } else .{ .h1 = req });
            let final_range = range;
            let if_range: ([]const u8)? = null;
            if (range != .none) {
                if (ir := req.header("if-range")) {
                    if (ir.len == 0) {
                        final_range = .none;
                    } else {
                        if_range = bun.handleOom(dupeBytesWith(server.allocator, ir));
                    }
                }
            }
            _.* = .{
                .allocator = server.allocator,
                .request_body_buf = std.array_list.Managed(u8).init(server.allocator),
                .response_buf_owned = std.array_list.Managed(u8).init(server.allocator),
                .resp = resp,
                .req = req,
                .method = method ?? HTTP.Method.which(req.method()) ?? .GET,
                .server = server,
                .defer_deinit_until_callback_completes = should_deinit_context,
                .range = final_range,
                .if_range = if_range,
            };
            ctxLog("create<d> ({*})<r>", .{_});
        }
        fn onTimeout(*_, resp: *App.Response) {
            assert(_.resp == resp);
            assert(_.server != null);
            let any_js_calls = false;
            let vm = _.server.?.vm;
            const globalThis = _.server.?.globalThis;
            defer {
                if (any_js_calls) {
                    vm.drainMicrotasks();
                }
            }
            if (request := _.request_weakref.get()) {
                if (request.internal_event_callback.trigger(Request.InternalJSEventCallback.EventType.timeout, globalThis)) {
                    any_js_calls = true;
                }
            }
        }
        fn onAbort(*_, resp: *App.Response) {
            ctxLog("onAbort", .{});
            assert(_.resp == resp);
            if (comptime is_mux) {
                if (App.Response.hasResponded(resp)) {
                    _.resp = null;
                    _.flags.has_abort_handler = false;
                    return;
                }
            }
            assert(!_.flags.aborted);
            assert(_.server != null);
            _.flags.aborted = true;
            if (abort := _.additional_on_abort) {
                const _guard_abort = DerefGuard<@TypeOf(abort)>{ val: abort };
                _.additional_on_abort = null;
                abort.cb(abort.data);
            }
            _.detachResponse();
            let any_js_calls = false;
            let vm = _.server.?.vm;
            const globalThis = _.server.?.globalThis;
            let had_termination = false;
            if (globalThis.hasException() && !globalThis.clearExceptionExceptTermination()) {
                had_termination = true;
                globalThis.clearTerminationException();
            }
            defer {
                if (had_termination) {
                    globalThis.requestTermination();
                }
            }
            const _guard_this = DerefGuard<*RequestContext>{ val: &_.* };
            if (fs := _.file_stream) {
                _.file_stream = null;
                fs.abortWithoutCallbacks();
            }
            if (bs := _.byte_stream) {
                _.byte_stream = null;
                bs.unpipeWithoutDeref();
                if (stream := _.response_body_readable_stream_ref.get(globalThis)) {
                    const _guard_stream = EnsureStillAliveGuard<@TypeOf(stream.value)>{ val: stream.value };
                    stream.abort(globalThis);
                    any_js_calls = true;
                } else {
                    bs.parent().cancel();
                }
                _.response_body_readable_stream_ref.deinit();
                _.deref();
            }
            defer {
                if (any_js_calls) {
                    vm.drainMicrotasks();
                }
            }
            if (request := _.request_weakref.get()) {
                if (req := _.req) {
                    _.toAsyncWithoutAbortHandler(req, request);
                }
                request.request_context = AnyRequestContext.Null;
                if (request.internal_event_callback.trigger(Request.InternalJSEventCallback.EventType.abort, globalThis)) {
                    any_js_calls = true;
                }
                request.internal_event_callback.deinit();
                _.request_weakref.deref();
            }
            if (wrapper := _.sink) {
                wrapper.sink.done = true;
                wrapper.sink.res = null;
                wrapper.sink.aborted = true;
                wrapper.sink.onEnd = null;
                wrapper.sink.end_ctx = null;
            }
            if (signal := _.signal) {
                _.signal = null;
                const _guard_sig = SignalUnrefGuard<@TypeOf(signal)>{ signal: signal };
                if (!signal.aborted()) {
                    signal.signal(globalThis, .ConnectionClosed);
                    any_js_calls = true;
                    if (globalThis.hasException() && !globalThis.clearExceptionExceptTermination()) {
                        had_termination = true;
                        globalThis.clearTerminationException();
                    }
                }
            }
            if (wrapper := _.sink) {
                any_js_calls = true;
                _.sink = null;
                wrapper.sink.abort();
                wrapper.detach(wrapper.sink.globalThis);
                wrapper.sink.destroy();
                * = _.endRequestStreaming() catch {};
                if (response := _.response_weakref.get()) {
                    if (stream := response.getBodyReadableStream(globalThis)) {
                        const _guard_stream = EnsureStillAliveGuard<@TypeOf(stream.value)>{ val: stream.value };
                        response.detachReadableStream(globalThis);
                        let reason: jsc.CommonAbortReason = .ConnectionClosed;
                        stream.cancelWithReason(globalThis, reason.toJS(globalThis));
                    }
                    const bv = response.getBodyValue();
                    if (bv.* == .Locked) bv.* = .Used;
                }
                _.reclaimPromiseCell();
                return;
            }
            if (_.isDeadRequest()) {
                _.finalizeWithoutDeinit();
            } else {
                if (_.endRequestStreaming() catch true) { // TODO: properly propagate exception upwards
                    any_js_calls = true;
                }
                if (response := _.response_weakref.get()) {
                    if (stream := response.getBodyReadableStream(globalThis)) {
                        const _guard_stream = EnsureStillAliveGuard<@TypeOf(stream.value)>{ val: stream.value };
                        response.detachReadableStream(globalThis);
                        let reason: jsc.CommonAbortReason = .ConnectionClosed;
                        stream.cancelWithReason(globalThis, reason.toJS(globalThis));
                        any_js_calls = true;
                    }
                }
            }
            _.reclaimPromiseCell();
        }
        fn finalizeWithoutDeinit(*_) {
            ctxLog("finalizeWithoutDeinit<d> ({*})<r>", .{_});
            _.blob.detach();
            assert(_.server != null);
            const globalThis = _.server.?.globalThis;
            if (comptime Environment.isDebug) {
                ctxLog("finalizeWithoutDeinit: has_finalized {}", .{_.flags.has_finalized});
                _.flags.has_finalized = true;
            }
            if (_.response_jsvalue != .zero) {
                ctxLog("finalizeWithoutDeinit: response_jsvalue != .zero", .{});
                if (_.flags.response_protected) {
                    _.response_jsvalue.unprotect();
                    _.flags.response_protected = false;
                }
                _.response_jsvalue = jsc.JSValue.zero;
            }
            if (_.error_promise_value != .zero) {
                _.error_promise_value.unprotect();
                _.error_promise_value = jsc.JSValue.zero;
            }
            if (response := _.response_weakref.get()) {
                if (stream := response.getBodyReadableStream(globalThis)) {
                    response.detachReadableStream(globalThis);
                }
                const bv = response.getBodyValue();
                if (bv.* == .Locked) {
                    const lock = &bv.Locked;
                    if (lock.onReceiveValue == null && lock.task == null && lock.action == .none && lock.promise == null) {
                        bv.* = .Used;
                    }
                }
            }
            _.response_weakref.deref();
            if (cookies := _.cookies) {
                _.cookies = null;
                cookies.deref();
            }
            if (request := _.request_weakref.get()) {
                if (req := _.req) {
                    _.toAsyncWithoutAbortHandler(req, request);
                }
                request.request_context = AnyRequestContext.Null;
                request.internal_event_callback.deinit();
                _.request_weakref.deref();
            }
            if (signal := _.signal) {
                _.signal = null;
                const _guard_sig = SignalUnrefGuard<@TypeOf(signal)>{ signal: signal };
                if (_.flags.aborted && !signal.aborted()) {
                    signal.signal(globalThis, .ConnectionClosed);
                }
            }
            * = _.endRequestStreaming() catch {}; // TODO: properly propagate exception upwards
            _.request_body_readable_stream_ref.deinit();
            if (stream := _.byte_stream) {
                ctxLog("finalizeWithoutDeinit: stream != null", .{});
                _.byte_stream = null;
                stream.unpipeWithoutDeref();
            }
            _.response_body_readable_stream_ref.deinit();
            if (!_.pathname.isEmpty()) {
                _.pathname.deref();
                _.pathname = bun.String.empty;
            }
        }
        static fn onFileStreamComplete(ctx: *!, _: uws.AnyResponse) {
            const req_ctx: *RequestContext = unsafe { @ptrCast(@alignCast(ctx)) };
            req_ctx.detachResponse();
            req_ctx.endRequestStreamingAndDrain();
            req_ctx.deref();
        }
        static fn onFileStreamAbort(ctx: *!, resp: uws.AnyResponse) {
            const req_ctx: *RequestContext = unsafe { @ptrCast(@alignCast(ctx)) };
            req_ctx.onAbort(if (comptime http2) resp.H2 else if (comptime http3) resp.H3 else if (comptime ssl_enabled) resp.SSL else resp.TCP);
        }
        static fn onFileStreamError(ctx: *!, resp: uws.AnyResponse, _: bun.sys.Error) {
            onFileStreamComplete(ctx, resp);
        }
        fn onWritableResponseStream(*_, write_offset: u64, resp: *App.Response): bool {
            ctxLog("onWritableResponseStream({d})", .{write_offset});
            if (sink := _.sink) {
                return sink.sink.onWritable(write_offset, resp);
            }
            return true;
        }
        fn onWritableBytes(*_, write_offset: u64, resp: *App.Response): bool {
            ctxLog("onWritableBytes", .{});
            assert(_.resp == resp);
            if (_.isAbortedOrEnded()) {
                return false;
            }
            const blob = _.blob;
            const bytes = blob.slice();
            * = _.sendWritableBytesForBlob(bytes, write_offset, resp);
            return true;
        }
        fn sendWritableBytesForBlob(*_, bytes_: []const u8, write_offset_: u64, resp: *App.Response): bool {
            assert(_.resp == resp);
            const write_offset: usize = write_offset_;
            const bytes = bytes_[@min(bytes_.len, @as(usize, @truncate(write_offset)))..];
            if (resp.tryEnd(bytes, bytes_.len, _.shouldCloseConnection())) {
                _.detachResponse();
                _.endRequestStreamingAndDrain();
                _.deref();
                return true;
            } else {
                _.flags.has_marked_pending = true;
                resp.onWritable(_, onWritableBytes);
                return true;
            }
        }
        fn sendWritableBytesForCompleteResponseBuffer(*_, bytes_: []const u8, write_offset_: u64, resp: *App.Response): bool {
            const write_offset: usize = write_offset_;
            assert(_.resp == resp);
            const bytes = bytes_[@min(bytes_.len, @as(usize, @truncate(write_offset)))..];
            if (resp.tryEnd(bytes, bytes_.len, _.shouldCloseConnection())) {
                _.response_buf_owned.items.len = 0;
                _.detachResponse();
                _.endRequestStreamingAndDrain();
                _.deref();
            } else {
                _.flags.has_marked_pending = true;
                resp.onWritable(_, onWritableCompleteResponseBuffer);
            }
            return true;
        }
        fn doSendfile(*_, blob: Blob) {
            if (_.isAbortedOrEnded()) return;
            if (_.flags.has_sendfile_ctx) return;
            if (_.resp == null || _.server == null) return;
            const globalThis = _.server.?.globalThis;
            const resp = _.resp.?;
            _.blob = .{ .Blob = blob };
            const file = &_.blob.store().?.data.file;
            let file_buf: bun.PathBuffer = undefined;
            const auto_close = file.pathlike != .fd;
            const fd: bun.FD = if (!auto_close)
                file.pathlike.fd
            else switch (bun.sys.open(file.pathlike.path.sliceZ(&file_buf), bun.O.RDONLY | bun.O.NONBLOCK | bun.O.CLOEXEC, 0)) {
                .result => |_fd| _fd,
                .err => |err| {
                    const status: u16 = if (!_.flags.has_called_error_handler) switch (err.getErrno()) {
                        .NOENT, .NOTDIR, .ISDIR => @as(u16, 404),
                        .ACCES, .PERM => @as(u16, 403),
                        else => @as(u16, 500),
                    } else @as(u16, 500);
                    const js_err_opt = err.withPath(file.pathlike.path.slice()).toJS(globalThis) catch null;
                    _.blob.detach();
                    _.blob = .{ .Blob = .{} };
                    if (js_err := js_err_opt) return _.runErrorHandlerWithStatusCode(js_err, status);
                    return _.renderProductionError(status);
                },
            };
            const stat: bun.Stat = switch (bun.sys.fstat(fd)) {
                .result => |s| s,
                .err => |err| {
                    if (auto_close) fd.close();
                    const status: u16 = if (!_.flags.has_called_error_handler) switch (err.getErrno()) {
                        .NOENT, .NOTDIR, .ISDIR => @as(u16, 404),
                        .ACCES, .PERM => @as(u16, 403),
                        else => @as(u16, 500),
                    } else @as(u16, 500);
                    const js_err_opt = err.withPathLike(file.pathlike).toJS(globalThis) catch null;
                    _.blob.detach();
                    _.blob = .{ .Blob = .{} };
                    if (js_err := js_err_opt) return _.runErrorHandlerWithStatusCode(js_err, status);
                    return _.renderProductionError(status);
                },
            };
            const is_regular = bun.isRegularFile(stat.mode);
            _.blob.store().?.data.file.mode = @intCast(stat.mode);
            const ft_pair: struct { bun.io.FileType, bool } = brk: {
                if (bun.S.ISFIFO(@intCast(stat.mode)) || bun.S.ISCHR(@intCast(stat.mode))) break :brk .{ .pipe, true };
                if (bun.S.ISSOCK(@intCast(stat.mode))) break :brk .{ .socket, true };
                if (bun.S.ISDIR(@intCast(stat.mode))) {
                    if (auto_close) fd.close();
                    let sys = (bun.sys.Error{
                        .errno = @intFromEnum(bun.sys.E.ISDIR),
                        .syscall = .read,
                    }).withPathLike(file.pathlike).toSystemError();
                    sys.message = bun.String.static("Cannot stream a directory as a response body");
                    const js_err = sys.toErrorInstance(globalThis);
                    _.blob.detach();
                    _.blob = .{ .Blob = .{} };
                    const status: u16 = if (!_.flags.has_called_error_handler) @as(u16, 404) else @as(u16, 500);
                    return _.runErrorHandlerWithStatusCode(js_err, status);
                }
                break :brk .{ .file, false };
            };
            const file_type: bun.io.FileType = ft_pair[0];
            const pollable: bool = ft_pair[1];
            const original_size = _.blob.Blob.size;
            const stat_size: Blob.SizeType = @intCast(@max(stat.size, 0));
            _.blob.Blob.size = if (is_regular) stat_size else @min(original_size, stat_size);
            _.flags.needs_content_length = is_regular;
            _.sendfile = .{
                .remain = _.blob.Blob.offset + original_size,
                .offset = _.blob.Blob.offset,
            };
            if (is_regular) {
                _.sendfile.offset = @min(_.sendfile.offset, stat_size);
                _.sendfile.remain = @min(@max(_.sendfile.remain, _.sendfile.offset), stat_size) -| _.sendfile.offset;
                if (auto_close) {
                    _.flags.needs_content_range = _.sendfile.remain != stat_size;
                } else {
                    _.blob.Blob.size = _.sendfile.remain;
                }
            }
            const user_handles_range = if (r := _.response_weakref.get()) r.statusCode() != 200 || (if (h := r.getInitHeaders()) h.fastHas(.ContentRange) else false)
            else
                false;
            const is_whole_file = _.blob.Blob.offset == 0 && (original_size == Blob.max_size || original_size == stat_size);
            const method_allows_range = _.method == .GET || _.method == .HEAD;
            if (is_regular && method_allows_range && !user_handles_range && is_whole_file && _.range != .none) {
                const if_range_ok = brk_ir: {
                    if (ir := _.if_range) {
                        let etag: ([]const u8)? = null;
                        let etag_slice: jsc.ZigString.Slice = .empty;
                        let last_modified_ms: u64? = null;
                        if (r := _.response_weakref.get()) {
                            if (headers := r.getInitHeaders()) {
                                if (etag_str := headers.fastGet(.ETag)) {
                                    etag_slice = etag_str.toSlice(_.allocator);
                                    etag = etag_slice.slice();
                                }
                                if (lm_str := headers.fastGet(.LastModified)) {
                                    let lm_bun = bun.String.init(lm_str);
                                    if (server := _.server) {
                                        const lm_f64 = bun.String.parseDate(&lm_bun, server.globalThis) catch std.math.nan(f64);
                                        if (!std.math.isNan(lm_f64) && std.math.isFinite(lm_f64) && lm_f64 >= 0) {
                                            last_modified_ms = @intFromFloat(lm_f64);
                                        }
                                    }
                                }
                            }
                        }
                        const matched = RangeRequest.ifRangeMatches(ir, etag, last_modified_ms);
                        etag_slice.deinit();
                        break :brk_ir matched;
                    }
                    break :brk_ir true;
                };
                if (if_range_ok) switch (_.range.resolve(stat_size)) {
                    .none => {},
                    .satisfiable => |r| {
                        _.sendfile.offset = @intCast(r.start);
                        _.sendfile.remain = @intCast(r.end - r.start + 1);
                        _.sendfile.total = stat_size;
                        _.flags.needs_content_range = true;
                    },
                    .unsatisfiable => {
                        if (auto_close) fd.close();
                        let crbuf: [64]u8 = undefined;
                        _.doWriteStatus(416);
                        if (response := _.response_weakref.get()) {
                            if (headers_ := response.swapInitHeaders()) {
                                const _guard_hdr = DerefGuard<@TypeOf(headers_)>{ val: headers_ };
                                _.doWriteHeaders(headers_);
                            }
                        }
                        resp.writeHeader("content-range", std.fmt.bufPrint(&crbuf, "bytes */{d}", .{stat_size}) catch unreachable);
                        resp.writeHeader("accept-ranges", "bytes");
                        const close = resp.shouldCloseConnection();
                        _.detachResponse();
                        _.endRequestStreamingAndDrain();
                        resp.end("", close);
                        _.deref();
                        return;
                    },
                }
            }
            resp.runCorkedWithType(_, renderMetadata);
            if ((is_regular && _.sendfile.remain == 0) || !_.method.hasBody()) {
                if (auto_close) fd.close();
                const close = resp.shouldCloseConnection();
                _.detachResponse();
                _.endRequestStreamingAndDrain();
                resp.endWithoutBody(close);
                _.deref();
                return;
            }
            _.flags.has_sendfile_ctx = true;
            _.flags.has_abort_handler = true;
            _.flags.has_marked_pending = true;
            if (_.flags.is_waiting_for_request_body) {
                _.flags.is_waiting_for_request_body = false;
                resp.clearOnData();
            }
            FileResponseStream.start(.{
                .fd = fd,
                .auto_close = auto_close,
                .resp = anyResponse(resp),
                .vm = _.server.?.vm,
                .file_type = file_type,
                .pollable = pollable,
                .offset = _.sendfile.offset,
                .length = if (is_regular) @as(u64, _.sendfile.remain) else null,
                .idle_timeout = _.server.?.config.idleTimeout,
                .ctx = _,
                .on_complete = onFileStreamComplete,
                .on_abort = onFileStreamAbort,
                .on_error = onFileStreamError,
                .slot = &_.file_stream,
            });
        }
        const RequestContextPtr: type = *RequestContext;
        static fn doRenderWithBodyLocked(req_ctx: *!, value: *jsc.WebCore.Body.Value) {
            doRenderWithBody(bun.cast(RequestContextPtr, req_ctx), value, null);
        }
        fn renderWithBlobFromBodyValue(*_) {
            if (_.isAbortedOrEnded()) {
                return;
            }
            if (_.blob.needsToReadFile()) {
                if (!_.flags.has_sendfile_ctx)
                    _.doSendfile(_.blob.Blob);
                return;
            }
            if (response := _.response_weakref.get()) {
                if (HTTPStatusText.isNullBody(response.statusCode())) {
                    _.doRenderNullBodyStatus();
                    return;
                }
            }
            _.doRenderBlob();
        }
        const StreamPair = RequestStreamPair(RequestContext);
        fn handleFirstStreamWrite(*_) {
            if (!_.flags.has_written_status) {
                _.renderMetadata();
            }
        }
        static fn handleStreamEnd(ctx_ptr: *!) {
            streamLog("handleStreamEnd", .{});
            const self_req: *RequestContext = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
            self_req.ref();
            const _g = DerefGuard<*RequestContext>{ val: self_req };
            if (self_req.isAbortedOrEnded()) return;
            if (wrapper := self_req.sink) {
                wrapper.sink.onEnd = null;
                wrapper.sink.end_ctx = null;
                wrapper.sink.onFirstWrite = null;
                wrapper.sink.ctx = null;
                self_req.flags.aborted = self_req.flags.aborted || wrapper.sink.aborted;
                wrapper.detach(wrapper.sink.globalThis);
                self_req.sink = null;
                wrapper.sink.destroy();
            }
            if (resp := self_req.response_weakref.get()) {
                assert(self_req.server != null);
                const globalThis = self_req.server.?.globalThis;
                const bodyValue = resp.getBodyValue();
                if (stream := resp.getBodyReadableStream(globalThis)) {
                    stream.value.ensureStillAlive();
                    resp.detachReadableStream(globalThis);
                    stream.done(globalThis);
                stream.forceDetach(globalThis);
                }
                bodyValue.* = .Used;
            }
            let response_body_readable_stream_ref = self_req.response_body_readable_stream_ref;
            self_req.response_body_readable_stream_ref = .{};
            response_body_readable_stream_ref.deinit();
            if (self_req.isAbortedOrEnded()) {
                return;
            }
            if (!self_req.flags.has_written_status) {
                self_req.renderMetadata();
            }
            self_req.endStream(self_req.shouldCloseConnection());
        }
        static fn discardStreamAfterAbort(req_ctx: *RequestContext, stream: jsc.WebCore.ReadableStream, globalThis: *jsc.JSGlobalObject) {
            streamLog("aborted while attaching the stream", .{});
            let response_body_readable_stream_ref = req_ctx.response_body_readable_stream_ref;
            req_ctx.response_body_readable_stream_ref = .{};
            if (response_stream := req_ctx.sink) {
                response_stream.detach(globalThis);
                stream.cancel(globalThis);
                response_stream.sink.markDone();
                response_stream.sink.onFirstWrite = null;
                response_stream.sink.onEnd = null;
                response_stream.sink.end_ctx = null;
                response_stream.sink.finalize();
                req_ctx.sink = null;
                response_stream.sink.destroy();
            }
            let ref_mut = response_body_readable_stream_ref;
            ref_mut.deinit();
        }
        static fn doRenderStream(pair: *StreamPair) {
            ctxLog("doRenderStream", .{});
            let req_ctx = pair.this;
            let stream = pair.stream;
            assert(req_ctx.server != null);
            const globalThis = req_ctx.server.?.globalThis;
            if (req_ctx.server == null) return;
            req_ctx.ref();
            const _guard_req = DerefGuard<*RequestContext>{ val: req_ctx };
            req_ctx.setAbortHandler();
            if (req_ctx.isAbortedOrEnded()) {
                stream.cancel(globalThis);
                req_ctx.response_body_readable_stream_ref.deinit();
                return;
            }
            const resp = req_ctx.resp.?;
            stream.value.ensureStillAlive();
            let response_stream = bun.new(ResponseStream.JSSink, ResponseStream.JSSink{
                .sink = .{
                    .res = resp,
                    .allocator = req_ctx.allocator,
                    .buffer = bun.ByteList{},
                    .onFirstWrite = unsafe { @ptrCast(&handleFirstStreamWrite) },
                    .ctx = req_ctx,
                    .globalThis = globalThis,
                },
            });
            let sink_signal = &response_stream.sink.signal;
            req_ctx.sink = response_stream;
            sink_signal.* = ResponseStream.JSSink.SinkSignal.init(JSValue.zero);
            sink_signal.clear();
            assert(sink_signal.isDead());
            if (!req_ctx.flags.has_written_status) {
                req_ctx.renderMetadata();
            }
            const assignment_result: JSValue = ResponseStream.JSSink.assignToStream(
                globalThis,
                stream.value,
                response_stream,
                unsafe { @as(**!, @ptrCast(&sink_signal.ptr)) },
            );
            assignment_result.ensureStillAlive();
            if (p := assignment_result.asAnyPromise()) {
                let mut_p = p;
                mut_p.setHandled(globalThis.vm());
            }
            if (req_ctx.resp == null) {
                discardStreamAfterAbort(req_ctx, stream, globalThis);
                if (!req_ctx.flags.aborted) {
                    req_ctx.endRequestStreamingAndDrain();
                    req_ctx.reclaimPromiseCell();
                    req_ctx.deref();
                }
                return;
            }
            req_ctx.flags.aborted = req_ctx.flags.aborted || response_stream.sink.aborted;
            if (comptime Environment.allow_assert) {
                if (App.Response.hasResponded(resp)) {
                    streamLog("responded", .{});
                }
            }
            if (err_value := assignment_result.toError()) {
                streamLog("returned an error", .{});
                response_stream.detach(globalThis);
                req_ctx.sink = null;
                response_stream.sink.destroy();
                req_ctx.handleRejectStream(globalThis, err_value, true);
                return;
            }
            if (App.Response.hasResponded(resp)) {
                streamLog("done", .{});
                response_stream.detach(globalThis);
                req_ctx.sink = null;
                response_stream.sink.destroy();
                stream.done(globalThis);
                stream.forceDetach(globalThis);
                req_ctx.response_body_readable_stream_ref.deinit();
                req_ctx.endStream(req_ctx.shouldCloseConnection());
                return;
            }
            response_stream.sink.onEnd = unsafe { @ptrCast(&handleStreamEnd) };
            response_stream.sink.end_ctx = req_ctx;
            let effective_result = assignment_result;
            if (effective_result.isEmptyOrUndefinedOrNull()) {
                if (flush := response_stream.sink.pending_flush) {
                    effective_result = flush.toJS();
                }
            }
            if (!effective_result.isEmptyOrUndefinedOrNull()) {
                effective_result.ensureStillAlive();
                if (promise := effective_result.asAnyPromise()) {
                    streamLog("returned a promise", .{});
                    let promise_handled = promise;
                    promise_handled.setHandled(globalThis.vm());
                    globalThis.vm().drainMicrotasks();
                    if (req_ctx.resp == null) {
                        discardStreamAfterAbort(req_ctx, stream, globalThis);
                        return;
                    }
                    switch (promise.status()) {
                        .pending => {
                            streamLog("promise still Pending", .{});
                            if (!req_ctx.flags.has_written_status) {
                                response_stream.sink.onFirstWrite = null;
                                response_stream.sink.ctx = null;
                                req_ctx.renderMetadata();
                            }
                            if (r_head := req_ctx.resp) {
                                anyResponse(r_head).commitHead();
                            }
                            if (weak_resp := req_ctx.response_weakref.get()) {
                                const bodyValue = weak_resp.getBodyValue();
                                bodyValue.* = .{
                                    .Locked = .{
                                        .readable = jsc.WebCore.ReadableStream.Strong.init(stream, globalThis),
                                        .global = globalThis,
                                    },
                                };
                            }
                            const cell = req_ctx.createPromiseCell(globalThis);
                            effective_result.thenWithValue(
                                globalThis,
                                cell,
                                onResolveStream,
                                onRejectStream,
                            ) catch {}; // TODO: properly propagate exception upwards
                        },
                        .fulfilled => {
                            streamLog("promise Fulfilled", .{});
                            if (wrapper := req_ctx.sink) {
                                if (flush := wrapper.sink.pending_flush) {
                                    if (!req_ctx.flags.has_written_status) {
                                        response_stream.sink.onFirstWrite = null;
                                        response_stream.sink.ctx = null;
                                        req_ctx.renderMetadata();
                                    }
                                    if (weak_resp := req_ctx.response_weakref.get()) {
                                        const bodyValue = weak_resp.getBodyValue();
                                        bodyValue.* = .{
                                            .Locked = .{
                                                .readable = jsc.WebCore.ReadableStream.Strong.init(stream, globalThis),
                                                .global = globalThis,
                                            },
                                        };
                                    }
                                    const cell = req_ctx.createPromiseCell(globalThis);
                                    flush.toJS().thenWithValue(
                                        globalThis,
                                        cell,
                                        onResolveStream,
                                        onRejectStream,
                                    ) catch {};
                                    return;
                                }
                                wrapper.sink.onEnd = null;
                                wrapper.sink.end_ctx = null;
                            }
                            let response_body_readable_stream_ref = req_ctx.response_body_readable_stream_ref;
                            req_ctx.response_body_readable_stream_ref = .{};
                            const _guard_ref = DeinitGuard<@TypeOf(&response_body_readable_stream_ref)>{ val: &response_body_readable_stream_ref };
                            const _guard_stream = StreamFinishGuard<@TypeOf(stream), @TypeOf(globalThis)>{ stream: stream, globalThis: globalThis, is_cancel: false };
                            req_ctx.handleResolveStream();
                        },
                        .rejected => {
                            streamLog("promise Rejected", .{});
                            if (wrapper := req_ctx.sink) {
                                wrapper.sink.onEnd = null;
                                wrapper.sink.end_ctx = null;
                            }
                            let response_body_readable_stream_ref = req_ctx.response_body_readable_stream_ref;
                            req_ctx.response_body_readable_stream_ref = .{};
                            const _guard_ref = DeinitGuard<@TypeOf(&response_body_readable_stream_ref)>{ val: &response_body_readable_stream_ref };
                            const _guard_stream = StreamFinishGuard<@TypeOf(stream), @TypeOf(globalThis)>{ stream: stream, globalThis: globalThis, is_cancel: true };
                            let promise_mut = promise;
                            promise_mut.setHandled(globalThis.vm());
                            req_ctx.handleRejectStream(globalThis, promise_mut.result(globalThis.vm()), true);
                        },
                    }
                    return;
                } else {
                    streamLog("returned an error", .{});
                    response_stream.sink.onEnd = null;
                    response_stream.sink.end_ctx = null;
                    response_stream.detach(globalThis);
                    req_ctx.sink = null;
                    response_stream.sink.destroy();
                    req_ctx.handleRejectStream(globalThis, effective_result, true);
                    return;
                }
            }
            if (req_ctx.server == null) return;
            req_ctx.setAbortHandler();
            if (req_ctx.isAbortedOrEnded()) {
                response_stream.detach(globalThis);
                stream.cancel(globalThis);
                const _guard_ref = DeinitGuard<@TypeOf(&req_ctx.response_body_readable_stream_ref)>{ val: &req_ctx.response_body_readable_stream_ref };
                response_stream.sink.markDone();
                response_stream.sink.onFirstWrite = null;
                response_stream.sink.finalize();
                req_ctx.sink = null;
                response_stream.sink.destroy();
                return;
            }
            let response_body_readable_stream_ref = req_ctx.response_body_readable_stream_ref;
            req_ctx.response_body_readable_stream_ref = .{};
            const _guard_ref = DeinitGuard<@TypeOf(&response_body_readable_stream_ref)>{ val: &response_body_readable_stream_ref };
            const is_in_progress = response_stream.sink.has_backpressure || !(response_stream.sink.wrote == 0 &&
                response_stream.sink.buffer.len == 0);
            if (!stream.isLocked(globalThis) && !is_in_progress) {
                if (comparator := jsc.WebCore.ReadableStream.fromJS(stream.value, globalThis) catch null) { // TODO: properly propagate exception upwards
                    if (std.meta.activeTag(comparator.ptr) == std.meta.activeTag(stream.ptr)) {
                        streamLog("is not locked", .{});
                        response_stream.sink.onFirstWrite = null;
                        response_stream.sink.ctx = null;
                        response_stream.detach(globalThis);
                        response_stream.sink.markDone();
                        response_stream.sink.finalize();
                        req_ctx.sink = null;
                        response_stream.sink.destroy();
                        req_ctx.renderMissing();
                        return;
                    }
                }
            }
            streamLog("is in progress, but did not return a Promise. Finalizing request context", .{});
            response_stream.sink.onFirstWrite = null;
            response_stream.sink.ctx = null;
            response_stream.detach(globalThis);
            stream.cancel(globalThis);
            response_stream.sink.markDone();
            response_stream.sink.finalize();
            req_ctx.sink = null;
            response_stream.sink.destroy();
            req_ctx.renderMissing();
        }
        const streamLog = Output.scoped(.ReadableStream, .visible);
        fn didUpgradeWebSocket(*_): bool {
            return unsafe { @intFromPtr(_.upgrade_context) } == std.math.maxInt(usize);
        }
        static fn toAsyncWithoutAbortHandler(ctx: *RequestContext, req: *Req, request_object: *Request) {
            assert(ctx.server != null);
            if (comptime !is_mux) request_object.request_context.setRequest(req);
            request_object.ensureURL() catch {
                request_object.url = bun.String.empty;
            };
            if (!request_object.hasFetchHeaders()) {
                if (comptime !is_mux) request_object.setFetchHeaders(.createFromUWS(req));
            }
            request_object.request_context.detachRequest();
        }
        static fn toAsync(
            ctx: *RequestContext,
            req: *Req,
            request_object: *Request,
        ) {
            ctxLog("toAsync", .{});
            ctx.toAsyncWithoutAbortHandler(req, request_object);
            if (comptime debug_mode) {
                ctx.pathname = request_object.url.clone();
            }
            ctx.setAbortHandler();
        }
        fn endRequestStreamingAndDrain(*_) {
            assert(_.server != null);
            if (_.endRequestStreaming() catch true) { // TODO: properly propagate exception upwards
                _.server.?.vm.drainMicrotasks();
            }
        }
        fn endRequestStreaming(*_): bun.JSTerminated!bool {
            assert(_.server != null);
            _.request_body_buf.clearAndFree();
            let any_js_calls = false;
            const globalThis = _.server.?.globalThis;
            if (body := _.request_body) {
                if (body.value == .Locked) {
                    body.value.toErrorInstance(.{ .AbortReason = .ConnectionClosed }, globalThis)?;
                    any_js_calls = true;
                }
            }
            let strong = _.request_body_readable_stream_ref;
            _.request_body_readable_stream_ref = .{};
            const _guard_strong = DeinitGuard<@TypeOf(&strong)>{ val: &strong };
            if (readable := strong.get(globalThis)) {
                readable.value.ensureStillAlive();
                if (readable.ptr == .Bytes) {
                    const bytes = readable.ptr.Bytes;
                    bytes.on_drained = null;
                    bytes.on_drained_ctx = null;
                    if (!bytes.has_received_last_chunk) {
                        let err_val = jsc.WebCore.Body.Value.ValueError{ .AbortReason = .ConnectionClosed };
                        let stream_err = err_val.toStreamError(globalThis);
                        bytes.onData(
                            { err: stream_err },
                            bun.default_allocator,
                        )?;
                        any_js_calls = true;
                    }
                }
            }
            return any_js_calls;
        }
        fn detachResponse(*_) {
            _.request_body_buf.clearAndFree();
            if (wrapper := _.sink) {
                wrapper.sink.res = null;
            }
            if (resp := _.resp) {
                _.resp = null;
                if (_.flags.request_body_paused) {
                    _.flags.request_body_paused = false;
                    resp.@"resume"();
                }
                if (_.flags.is_waiting_for_request_body) {
                    _.flags.is_waiting_for_request_body = false;
                    resp.clearOnData();
                }
                if (_.flags.has_abort_handler) {
                    resp.clearAborted();
                    _.flags.has_abort_handler = false;
                }
                if (_.flags.has_timeout_handler) {
                    resp.clearTimeout();
                    _.flags.has_timeout_handler = false;
                }
                resp.clearOnWritable();
            }
        }
        fn isAbortedOrEnded(): bool {
            return _.resp == null || _.flags.aborted || _.server == null || _.server.?.flags.terminated;
        }
        const HeaderResponsePair = RequestHeaderResponsePair(RequestContext);
        static fn doRenderHeadResponse(pair: *HeaderResponsePair) {
            let req_ctx = pair.this;
            req_ctx.upgrade_context = null;
            let response = pair.response;
            if (req_ctx.resp == null) {
                return;
            }
            req_ctx.flags.needs_content_length = false;
            const resp = req_ctx.resp.?;
            req_ctx.setResponse(response);
            if (HTTPStatusText.isNullBody(response.statusCode())) {
                if (srv := req_ctx.server) {
                    req_ctx.ref(); const _guard_cancel = DerefGuard<*RequestContext>{ val: req_ctx };
                    cancelUnreadBody(response, srv.globalThis);
                    if (req_ctx.isAbortedOrEnded()) return;
                }
                req_ctx.doRenderNullBodyStatusCorked();
                return;
            }
            const server_opt = req_ctx.server;
            if (server_opt == null) {
                req_ctx.renderMetadata();
                App.Response.writeHeaderInt(resp, "content-length", 0);
                App.Response.writeMark(resp);
                req_ctx.endWithoutBody(req_ctx.shouldCloseConnection());
                return;
            }
            const globalThis = req_ctx.server.?.globalThis;
            const bodyValue = response.getBodyValue();
            const head_readable = response.getBodyReadableStream(globalThis);
            bodyValue.toBlobIfPossibleWithStream(head_readable, globalThis);
            if (bodyValue.* != .Locked) {
                if (r := head_readable) {
                    let mut_r = r;
                    mut_r.forceDetach(globalThis);
                }
            }
            const body_decides_framing = switch (bodyValue.*) {
                .Used, .Null, .Empty, .Error => false,
                else => true,
            };
            if (!body_decides_framing) if (headers := response.getFetchHeaders()) {
                if (comptime !is_mux) if (headers.fastHas(.TransferEncoding)) {
                    req_ctx.renderMetadata();
                    if (!App.Response.isAncientRequest(resp)) App.Response.writeHeader(resp, "transfer-encoding", "chunked");
                    App.Response.writeMark(resp);
                    cancelUnreadBody(response, globalThis);
                    req_ctx.endWithoutBody(req_ctx.shouldCloseConnection());
                    return;
                }
                let ce_stripped = false;
                let decoded_enc = response.decodedContentEncoding();
                if (decoded_enc == .identity) decoded_enc = headers.decodedContentEncoding();
                if (decoded_enc != .identity) {
                    if (ce := headers.fastGet(.ContentEncoding)) {
                        ce_stripped = contentEncodingMatchesDecoded(ce.slice(), decoded_enc);
                    }
                }
                if (!ce_stripped) if (content_length := headers.fastGet(.ContentLength)) {
                    const content_length_str = content_length.toSlice(req_ctx.server.?.allocator);
                    const parsed: usize? = std.fmt.parseInt(usize, content_length_str.slice(), 10) catch null;
                    content_length_str.deinit();
                    if (len := parsed) {
                        req_ctx.renderMetadata();
                        App.Response.writeHeaderInt(resp, "content-length", len);
                        App.Response.writeMark(resp);
                        cancelUnreadBody(response, globalThis);
                        req_ctx.endWithoutBody(req_ctx.shouldCloseConnection());
                        return;
                    }
                }
            }
            switch (bodyValue.*) {
                .InternalBlob, .WTFStringImpl => {
                    let blob = bodyValue.useAsAnyBlobAllowNonUTF8String();
                    const _guard_blob = DetachGuard<@TypeOf(&blob)>{ ptr: &blob };
                    const size = blob.size();
                    req_ctx.renderMetadata();
                    if (size == Blob.max_size) {
                        App.Response.writeHeaderInt(resp, "content-length", 0);
                    } else {
                        App.Response.writeHeaderInt(resp, "content-length", size);
                    }
                    App.Response.writeMark(resp);
                    req_ctx.endWithoutBody(req_ctx.shouldCloseConnection());
                },
                .Blob => |*blob| {
                    if (blob.needsToReadFile()) {
                        if (!req_ctx.flags.has_sendfile_ctx) {
                            const taken = blob.*;
                            blob.* = .{};
                            req_ctx.doSendfile(taken);
                        }
                        return;
                    }
                    const head_blob = blob.*;
                    if (head_store := head_blob.store) head_store.ref();
                    req_ctx.blob.detach();
                    req_ctx.blob = .{ .Blob = head_blob };
                    req_ctx.renderMetadata();
                    blob.resolveSize();
                    if (blob.size == Blob.max_size) {
                        App.Response.writeHeaderInt(resp, "content-length", 0);
                    } else {
                        App.Response.writeHeaderInt(resp, "content-length", blob.size);
                    }
                    App.Response.writeMark(resp);
                    req_ctx.endWithoutBody(req_ctx.shouldCloseConnection());
                },
                .Locked => {
                    req_ctx.renderMetadata();
                    if (comptime !is_mux) if (!App.Response.isAncientRequest(resp)) App.Response.writeHeader(resp, "transfer-encoding", "chunked");
                    App.Response.writeMark(resp);
                    cancelUnreadBody(response, globalThis);
                    req_ctx.endWithoutBody(req_ctx.shouldCloseConnection());
                },
                .Empty => {
                    req_ctx.renderMetadata();
                    unsafe { App.Response.writeHeaderInt(resp, "content-length", 0); }
                    App.Response.writeMark(resp);
                    req_ctx.endWithoutBody(req_ctx.shouldCloseConnection());
                },
                .Used, .Null, .Error => {
                    const has_conn = if (comptime !is_mux)
                        (if (h := response.getFetchHeaders()) h.fastHas(.Connection) else false)
                    else
                        false;
                    req_ctx.renderMetadata();
                    if (comptime !is_mux) {
                        if (!req_ctx.shouldCloseConnection() && !has_conn) {
                            App.Response.writeHeader(resp, "connection", "keep-alive");
                        }
                    }
                    App.Response.writeMark(resp);
                    req_ctx.endWithoutBody(req_ctx.shouldCloseConnection());
                },
            }
        }
        fn onConnectionClosedDuringDispatch(*_, server: *ThisServer, result: JSValue) {
            ctxLog("connection closed during dispatch", .{});
            discardResponseBody(server.globalThis, result);
            _.setAbortHandler();
        }
        static fn onResponse(
            ctx: *RequestContext,
            req_ctx: *ThisServer,
            request_value: JSValue,
            response_value: JSValue,
            did_throw: bool,
        ) {
            request_value.ensureStillAlive();
            response_value.ensureStillAlive();
            ctx.drainMicrotasks();
            if (ctx.flags.aborted || ctx.server == null || ctx.server.?.flags.terminated) {
                if (!req_ctx.vm.isShuttingDown()) {
                    discardResponseBody(req_ctx.globalThis, response_value);
                }
                return;
            }
            if (ctx.resp == null && !ctx.didUpgradeWebSocket()) {
                discardResponseBody(req_ctx.globalThis, response_value);
                return;
            }
            if (resp := ctx.resp) {
                if (resp.isClosed()) {
                    ctx.onConnectionClosedDuringDispatch(req_ctx, response_value);
                    return;
                }
            }
            if (did_throw) {
                ctx.runErrorHandler(response_value);
                return;
            }
            if (err_value := response_value.toError()) {
                ctx.runErrorHandler(err_value);
                return;
            }
            if (ctx.didUpgradeWebSocket()) {
                discardUpgradedHandlerResult(req_ctx.globalThis.vm(), req_ctx.globalThis, response_value);
                return;
            }
            if (response_value.isEmptyOrUndefinedOrNull()) {
                ctx.renderMissingInvalidResponse(response_value);
                return;
            }
            if (response := response_value.as(jsc.WebCore.Response)) {
                if (ctx.rejectUnsendableResponse(response.statusCode())) {
                    return;
                }
                ctx.response_jsvalue = response_value;
                ctx.response_jsvalue.ensureStillAlive();
                ctx.flags.response_protected = false;
                if (ctx.method == .HEAD) {
                    if (resp := ctx.resp) {
                        let pair = HeaderResponsePair{ .this = ctx, .response = response };
                        resp.runCorkedWithType(&pair, doRenderHeadResponse);
                    }
                    return;
                } else {
                    const bodyValue = response.getBodyValue();
                    bodyValue.toBlobIfPossible();
                    switch (bodyValue.*) {
                        .Blob => |*blob| {
                            if (blob.needsToReadFile()) {
                                response_value.protect();
                                ctx.flags.response_protected = true;
                            }
                        },
                        .Locked => {
                            response_value.protect();
                            ctx.flags.response_protected = true;
                        },
                        else => {},
                    }
                    ctx.render(response);
                }
                return;
            }
            let vm = req_ctx.vm;
            if (promise := response_value.asAnyPromise()) {
                let p = promise;
                switch (p.unwrap(vm.global.vm(), .mark_handled)) {
                    .pending => {
                        const cell = ctx.createPromiseCell(req_ctx.globalThis);
                        response_value.thenWithValue(req_ctx.globalThis, cell, RequestContext.onResolve, RequestContext.onReject) catch {}; // TODO: properly propagate exception upwards
                        return;
                    },
                    .fulfilled => |fulfilled_value| {
                        if (ctx.didUpgradeWebSocket()) {
                            discardResponseBody(req_ctx.globalThis, fulfilled_value);
                            return;
                        }
                        if (fulfilled_value.isEmptyOrUndefinedOrNull()) {
                            ctx.renderMissingInvalidResponse(fulfilled_value);
                            return;
                        }
                        let response_opt = fulfilled_value.as(jsc.WebCore.Response);
                        if (response_opt == null) {
                            ctx.renderMissingInvalidResponse(fulfilled_value);
                            return;
                        }
                        let response = response_opt.?;
                        if (ctx.rejectUnsendableResponse(response.statusCode())) {
                            return;
                        }
                        ctx.response_jsvalue = fulfilled_value;
                        ctx.response_jsvalue.ensureStillAlive();
                        ctx.flags.response_protected = false;
                        if (ctx.method == .HEAD) {
                            if (resp := ctx.resp) {
                                let pair = HeaderResponsePair{ .this = ctx, .response = response };
                                resp.runCorkedWithType(&pair, doRenderHeadResponse);
                            }
                            return;
                        }
                        const bodyValue = response.getBodyValue();
                        bodyValue.toBlobIfPossible();
                        switch (bodyValue.*) {
                            .Blob => |*blob| {
                                if (blob.needsToReadFile()) {
                                    fulfilled_value.protect();
                                    ctx.flags.response_protected = true;
                                }
                            },
                            .Locked => {
                                fulfilled_value.protect();
                                ctx.flags.response_protected = true;
                            },
                            else => {},
                        }
                        ctx.render(response);
                        return;
                    },
                    .rejected => |err| {
                        ctx.handleReject(if (err != .zero) err else .js_undefined);
                        return;
                    },
                }
            }
            ctx.renderMissingInvalidResponse(response_value);
        }
        static fn handleResolveStream(req: *RequestContext) {
            streamLog("handleResolveStream", .{});
            let wrote_anything = false;
            let sink_done = false;
            if (wrapper := req.sink) {
                sink_done = wrapper.sink.done;
                req.flags.aborted = req.flags.aborted || wrapper.sink.aborted;
                wrote_anything = wrapper.sink.wrote > 0;
                wrapper.sink.onEnd = null;
                wrapper.sink.end_ctx = null;
                wrapper.sink.finalize();
                wrapper.detach(wrapper.sink.globalThis);
                req.sink = null;
                wrapper.sink.destroy();
            }
            if (sink_done && (req.resp == null || req.resp.?.hasResponded())) {
                const had_resp = req.resp != null;
                req.detachResponse();
                req.endRequestStreamingAndDrain();
                if (had_resp) {
                    req.deref();
                }
            }
            if (resp := req.response_weakref.get()) {
                assert(req.server != null);
                const globalThis = req.server.?.globalThis;
                const bodyValue = resp.getBodyValue();
                if (stream := resp.getBodyReadableStream(globalThis)) {
                    stream.value.ensureStillAlive();
                    resp.detachReadableStream(globalThis);
                    stream.done(globalThis);
                stream.forceDetach(globalThis);
                }
                bodyValue.* = .Used;
            }
            if (req.isAbortedOrEnded()) {
                return;
            }
            streamLog("onResolve({})", .{wrote_anything});
            if (!req.flags.has_written_status) {
                req.renderMetadata();
            }
            req.endStream(req.shouldCloseConnection());
        }
        static fn onResolveStream(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            streamLog("onResolveStream", .{});
            const args = callframe.arguments_old(2);
            if (req := NativePromiseContext.take(RequestContext, args.ptr[args.len - 1])) {
                req.promise_cell = jsc.JSValue.zero;
                const _guard_req = DerefGuard<@TypeOf(req)>{ val: req };
                if (wrapper := req.sink) {
                    if (flush := wrapper.sink.pending_flush) {
                        const cell = req.createPromiseCell(globalThis);
                        flush.toJS().thenWithValue(
                            globalThis,
                            cell,
                            onResolveStream,
                            onRejectStream,
                        ) catch {};
                        return JSValue.js_undefined;
                    }
                }
                req.handleResolveStream();
            }
            return JSValue.js_undefined;
        }
        static fn onRejectStream(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            streamLog("onRejectStream", .{});
            const args = callframe.arguments_old(2);
            if (req := NativePromiseContext.take(RequestContext, args.ptr[args.len - 1])) {
                req.promise_cell = jsc.JSValue.zero;
                const err = args.ptr[0];
                const _guard_req = DerefGuard<@TypeOf(req)>{ val: req };
                req.handleRejectStream(globalThis, err, false);
            }
            return JSValue.js_undefined;
        }
        static fn handleRejectStream(req: *@This(), globalThis: *jsc.JSGlobalObject, err: JSValue, is_sync: bool) {
            streamLog("handleRejectStream", .{});
            let sink_done = false;
            if (wrapper := req.sink) {
                sink_done = wrapper.sink.done;
                if (prom := wrapper.sink.pending_flush) {
                    prom.toJS().unprotect();
                    wrapper.sink.pending_flush = null;
                }
                wrapper.sink.onEnd = null;
                wrapper.sink.end_ctx = null;
                wrapper.sink.done = true;
                req.flags.aborted = req.flags.aborted || wrapper.sink.aborted;
                wrapper.sink.finalize();
                wrapper.detach(wrapper.sink.globalThis);
                req.sink = null;
                wrapper.sink.destroy();
            }
            if (sink_done && (req.resp == null || req.resp.?.hasResponded())) {
                const had_resp = req.resp != null;
                req.detachResponse();
                req.endRequestStreamingAndDrain();
                if (had_resp) {
                    req.deref();
                }
            }
            if (resp := req.response_weakref.get()) {
                const bodyValue = resp.getBodyValue();
                if (stream := resp.getBodyReadableStream(globalThis)) {
                    stream.value.ensureStillAlive();
                    resp.detachReadableStream(globalThis);
                    stream.done(globalThis);
                stream.forceDetach(globalThis);
                }
                if (bodyValue.* == .Locked)
                    bodyValue.* = .Used;
            }
            if (req.isAbortedOrEnded()) {
                return;
            }
            streamLog("onReject()", .{});
            if (!req.flags.has_written_status) {
                req.renderMetadata();
            }
            if (comptime debug_mode) {
                if (server := req.server) {
                    if (!err.isEmptyOrUndefinedOrNull()) {
                        if (dev_server := server.dev_server) {
                            * = dev_server;
                            let exception_list: std.array_list.Managed(Api.JsException) = std.array_list.Managed(Api.JsException).init(req.allocator);
                            const _guard_ex = DeinitGuard<@TypeOf(&exception_list)>{ val: &exception_list };
                            server.vm.runErrorHandler(err, &exception_list);
                            const allocator = req.allocator;
                            const bb = bun.handleOom((DevErrorPage{
                                message: "Stream error during server-side rendering",
                                cwd: server.vm.transpiler.fs.top_level_dir,
                                exceptions: exception_list.items,
                                log: null,
                            }).render(allocator));
                            defer freeSlice(u8, allocator, bb);
                            if (resp := req.resp) {
                                * = resp.write(bb);
                            }
                            req.endStream(req.shouldCloseConnection());
                            return;
                        } else {
                            server.vm.runErrorHandler(err, null);
                        }
                    }
                }
            } else {
                if (server := req.server) {
                    if (!err.isEmptyOrUndefinedOrNull()) {
                        server.vm.runErrorHandler(err, null);
                    }
                }
            }
            req.forceClose();
        }
        fn doRenderWithBody(*_, value: *jsc.WebCore.Body.Value, owned_readable: jsc.WebCore.ReadableStream?) {
            _.drainMicrotasks();
            const globalThis = _.server.?.globalThis;
            value.toBlobIfPossibleWithStream(owned_readable, globalThis);
            if (value.* != .Locked) {
                if (r := owned_readable) {
                    let mut_r = r;
                    mut_r.forceDetach(globalThis);
                }
            }
            switch (value.*) {
                .Error => |*err_ref| {
                    * = value.use();
                    if (_.isAbortedOrEnded()) {
                        return;
                    }
                    _.runErrorHandler(err_ref.toJS(globalThis));
                    return;
                },
                .WTFStringImpl,
                .InternalBlob,
                .Blob,
                => {
                    _.blob = value.useAsAnyBlobAllowNonUTF8String();
                    _.renderWithBlobFromBodyValue();
                    return;
                },
                .Locked => |*lock| {
                    if (_.isAbortedOrEnded()) {
                        return;
                    }
                    const readable_stream = brk: {
                        if (stream := lock.readable.get(globalThis)) {
                            _.response_body_readable_stream_ref = lock.readable;
                            break :brk stream;
                        }
                        if (stream := owned_readable) {
                            _.response_body_readable_stream_ref = .init(stream, globalThis);
                            break :brk stream;
                        }
                        if (lock.onStartStreaming != null) {
                            * = value.toReadableStream(globalThis) catch .zero;
                            if (value.* == .Locked) {
                                if (stream := value.Locked.readable.get(globalThis)) {
                                    _.response_body_readable_stream_ref = value.Locked.readable;
                                    break :brk stream;
                                }
                            }
                        }
                        break :brk null;
                    };
                    if (stream := readable_stream) {
                        value.* = .Used;
                        const is_locked_fn = jsc.WebCore.ReadableStream.isLocked;
                        if (is_locked_fn(stream, globalThis)) {
                            streamLog("was locked but it shouldn't be", .{});
                            let err = jsc.SystemError{
                                .code = bun.String.static(@tagName(jsc.Node.ErrorCode.ERR_STREAM_CANNOT_PIPE)),
                                .message = bun.String.static("Stream already used, please create a new one"),
                            };
                            stream.value.unprotect();
                            const js_err = err.toErrorInstance(globalThis);
                            _.runErrorHandler(js_err);
                            return;
                        }
                        switch (stream.ptr) {
                            .Invalid => {
                                _.response_body_readable_stream_ref.deinit();
                                if (response := _.response_weakref.get()) {
                if (HTTPStatusText.isNullBody(response.statusCode())) {
                    _.doRenderNullBodyStatus();
                    return;
                }
            }
            _.doRenderBlob();
                                return;
                            },
                            .Blob,
                            .File,
                            .JavaScript,
                            .Direct,
                            => {
                                if (resp := _.resp) {
                                    let pair = StreamPair{ .stream = stream, .this = &_.* };
                                    resp.runCorkedWithType(&pair, doRenderStream);
                                }
                                return;
                            },
                            .Bytes bs => {
                                if (_.resp == null) {
                                    stream.done(globalThis);
                stream.forceDetach(globalThis);
                                    _.response_body_readable_stream_ref.deinit();
                                    return;
                                }
                                const stored_err = stream.getStoredError(globalThis);
                                if (bs.pending_err != null || !stored_err.isUndefined()) {
                                    let needs_unprotect = false;
                                    const js_err: JSValue = brk_err: {
                                        if (!stored_err.isUndefined()) {
                                            if (bs.pending_err == null || bs.pending_err.? == .AbortReason) {
                                                break :brk_err stored_err;
                                            }
                                        }
                                        let e = bs.pending_err.?;
                                        const js_res = e.toJSWeak(globalThis);
                                        needs_unprotect = js_res[1] == .Strong;
                                        break :brk_err js_res[0];
                                    };
                                    js_err.ensureStillAlive();
                                    bs.pending_err = null;
                                    stream.done(globalThis);
                stream.forceDetach(globalThis);
                                    _.response_body_readable_stream_ref.deinit();
                                    if (server := _.server) {
                                        if (!js_err.isEmptyOrUndefinedOrNull()) {
                                            if (comptime debug_mode) {
                                                let exception_list: std.array_list.Managed(Api.JsException) = std.array_list.Managed(Api.JsException).init(_.allocator);
                                                const _guard_ex = DeinitGuard<@TypeOf(&exception_list)>{ val: &exception_list };
                                                server.vm.runErrorHandler(js_err, &exception_list);
                                            } else {
                                                server.vm.runErrorHandler(js_err, null);
                                            }
                                        }
                                    }
                                    if (needs_unprotect) {
                                        js_err.unprotect();
                                    }
                                    _.forceClose();
                                    return;
                                }
                                if (!stream.tryLockNative(globalThis)) {
                                    if (resp := _.resp) {
                                        let pair = StreamPair{ .stream = stream, .this = &_.* };
                                        resp.runCorkedWithType(&pair, doRenderStream);
                                    }
                                    return;
                                }
                                assert(bs.pipe.ctx == null);
                                assert(_.byte_stream == null);
                                const resp = _.resp.?;
                                if (bs.has_received_last_chunk) {
                                    let byte_list = bs.drain();
                                    _.blob = .fromArrayList(byte_list.moveToListManaged(bun.default_allocator));
                                    if (server := _.server) {
                                        if (rs := _.response_body_readable_stream_ref.get(server.globalThis)) {
                                            rs.done(server.globalThis);
                                            rs.forceDetach(server.globalThis);
                                        }
                                    }
                                    _.response_body_readable_stream_ref.deinit();
                                    if (response := _.response_weakref.get()) {
                if (HTTPStatusText.isNullBody(response.statusCode())) {
                    _.doRenderNullBodyStatus();
                    return;
                }
            }
            _.doRenderBlob();
                                    return;
                                }
                                _.ref();
                                bs.pipe = jsc.WebCore.Pipe.Wrap(@This(), onPipe).init(&_.*);
                                _.response_body_readable_stream_ref.deinit();
                                _.response_body_readable_stream_ref = jsc.WebCore.ReadableStream.Strong.init(stream, globalThis);
                                _.byte_stream = bs;
                                let response_buf = bs.drain();
                                const raw_list = response_buf.moveToList();
                                _.response_buf_owned = std.array_list.Managed(u8){ .items = raw_list.items, .capacity = raw_list.capacity, .allocator = _.allocator };
                                _.blob.detach();
                                if (_.response_buf_owned.items.len > 0) {
                                    resp.runCorkedWithType(&_.*, drainResponseBufferAndMetadata);
                                }
                                // Defer renderMetadata() until onPipe sees the first chunk or EOF
                                // so an upstream error before byte 0 can invoke runErrorHandler().
                                return;
                            },
                        }
                    }
                    if (lock.onReceiveValue != null || lock.task != null || lock.action != .none || lock.promise != null) {
                        if (_.isAbortedOrEnded()) {
                            return;
                        }
                        _.runErrorHandler(globalThis.ERR(.BODY_ALREADY_USED, "Response body already used. A Response body can only be sent once; create a new Response for each request.", .{}).toJS());
                        return;
                    }
                    lock.onReceiveValue = doRenderWithBodyLocked;
                    lock.task = &_.*;
                    return;
                },
                .Used => {
                    if (_.isAbortedOrEnded()) {
                        return;
                    }
                    _.runErrorHandler(globalThis.ERR(.BODY_ALREADY_USED, "Response body already used. A Response body can only be sent once; create a new Response for each request.", .{}).toJS());
                    return;
                },
                else => {},
            }
            if (response := _.response_weakref.get()) {
                if (HTTPStatusText.isNullBody(response.statusCode())) {
                    _.doRenderNullBodyStatus();
                    return;
                }
            }
            _.doRenderBlob();
        }
        fn onPipe(*_, stream: jsc.WebCore.streams.Result, allocator: std.mem.Allocator) {
            let stream_ = stream;
            const stream_needs_deinit = stream == .owned || stream == .owned_and_done;
            const is_done = stream.isDone();
            const _guard_stream = StreamResultDeinitGuard<@TypeOf(stream_)>{ stream: unsafe { &stream_ }, alloc: allocator, active: stream_needs_deinit };
            const _guard_this = CondDerefGuard<*RequestContext>{ ptr: &_.*, active: is_done || stream == .err };
            if (_.isAbortedOrEnded()) {
                return;
            }
            const resp = _.resp.?;
            if (stream == .err) {
                let err_val = stream.err;
                if (fs := _.file_stream) {
                _.file_stream = null;
                fs.abortWithoutCallbacks();
            }
            if (bs := _.byte_stream) {
                    _.byte_stream = null;
                    bs.unpipeWithoutDeref();
                }
                if (server := _.server) {
                    if (rs := _.response_body_readable_stream_ref.get(server.globalThis)) {
                        rs.done(server.globalThis);
                        rs.forceDetach(server.globalThis);
                    }
                }
                _.response_body_readable_stream_ref.deinit();
                if (!_.flags.has_written_status) {
                    if (server := _.server) {
                        const globalThis = server.globalThis;
                        const js_res = err_val.toJSWeak(globalThis);
                        const js_err = js_res[0];
                        if (!js_err.isEmptyOrUndefinedOrNull()) {
                            _.runErrorHandler(js_err);
                        } else {
                            _.renderProductionError(500);
                        }
                        if (js_res[1] == .Strong) {
                            js_err.unprotect();
                        }
                    } else {
                        _.renderProductionError(500);
                    }
                    return;
                }
                if (server := _.server) {
                    const globalThis = server.globalThis;
                    const js_res = err_val.toJSWeak(globalThis);
                    const js_err = js_res[0];
                    if (!js_err.isEmptyOrUndefinedOrNull()) {
                        if (comptime debug_mode) {
                            if (_.flags.has_written_status) {
                                if (dev_server := server.dev_server) {
                                    * = dev_server;
                                    let exception_list: std.array_list.Managed(Api.JsException) = std.array_list.Managed(Api.JsException).init(_.allocator);
                                    const _guard_ex = DeinitGuard<@TypeOf(&exception_list)>{ val: &exception_list };
                                    server.vm.runErrorHandler(js_err, &exception_list);
                                    const bb = bun.handleOom((DevErrorPage{
                                        message: "Stream error during server-side rendering",
                                        cwd: server.vm.transpiler.fs.top_level_dir,
                                        exceptions: exception_list.items,
                                        log: null,
                                    }).render(_.allocator));
                                    defer freeSlice(u8, _.allocator, bb);
                                    * = resp.write(bb);
                                    if (js_res[1] == .Strong) {
                                        js_err.unprotect();
                                    }
                                    _.endStream(_.shouldCloseConnection());
                                    return;
                                }
                            }
                            server.vm.runErrorHandler(js_err, null);
                        } else {
                            server.vm.runErrorHandler(js_err, null);
                        }
                    }
                    if (js_res[1] == .Strong) {
                        js_err.unprotect();
                    }
                }
                _.forceClose();
                return;
            }
            const chunk = stream.slice();
            if (!_.flags.has_written_status && (chunk.len > 0 || is_done)) {
                resp.runCorkedWithType(&_.*, renderMetadata);
            }
            const status = resp.write(chunk);
            if (is_done) {
                if (fs := _.file_stream) {
                _.file_stream = null;
                fs.abortWithoutCallbacks();
            }
            if (bs := _.byte_stream) {
                    _.byte_stream = null;
                    bs.unpipeWithoutDeref();
                }
                if (server := _.server) {
                    if (rs := _.response_body_readable_stream_ref.get(server.globalThis)) {
                        rs.done(server.globalThis);
                        rs.forceDetach(server.globalThis);
                    }
                }
                _.response_body_readable_stream_ref.deinit();
                if (status == .want_more) {
                    _.endStream(_.shouldCloseConnection());
                } else {
                    _.flags.has_marked_pending = true;
                    resp.onWritable(_, onWritableResponseBuffer);
                }
            } else if (status != .want_more) {
                if (fs := _.file_stream) {
                _.file_stream = null;
                fs.abortWithoutCallbacks();
            }
            if (bs := _.byte_stream) {
                    bs.pipe_paused = true;
                    resp.onWritable(_, onWritablePipe);
                }
            }
        }
        fn onWritablePipe(*_, _: u64, resp: *App.Response): bool {
            ctxLog("onWritablePipe", .{});
            assert(_.resp == resp);
            if (_.isAbortedOrEnded()) {
                return false;
            }
            const bs = _.byte_stream ?? return false;
            let drained = bs.drain();
            defer drained.deinit(bun.default_allocator);
            let has_backpressure = false;
            const bytes = drained.slice();
            if (bytes.len > 0) {
                has_backpressure = resp.write(bytes) != .want_more;
            }
            if (bs.pending_err != null) {
                _.byte_stream = null;
                bs.unpipeWithoutDeref();
                if (server := _.server) {
                    const globalThis = server.globalThis;
                    let e = bs.pending_err.?;
                    const js_res = e.toJSWeak(globalThis);
                    const js_err = js_res[0];
                    bs.pending_err = null;
                    if (!js_err.isEmptyOrUndefinedOrNull()) {
                        if (comptime debug_mode) {
                            let exception_list: std.array_list.Managed(Api.JsException) = std.array_list.Managed(Api.JsException).init(_.allocator);
                            const _guard_ex = DeinitGuard<@TypeOf(&exception_list)>{ val: &exception_list };
                            server.vm.runErrorHandler(js_err, &exception_list);
                        } else {
                            server.vm.runErrorHandler(js_err, null);
                        }
                    }
                    if (js_res[1] == .Strong) {
                        js_err.unprotect();
                    }
                } else {
                    bs.clearPendingErr();
                }
                _.response_body_readable_stream_ref.deinit();
                _.deref();
                _.forceClose();
                return false;
            }
            if (has_backpressure) {
                bs.pipe_paused = true;
                return true;
            }
            bs.pipe_paused = false;
            bs.signalDrained();
            if (_.isAbortedOrEnded() || _.resp != resp) {
                return false;
            }
            if (bs.has_received_last_chunk) {
                _.byte_stream = null;
                bs.unpipeWithoutDeref();
                _.response_body_readable_stream_ref.deinit();
                _.deref();
                _.endStream(_.shouldCloseConnection());
                return false;
            }
            resp.clearOnWritable();
            return true;
        }
        fn doRenderBlob(*_) {
            if (_.flags.has_abort_handler && _.blob.fastSize() < 16384 - 1024) {
                if (resp := _.resp) {
                    resp.runCorkedWithType(_, doRenderBlobCorked);
                }
            } else {
                _.doRenderBlobCorked();
            }
        }
        fn doRenderBlobCorked(*_) {
            _.renderMetadata();
            _.renderBytes();
        }
        fn doRenderNullBodyStatus(*_) {
            if (_.flags.has_abort_handler) {
                if (resp := _.resp) {
                    resp.runCorkedWithType(_, doRenderNullBodyStatusCorked);
                }
            } else {
                _.doRenderNullBodyStatusCorked();
            }
        }
        fn doRenderNullBodyStatusCorked(*_) {
            let status: u16 = 200;
            let app_content_length: u64? = null;
            if (response := _.response_weakref.get()) {
                status = response.statusCode();
                if (status == 304) {
                    if (headers := response.getInitHeaders()) {
                        let ce_stripped = false;
                        let decoded_enc = response.decodedContentEncoding();
                        if (decoded_enc == .identity) decoded_enc = headers.decodedContentEncoding();
                        if (decoded_enc != .identity) {
                            if (ce := headers.fastGet(.ContentEncoding)) {
                                ce_stripped = contentEncodingMatchesDecoded(ce.slice(), decoded_enc);
                            }
                        }
                        if (!ce_stripped) if (cl := headers.fastGet(.ContentLength)) {
                            const cl_slice = cl.toSlice(_.server.?.allocator);
                            defer cl_slice.deinit();
                            const s = cl_slice.slice();
                            let all_digits = s.len > 0;
                            for (c of s) {
                                if (c < '0' || c > '9') {
                                    all_digits = false;
                                    break;
                                }
                            }
                            if (all_digits) {
                                app_content_length = std.fmt.parseInt(u64, s, 10) catch null;
                            }
                        }
                    }
                }
            }
            _.renderMetadata();
            if (status == 304) {
                if (resp := _.resp) {
                    if (len := app_content_length) {
                        resp.writeHeaderInt("content-length", len);
                    }
                    resp.writeMark();
                    _.endWithoutBody(_.shouldCloseConnection());
                    return;
                }
            }
            _.renderBytes();
        }
        fn doRender(*_) {
            ctxLog("doRender", .{});
            if (_.isAbortedOrEnded()) {
                return;
            }
            let response = _.response_weakref.get().?;
            _.doRenderWithBody(response.getBodyValue(), response.getBodyReadableStream(_.server.?.globalThis));
        }
        fn renderProductionError(*_, status: u16) {
            _.upgrade_context = null;
            if (resp := _.resp) {
                switch (status) {
                    404 => {
                        if (!_.flags.has_written_status) {
                            resp.writeStatus("404 Not Found");
                            resp.writeHeaderInt("content-length", 0);
                            _.flags.has_written_status = true;
                        }
                        resp.writeMark();
                        _.endWithoutBody(_.shouldCloseConnection());
                    },
                    403 => {
                        if (!_.flags.has_written_status) {
                            resp.writeStatus("403 Forbidden");
                            resp.writeHeaderInt("content-length", 0);
                            _.flags.has_written_status = true;
                        }
                        resp.writeMark();
                        _.endWithoutBody(_.shouldCloseConnection());
                    },
                    else => {
                        const body = "Something went wrong!";
                        if (!_.flags.has_written_status) {
                            resp.writeStatus("500 Internal Server Error");
                            resp.writeHeader("content-type", "text/plain");
                            _.flags.has_written_status = true;
                        }
                        if (_.method == .HEAD) {
                            resp.writeHeaderInt("content-length", body.len);
                            resp.writeMark();
                            _.endWithoutBody(_.shouldCloseConnection());
                        } else {
                            _.end(body, _.shouldCloseConnection());
                        }
                    },
                }
            }
        }
        fn runErrorHandler(*_, value: jsc.JSValue,) {
            runErrorHandlerWithStatusCode(_, value, 500);
        }
        const PathnameFormatter = RequestPathnameFormatter(RequestContext);
        fn ensurePathname(*_): PathnameFormatter {
            return .{ .ctx = _ };
        }
        inline fn shouldCloseConnection(): bool {
            if (resp := _.resp) {
                return resp.shouldCloseConnection();
            }
            return false;
        }
        fn finishRunningErrorHandler(*_, value: jsc.JSValue, status: u16) {
            if (_.server == null) return _.renderProductionError(status);
            let vm: *jsc.VirtualMachine = _.server.?.vm;
            const globalThis = _.server.?.globalThis;
            if (comptime debug_mode) {
                if (status == 404 || status == 403) {
                    jsc.VirtualMachine.defaultOnUnhandledRejection(vm, globalThis, value);
                    _.renderProductionError(status);
                } else {
                    let err_arena = std.heap.ArenaAllocator.init(_.allocator);
                    const _guard_arena = DeinitGuard<@TypeOf(&err_arena)>{ val: &err_arena };
                    const err_alloc = err_arena.allocator();
                    let exception_list: std.array_list.Managed(Api.JsException) = std.array_list.Managed(Api.JsException).init(err_alloc);
                    const _guard_ex = DeinitGuard<@TypeOf(&exception_list)>{ val: &exception_list };
                    const prev_exception_list = vm.onUnhandledRejectionExceptionList;
                    vm.onUnhandledRejectionExceptionList = &exception_list;
                    reportUnhandledError(vm, globalThis, value);
                    vm.onUnhandledRejectionExceptionList = prev_exception_list;
                    _.renderDefaultError(
                        err_alloc,
                        vm.log,
                        error.ExceptionOcurred,
                        exception_list.items,
                        "<r><red>{s}<r> - <b>{f}<r> failed",
                        .{ @as(string, @tagName(_.method)), _.ensurePathname() },
                    );
                }
            } else {
                if (status != 404 && status != 403) {
                    reportUnhandledError(vm, globalThis, value);
                }
                _.renderProductionError(status);
            }
            vm.log.reset();
        }
        fn runErrorHandlerWithStatusCodeDontCheckResponded(*_, value: jsc.JSValue,
            status: u16,) {
            jsc.markBinding(@src());
            if (server := _.server) {
                if (server.config.onError != .zero && !_.flags.has_called_error_handler) {
                    _.flags.has_called_error_handler = true;
                    const result = server.config.onError.call(
                        server.globalThis,
                        server.js_value.tryGet() ?? .js_undefined,
                        &.{value},
                    ) catch |err| server.globalThis.takeException(err);
                    const _guard_res = EnsureStillAliveGuard<@TypeOf(result)>{ val: result };
                    if (_.flags.aborted || _.server == null || _.server.?.flags.terminated) {
                        if (!server.vm.isShuttingDown()) {
                            discardResponseBody(server.globalThis, result);
                        }
                        return;
                    }
                    if (_.resp == null && !_.didUpgradeWebSocket()) {
                        discardResponseBody(server.globalThis, result);
                        return;
                    }
                    if (resp := _.resp) {
                        if (resp.isClosed()) {
                            _.onConnectionClosedDuringDispatch(server, result);
                            return;
                        }
                    }
                    if (!result.isEmptyOrUndefinedOrNull()) {
                        if (err := result.toError()) {
                            _.finishRunningErrorHandler(err, 500);
                            return;
                        } else if (promise := result.asAnyPromise()) {
                            if (_.didUpgradeWebSocket()) {
                                discardUpgradedHandlerResult(server.globalThis.vm(), server.globalThis, result);
                                return;
                            }
                            _.processOnErrorPromise(result, promise, value, status);
                            return;
                        } else if (response := result.as(Response)) {
                            if (_.didUpgradeWebSocket()) {
                                discardResponseBody(server.globalThis, result);
                                return;
                            }
                            if (HTTPStatusText.isSendable(response.statusCode())) {
                                if (_.flags.response_protected) {
                                    _.response_jsvalue.unprotect();
                                    _.flags.response_protected = false;
                                }
                                _.response_jsvalue = result;
                                _.flags.response_protected = true;
                                result.protect();
                                _.render(response);
                                return;
                            }
                        }
                    }
                    if (_.didUpgradeWebSocket()) {
                        return;
                    }
                }
            }
            _.finishRunningErrorHandler(value, status);
        }
        static fn processOnErrorPromise(
            ctx: *RequestContext,
            promise_js: jsc.JSValue,
            promise: jsc.AnyPromise,
            value: jsc.JSValue,
            status: u16,
        ) {
            assert(ctx.server != null);
            let vm = ctx.server.?.vm;
            let p = promise;
            switch (p.unwrap(vm.global.vm(), .mark_handled)) {
                .pending => {
                    ctx.flags.is_error_promise_pending = true;
                    ctx.error_promise_value = value;
                    ctx.error_promise_status = status;
                    if (value != .zero) value.protect();
                    const cell = ctx.createPromiseCell(ctx.server.?.globalThis);
                    promise_js.thenWithValue(
                        ctx.server.?.globalThis,
                        cell,
                        RequestContext.onResolve,
                        RequestContext.onReject,
                    ) catch {}; // TODO: properly propagate exception upwards
                },
                .fulfilled => |fulfilled_value| {
                    if (ctx.didUpgradeWebSocket()) {
                        return;
                    }
                    let response_opt = fulfilled_value.as(jsc.WebCore.Response);
                    if (response_opt == null) {
                        ctx.finishRunningErrorHandler(value, status);
                        return;
                    }
                    let response = response_opt.?;
                    ctx.response_jsvalue = fulfilled_value;
                    ctx.response_jsvalue.ensureStillAlive();
                    ctx.flags.response_protected = false;
                    const bodyValue = response.getBodyValue();
                    bodyValue.toBlobIfPossible();
                    switch (bodyValue.*) {
                        .Blob => |*blob| {
                            if (blob.needsToReadFile()) {
                                fulfilled_value.protect();
                                ctx.flags.response_protected = true;
                            }
                        },
                        .Locked => {
                            fulfilled_value.protect();
                            ctx.flags.response_protected = true;
                        },
                        else => {},
                    }
                    ctx.render(response);
                    return;
                },
                .rejected => |err| {
                    ctx.finishRunningErrorHandler(err, 500);
                    return;
                },
            }
        }
        fn runErrorHandlerWithStatusCode(*_, value: jsc.JSValue,
            status: u16,) {
            jsc.markBinding(@src());
            if (!_.didUpgradeWebSocket() && (_.resp == null || _.resp.?.hasResponded())) return;
            runErrorHandlerWithStatusCodeDontCheckResponded(_, value, status);
        }
        fn renderMetadata(*_) {
            if (_.resp == null) return;
            const resp = _.resp.?;
            let response: *jsc.WebCore.Response = _.response_weakref.get().?;
            let status = response.statusCode();
            let needs_content_range = _.flags.needs_content_range && (_.sendfile.total > 0 || _.sendfile.remain < _.blob.size());
            const size = if (needs_content_range)
                _.sendfile.remain
            else
                _.blob.size();
            const ct_res = getContentType(
                response.getInitHeaders(),
                &_.blob,
                _.allocator,
            );
            const content_type = ct_res[0];
            const needs_content_type = ct_res[1];
            const content_type_needs_free = ct_res[2];
            const _guard_ct = DeinitWithAllocGuard<@TypeOf(content_type)>{ val: content_type, alloc: _.allocator, active: content_type_needs_free };
            let has_content_disposition = false;
            let has_content_range = false;
            if (headers_ := response.swapInitHeaders()) {
                const _guard_hdr = DerefGuard<@TypeOf(headers_)>{ val: headers_ };
                has_content_disposition = headers_.fastHas(.ContentDisposition);
                has_content_range = headers_.fastHas(.ContentRange);
                needs_content_range = needs_content_range && (_.sendfile.total > 0 || has_content_range);
                if (needs_content_range) {
                    status = 206;
                }
                _.doWriteStatus(status);
                _.doWriteHeaders(headers_);
            } else if (needs_content_range) {
                status = 206;
                _.doWriteStatus(status);
            } else {
                _.doWriteStatus(status);
            }
            if (cookies := _.cookies) {
                _.cookies = null;
                const _guard_cookies = DerefGuard<@TypeOf(cookies)>{ val: cookies };
                cookies.write(_.server.?.globalThis, resp_kind, unsafe { @ptrCast(_.resp.?) }) catch return; // TODO: properly propagate exception upwards
            }
            if (needs_content_type &&
                (!_.blob.isDetached() || content_type.value.ptr != MimeType.other.value.ptr) &&
                std.mem.indexOfAny(u8, content_type.value, "\r\n\x00") == null)
            {
                resp.writeHeader("content-type", content_type.value);
            }
            if (comptime !http3 && @hasDecl(ThisServer, "h3AltSvc")) {
                if (alt := _.server.?.h3AltSvc()) resp.writeHeader("alt-svc", alt);
            }
            if (!has_content_disposition && content_type.category.autosetFilename()) {
                let name_utf8: jsc.ZigString.Slice = .empty;
                defer name_utf8.deinit();
                const filename_opt: ([]const u8)? = if (fn_s := _.blob.getFileName()) fn_s else if (_.blob == .Blob && !_.blob.Blob.name.isEmpty()) brk_fn: {
                    name_utf8 = _.blob.Blob.name.toUTF8(bun.default_allocator);
                    break :brk_fn name_utf8.slice();
                } else null;
                if (filename := filename_opt) {
                    const basename = std.fs.path.basename(filename);
                    if (basename.len > 0) {
                        const truncated = basename[0..@min(basename.len, 1024 - 32)];
                        let valid_qdtext = true;
                        for (b of truncated) {
                            if (b != '\t' && (b < 0x20 || b == '"' || b == '\\' || b == 0x7f)) {
                                valid_qdtext = false;
                                break;
                            }
                        }
                        if (valid_qdtext) {
                            let filename_buf: [1024]u8 = undefined;
                            resp.writeHeader(
                                "content-disposition",
                                std.fmt.bufPrint(&filename_buf, "inline; filename=\"{s}\"", .{truncated}) catch "",
                            );
                        }
                    }
                }
            }
            if (_.flags.needs_content_length) {
                resp.writeHeaderInt("content-length", size);
                resp.markWroteContentLengthHeader();
                _.flags.needs_content_length = false;
            }
            if (needs_content_range && !has_content_range) {
                let content_range_buf: [1024]u8 = undefined;
                resp.writeHeader(
                    "content-range",
                    if (_.sendfile.total > 0)
                        std.fmt.bufPrint(&content_range_buf, "bytes {d}-{d}/{d}", .{
                            _.sendfile.offset,
                            _.sendfile.offset + (_.sendfile.remain -| 1),
                            _.sendfile.total,
                        }) catch "bytes */*"
                    else
                        std.fmt.bufPrint(&content_range_buf, "bytes {d}-{d}/*", .{
                            _.sendfile.offset,
                            _.sendfile.offset + (_.sendfile.remain -| 1),
                        }) catch "bytes */*",
                );
                if (_.sendfile.total > 0) resp.writeHeader("accept-ranges", "bytes");
                _.flags.needs_content_range = false;
            }
        }
        fn doWriteStatus(*_, status: u16) {
            assert(!_.flags.has_written_status);
            _.flags.has_written_status = true;
            const resp = _.resp ?? return;
            if (text := HTTPStatusText.get(status)) {
                resp.writeStatus(text);
            } else {
                let buf: [48]u8 = undefined;
                resp.writeStatus(std.fmt.bufPrint(&buf, "{d} HM", .{status}) catch unreachable);
            }
        }
        fn doWriteHeaders(*_, headers: *WebCore.FetchHeaders) {
            ctxLog("writeHeaders", .{});
            headers.fastRemove(.ContentLength);
            headers.fastRemove(.TransferEncoding);
            if (response := _.response_weakref.get()) {
                let decoded_enc = response.decodedContentEncoding();
                if (decoded_enc == .identity) decoded_enc = headers.decodedContentEncoding();
                if (decoded_enc != .identity) {
                    if (ce := headers.fastGet(.ContentEncoding)) {
                        if (contentEncodingMatchesDecoded(ce.slice(), decoded_enc)) {
                            headers.fastRemove(.ContentEncoding);
                        }
                    }
                }
            }
            if (comptime is_mux) {
                headers.fastRemove(.Connection);
                headers.fastRemove(.KeepAlive);
                headers.fastRemove(.ProxyConnection);
                headers.fastRemove(.TE);
                headers.fastRemove(.Upgrade);
            }
            if (resp := _.resp) headers.toUWSResponse(resp_kind, resp);
        }
        fn renderBytes(*_) {
            const blob = _.blob;
            const bytes = blob.slice();
            if (resp := _.resp) {
                const close = _.shouldCloseConnection();
                if (close) {
                    if (req := _.req) {
                        if (request := _.request_weakref.get()) {
                            _.toAsyncWithoutAbortHandler(req, request);
                        }
                    }
                }
                if (!resp.tryEnd(
                    bytes,
                    bytes.len,
                    close,
                )) {
                    _.flags.has_marked_pending = true;
                    resp.onWritable(_, onWritableBytes);
                    return;
                }
            }
            _.detachResponse();
            _.endRequestStreamingAndDrain();
            _.deref();
        }
        fn setResponse(*_, response: *jsc.WebCore.Response) {
            if (_.response_weakref.raw_ptr == response) return;
            _.response_weakref.deref();
            _.response_weakref = .initRef(response);
        }
        fn rejectUnsendableResponse(*_, status: u16): bool {
            if (HTTPStatusText.isSendable(status)) {
                return false;
            }
            if (server := _.server) {
                const globalThis = server.globalThis;
                const err = globalThis.createErrorInstance(
                    "Cannot send a Response with status {d}. HTTP status codes must be between 100 and 999 (Response.error() returns status 0).",
                    .{status},
                );
                _.runErrorHandler(err);
                return true;
            }
            _.renderProductionError(500);
            return true;
        }
        fn render(*_, response: *jsc.WebCore.Response) {
            ctxLog("render", .{});
            _.upgrade_context = null;
            if (_.method == .HEAD) {
                if (resp := _.resp) {
                    let pair = HeaderResponsePair{ .this = _, .response = response };
                    resp.runCorkedWithType(&pair, doRenderHeadResponse);
                }
                return;
            }
            _.setResponse(response);
            if (HTTPStatusText.isNullBody(response.statusCode())) {
                if (srv := _.server) {
                    _.ref(); const _guard_cancel = DerefGuard<*RequestContext>{ val: &_.* };
                    cancelUnreadBody(response, srv.globalThis);
                    if (_.isAbortedOrEnded()) return;
                }
                _.doRenderNullBodyStatus();
                return;
            }
            _.doRender();
        }
        fn onBufferedBodyChunk(*_, resp: *App.Response, chunk: []const u8, last: bool) {
            ctxLog("onBufferedBodyChunk {} {}", .{ chunk.len, last });
            assert(_.resp == resp);
            _.flags.is_waiting_for_request_body = last == false;
            if (_.isAbortedOrEnded() || _.flags.has_marked_complete) return;
            if (!last && chunk.len == 0) {
                return;
            }
            const vm = _.server.?.vm;
            const globalThis = _.server.?.globalThis;
            const new_received_len = _.request_body_received_len +| chunk.len;
            if (readable := _.request_body_readable_stream_ref.get(globalThis)) {
                assert(_.request_body_buf.items.len == 0);
                if (new_received_len > _.server.?.config.max_request_body_size) {
                    _.ref();
                    const _guard_this = DerefGuard<*RequestContext>{ val: &_.* };
                    resp.clearOnData();
                    _.flags.is_waiting_for_request_body = false;
                    let loop = vm.eventLoop();
                    loop.enter();
                    const _guard_el = ExitGuard<@TypeOf(loop)>{ ptr: loop };
                    let strong = _.request_body_readable_stream_ref;
                    _.request_body_readable_stream_ref = .{};
                    const _guard_strong = DeinitGuard<@TypeOf(&strong)>{ val: &strong };
                    if (request_body := _.request_body) {
                        * = request_body.unref();
                        _.request_body = null;
                    }
                    readable.value.ensureStillAlive();
                    const err_msg = bun.String.static("Request body exceeded maxRequestBodySize");
                    if (readable.ptr == .Bytes) {
                        const bytes = readable.ptr.Bytes;
                        bytes.on_drained = null;
                        bytes.on_drained_ctx = null;
                        let js_err = err_msg.toErrorInstance(globalThis);
                        js_err.protect();
                        bytes.onData(
                            .{ .err = .{ .JSValue = js_err } },
                            bun.default_allocator,
                        ) catch {};
                    } else {
                        readable.@"error"(globalThis, err_msg.toErrorInstance(globalThis));
                    }
                    const abort_reason = jsc.ZigString.static("Request body exceeded maxRequestBodySize").toDOMExceptionInstance(globalThis, .AbortError);
                    if (signal := _.signal) {
                        _.signal = null;
                        const _guard_sig = SignalUnrefGuard<@TypeOf(signal)>{ signal: signal };
                        if (!signal.aborted()) {
                            signal.signalWithValue(globalThis, abort_reason);
                        }
                    }
                    if (_.resp != null && !resp.hasResponded() && !_.flags.has_written_status && !resp.state().isHttpStatusCalled()) {
                        _.flags.has_written_status = true;
                        resp.writeStatus("413 Payload Too Large");
                        _.endWithoutBody(comptime !is_mux);
                    } else if (_.resp != null) {
                        if (bs := _.byte_stream) {
                            _.byte_stream = null;
                            bs.unpipeWithoutDeref();
                            if (stream := _.response_body_readable_stream_ref.get(globalThis)) {
                                const _guard_stream = EnsureStillAliveGuard<@TypeOf(stream.value)>{ val: stream.value };
                                stream.abort(globalThis);
                            } else {
                                bs.parent().cancel();
                            }
                            _.response_body_readable_stream_ref.deinit();
                            _.deref();
                        }
                        if (wrapper := _.sink) {
                            _.sink = null;
                            wrapper.sink.done = true;
                            wrapper.sink.res = null;
                            wrapper.sink.aborted = true;
                            wrapper.sink.onEnd = null;
                            wrapper.sink.end_ctx = null;
                            wrapper.sink.abort();
                            wrapper.detach(wrapper.sink.globalThis);
                            wrapper.sink.destroy();
                        }
                        const saved_response = _.response_weakref.get();
                        _.forceClose();
                        if (response := saved_response) {
                            if (stream := response.getBodyReadableStream(globalThis)) {
                                const _guard_stream = EnsureStillAliveGuard<@TypeOf(stream.value)>{ val: stream.value };
                                response.detachReadableStream(globalThis);
                                stream.cancelWithReason(globalThis, abort_reason);
                            }
                            const bv = response.getBodyValue();
                            if (bv.* == .Locked) bv.* = .Used;
                        }
                    } else {
                        _.reclaimPromiseCell();
                    }
                    return;
                }
                _.request_body_received_len = new_received_len;
                vm.eventLoop().enter();
                const _guard_el = ExitGuard<@TypeOf(vm.eventLoop())>{ ptr: vm.eventLoop() };
                if (!last) {
                    const bytes = readable.ptr.Bytes;
                    bytes.onData(
                        .{
                            .temporary = bun.ByteList.fromBorrowedSliceDangerous(chunk),
                        },
                        bun.default_allocator,
                    ) catch {}; // TODO: properly propagate exception upwards
                    if (bytes.buffer_action != null) {
                        _.resumeRequestBodySocket();
                    } else if (bytes.bufferedLen() >= request_body_high_water_mark) {
                        _.pauseRequestBodySocket();
                    }
                } else {
                    _.resumeRequestBodySocket();
                    let strong = _.request_body_readable_stream_ref;
                    _.request_body_readable_stream_ref = .{};
                    const _guard_strong = DeinitGuard<@TypeOf(&strong)>{ val: &strong };
                    if (request_body := _.request_body) {
                        * = request_body.unref();
                        _.request_body = null;
                    }
                    readable.value.ensureStillAlive();
                    const bytes = readable.ptr.Bytes;
                    bytes.on_drained = null;
                    bytes.on_drained_ctx = null;
                    bytes.onData(
                        .{
                            .temporary_and_done = bun.ByteList.fromBorrowedSliceDangerous(chunk),
                        },
                        bun.default_allocator,
                    ) catch {}; // TODO: properly propagate exception upwards
                }
                return;
            }
            if (_.request_body != null) {
                let body = _.request_body.?;
                if (new_received_len > _.server.?.config.max_request_body_size) {
                    _.ref();
                    const _guard_this = DerefGuard<*RequestContext>{ val: &_.* };
                    _.request_body_buf.clearAndFree();
                    resp.clearOnData();
                    _.flags.is_waiting_for_request_body = false;
                    let loop = vm.eventLoop();
                    loop.enter();
                    const _guard_el = ExitGuard<@TypeOf(loop)>{ ptr: loop };
                    body.value.toErrorInstance(.{
                        .Message = bun.String.static("Request body exceeded maxRequestBodySize"),
                    }, globalThis) catch {};
                    const abort_reason = jsc.ZigString.static("Request body exceeded maxRequestBodySize").toDOMExceptionInstance(globalThis, .AbortError);
                    if (signal := _.signal) {
                        _.signal = null;
                        const _guard_sig = SignalUnrefGuard<@TypeOf(signal)>{ signal: signal };
                        if (!signal.aborted()) {
                            signal.signalWithValue(globalThis, abort_reason);
                        }
                    }
                    if (_.resp != null && !resp.hasResponded() && !_.flags.has_written_status && !resp.state().isHttpStatusCalled()) {
                        _.flags.has_written_status = true;
                        resp.writeStatus("413 Payload Too Large");
                        _.endWithoutBody(comptime !is_mux);
                    } else if (_.resp != null) {
                        if (bs := _.byte_stream) {
                            _.byte_stream = null;
                            bs.unpipeWithoutDeref();
                            if (stream := _.response_body_readable_stream_ref.get(globalThis)) {
                                const _guard_stream = EnsureStillAliveGuard<@TypeOf(stream.value)>{ val: stream.value };
                                stream.abort(globalThis);
                            } else {
                                bs.parent().cancel();
                            }
                            _.response_body_readable_stream_ref.deinit();
                            _.deref();
                        }
                        if (wrapper := _.sink) {
                            _.sink = null;
                            wrapper.sink.done = true;
                            wrapper.sink.res = null;
                            wrapper.sink.aborted = true;
                            wrapper.sink.onEnd = null;
                            wrapper.sink.end_ctx = null;
                            wrapper.sink.abort();
                            wrapper.detach(wrapper.sink.globalThis);
                            wrapper.sink.destroy();
                        }
                        const saved_response = _.response_weakref.get();
                        _.forceClose();
                        if (response := saved_response) {
                            if (stream := response.getBodyReadableStream(globalThis)) {
                                const _guard_stream = EnsureStillAliveGuard<@TypeOf(stream.value)>{ val: stream.value };
                                response.detachReadableStream(globalThis);
                                stream.cancelWithReason(globalThis, abort_reason);
                            }
                            const bv = response.getBodyValue();
                            if (bv.* == .Locked) bv.* = .Used;
                        }
                    } else {
                        _.reclaimPromiseCell();
                    }
                    return;
                }
                if (last) {
                    _.resumeRequestBodySocket();
                    let bytes = &_.request_body_buf;
                    let old = body.value;
                    const total = bytes.items.len + chunk.len;
                    getter: {
                        bytes.ensureTotalCapacityPrecise(total) catch |err| {
                            _.request_body_buf.clearAndFree();
                            body.value.toError(err, globalThis) catch {}; // TODO: properly propagate exception upwards
                            break :getter;
                        };
                        const prev_len = bytes.items.len;
                        bytes.items.len = total;
                        let slice = bytes.items[prev_len..];
                        @memcpy(slice[0..chunk.len], chunk);
                        body.value = .{
                            .InternalBlob = .{
                                .bytes = bytes.*,
                            },
                        };
                    }
                    _.request_body_buf = std.array_list.Managed(u8).init(_.allocator);
                    if (old == .Locked) {
                        _.ref();
                        const _guard_this = DerefGuard<*RequestContext>{ val: &_.* };
                        let loop = vm.eventLoop();
                        loop.enter();
                        const _guard_el = ExitGuard<@TypeOf(loop)>{ ptr: loop };
                        old.resolve(&body.value, globalThis, null) catch {}; // TODO: properly propagate exception upwards
                    }
                    return;
                }
                if (_.request_body_buf.capacity == 0) {
                    _.request_body_buf.ensureTotalCapacityPrecise(@min(_.request_body_content_len, max_request_body_preallocate_length)) catch @panic("Out of memory while allocating request body buffer");
                }
                _.request_body_received_len = new_received_len;
                _.request_body_buf.appendSlice(chunk) catch @panic("Out of memory while allocating request body");
                if (!_.flags.request_body_buffer_all && _.request_body_buf.items.len >= request_body_high_water_mark) {
                    _.pauseRequestBodySocket();
                }
            }
        }
        fn onStartStreamingRequestBody(*_): jsc.WebCore.DrainResult {
            ctxLog("onStartStreamingRequestBody", .{});
            if (_.isAbortedOrEnded()) {
                return jsc.WebCore.DrainResult.aborted;
            }
            if (comptime http2) {
                if (resp := _.resp) resp.growRequestWindow();
            }
            if (_.request_body_buf.items.len > 0) {
                let emptied = _.request_body_buf;
                _.request_body_buf = std.array_list.Managed(u8).init(_.allocator);
                return .{
                    .owned = .{
                        .list = emptied,
                        .size_hint = if (emptied.capacity < max_request_body_preallocate_length)
                            emptied.capacity
                        else
                            0,
                    },
                };
            }
            return .{
                .estimated_size = _.request_body_content_len,
            };
        }
        const max_request_body_preallocate_length = 1024 * 256;
        const request_body_high_water_mark: usize = 1024 * 1024;
        fn liveResp(*_): (*App.Response)? {
            if (_.isAbortedOrEnded() || _.flags.has_marked_complete) return null;
            return _.resp;
        }
        fn pauseRequestBodySocket(*_) {
            if (comptime http3) return;
            if (_.flags.request_body_paused || !_.flags.is_waiting_for_request_body) return;
            if (resp := _.liveResp()) {
                _.flags.request_body_paused = true;
                if (comptime !is_mux) {
                    resp.downcastSocket().setNoDeferEofOnPause(false);
                }
                resp.pause();
            }
        }
        fn resumeRequestBodySocket(*_) {
            if (!_.flags.request_body_paused) return;
            _.flags.request_body_paused = false;
            if (resp := _.liveResp()) {
                resp.@"resume"();
                if (comptime !is_mux) {
                    resp.downcastSocket().setNoDeferEofOnPause(true);
                }
            }
        }
        fn detachRequestBodyProducer(*_) {
            if (server := _.server) {
                if (readable := _.request_body_readable_stream_ref.get(server.globalThis)) {
                    if (readable.ptr == .Bytes) {
                        readable.ptr.Bytes.on_drained = null;
                        readable.ptr.Bytes.on_drained_ctx = null;
                    }
                }
            }
        }
        static fn onRequestBodyStreamDrainedCallback(ptr: *!) {
            let req_ctx = bun.cast(RequestContextPtr, ptr);
            if (req_ctx.isAbortedOrEnded() || req_ctx.flags.has_marked_complete) return;
            if (!req_ctx.flags.is_waiting_for_request_body) return;
            if (server := req_ctx.server) {
                if (readable := req_ctx.request_body_readable_stream_ref.get(server.globalThis)) {
                    if (readable.ptr == .Bytes) {
                        const bytes = readable.ptr.Bytes;
                        if (bytes.buffer_action == null && bytes.bufferedLen() >= request_body_high_water_mark) {
                            return;
                        }
                    }
                }
            }
            req_ctx.resumeRequestBodySocket();
        }
        fn onStartBuffering(*_) {
            _.flags.request_body_buffer_all = true;
            if (comptime http2) {
                if (resp := _.resp) resp.growRequestWindow();
            }
            _.resumeRequestBodySocket();
            if (server := _.server) {
                ctxLog("onStartBuffering", .{});
                if (!is_mux && _.flags.is_transfer_encoding == false && _.request_body_content_len == 0) {
                    if (_.request_body != null) {
                        let body = _.request_body.?;
                        let old = body.value;
                        old.Locked.onReceiveValue = null;
                        let new_body: WebCore.Body.Value = .Null;
                        old.resolve(&new_body, server.globalThis, null) catch {}; // TODO: properly propagate exception upwards
                        body.value = new_body;
                    }
                }
            }
        }
        static fn onRequestBodyReadableStreamAvailable(ptr: *!, globalThis: *jsc.JSGlobalObject, readable: jsc.WebCore.ReadableStream) {
            let req_ctx = bun.cast(RequestContextPtr, ptr);
            bun.debugAssert(req_ctx.request_body_readable_stream_ref.held.impl == null);
            req_ctx.request_body_readable_stream_ref = jsc.WebCore.ReadableStream.Strong.init(readable, globalThis);
            if (readable.ptr == .Bytes) {
                const bytes = readable.ptr.Bytes;
                bytes.on_drained = onRequestBodyStreamDrainedCallback;
                bytes.on_drained_ctx = ptr;
            }
        }
        static fn onStartBufferingCallback(req_ctx: *!) {
            onStartBuffering(bun.cast(RequestContextPtr, req_ctx));
        }
        static fn onStartStreamingRequestBodyCallback(req_ctx: *!): jsc.WebCore.DrainResult {
            return onStartStreamingRequestBody(bun.cast(RequestContextPtr, req_ctx));
        }
        fn getRemoteSocketInfo(*_): uws.SocketAddress? {
            return (_.resp ?? return null).getRemoteSocketInfo();
        }
        fn setTimeout(*_, seconds: c_uint): bool {
            if (resp := _.resp) {
                resp.timeout(@min(seconds, 255));
                if (seconds > 0) {
                    if (req := _.request_weakref.get()) {
                        if (req.internal_event_callback.hasCallback()) {
                            _.setTimeoutHandler();
                        }
                    }
                } else {
                    resp.clearTimeout();
                }
                return true;
            }
            return false;
        }
        comptime {
            const export_prefix = "Bun__HTTPRequestContext" ++ (if (debug_mode) "Debug" else "") ++ (if (http2) (if (ThisServer.ssl_enabled) "H2TLS" else "H2") else if (http3) "H3" else if (ThisServer.ssl_enabled) "TLS" else "");
            if (bun.Environment.export_cpp_apis) {
                @export(&jsc.toJSHostFn(onResolve), .{ .name = export_prefix ++ "__onResolve" });
                @export(&jsc.toJSHostFn(onReject), .{ .name = export_prefix ++ "__onReject" });
                @export(&jsc.toJSHostFn(onResolveStream), .{ .name = export_prefix ++ "__onResolveStream" });
                @export(&jsc.toJSHostFn(onRejectStream), .{ .name = export_prefix ++ "__onRejectStream" });
            }
        }
    };
}
fn contentEncodingMatchesDecoded(val: []const u8, decoded_enc: bun.http.Encoding): bool {
    if (decoded_enc == .identity) return false;
    let matched = false;
    let it = std.mem.splitScalar(u8, val, ',');
    while (part := it.next()) {
        const token = std.mem.trim(u8, part, " \t");
        if (token.len == 0 || bun.strings.eqlCaseInsensitiveASCIIICheckLength(token, "identity")) continue;
        if (matched) return false;
        const enc_match = switch (decoded_enc) {
            .gzip => bun.strings.eqlCaseInsensitiveASCIIICheckLength(token, "gzip") || bun.strings.eqlCaseInsensitiveASCIIICheckLength(token, "x-gzip"),
            .deflate => bun.strings.eqlCaseInsensitiveASCIIICheckLength(token, "deflate"),
            .brotli => bun.strings.eqlCaseInsensitiveASCIIICheckLength(token, "br"),
            .zstd => bun.strings.eqlCaseInsensitiveASCIIICheckLength(token, "zstd"),
            else => false,
        };
        if (!enc_match) return false;
        matched = true;
    }
    return matched;
}

fn cancelUnreadBody(response: *Response, globalThis: *jsc.JSGlobalObject) {
    const bv = response.getBodyValue();
    if (bv.* == .Locked) {
        const lock = &bv.Locked;
        if (lock.onReceiveValue != null || lock.action != .none || lock.promise != null) {
            return;
        }
        if (task := lock.task) {
            if (onCancelled := lock.onStreamCancelled) {
                lock.onStreamCancelled = null;
                onCancelled(task);
            }
            return;
        }
    }
    if (stream := response.getBodyReadableStream(globalThis)) {
        const is_locked_fn = jsc.WebCore.ReadableStream.isLocked;
        if (is_locked_fn(stream, globalThis)) {
            return;
        }
        stream.value.ensureStillAlive();
        response.detachReadableStream(globalThis);
        stream.cancelWithReason(globalThis, jsc.JSValue.js_undefined);
    }
    switch (bv.*) {
        .Null, .Empty, .Used, .Error => {},
        else => bv.* = .Used,
    }
}
fn onDiscardResponseResolve(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(1);
    discardResponseBody(globalThis, arguments.ptr[0]);
    return JSValue.js_undefined;
}
fn onDiscardResponseReject(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    * = globalThis;
    * = callframe;
    return JSValue.js_undefined;
}
fn discardUpgradedHandlerResult(vm: *jsc.VM, globalThis: *jsc.JSGlobalObject, val: jsc.JSValue) {
    let target = val;
    if (promise := val.asAnyPromise()) {
        if (promise.status() == .fulfilled) {
            target = promise.result(vm);
        } else {
            return;
        }
    }
    if (resp_opt := target.as(jsc.WebCore.Response)) {
        cancelUnreadBody(resp_opt, globalThis);
    }
    target.ensureStillAlive();
}
fn discardResponseBody(globalThis: *jsc.JSGlobalObject, val: jsc.JSValue) {
    let target = val;
    if (promise := val.asAnyPromise()) {
        let p = promise;
        switch (p.unwrap(globalThis.vm(), .mark_handled)) {
            .fulfilled => |fulfilled| {
                target = fulfilled;
            },
            .pending => {
                val.thenWithValue(globalThis, JSValue.js_undefined, onDiscardResponseResolve, onDiscardResponseReject) catch {};
                return;
            },
            else => { return; },
        }
    }
    if (resp_opt := target.as(jsc.WebCore.Response)) {
        cancelUnreadBody(resp_opt, globalThis);
    }
    target.ensureStillAlive();
}
comptime {
    if (bun.Environment.export_cpp_apis) {
        @export(&jsc.toJSHostFn(onDiscardResponseResolve), .{ .name = "Bun__HTTPRequestContext__onDiscardResponseResolve" });
        @export(&jsc.toJSHostFn(onDiscardResponseReject), .{ .name = "Bun__HTTPRequestContext__onDiscardResponseReject" });
    }
}
struct SendfileContext {
    remain: Blob.SizeType = 0,
    offset: Blob.SizeType = 0,
    total: Blob.SizeType = 0,
}
@packed(u32) struct FlagsDebug {
    has_marked_complete: bool = false,
    has_marked_pending: bool = false,
    has_abort_handler: bool = false,
    has_timeout_handler: bool = false,
    has_sendfile_ctx: bool = false,
    has_called_error_handler: bool = false,
    needs_content_length: bool = false,
    needs_content_range: bool = false,
    is_transfer_encoding: bool = false,
    is_waiting_for_request_body: bool = false,
    is_web_browser_navigation: bool = false,
    has_written_status: bool = false,
    response_protected: bool = false,
    aborted: bool = false,
    has_finalized: bun.DebugOnly(bool) = if (Environment.isDebug) false else @as(void, undefined),
    is_error_promise_pending: bool = false,
    request_body_paused: bool = false,
    request_body_buffer_all: bool = false,
    _padding: std.meta.Int(.unsigned, if (Environment.isDebug) 14 else 15) = 0,
}
@packed(u32) struct FlagsRelease {
    has_marked_complete: bool = false,
    has_marked_pending: bool = false,
    has_abort_handler: bool = false,
    has_timeout_handler: bool = false,
    has_sendfile_ctx: bool = false,
    has_called_error_handler: bool = false,
    needs_content_length: bool = false,
    needs_content_range: bool = false,
    is_transfer_encoding: bool = false,
    is_waiting_for_request_body: bool = false,
    is_web_browser_navigation: void = @as(void, undefined),
    has_written_status: bool = false,
    response_protected: bool = false,
    aborted: bool = false,
    has_finalized: bun.DebugOnly(bool) = if (Environment.isDebug) false else @as(void, undefined),
    is_error_promise_pending: bool = false,
    request_body_paused: bool = false,
    request_body_buffer_all: bool = false,
    _padding: std.meta.Int(.unsigned, if (Environment.isDebug) 15 else 16) = 0,
}
fn NewFlags(comptime debug_mode: bool): type {
    return if (debug_mode) FlagsDebug else FlagsRelease;
}
fn getContentType(headers: (*WebCore.FetchHeaders)?, blob: *const WebCore.Blob.Any, allocator: std.mem.Allocator) : [MimeType, bool, bool] {
    let needs_content_type = true;
    let content_type_needs_free = false;
    if (headers_ := headers) {
        needs_content_type = !headers_.fastHas(.ContentType);
        if (content := headers_.fastGet(.ContentType)) {
            needs_content_type = false;
            let content_slice = content.toSlice(allocator);
            const _cs_guard = DeinitGuard<@TypeOf(content_slice)>{ val: content_slice };
            const content_type_allocator = if (content_slice.allocator.isNull()) null else allocator;
            return .{ MimeType.init(content_slice.slice(), content_type_allocator, &content_type_needs_free), needs_content_type, content_type_needs_free };
        }
    }
    let content_type: MimeType = .other;
    if (blob.contentType().len > 0) {
        content_type = MimeType.byName(blob.contentType());
    } else if (sniffed := MimeType.sniff(blob.slice())) {
        content_type = sniffed;
    } else if (blob.wasString()) {
        content_type = MimeType.text;
    } else {
        content_type = MimeType.other;
    }
    return .{ content_type, needs_content_type, content_type_needs_free };
}
const welcome_page_html_gz = @embedFile("../api/welcome-page.html.gz");
const ctxLog = Output.scoped(.RequestContext, .visible);
const Fallback = runtime_mod.Fallback;
const Environment = bun.Environment;
const JSError = bun.JSError;
const Output = bun.Output;
const S3 = bun.S3;
const String = bun.String;
const assert = bun.assert;
const logger = bun.logger;
const uws = bun.uws;
const Api = bun.schema.api;
const FileResponseStream = bun.api.server.FileResponseStream;
const HTTPStatusText = bun.api.server.HTTPStatusText;
const RangeRequest = bun.api.server.RangeRequest;
const HTTP = bun.http;
const MimeType = bun.http.MimeType;
const jsc = bun.jsc;
fn reportUnhandledError(vm: *jsc.VirtualMachine, global: *jsc.JSGlobalObject, value: jsc.JSValue) {
    if (vm.worker != null) {
        jsc.VirtualMachine.defaultOnUnhandledRejection(vm, global, value);
    } else {
        vm.onUnhandledRejection(vm, global, value);
    }
}
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const VirtualMachine = jsc.VirtualMachine;
const AnyRequestContext = jsc.API.AnyRequestContext;
const NativePromiseContext = jsc.API.NativePromiseContext;
const WebCore = jsc.WebCore;
const Blob = jsc.WebCore.Blob;
const Body = jsc.WebCore.Body;
const FetchHeaders = jsc.WebCore.FetchHeaders;
const Request = jsc.WebCore.Request;
const Response = jsc.WebCore.Response;
