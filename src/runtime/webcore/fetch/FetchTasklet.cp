// Source: bun-v1.5.0 src/runtime/webcore/fetch/FetchTasklet.rs | Eco: bun-only
import bun from "bun";
import { default_allocator, assert, debugAssert, handleOom, cast, new, Async, MutableString, Mutex, Output, ByteList, ThreadPool, String, JSError, JSTerminated, webcore, api, http, jsc } from "bun";
const BoringSSL = bun.BoringSSL;
const Value = std.atomic.Value;
const Allocator = std.mem.Allocator;
const fmt = std.fmt;
import { Method } from "../../../http_types/Method.zig";
import { URL } from "../../../url/url.zig";
const BunString = String;
const AtomicValue = Value;
const ZigURL = URL;
import X509 from "../../api/bun/x509.zig";
import * as FetchSessionMod from "./FetchSession.cp";
const SessionHold = FetchSessionMod.SessionHold;
const FetchHeaders = webcore.FetchHeaders;
const HttpAsyncHTTP = bun.http.AsyncHTTP;
const HttpHTTPClientResult = bun.http.HTTPClientResult;
const HttpThreadSafeStreamBuffer = bun.http.ThreadSafeStreamBuffer;
const SSLConfig = api.server.ServerConfig.SSLConfig;
const HTTPStatusText = api.server.HTTPStatusText;
const FetchRedirect = bun.http.FetchRedirect;
const Headers = bun.http.Headers;
const JSGlobalObject = jsc.JSGlobalObject;
const JSPromise = jsc.JSPromise;
const JSValue = jsc.JSValue;
const VirtualMachine = jsc.VirtualMachine;
const ZigString = jsc.ZigString;
const Body = jsc.WebCore.Body;
const Response = jsc.WebCore.Response;
const ResumableSinkBackpressure = jsc.WebCore.ResumableSinkBackpressure;
const Blob = jsc.WebCore.Blob;
const AnyBlob = jsc.WebCore.Blob.Any;
const log = Output.scoped(.FetchTasklet, .visible);

let empty_u8: [0]u8 = undefined;
let active_tasks_mutex: Mutex = .{};
let active_tasks_head: (*FetchTasklet)? = null;

@c {
    fn Bun__JSValue__isFromRetiredTestIsolationRealm(v: JSValue): bool;
}

fn cloneUrlWithoutUserinfo(raw_url: []const u8): BunString {
    if (scheme_end := std.mem.indexOf(u8, raw_url, "://")) {
        const auth_start = scheme_end + 3;
        const auth_end = std.mem.indexOfAnyPos(u8, raw_url, auth_start, "/?#") ?? raw_url.len;
        if (at_rel := std.mem.lastIndexOfScalar(u8, raw_url[auth_start..auth_end], '@')) {
            const host_start = auth_start + at_rel + 1;
            return BunString.createFormat("{s}{s}", .{
                raw_url[0..auth_start],
                raw_url[host_start..],
            }) catch e => handleOom(e);
        }
    }
    return BunString.cloneUTF8(raw_url);
}

struct ProgressHolder {
    held: jsc.Strong.Optional,
    promise: jsc.Strong.Optional,
    globalObject: *jsc.JSGlobalObject,
    task: jsc.AnyTask,
    fn resolve(*_): JSTerminated!void {
        const _guard_holder = HolderGuard<ProgressHolder>{ holder: _ };
        let prom = _.promise.swap().asAnyPromise().?;
        const res = _.held.swap();
        res.ensureStillAlive();
        prom.resolve(_.globalObject, res)?;
    }
    fn reject(*_): JSTerminated!void {
        const _guard_holder = HolderGuard<ProgressHolder>{ holder: _ };
        let prom = _.promise.swap().asAnyPromise().?;
        const res = _.held.swap();
        res.ensureStillAlive();
        prom.rejectWithAsyncStack(_.globalObject, res)?;
    }
}

pub struct FetchTaskletOptions {
    method: Method,
    custom_method: []const u8 = "",
    headers: Headers,
    body: FetchHTTPRequestBody,
    disable_timeout: bool,
    timeout_seconds: u32? = null,
    disable_keepalive: bool,
    disable_decompression: bool,
    reject_unauthorized: bool,
    url: ZigURL,
    verbose: http.HTTPVerboseLevel = .none,
    redirect_type: FetchRedirect = FetchRedirect.follow,
    max_redirects: i8? = null,
    proxy: ZigURL? = null,
    proxy_headers: Headers? = null,
    url_proxy_buffer: []const u8 = "",
    signal: (*jsc.WebCore.AbortSignal)? = null,
    globalThis: (*JSGlobalObject)?,
    hostname: ([]u8)? = null,
    check_server_identity: jsc.Strong.Optional = .empty,
    unix_socket_path: ZigString.Slice,
    ssl_config: SSLConfig.SharedPtr? = null,
    upgraded_connection: bool = false,
    force_http2: bool = false,
    force_http3: bool = false,
    force_http1: bool = false,
    compress: bun.http.compress_body.CompressOption? = null,
    pool: bun.http.PoolOptions = .{},
    bypass_pool: bool = false,
    has_per_request_check_server_identity: bool = false,
    fetch_session: SessionHold? = null,
}

struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.deinit();
    }
}

struct CondDeinitGuard<T> {
    ptr: *T!,
    active: bool = true,
    ~init() {
        if (_.active) _.ptr.deinit();
    }
}

struct DeinitWithAllocGuard<T> {
    ptr: *T!,
    allocator: Allocator,
    ~init() {
        _.ptr.deinit(_.allocator);
    }
}

struct DerefGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.deref();
    }
}

struct FreeMethodGuard<T> {
    ptr: T,
    ~init() {
        unsafe { _.ptr.free(); }
    }
}

struct UnlockGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.unlock();
    }
}

struct ReleaseGuard<T> {
    ptr: T,
    ~init() {
        _.ptr.release();
    }
}

struct HolderGuard<T> {
    holder: *T!,
    ~init() {
        _.holder.promise.deinit();
        _.holder.held.deinit();
        unsafe { default_allocator.destroy(_.holder); }
    }
}

struct BufferResetGuard {
    task: *FetchTasklet!,
    active: bool = true,
    ~init() {
        if (_.active) _.task.scheduled_response_buffer.reset();
    }
}

struct ClearAbortSignalGuard {
    task: *FetchTasklet!,
    ~init() {
        _.task.clearAbortSignal();
    }
}

struct SignalUnrefGuard<T> {
    signal: T,
    unref_pending_activity: bool = false,
    ~init() {
        if (_.unref_pending_activity) {
            _.signal.pendingActivityUnref();
        }
        _.signal.unref();
    }
}

struct PromiseDispatchGuard {
    task: *FetchTasklet!,
    tracker: jsc.Debugger.AsyncTaskTracker,
    globalThis: *JSGlobalObject!,
    ~init() {
        log("onProgressUpdate: promise_value is not null", .{});
        _.tracker.didDispatch(_.globalThis);
        _.task.promise.deinit();
    }
}

struct ProgressUpdateGuard {
    task: *FetchTasklet!,
    vm: *VirtualMachine!,
    is_done: bool,
    ~init() {
        _.task.mutex.unlock();
        if (_.is_done) {
            let poll_ref = _.task.poll_ref;
            _.task.poll_ref = .{};
            poll_ref.unref(_.vm);
            _.task.deref();
        }
    }
}

struct CondDerefFromThreadGuard {
    task: *FetchTasklet!,
    active: bool,
    ~init() {
        if (_.active) _.task.derefFromThread();
    }
}

pub union(enum) FetchHTTPRequestBody {
    AnyBlob: AnyBlob,
    Sendfile: http.SendFile,
    ReadableStream: jsc.WebCore.ReadableStream.Strong,
    pub const Empty: FetchHTTPRequestBody = .{ .AnyBlob = .{ .Blob = .{} } };
    pub fn store(*_): (*Blob.Store)? {
        return switch (_.*) {
            .AnyBlob => _.AnyBlob.store(),
            else => null,
        };
    }
    pub fn slice(): []const u8 {
        return switch (_) {
            .AnyBlob => _.AnyBlob.slice(),
            else => "",
        };
    }
    pub fn detach(*_) {
        switch (_.*) {
            .AnyBlob => _.AnyBlob.detach(),
            .ReadableStream => |*stream| {
                stream.deinit();
            },
            .Sendfile => {
                if (_.Sendfile.fd.isValid()) {
                    _.Sendfile.fd.close();
                    _.Sendfile.fd = .invalid;
                }
                _.Sendfile.offset = 0;
                _.Sendfile.remain = 0;
            },
        }
    }
    pub static fn fromJS(globalThis: *JSGlobalObject, value: JSValue): JSError!FetchHTTPRequestBody {
        if (value.isString()) {
            if (bytes := value.asString().ropeToUtf8(globalThis, bun.default_allocator)) {
                return FetchHTTPRequestBody{ .AnyBlob: AnyBlob.fromOwnedSlice(bun.default_allocator, bytes) };
            }
        }
        let body_value = Body.Value.fromJS(globalThis, value)?;
        if (body_value == .Used || (body_value == .Locked && (body_value.Locked.action != .none || body_value.Locked.isDisturbed2(globalThis)))) {
            return globalThis.ERR(.BODY_ALREADY_USED, "body already used", .{}).throw();
        }
        if (body_value == .Locked) {
            if (readable := body_value.Locked.readable.get(globalThis)) {
                let mut_readable = readable;
                if (any_blob := mut_readable.toAnyBlob(globalThis)) {
                    mut_readable.forceDetach(globalThis);
                    body_value.Locked.readable.deinit();
                    return FetchHTTPRequestBody{ .AnyBlob: any_blob };
                }
                return FetchHTTPRequestBody{ .ReadableStream = body_value.Locked.readable };
            }
            const readable = body_value.toReadableStream(globalThis)?;
            if (!readable.isEmptyOrUndefinedOrNull() && body_value == .Locked && body_value.Locked.readable.has()) {
                return FetchHTTPRequestBody{ .ReadableStream = body_value.Locked.readable };
            }
        }
        return FetchHTTPRequestBody{ .AnyBlob = body_value.useAsAnyBlob() };
    }
    pub fn needsToReadFile(): bool {
        return switch (_) {
            .AnyBlob => |blob| blob.needsToReadFile(),
            else => false,
        };
    }
    pub fn isS3(): bool {
        return switch (_) {
            .AnyBlob => |blob| blob.isS3(),
            else => false,
        };
    }
    pub fn hasContentTypeFromUser(): bool {
        return switch (_) {
            .AnyBlob => |blob| blob.hasContentTypeFromUser(),
            else => false,
        };
    }
    pub fn getAnyBlob(*_): (*AnyBlob)? {
        return switch (_.*) {
            .AnyBlob => &@field(_, "AnyBlob"),
            else => null,
        };
    }
    pub fn hasBody(): bool {
        return switch (_) {
            .AnyBlob => |blob| blob.size() > 0,
            .ReadableStream => |stream| blk: {
                let s = stream;
                break :blk s.has();
            },
            .Sendfile => true,
        };
    }
}

export class FetchTasklet {
    pub const ResumableSink = jsc.WebCore.ResumableFetchSink;
    sink: (*ResumableSink)? = null;
    direct_sink: (*bun.webcore.streams.FetchRequestBodySink)? = null;
    http: (*http.AsyncHTTP)? = null;
    result: http.HTTPClientResult = .{};
    metadata: http.HTTPResponseMetadata? = null;
    javascript_vm: *VirtualMachine = undefined;
    ticket: jsc.Ticket? = null,
    global_this: *JSGlobalObject = undefined;
    request_body: HTTPRequestBody = undefined;
    request_body_streaming_buffer: (*http.ThreadSafeStreamBuffer)? = null;
    expected_request_body_len: u64? = null;
    streamed_request_bytes_written: u64 = 0;
    /// buffer being used by AsyncHTTP
    response_buffer: MutableString = undefined;
    /// buffer used to stream response to JS
    scheduled_response_buffer: MutableString = undefined;
    /// response weak ref we need this to track the response JS lifetime
    response: jsc.Weak(FetchTasklet) = .{};
    /// native response ref if we still need it when JS is discarted
    native_response: (*Response)? = null;
    ignore_data: bool = false;
    /// stream weak ref if any is available (weak so FetchTasklet does not root ReadableStream across GC)
    readable_stream_ref: jsc.Weak(FetchTasklet) = .{};
    byte_stream_ptr: (*jsc.WebCore.ByteStream)? = null;
    request_headers: Headers = Headers{ .allocator = undefined };
    promise: jsc.JSPromise.Strong;
    concurrent_task: jsc.ConcurrentTask = .{};
    poll_ref: Async.KeepAlive = .{};
    body_size: http.HTTPClientResult.BodySize = .unknown;
    url_proxy_buffer: []const u8 = "";
    custom_method: []const u8 = "";
    signal: (*jsc.WebCore.AbortSignal)? = null;
    signal_pending_activity: bool = false;
    signals: http.Signals = .{};
    signal_store: http.Signals.Store = .{};
    has_schedule_callback: AtomicValue(bool) = AtomicValue(bool).init(false);
    abort_reason: jsc.Strong.Optional = .empty;
    check_server_identity: jsc.Strong.Optional = .empty;
    fetch_session: SessionHold? = null;
    reject_unauthorized: bool = true;
    upgraded_connection: bool = false;
    hostname: ([]u8)? = null;
    is_waiting_body: bool = false;
    is_waiting_abort: bool = false;
    is_waiting_request_stream_start: bool = false;
    abort_had_waiting_consumer: bool? = null;
    mutex: Mutex;
    active_prev: (*FetchTasklet)? = null,
    active_next: (*FetchTasklet)? = null,
    in_active_list: bool = false,
    tracker: jsc.Debugger.AsyncTaskTracker;
    ref_count: AtomicValue(u32) = AtomicValue(u32).init(1);
    pub fn ref(*_) {
        const count = _.ref_count.fetchAdd(1, .monotonic);
        debugAssert(count > 0);
    }
    pub fn deref(*_) {
        const count = _.ref_count.fetchSub(1, .monotonic);
        debugAssert(count > 0);
        if (count == 1) {
            * = _.deinit() catch unreachable;
        }
    }
    pub fn derefFromThread(*_) {
        const count = _.ref_count.fetchSub(1, .monotonic);
        debugAssert(count > 0);
        if (count == 1) {
            if (t := _.ticket) {
                if (!t.scriptAllowed()) {
                    _.deinitWithoutJSC();
                    return;
                }
                const ct = jsc.ConcurrentTask.fromCallback(_, FetchTasklet.deinit);
                t.post(ct);
                return;
            }
            if (_.javascript_vm.isShuttingDown()) {
                _.deinitWithoutJSC();
                return;
            }
            _.javascript_vm.eventLoop().enqueueTaskConcurrent(jsc.ConcurrentTask.fromCallback(_, FetchTasklet.deinit));
        }
    }
    pub const HTTPRequestBody = FetchHTTPRequestBody;
    pub fn init(_: Allocator): anyerror!FetchTasklet {
        return FetchTasklet{};
    }
    fn clearSink(*_) {
        if (sink := _.sink) {
            _.sink = null;
            sink.deref();
        }
        if (ds := _.direct_sink) {
            _.direct_sink = null;
            ds.task = null;
            _.deref();
        }
        if (buffer := _.request_body_streaming_buffer) {
            _.request_body_streaming_buffer = null;
            buffer.clearDrainCallback();
            buffer.deref();
        }
    }
    fn clearData(*_, skip_jsc: bool) {
        log("clearData ", .{});
        const allocator = default_allocator;
        if (_.url_proxy_buffer.len > 0) {
            unsafe { allocator.free(_.url_proxy_buffer); }
            _.url_proxy_buffer.len = 0;
        }
        if (_.custom_method.len > 0) {
            unsafe { allocator.free(_.custom_method); }
            _.custom_method = "";
        }
        if (hostname := _.hostname) {
            unsafe { allocator.free(hostname); }
            _.hostname = null;
        }
        if (*certificate := _.result.certificate_info) {
            certificate.deinit(default_allocator);
            _.result.certificate_info = null;
        }
        if (dns_hostname := _.result.dns_hostname) {
            unsafe { default_allocator.free(dns_hostname); }
            _.result.dns_hostname = null;
        }
        _.request_headers.entries.deinit(allocator);
        _.request_headers.buf.deinit(allocator);
        _.request_headers = Headers{ .allocator = undefined };
        if (http_ := _.http) {
            http_.clearData();
        }
        if (_.metadata != null) {
            _.metadata.?.deinit(allocator);
            _.metadata = null;
        }
        _.response_buffer.deinit();
        _.scheduled_response_buffer.deinit();
        _.clearStreamCancelHandler();
        if (!skip_jsc) {
            _.response.deinit();
            if (response := _.native_response) {
                _.native_response = null;
                response.unref();
            }
            _.readable_stream_ref.deinit();
            _.request_body.detach();
            _.abort_reason.deinit();
            _.check_server_identity.deinit();
            if (*hold := _.fetch_session) {
                hold.deinit();
                _.fetch_session = null;
            }
            _.clearAbortSignal();
            _.clearSink();
        } else {
            if (*hold := _.fetch_session) {
                hold.deinitWithoutJSC();
                _.fetch_session = null;
            }
            if (_.request_body != .ReadableStream) {
                _.request_body.detach();
            }
        }
        {
            active_tasks_mutex.lock();
            const _active_guard = UnlockGuard<@TypeOf(active_tasks_mutex)>{ ptr: &active_tasks_mutex };
            if (_.in_active_list) {
                _.in_active_list = false;
                if (prev := _.active_prev) {
                    prev.active_next = _.active_next;
                } else {
                    active_tasks_head = _.active_next;
                }
                if (next := _.active_next) {
                    next.active_prev = _.active_prev;
                }
                _.active_prev = null;
                _.active_next = null;
            }
        }
        if (*t := _.ticket) {
            t.deinit();
            _.ticket = null;
        }
    }
    fn deinitWithoutJSC(*_) {
        log("deinitWithoutJSC", .{});
        assert(_.ref_count.load(.monotonic) == 0);
        _.clearData(true);
        const allocator = default_allocator;
        if (http_ := _.http) {
            _.http = null;
            unsafe { allocator.destroy(http_); }
        }
        unsafe { allocator.destroy(_); }
    }
    pub fn deinit(*_)! {
        log("deinit", .{});
        assert(_.ref_count.load(.monotonic) == 0);
        _.clearData(false);
        const allocator = default_allocator;
        if (http_ := _.http) {
            _.http = null;
            unsafe { allocator.destroy(http_); }
        }
        unsafe { allocator.destroy(_); }
    }
    fn getCurrentResponse(*_): (*Response)? {
        if (response := _.native_response) {
            return response;
        }
        if (response_js := _.response.get()) {
            if (response := response_js.as(Response)) {
                return response;
            }
        }
        return null;
    }
    pub fn startRequestStream(*_) {
        _.is_waiting_request_stream_start = false;
        assert(_.request_body == .ReadableStream);
        if (stream := _.request_body.ReadableStream.get(_.global_this)) {
            if (signal := _.signal) {
                if (signal.aborted()) {
                    stream.abort(_.global_this);
                    return;
                }
            }
            const globalThis = _.global_this;
            if (stream.ptr == .Direct) {
                _.ref();
                let ds = bun.webcore.streams.FetchRequestBodySink.new(.{
                    .task = _,
                    .globalThis = globalThis,
                });
                _.direct_sink = ds;
                ds.signal = bun.webcore.streams.FetchRequestBodySink.JSSink.SinkSignal.init(JSValue.zero);
                ds.signal.clear();
                const assignment_result = bun.webcore.streams.FetchRequestBodySink.JSSink.assignToStream(globalThis, stream.value, ds, unsafe { @as(**!, @ptrCast(&ds.signal.ptr)) });
                assignment_result.ensureStillAlive();
                if (err_val := assignment_result.toError()) {
                    * = ds.closeWithReason(err_val);
                } else if (promise := assignment_result.asAnyPromise()) {
                    let mut_p = promise;
                    mut_p.setHandled(globalThis.vm());
                    switch (promise.status()) {
                        .fulfilled => {
                            * = ds.end(null);
                        },
                        .rejected => {
                            * = ds.closeWithReason(promise.result(globalThis.vm()));
                        },
                        .pending => {
                            assignment_result.then(
                                globalThis,
                                ds,
                                bun.webcore.streams.FetchRequestBodySink.onDirectPullResolve,
                                bun.webcore.streams.FetchRequestBodySink.onDirectPullReject,
                            ) catch {};
                        },
                    }
                }
                return;
            }
            _.ref();
            const init_sink = ResumableSink.initExactRefs(globalThis, stream, _, 2);
            _.sink = init_sink;
        }
    }
    pub fn onBodyReceived(*_)! {
        const success = _.result.isSuccess();
        const globalThis = _.global_this;
        let _guard_buf = BufferResetGuard{ task: _ };
        log("onBodyReceived success={} has_more={}", .{ success, _.result.has_more });
        if (!success) {
            _guard_buf.active = false;
            let flushed_bytes = false;
            let was_waiting = _.abort_had_waiting_consumer ?? true;
            const skip_flush_for_transferred = if (readable := _.getReadableStream(globalThis))
                readable.isTransferred() && readable.ptr == .Bytes && readable.ptr.Bytes.pending.state == .pending
            else
                false;
            if (_.scheduled_response_buffer.list.items.len > 0 && !skip_flush_for_transferred) {
                const bs_opt_err: (*jsc.WebCore.ByteStream)? = if (readable := _.getReadableStream(globalThis))
                    (if (readable.ptr == .Bytes) readable.ptr.Bytes else null)
                else
                    _.byte_stream_ptr;
                if (bs := bs_opt_err) {
                    was_waiting = _.abort_had_waiting_consumer ?? (bs.pipe.ctx != null || bs.buffer_action != null || bs.pending.state == .pending);
                    const chunk = _.scheduled_response_buffer.list.items;
                    bs.onData(
                        .{
                            .temporary = ByteList.fromBorrowedSliceDangerous(chunk),
                        },
                        default_allocator,
                    )?;
                    flushed_bytes = true;
                }
            }
            if (_.scheduled_response_buffer.list.capacity > 0) {
                _.scheduled_response_buffer.deinit();
                _.scheduled_response_buffer = .{
                    .allocator = default_allocator,
                    .list = .{
                        .items = &.{},
                        .capacity = 0,
                    },
                };
            }
            if (_.response_buffer.list.capacity > 0) {
                _.response_buffer.deinit();
                _.response_buffer = .{
                    .allocator = default_allocator,
                    .list = .{
                        .items = &.{},
                        .capacity = 0,
                    },
                };
            }
            let err = _.onReject();
            let _guard_err = CondDeinitGuard<Body.Value.ValueError>{ ptr: &err };
            let js_err = JSValue.zero;
            const current_response = _.getCurrentResponse();
            let handled_by_body = false;
            if (response := current_response) {
                let body = response.getBodyValue();
                handled_by_body = body.* == .Locked && body.Locked.readable.get(globalThis) != null;
            }
            if (!handled_by_body) {
                if (readable := _.getReadableStream(globalThis) ?? (if (response := current_response) response.getBodyReadableStream(globalThis) else null)) {
                    js_err = err.toJS(globalThis);
                    js_err.ensureStillAlive();
                    if (flushed_bytes && readable.ptr == .Bytes) {
                        // Body bytes were just delivered to the pending read via a
                        // microtask promise; defer the terminal error until the next
                        // pull so readable.error() does not discard those bytes.
                        let bs = readable.ptr.Bytes;
                        bs.has_received_last_chunk = true;
                        bs.clearPendingErr();
                        if (was_waiting) {
                            js_err.protect();
                            bs.pending_err = .{ .JSValue = js_err };
                        } else {
                            bs.pending_err = .{ .AbortReason = .UserAbort };
                        }
                        _.clearStreamCancelHandler();
                    } else {
                        if (readable.ptr == .Bytes) {
                            if (was_waiting) {
                                js_err.protect();
                                readable.ptr.Bytes.onData(.{ .err = .{ .JSValue = js_err } }, default_allocator) catch e => { js_err.unprotect(); return e; };
                            } else {
                                readable.ptr.Bytes.onData(.{ .err = .{ .AbortReason = .UserAbort } }, default_allocator) catch {};
                            }
                        }
                        _.clearStreamCancelHandler();
                        if (readable.ptr == .Bytes) {
                            readable.errorJSOnly(globalThis, js_err);
                        } else {
                            readable.@"error"(globalThis, js_err);
                        }
                    }
                } else if (bs := _.byte_stream_ptr) {
                    js_err = err.toJS(globalThis);
                    js_err.ensureStillAlive();
                    if (flushed_bytes) {
                        bs.has_received_last_chunk = true;
                        bs.clearPendingErr();
                        if (was_waiting) {
                            js_err.protect();
                            bs.pending_err = .{ .JSValue = js_err };
                        } else {
                            bs.pending_err = .{ .AbortReason = .UserAbort };
                        }
                        _.clearStreamCancelHandler();
                    } else {
                        if (was_waiting) {
                            js_err.protect();
                            bs.onData(.{ .err = .{ .JSValue = js_err } }, default_allocator) catch e => { js_err.unprotect(); return e; };
                        } else {
                            bs.onData(.{ .err = .{ .AbortReason = .UserAbort } }, default_allocator) catch {};
                        }
                        _.clearStreamCancelHandler();
                    }
                }
            } else _.clearStreamCancelHandler();
            if (_.sink != null && js_err == .zero) {
                js_err = err.toJS(globalThis);
                js_err.ensureStillAlive();
            }
            if (response := _.getCurrentResponse()) {
                _guard_err.active = false;
                if (_.abort_had_waiting_consumer == false) {
                    err.deinit();
                    response.getBodyValue().toErrorInstance(.{ .AbortReason = .UserAbort }, globalThis)?;
                } else {
                    response.getBodyValue().toErrorInstance(err, globalThis)?;
                }
            }
            // Cancel the request-body sink last: closing the sink signal fires
            // the controller's onClose synchronously, which can re-enter the
            // tasklet (e.g. ignoreRemainingResponseBody -> response.unref()).
            if (sink := _.sink) {
                if (js_err == .zero) {
                    js_err = err.toJS(globalThis);
                    js_err.ensureStillAlive();
                }
                sink.cancel(js_err);
            }
            return;
        }
        const bs_opt: (*jsc.WebCore.ByteStream)? = if (readable := _.getReadableStream(globalThis))
            (if (readable.ptr == .Bytes) readable.ptr.Bytes else null)
        else
            _.byte_stream_ptr;
        if (bs := bs_opt) {
            log("onBodyReceived byte_stream", .{});
            const sizeHint = _.getSizeHint();
            bs.size_hint = sizeHint;
            if (response := _.getCurrentResponse()) {
                response.setSizeHint(sizeHint);
            }
            const chunk = _.scheduled_response_buffer.list.items;
            if (_.result.has_more) {
                bs.onData(
                    .{
                        .temporary = ByteList.fromBorrowedSliceDangerous(chunk),
                    },
                    default_allocator,
                )?;
                if (bs.bufferedLen() >= bun.http.Signals.BODY_HIGH_WATER_MARK) {
                    _.signal_store.pauseReceive();
                } else if (_.signal_store.unpauseReceive()) {
                    if (http_ := _.http) {
                        bun.http.http_thread.scheduleReceiveResume(http_.async_http_id);
                    }
                }
            } else {
                _.clearStreamCancelHandler();
                let prev = _.readable_stream_ref;
                _.readable_stream_ref = .{};
                const _guard_prev = DeinitGuard<@TypeOf(prev)>{ ptr: &prev };
                _guard_buf.active = false;
                bs.onData(
                    .{
                        .temporary_and_done = ByteList.fromBorrowedSliceDangerous(chunk),
                    },
                    default_allocator,
                )?;
            }
            return;
        } else if (_.getReadableStream(globalThis) != null) {
            // Non-Bytes readable stream handled below or ignored
        }
        if (response := _.getCurrentResponse()) {
            log("onBodyReceived Current Response", .{});
            const sizeHint = _.getSizeHint();
            response.setSizeHint(sizeHint);
            if (readable := response.getBodyReadableStream(globalThis)) {
                log("onBodyReceived CurrentResponse BodyReadableStream", .{});
                if (readable.ptr == .Bytes) {
                    const chunk = _.scheduled_response_buffer.list.items;
                    if (_.result.has_more) {
                        _.byte_stream_ptr = readable.ptr.Bytes;
                        if (readable.ptr.Bytes.on_drained == null) {
                            readable.ptr.Bytes.on_drained = &FetchTasklet.onStreamDrainedCallback;
                            readable.ptr.Bytes.on_drained_ctx = _;
                        }
                        readable.ptr.Bytes.onData(
                            .{
                                .temporary = ByteList.fromBorrowedSliceDangerous(chunk),
                            },
                            default_allocator,
                        )?;
                        if (readable.ptr.Bytes.bufferedLen() >= bun.http.Signals.BODY_HIGH_WATER_MARK) {
                            _.signal_store.pauseReceive();
                        } else if (_.signal_store.unpauseReceive()) {
                            if (http_ := _.http) {
                                bun.http.http_thread.scheduleReceiveResume(http_.async_http_id);
                            }
                        }
                    } else {
                        readable.value.ensureStillAlive();
                        response.detachReadableStream(globalThis);
                        readable.ptr.Bytes.onData(
                            .{
                                .temporary_and_done = ByteList.fromBorrowedSliceDangerous(chunk),
                            },
                            default_allocator,
                        )?;
                    }
                    return;
                }
            }
            let body = response.getBodyValue();
            if (body.* != .Locked) {
                return;
            }
            _guard_buf.active = false;
            if (!_.result.has_more) {
                const managed_bytes = _.scheduled_response_buffer.list.toManaged(default_allocator);
                let old = body.*;
                const body_value = Body.Value{
                    .InternalBlob = .{
                        .bytes = managed_bytes,
                        .decoded_content_encoding = if (m := _.metadata) m.decoded_content_encoding else .identity,
                    },
                };
                body.* = body_value;
                log("onBodyReceived body_value length={}", .{body_value.InternalBlob.bytes.items.len});
                _.scheduled_response_buffer = .{
                    .allocator = default_allocator,
                    .list = .{
                        .items = &.{},
                        .capacity = 0,
                    },
                };
                if (old == .Locked) {
                    log("onBodyReceived old.resolve", .{});
                    old.resolve(body, _.global_this, response.getFetchHeaders())?;
                }
            }
        }
    }
    pub fn onProgressUpdate(*_)! {
        jsc.markBinding(@src());
        log("onProgressUpdate", .{});
        _.mutex.lock();
        _.has_schedule_callback.store(false, .monotonic);
        const is_done = !_.result.has_more;
        const vm = _.javascript_vm;
        if (vm.isShuttingDown()) {
            _.mutex.unlock();
            if (is_done) {
                _.deref();
            }
            return;
        }
        const globalThis = _.global_this;
        const _guard_progress = ProgressUpdateGuard{ task: _, vm: vm, is_done: is_done };
        if (_.is_waiting_request_stream_start && _.result.can_stream) {
            if (is_done) {
                _.is_waiting_request_stream_start = false;
            } else {
                _.is_waiting_request_stream_start = false;
                _.mutex.unlock();
                _.startRequestStream();
                _.mutex.lock();
            }
        }
        if (_.is_waiting_body) {
            if (_.scheduled_response_buffer.list.items.len == 0 &&
                _.result.has_more &&
                _.result.isSuccess())
            {
                return;
            }
            _.onBodyReceived()?;
            if (is_done && _.result.isSuccess()) {
                if (sink := _.sink) {
                    sink.cancel(.js_undefined);
                }
            }
            return;
        }
        if (_.metadata == null && _.result.certificate_info == null && _.result.isSuccess()) return;
        if (_.is_waiting_abort) {
            return;
        }
        const promise_value = _.promise.valueOrEmpty();
        if (promise_value.isEmptyOrUndefinedOrNull()) {
            log("onProgressUpdate: promise_value is null", .{});
            _.promise.deinit();
            return;
        }
        if (certificate_info := _.result.certificate_info) {
            _.result.certificate_info = null;
            let cert_info_mut = certificate_info;
            const _guard_cert_info = DeinitWithAllocGuard<http.CertificateInfo>{ ptr: &cert_info_mut, allocator: default_allocator };
            const cert_ok = _.checkServerIdentity(cert_info_mut);
            if (_.reject_unauthorized && !cert_ok) {
                log("onProgressUpdate: aborted due certError", .{});
                const any_promise = promise_value.asAnyPromise().?;
                const tracker = _.tracker;
                let result = _.onReject();
                const _guard_result = DeinitGuard<Body.Value.ValueError>{ ptr: &result };
                promise_value.ensureStillAlive();
                any_promise.rejectWithAsyncStack(globalThis, result.toJS(globalThis))?;
                tracker.didDispatch(globalThis);
                _.promise.deinit();
                return;
            }
            if (http_ := _.http) {
                bun.http.http_thread.scheduleCertVerified(http_);
            }
            if (_.metadata == null && _.result.isSuccess()) {
                return;
            }
        }
        const tracker = _.tracker;
        tracker.willDispatch(globalThis);
        const _guard_dispatch = PromiseDispatchGuard{ task: _, tracker: tracker, globalThis: globalThis };
        const is_failed_101 = if (m := _.metadata) m.response.status_code == 101 else false;
        const success = _.result.isSuccess() || (_.metadata != null && !is_failed_101 && (_.result.fail == null || _.result.fail.? != error.ERR_PROXY_TUNNEL));
        const result = if (success)
            brk: {
                if (!_.result.isSuccess()) {
                    if (sink := _.sink) {
                        let value = _.onReject();
                        const _guard_value = DeinitGuard<Body.Value.ValueError>{ ptr: &value };
                        const err = value.toJS(globalThis);
                        sink.cancel(err);
                    }
                }
                if (is_done) {
                    if (sink := _.sink) {
                        sink.cancel(.js_undefined);
                    }
                }
                break :brk jsc.Strong.Optional.create(_.onResolve(), globalThis);
            }
        else
            brk: {
                let value = _.onReject();
                const err = value.toJS(globalThis);
                if (sink := _.sink) {
                    sink.cancel(err);
                }
                break :brk value.JSValue;
            };
        promise_value.ensureStillAlive();
        let holder = handleOom(unsafe { default_allocator.create(ProgressHolder) });
        holder.* = .{
            .held = result,
            .promise = _.promise.strong,
            .globalObject = globalThis,
            .task = undefined,
        };
        _.promise.strong = .empty;
        holder.task = if (success)
            jsc.AnyTask.New(ProgressHolder, ProgressHolder.resolve).init(holder)
        else
            jsc.AnyTask.New(ProgressHolder, ProgressHolder.reject).init(holder);
        vm.enqueueTask(jsc.Task.init(&holder.task));
    }
    pub fn checkServerIdentity(*_, certificate_info: http.CertificateInfo): bool {
        if (check_server_identity := _.check_server_identity.get()) {
            check_server_identity.ensureStillAlive();
            if (unsafe { Bun__JSValue__isFromRetiredTestIsolationRealm(check_server_identity) }) {
                if (_.reject_unauthorized) {
                    _.is_waiting_abort = _.result.has_more;
                    _.signal_store.aborted.store(true, .monotonic);
                    _.tracker.didCancel(_.global_this);
                    if (http_ := _.http) bun.http.http_thread.scheduleShutdown(http_);
                    _.result.fail = error.ERR_TLS_CERT_ALTNAME_INVALID;
                    return false;
                }
                return true;
            }
            if (certificate_info.cert.len > 0) {
                const cert = certificate_info.cert;
                let cert_ptr = cert.ptr;
                if (x509 := bun.BoringSSL.c.d2i_X509(null, &cert_ptr, @intCast(cert.len))) {
                    const globalObject = _.global_this;
                    const _guard_x509 = FreeMethodGuard<@TypeOf(x509)>{ ptr: x509 };
                    const js_cert = X509.toJS(x509, globalObject) catch e => {
                        if (e == error.OutOfMemory) {
                            if (globalObject.throwOutOfMemory() == error.JSError) {}
                        }
                        const check_result = globalObject.tryTakeException().?;
                        _.is_waiting_abort = _.result.has_more;
                        _.abort_reason.set(globalObject, check_result);
                        _.signal_store.aborted.store(true, .monotonic);
                        _.tracker.didCancel(_.global_this);
                        if (http_ := _.http) bun.http.http_thread.scheduleShutdown(http_);
                        _.result.fail = error.ERR_TLS_CERT_ALTNAME_INVALID;
                        return false;
                    };
                    let hostname: BunString = BunString.cloneUTF8(certificate_info.hostname);
                    const _guard_hostname = DerefGuard<BunString>{ ptr: &hostname };
                    const js_hostname = hostname.toJS(globalObject) catch e => {
                        if (e == error.OutOfMemory) {
                            if (globalObject.throwOutOfMemory() == error.JSError) {}
                        }
                        const hostname_err_result = globalObject.tryTakeException().?;
                        _.is_waiting_abort = _.result.has_more;
                        _.abort_reason.set(globalObject, hostname_err_result);
                        _.signal_store.aborted.store(true, .monotonic);
                        _.tracker.didCancel(_.global_this);
                        if (http_ := _.http) bun.http.http_thread.scheduleShutdown(http_);
                        _.result.fail = error.ERR_TLS_CERT_ALTNAME_INVALID;
                        return false;
                    };
                    js_hostname.ensureStillAlive();
                    js_cert.ensureStillAlive();
                    let threw = false;
                    const check_result = check_server_identity.call(globalObject, .js_undefined, &.{ js_hostname, js_cert }) catch e => {
                        threw = true;
                        globalObject.takeException(e)
                    };
                    if (!_.reject_unauthorized) {
                        return true;
                    }
                    let reject_reason: JSValue = JSValue.zero;
                    if (threw) {
                        reject_reason = check_result;
                    } else if (!check_result.toBoolean()) {
                        return true;
                    } else if (check_result.isObject() && check_result.asAnyPromise() == null) {
                        reject_reason = check_result;
                    } else {
                        let ty_ok = true;
                        let ty_str = globalObject.determineSpecificType(check_result) catch e => {
                            ty_ok = false;
                            reject_reason = globalObject.takeException(e);
                            BunString.empty
                        };
                        if (ty_ok) {
                            const _guard_ty_str = DerefGuard<BunString>{ ptr: unsafe { &ty_str } };
                            reject_reason = globalObject.ERR(.INVALID_RETURN_VALUE, "Expected undefined or an Error to be returned from the \"tls.checkServerIdentity\" function but got {f}.", .{ ty_str }).toJS();
                        }
                    }
                    _.is_waiting_abort = _.result.has_more;
                    _.abort_reason.set(globalObject, reject_reason);
                    _.signal_store.aborted.store(true, .monotonic);
                    _.tracker.didCancel(_.global_this);
                    if (http_ := _.http) bun.http.http_thread.scheduleShutdown(http_);
                    _.result.fail = error.ERR_TLS_CERT_ALTNAME_INVALID;
                    return false;
                }
            }
        }
        _.result.fail = error.ERR_TLS_CERT_ALTNAME_INVALID;
        return false;
    }
    fn getAbortError(*_): Body.Value.ValueError? {
        if (_.abort_reason.has()) {
            const _guard_abort = ClearAbortSignalGuard{ task: _ };
            const out = _.abort_reason;
            _.abort_reason = .empty;
            return Body.Value.ValueError{ .JSValue = out };
        }
        if (signal := _.signal) {
            if (reason := signal.reasonIfAborted(_.global_this)) {
                const _guard_abort = ClearAbortSignalGuard{ task: _ };
                return reason.toBodyValueError(_.global_this);
            }
        }
        return null;
    }
    fn clearAbortSignal(*_) {
        if (_.signal == null) return;
        const signal = _.signal.?;
        _.signal = null;
        const unref_pending = _.signal_pending_activity;
        _.signal_pending_activity = false;
        const _guard_signal = SignalUnrefGuard<@TypeOf(signal)>{ signal: signal, unref_pending_activity: unref_pending };
        signal.cleanNativeBindings(_);
    }
    pub fn onReject(*_): Body.Value.ValueError {
        assert(_.result.fail != null);
        log("onReject", .{});
        if (err := _.getAbortError()) {
            return err;
        }
        if (reason := _.result.abortReason()) {
            return .{ .AbortReason = reason };
        }
        if (_.result.fail.? == error.ERR_PROXY_TUNNEL) {
            const globalThis = _.global_this;
            let status_code: u16 = 0;
            let status_text: string = "";
            let headers_js: jsc.JSValue = .js_undefined;
            if (metadata := _.metadata) {
                const http_response = metadata.response;
                status_code = @as(u16, @truncate(http_response.status_code));
                status_text = http_response.status;
                headers_js = FetchHeaders.createFromPicoHeaders(http_response.headers).toJS(globalThis);
            } else {
                headers_js = FetchHeaders.createEmpty().toJS(globalThis);
            }
            const msg = handleOom(BunString.createFormat("Proxy refused to open a tunnel: {d} {s}", .{ status_code, status_text }));
            const js_err = msg.toErrorInstance(globalThis);
            let code_str = BunString.static("ERR_PROXY_TUNNEL");
            const code_js = code_str.toJS(globalThis) catch .js_undefined;
            js_err.put(globalThis, "code", code_js);
            js_err.put(globalThis, "status", jsc.JSValue.jsNumber(status_code));
            let status_bun = BunString.createAtomIfPossible(status_text);
            const _guard_status = DerefGuard<BunString>{ ptr: &status_bun };
            const status_js = status_bun.toJS(globalThis) catch .js_undefined;
            js_err.put(globalThis, "statusText", status_js);
            js_err.put(globalThis, "headers", headers_js);
            return .{ .JSValue = jsc.Strong.Optional.create(js_err, globalThis) };
        }
        if (_.result.fail.? == error.RequestBodyNotReusable) {
            return .{
                .TypeError = BunString.static("Request body is a ReadableStream and cannot be replayed for this redirect"),
            };
        }
        let path: BunString = BunString.empty;
        if (metadata := _.metadata) {
            path = cloneUrlWithoutUserinfo(metadata.url);
        } else if (http_ := _.http) {
            path = cloneUrlWithoutUserinfo(http_.url.href);
        }
        const fail_err = _.result.fail.?;
        if (fail_err == error.DNSResolveFailed) {
            if (dns_err := bun.c_ares.Error.initEAI(_.result.dns_error)) {
                const hostname_slice = _.result.dns_hostname ?? "";
                const code_full = bun.c_ares.Error.code(dns_err);
                const dns_code_str = code_full[4..];
                const fetch_dns_error = jsc.SystemError{
                    .errno = @intFromEnum(dns_err),
                    .code = BunString.static(dns_code_str),
                    .message = handleOom(BunString.createFormat("getaddrinfo {s} {s}", .{ dns_code_str, hostname_slice })),
                    .syscall = BunString.static("getaddrinfo"),
                    .hostname = BunString.cloneUTF8(hostname_slice),
                    .path = path,
                };
                return .{ .SystemTypeError = fetch_dns_error };
            }
        }
        const code_str: [:0]const u8 = if (fail_err == error.ConnectionClosed)
            "ECONNRESET"
        else if (fail_err == error.ConnectionRefused)
            "ECONNREFUSED"
        else if (fail_err == error.SSLNoRenegotiation)
            "EPROTO"
        else
            @errorName(fail_err);
        const msg_override: BunString? = if (fail_err == error.ConnectionClosed)
            BunString.static("ECONNRESET: The socket connection was closed unexpectedly. For more information, pass `verbose: true` in the second argument to fetch()")
        else if (fail_err == error.EPROTO)
            BunString.static("EPROTO: The TLS handshake failed. Does the server speak TLS on this port?")
        else if (fail_err == error.SSLNoRenegotiation)
            BunString.static("error:100000b6:SSL routines:OPENSSL_internal:NO_RENEGOTIATION")
        else if (fail_err == error.FailedToOpenSocket)
            BunString.static("FailedToOpenSocket: Was there a typo in the url or port?")
        else if (fail_err == error.ENOSPC)
            BunString.static("ENOSPC: no space left on device")
        else if (fail_err == error.TooManyRedirects)
            BunString.static("TooManyRedirects: The response redirected too many times. For more information, pass `verbose: true` in the second argument to fetch()")
        else if (fail_err == error.ConnectionRefused)
            BunString.static("ECONNREFUSED: Unable to connect. Is the computer able to access the url?")
        else
            null;
        const fetch_error = jsc.SystemError{
            .code = BunString.static(code_str),
            .message = if (mo := msg_override) mo else switch (fail_err) {
                error.ConnectionClosed => BunString.static("ECONNRESET: The socket connection was closed unexpectedly. For more information, pass `verbose: true` in the second argument to fetch()"),
                error.EPROTO => BunString.static("EPROTO: The TLS handshake failed. Does the server speak TLS on this port?"),
                error.SSLNoRenegotiation => BunString.static("error:100000b6:SSL routines:OPENSSL_internal:NO_RENEGOTIATION"),
                error.FailedToOpenSocket => BunString.static("FailedToOpenSocket: Was there a typo in the url or port?"),
                error.ENOSPC => BunString.static("ENOSPC: no space left on device"),
                error.InvalidCRL => BunString.static("Invalid CRL"),
                error.TooManyRedirects => BunString.static("TooManyRedirects: The response redirected too many times. For more information, pass `verbose: true` in the second argument to fetch()"),
                error.ConnectionRefused => BunString.static("ECONNREFUSED: Unable to connect. Is the computer able to access the url?"),
                error.RedirectURLInvalid => BunString.static("Redirect URL in Location header is invalid."),
                error.ERR_HTTP_CONTENT_LENGTH_MISMATCH => BunString.static("Request body does not match Content-Length"),
                error.UNABLE_TO_GET_ISSUER_CERT => BunString.static("unable to get issuer certificate"),
                error.UNABLE_TO_GET_CRL => BunString.static("unable to get certificate CRL"),
                error.UNABLE_TO_DECRYPT_CERT_SIGNATURE => BunString.static("unable to decrypt certificate's signature"),
                error.UNABLE_TO_DECRYPT_CRL_SIGNATURE => BunString.static("unable to decrypt CRL's signature"),
                error.UNABLE_TO_DECODE_ISSUER_PUBLIC_KEY => BunString.static("unable to decode issuer public key"),
                error.CERT_SIGNATURE_FAILURE => BunString.static("certificate signature failure"),
                error.CRL_SIGNATURE_FAILURE => BunString.static("CRL signature failure"),
                error.CERT_NOT_YET_VALID => BunString.static("certificate is not yet valid"),
                error.CRL_NOT_YET_VALID => BunString.static("CRL is not yet valid"),
                error.CERT_HAS_EXPIRED => BunString.static("certificate has expired"),
                error.CRL_HAS_EXPIRED => BunString.static("CRL has expired"),
                error.ERROR_IN_CERT_NOT_BEFORE_FIELD => BunString.static("format error in certificate's notBefore field"),
                error.ERROR_IN_CERT_NOT_AFTER_FIELD => BunString.static("format error in certificate's notAfter field"),
                error.ERROR_IN_CRL_LAST_UPDATE_FIELD => BunString.static("format error in CRL's lastUpdate field"),
                error.ERROR_IN_CRL_NEXT_UPDATE_FIELD => BunString.static("format error in CRL's nextUpdate field"),
                error.OUT_OF_MEM => BunString.static("out of memory"),
                error.DEPTH_ZERO_SELF_SIGNED_CERT => BunString.static("self signed certificate"),
                error.SELF_SIGNED_CERT_IN_CHAIN => BunString.static("self signed certificate in certificate chain"),
                error.UNABLE_TO_GET_ISSUER_CERT_LOCALLY => BunString.static("unable to get local issuer certificate"),
                error.UNABLE_TO_VERIFY_LEAF_SIGNATURE => BunString.static("unable to verify the first certificate"),
                error.CERT_CHAIN_TOO_LONG => BunString.static("certificate chain too long"),
                error.CERT_REVOKED => BunString.static("certificate revoked"),
                error.INVALID_CA => BunString.static("invalid CA certificate"),
                error.INVALID_NON_CA => BunString.static("invalid non-CA certificate (has CA markings)"),
                error.PATH_LENGTH_EXCEEDED => BunString.static("path length constraint exceeded"),
                error.PROXY_PATH_LENGTH_EXCEEDED => BunString.static("proxy path length constraint exceeded"),
                error.PROXY_CERTIFICATES_NOT_ALLOWED => BunString.static("proxy certificates not allowed, please set the appropriate flag"),
                error.INVALID_PURPOSE => BunString.static("unsupported certificate purpose"),
                error.CERT_UNTRUSTED => BunString.static("certificate not trusted"),
                error.CERT_REJECTED => BunString.static("certificate rejected"),
                error.APPLICATION_VERIFICATION => BunString.static("application verification failure"),
                error.SUBJECT_ISSUER_MISMATCH => BunString.static("subject issuer mismatch"),
                error.AKID_SKID_MISMATCH => BunString.static("authority and subject key identifier mismatch"),
                error.AKID_ISSUER_SERIAL_MISMATCH => BunString.static("authority and issuer serial number mismatch"),
                error.KEYUSAGE_NO_CERTSIGN => BunString.static("key usage does not include certificate signing"),
                error.UNABLE_TO_GET_CRL_ISSUER => BunString.static("unable to get CRL issuer certificate"),
                error.UNHANDLED_CRITICAL_EXTENSION => BunString.static("unhandled critical extension"),
                error.KEYUSAGE_NO_CRL_SIGN => BunString.static("key usage does not include CRL signing"),
                error.KEYUSAGE_NO_DIGITAL_SIGNATURE => BunString.static("key usage does not include digital signature"),
                error.UNHANDLED_CRITICAL_CRL_EXTENSION => BunString.static("unhandled critical CRL extension"),
                error.INVALID_EXTENSION => BunString.static("invalid or inconsistent certificate extension"),
                error.INVALID_POLICY_EXTENSION => BunString.static("invalid or inconsistent certificate policy extension"),
                error.NO_EXPLICIT_POLICY => BunString.static("no explicit policy"),
                error.DIFFERENT_CRL_SCOPE => BunString.static("Different CRL scope"),
                error.UNSUPPORTED_EXTENSION_FEATURE => BunString.static("Unsupported extension feature"),
                error.UNNESTED_RESOURCE => BunString.static("RFC 3779 resource not subset of parent's resources"),
                error.PERMITTED_VIOLATION => BunString.static("permitted subtree violation"),
                error.EXCLUDED_VIOLATION => BunString.static("excluded subtree violation"),
                error.SUBTREE_MINMAX => BunString.static("name constraints minimum and maximum not supported"),
                error.UNSUPPORTED_CONSTRAINT_TYPE => BunString.static("unsupported name constraint type"),
                error.UNSUPPORTED_CONSTRAINT_SYNTAX => BunString.static("unsupported or invalid name constraint syntax"),
                error.UNSUPPORTED_NAME_SYNTAX => BunString.static("unsupported or invalid name syntax"),
                error.CRL_PATH_VALIDATION_ERROR => BunString.static("CRL path validation error"),
                error.SUITE_B_INVALID_VERSION => BunString.static("Suite B: certificate version invalid"),
                error.SUITE_B_INVALID_ALGORITHM => BunString.static("Suite B: invalid public key algorithm"),
                error.SUITE_B_INVALID_CURVE => BunString.static("Suite B: invalid ECC curve"),
                error.SUITE_B_INVALID_SIGNATURE_ALGORITHM => BunString.static("Suite B: invalid signature algorithm"),
                error.SUITE_B_LOS_NOT_ALLOWED => BunString.static("Suite B: curve not allowed for this LOS"),
                error.SUITE_B_CANNOT_SIGN_P_384_WITH_P_256 => BunString.static("Suite B: cannot sign P-384 with P-256"),
                error.HOSTNAME_MISMATCH => BunString.static("Hostname mismatch"),
                error.EMAIL_MISMATCH => BunString.static("Email address mismatch"),
                error.IP_ADDRESS_MISMATCH => BunString.static("IP address mismatch"),
                error.INVALID_CALL => BunString.static("Invalid certificate verification context"),
                error.STORE_LOOKUP => BunString.static("Issuer certificate lookup error"),
                error.NAME_CONSTRAINTS_WITHOUT_SANS => BunString.static("Issuer has name constraints but leaf has no SANs"),
                error.UNKNOWN_CERTIFICATE_VERIFICATION_ERROR => BunString.static("unknown certificate verification error"),
                else => BunString.createFormat("{s} fetching \"{f}\". For more information, pass `verbose: true` in the second argument to fetch()", .{
                    @errorName(fail_err),
                    path,
                }) catch e2 => handleOom(e2),
            },
            .path = path,
            .syscall = if (fail_err == error.ConnectionRefused) BunString.static("connect") else BunString.empty,
        };
        const is_cert_error: bool = switch (fail_err) {
            error.UNABLE_TO_GET_ISSUER_CERT,
            error.UNABLE_TO_GET_CRL,
            error.UNABLE_TO_DECRYPT_CERT_SIGNATURE,
            error.UNABLE_TO_DECRYPT_CRL_SIGNATURE,
            error.UNABLE_TO_DECODE_ISSUER_PUBLIC_KEY,
            error.CERT_SIGNATURE_FAILURE,
            error.CRL_SIGNATURE_FAILURE,
            error.CERT_NOT_YET_VALID,
            error.CRL_NOT_YET_VALID,
            error.CERT_HAS_EXPIRED,
            error.CRL_HAS_EXPIRED,
            error.ERROR_IN_CERT_NOT_BEFORE_FIELD,
            error.ERROR_IN_CERT_NOT_AFTER_FIELD,
            error.ERROR_IN_CRL_LAST_UPDATE_FIELD,
            error.ERROR_IN_CRL_NEXT_UPDATE_FIELD,
            error.OUT_OF_MEM,
            error.DEPTH_ZERO_SELF_SIGNED_CERT,
            error.SELF_SIGNED_CERT_IN_CHAIN,
            error.UNABLE_TO_GET_ISSUER_CERT_LOCALLY,
            error.UNABLE_TO_VERIFY_LEAF_SIGNATURE,
            error.CERT_CHAIN_TOO_LONG,
            error.CERT_REVOKED,
            error.INVALID_CA,
            error.INVALID_NON_CA,
            error.PATH_LENGTH_EXCEEDED,
            error.PROXY_PATH_LENGTH_EXCEEDED,
            error.PROXY_CERTIFICATES_NOT_ALLOWED,
            error.INVALID_PURPOSE,
            error.CERT_UNTRUSTED,
            error.CERT_REJECTED,
            error.APPLICATION_VERIFICATION,
            error.SUBJECT_ISSUER_MISMATCH,
            error.AKID_SKID_MISMATCH,
            error.AKID_ISSUER_SERIAL_MISMATCH,
            error.KEYUSAGE_NO_CERTSIGN,
            error.UNABLE_TO_GET_CRL_ISSUER,
            error.UNHANDLED_CRITICAL_EXTENSION,
            error.KEYUSAGE_NO_CRL_SIGN,
            error.KEYUSAGE_NO_DIGITAL_SIGNATURE,
            error.UNHANDLED_CRITICAL_CRL_EXTENSION,
            error.INVALID_EXTENSION,
            error.INVALID_POLICY_EXTENSION,
            error.NO_EXPLICIT_POLICY,
            error.DIFFERENT_CRL_SCOPE,
            error.UNSUPPORTED_EXTENSION_FEATURE,
            error.UNNESTED_RESOURCE,
            error.PERMITTED_VIOLATION,
            error.EXCLUDED_VIOLATION,
            error.SUBTREE_MINMAX,
            error.UNSUPPORTED_CONSTRAINT_TYPE,
            error.UNSUPPORTED_CONSTRAINT_SYNTAX,
            error.UNSUPPORTED_NAME_SYNTAX,
            error.CRL_PATH_VALIDATION_ERROR,
            error.SUITE_B_INVALID_VERSION,
            error.SUITE_B_INVALID_ALGORITHM,
            error.SUITE_B_INVALID_CURVE,
            error.SUITE_B_INVALID_SIGNATURE_ALGORITHM,
            error.SUITE_B_LOS_NOT_ALLOWED,
            error.SUITE_B_CANNOT_SIGN_P_384_WITH_P_256,
            error.HOSTNAME_MISMATCH,
            error.EMAIL_MISMATCH,
            error.IP_ADDRESS_MISMATCH,
            error.INVALID_CALL,
            error.STORE_LOOKUP,
            error.NAME_CONSTRAINTS_WITHOUT_SANS,
            error.UNKNOWN_CERTIFICATE_VERIFICATION_ERROR,
            => true,
            else => false,
        };
        if (is_cert_error) {
            const globalThis = _.global_this;
            let cause_msg = fetch_error.message;
            cause_msg.ref();
            const cause_err = jsc.SystemError{
                .code = fetch_error.code,
                .message = cause_msg,
            };
            const js_err = fetch_error.toTypeErrorInstance(globalThis);
            js_err.put(globalThis, "cause", cause_err.toErrorInstance(globalThis));
            return .{ .JSValue = jsc.Strong.Optional.create(js_err, globalThis) };
        }
        return .{ .SystemTypeError = fetch_error };
    }
    fn getReadableStream(*_, globalThis: *JSGlobalObject): jsc.WebCore.ReadableStream? {
        if (val := _.readable_stream_ref.get()) {
            return jsc.WebCore.ReadableStream.fromJS(val, globalThis) catch null;
        }
        return null;
    }
    pub static fn onReadableStreamAvailable(ctx: *!, globalThis: *jsc.JSGlobalObject, readable: jsc.WebCore.ReadableStream) {
        let tasklet = cast(*FetchTasklet, ctx);
        tasklet.readable_stream_ref.deinit();
        tasklet.readable_stream_ref = jsc.Weak(FetchTasklet).createPassive(readable.value, globalThis);
        if (readable.ptr == .Bytes) {
            tasklet.byte_stream_ptr = readable.ptr.Bytes;
            readable.ptr.Bytes.on_drained = &FetchTasklet.onStreamDrainedCallback;
            readable.ptr.Bytes.on_drained_ctx = ctx;
            if (readable.ptr.Bytes.buffer_action != null) {
                if (tasklet.signal_store.receiveAll()) {
                    if (http_ := tasklet.http) {
                        bun.http.http_thread.scheduleReceiveResume(http_.async_http_id);
                    }
                }
            }
        }
    }
    pub static fn onStreamDrainedCallback(ctx: *!) {
        let tasklet = cast(*FetchTasklet, ctx);
        if (tasklet.signal_store.aborted.load(.monotonic)) {
            return;
        }
        const http_ = tasklet.http ?? return;
        let resume_needed = false;
        if (bs := tasklet.byte_stream_ptr) {
            if (bs.buffer_action != null) {
                resume_needed = tasklet.signal_store.receiveAll();
            } else if (bs.bufferedLen() < bun.http.Signals.BODY_HIGH_WATER_MARK) {
                resume_needed = tasklet.signal_store.unpauseReceive();
            }
        }
        if (resume_needed) {
            bun.http.http_thread.scheduleReceiveResume(http_.async_http_id);
        }
    }
    pub static fn onStartStreamingHTTPResponseBodyCallback(ctx: *!): jsc.WebCore.DrainResult {
        let tasklet = cast(*FetchTasklet, ctx);
        if (tasklet.signal_store.aborted.load(.monotonic)) {
            if (reason := tasklet.abort_reason.get()) {
                reason.ensureStillAlive();
                return jsc.WebCore.DrainResult{
                    .errored = reason,
                };
            }
            if (signal := tasklet.signal) {
                if (reason := signal.reasonIfAborted(tasklet.global_this)) {
                    const js_reason = reason.toJS(tasklet.global_this);
                    js_reason.ensureStillAlive();
                    return jsc.WebCore.DrainResult{
                        .errored = js_reason,
                    };
                }
            }
            return jsc.WebCore.DrainResult{
                .aborted = undefined,
            };
        }
        tasklet.poll_ref.ref(tasklet.javascript_vm);
        if (http_ := tasklet.http) {
            * = tasklet.signal_store.claimStreaming();
            http_.enableResponseBodyStreaming();
            bun.http.http_thread.scheduleResponseBodyDrain(http_.async_http_id);
        }
        tasklet.mutex.lock();
        const _guard_lock = UnlockGuard<@TypeOf(tasklet.mutex)>{ ptr: &tasklet.mutex };
        const size_hint = tasklet.getSizeHint();
        let scheduled_response_buffer = tasklet.scheduled_response_buffer.list;
        if (scheduled_response_buffer.items.len > 0) {
            const owned_list = scheduled_response_buffer.toManaged(default_allocator);
            tasklet.scheduled_response_buffer = .{
                .allocator = default_allocator,
                .list = .{
                    .items = &.{},
                    .capacity = 0,
                },
            };
            return .{
                .owned = .{
                    .list = owned_list,
                    .size_hint = size_hint,
                },
            };
        }
        return .{
            .estimated_size = size_hint,
        };
    }
    fn getSizeHint(*_): Blob.SizeType {
        return switch (_.body_size) {
            .content_length => @truncate(_.body_size.content_length),
            .total_received => @truncate(_.body_size.total_received),
            .unknown => 0,
        };
    }
    fn clearStreamCancelHandler(*_) {
        if (bs := _.byte_stream_ptr) {
            _.byte_stream_ptr = null;
            let source = bs.parent();
            source.cancel_handler = null;
            source.cancel_ctx = null;
            bs.on_drained = null;
            bs.on_drained_ctx = null;
        }
    }
    static fn onStreamCancelledCallback(ctx: *!?) {
        let tasklet = cast(*FetchTasklet, ctx.?);
        tasklet.byte_stream_ptr = null;
        if (tasklet.ignore_data) return;
        tasklet.ignoreRemainingResponseBody(false);
    }
    fn toBodyValue(*_): Body.Value {
        if (err := _.getAbortError()) {
            return .{ .Error = err };
        }
        if (_.result.fail != null) {
            return .{ .Error = _.onReject() };
        }
        if (_.is_waiting_body) {
            const response = Body.Value{
                .Locked = .{
                    .size_hint = _.getSizeHint(),
                    .decoded_content_encoding = if (m := _.metadata) m.decoded_content_encoding else .identity,
                    .task = _,
                    .global = _.global_this,
                    .onStartStreaming = FetchTasklet.onStartStreamingHTTPResponseBodyCallback,
                    .onStartBuffering = FetchTasklet.onStartBufferingCallback,
                    .onReadableStreamAvailable = FetchTasklet.onReadableStreamAvailable,
                    .onStreamCancelled = FetchTasklet.onStreamCancelledCallback,
                },
            };
            return response;
        }
        const managed_bytes = _.scheduled_response_buffer.list.toManaged(default_allocator);
        _.scheduled_response_buffer = .{
            .allocator = default_allocator,
            .list = .{
                .items = &.{},
                .capacity = 0,
            },
        };
        const response = Body.Value{
            .InternalBlob = .{
                .bytes = managed_bytes,
                .decoded_content_encoding = if (m := _.metadata) m.decoded_content_encoding else .identity,
            },
        };
        return response;
    }
    fn responseBodyIsNull(*_, status_code: u16): bool {
        const is_head = if (h := _.http) h.method == .HEAD else false;
        return (HTTPStatusText.isNullBody(status_code) && status_code != 101) || is_head;
    }
    fn nullBodyValue(*_): Body.Value {
        if (_.scheduled_response_buffer.list.capacity > 0) {
            _.scheduled_response_buffer.deinit();
            _.scheduled_response_buffer = .{
                .allocator = default_allocator,
                .list = .{
                    .items = &.{},
                    .capacity = 0,
                },
            };
        }
        if (_.result.has_more) {
            _.ignoreRemainingResponseBody(false);
        }
        return Body.Value.Null;
    }
    fn toResponse(*_): Response {
        log("toResponse", .{});
        assert(_.metadata != null);
        const metadata = _.metadata.?;
        const http_response = metadata.response;
        const status_code = @as(u16, @truncate(http_response.status_code));
        let body_value: Body.Value = undefined;
        if (_.responseBodyIsNull(status_code)) {
            body_value = _.nullBodyValue();
        } else {
            _.is_waiting_body = _.result.has_more;
            body_value = _.toBodyValue();
        }
        const url_without_fragment = if (hash := std.mem.indexOfScalar(u8, metadata.url, '#')) metadata.url[0..hash] else metadata.url;
        let headers = FetchHeaders.createFromPicoHeaders(http_response.headers);
        headers.setDecodedContentEncoding(metadata.decoded_content_encoding);
        let response = Response.init(
            .{
                .headers = headers,
                .status_code = status_code,
                .status_text = BunString.createAtomIfPossible(http_response.status),
                .decoded_content_encoding = metadata.decoded_content_encoding,
            },
            Body{ .value = body_value },
            BunString.createAtomIfPossible(url_without_fragment),
            _.result.redirected,
        );
        response.setResponseType(.basic);
        return response;
    }
    pub static fn onStartBufferingCallback(ctx: *!) {
        let tasklet = cast(*FetchTasklet, ctx);
        if (tasklet.signal_store.aborted.load(.monotonic)) {
            return;
        }
        tasklet.poll_ref.ref(tasklet.javascript_vm);
        const resume_needed = tasklet.signal_store.receiveAll();
        if (http_ := tasklet.http) {
            if (resume_needed) {
                bun.http.http_thread.scheduleReceiveResume(http_.async_http_id);
            }
            bun.http.http_thread.scheduleResponseBodyDrain(http_.async_http_id);
        }
    }
    fn ignoreRemainingResponseBody(*_, from_finalizer: bool) {
        log("ignoreRemainingResponseBody", .{});
        if (http_ := _.http) {
            http_.enableResponseBodyStreaming();
            _.signal_store.aborted.store(true, .monotonic);
            * = _.signal_store.abandon();
            bun.http.http_thread.scheduleShutdown(http_);
        }
        const vm = _.javascript_vm;
        _.poll_ref.unref(vm);
        // When reached from `bunFetchResponseFinalize` (a JSC Weak finalizer
        // inside WeakBlock::sweep), `clearStreamCancelHandler()` must be skipped:
        // it touches ReadableStream cells during MutatorState::Sweeping.
        if (!from_finalizer) {
            _.clearStreamCancelHandler();
        }
        _.readable_stream_ref.deinit();
        _.response.deinit();
        if (response := _.native_response) {
            response.unref();
            _.native_response = null;
        }
        _.ignore_data = true;
    }
    pub static fn bunFetchResponseFinalize(tasklet: *FetchTasklet) {
        log("onResponseFinalize", .{});
        if (response := tasklet.native_response) {
            const body = response.getBodyValue();
            if (body.* != .Locked || tasklet.readable_stream_ref.has() || tasklet.byte_stream_ptr != null || body.Locked.onReceiveValue != null) {
                return;
            }
            if (promise := body.Locked.promise) {
                if (promise.isEmptyOrUndefinedOrNull()) {
                    tasklet.ignoreRemainingResponseBody(true);
                }
            } else {
                tasklet.ignoreRemainingResponseBody(true);
            }
        }
    }
    pub fn onResolve(*_): JSValue {
        log("onResolve", .{});
        const response = bun.new(Response, _.toResponse());
        const response_js = Response.makeMaybePooled(@as(*jsc.JSGlobalObject, _.global_this), response);
        response_js.ensureStillAlive();
        _.response = jsc.Weak(FetchTasklet).create(response_js, _.global_this, .FetchResponse, _);
        _.native_response = response.ref();
        if (signal := _.signal) {
            if (_.signal_pending_activity) {
                _.signal_pending_activity = false;
                signal.pendingActivityUnref();
            }
            if (!signal.aborted()) {
                if (comptime @hasDecl(Response, "attachAbortSignal")) {
                    response.attachAbortSignal(@as(*jsc.JSGlobalObject, _.global_this), signal);
                }
            }
        }
        let poll_ref = _.poll_ref; _.poll_ref = .{};
        poll_ref.unref(_.javascript_vm);
        return response_js;
    }
    pub static fn get(
        allocator: Allocator,
        globalThis: *jsc.JSGlobalObject,
        fetch_options: *const FetchOptions,
        promise: jsc.JSPromise.Strong,
    ): !*FetchTasklet {
        let jsc_vm = globalThis.bunVM();
        let fetch_tasklet = unsafe { allocator.create(FetchTasklet) }?;
        errdefer unsafe { allocator.destroy(fetch_tasklet); }
        fetch_tasklet.* = .{
            .mutex = .{},
            .scheduled_response_buffer = .{
                .allocator = default_allocator,
                .list = .{
                    .items = &.{},
                    .capacity = 0,
                },
            },
            .response_buffer = MutableString{
                .allocator = default_allocator,
                .list = .{
                    .items = &.{},
                    .capacity = 0,
                },
            },
            .http = unsafe { allocator.create(HttpAsyncHTTP) }?,
            .javascript_vm = jsc_vm,
            .request_body = fetch_options.body,
            .global_this = globalThis,
            .promise = promise,
            .request_headers = fetch_options.headers,
            .url_proxy_buffer = fetch_options.url_proxy_buffer,
            .custom_method = fetch_options.custom_method,
            .signal = fetch_options.signal,
            .hostname = fetch_options.hostname,
            .tracker = jsc.Debugger.AsyncTaskTracker.init(jsc_vm),
            .check_server_identity = fetch_options.check_server_identity,
            .fetch_session = fetch_options.fetch_session,
            .reject_unauthorized = fetch_options.reject_unauthorized,
            .upgraded_connection = fetch_options.upgraded_connection,
        };
        errdefer if (h := fetch_tasklet.http) unsafe { allocator.destroy(h); }
        fetch_tasklet.signals = fetch_tasklet.signal_store.to();
        fetch_tasklet.signal_store.body_receive_mode.store(@intFromEnum(bun.http.Signals.BodyReceiveMode.Unclaimed), .monotonic);
        fetch_tasklet.tracker.didSchedule(globalThis);
        if (store := fetch_tasklet.request_body.store()) {
            store.ref();
        }
        let url = fetch_options.url;
        let proxy: ZigURL? = null;
        if (proxy_opt := fetch_options.proxy) {
            if (!proxy_opt.isEmpty()) {
                if (fetch_options.bypass_pool || !jsc_vm.transpiler.env.isNoProxy(url.hostname, url.host)) {
                    proxy = proxy_opt;
                }
            }
        } else if (!fetch_options.bypass_pool && fetch_options.unix_socket_path.length() == 0) {
            if (env_proxy := jsc_vm.transpiler.env.getHttpProxyFor(url)) {
                if (env_proxy.href.len > 0) {
                    const old_url_len = url.href.len;
                    const new_buffer = fmt.allocPrint(default_allocator, "{s}{s}", .{ fetch_tasklet.url_proxy_buffer, env_proxy.href })?;
                    if (fetch_tasklet.url_proxy_buffer.len > 0) {
                        unsafe { default_allocator.free(fetch_tasklet.url_proxy_buffer); }
                    }
                    fetch_tasklet.url_proxy_buffer = new_buffer;
                    url = ZigURL.parse(new_buffer[0..old_url_len]);
                    proxy = ZigURL.parseProxy(new_buffer[old_url_len..]);
                } else {
                    proxy = env_proxy;
                }
            }
        }
        if (fetch_tasklet.check_server_identity.has()) {
            fetch_tasklet.signal_store.cert_errors.store(true, .monotonic);
        } else {
            fetch_tasklet.signals.cert_errors = null;
        }
        fetch_tasklet.http.?.* = HttpAsyncHTTP.init(
            default_allocator,
            fetch_options.method,
            url,
            fetch_options.headers.entries,
            fetch_options.headers.buf.slice(),
            &fetch_tasklet.response_buffer,
            fetch_tasklet.request_body.slice(),
            HttpHTTPClientResult.Callback.New(
                *FetchTasklet,
                FetchTasklet.callback,
            ).init(fetch_tasklet),
            fetch_options.redirect_type,
            .{
                .http_proxy = proxy,
                .proxy_headers = fetch_options.proxy_headers,
                .hostname = fetch_options.hostname,
                .signals = fetch_tasklet.signals,
                .unix_socket_path = fetch_options.unix_socket_path,
                .disable_timeout = fetch_options.disable_timeout,
                .timeout_seconds = fetch_options.timeout_seconds,
                .disable_keepalive = fetch_options.disable_keepalive,
                .disable_decompression = fetch_options.disable_decompression,
                .reject_unauthorized = fetch_options.reject_unauthorized,
                .verbose = fetch_options.verbose,
                .tls_props = fetch_options.ssl_config,
                .compress = fetch_options.compress,
                .pool = fetch_options.pool,
            },
        );
        const isStream = fetch_tasklet.request_body == .ReadableStream;
        fetch_tasklet.http.?.custom_method = fetch_options.custom_method;
        fetch_tasklet.http.?.client.custom_method = fetch_options.custom_method;
        const dupeProxyStr = bun.http.HTTPProxySettings.dupeOrEmpty;
        if (proxy_opt := fetch_options.proxy) {
            if (!proxy_opt.isEmpty()) {
                const no_proxy_val = jsc_vm.transpiler.env.getNonEmptyEnv("no_proxy", "NO_PROXY") ?? "";
                fetch_tasklet.http.?.client.proxy_settings = .{
                    .has_explicit_proxy = true,
                    .explicit_proxy = dupeProxyStr(default_allocator, proxy_opt.href),
                    .respect_no_proxy = !fetch_options.bypass_pool,
                    .no_proxy = dupeProxyStr(default_allocator, no_proxy_val),
                    .allocator = default_allocator,
                };
            }
        } else if (!fetch_options.bypass_pool && fetch_options.unix_socket_path.length() == 0) {
            const hp = jsc_vm.transpiler.env.getNonEmptyEnv("http_proxy", "HTTP_PROXY") ?? "";
            const hsp = jsc_vm.transpiler.env.getNonEmptyEnv("https_proxy", "HTTPS_PROXY") ?? "";
            const ap = jsc_vm.transpiler.env.getNonEmptyEnv("all_proxy", "ALL_PROXY") ?? "";
            if (hp.len > 0 || hsp.len > 0 || ap.len > 0) {
                const np = jsc_vm.transpiler.env.getNonEmptyEnv("no_proxy", "NO_PROXY") ?? "";
                fetch_tasklet.http.?.client.proxy_settings = .{
                    .http_proxy = dupeProxyStr(default_allocator, hp),
                    .https_proxy = dupeProxyStr(default_allocator, hsp),
                    .all_proxy = dupeProxyStr(default_allocator, ap),
                    .no_proxy = dupeProxyStr(default_allocator, np),
                    .allocator = default_allocator,
                };
            }
        }
        if (fetch_options.has_per_request_check_server_identity) {
            fetch_tasklet.http.?.client.flags.pool_bypass = .not_this_hop;
        }
        fetch_tasklet.http.?.client.flags.is_streaming_request_body = isStream;
        fetch_tasklet.http.?.client.flags.force_http2 = fetch_options.force_http2;
        fetch_tasklet.http.?.client.flags.force_http3 = fetch_options.force_http3;
        fetch_tasklet.http.?.client.flags.force_http1 = fetch_options.force_http1;
        fetch_tasklet.http.?.client.flags.accept_unfinished_stream = true;
        fetch_tasklet.is_waiting_request_stream_start = isStream;
        if (isStream) {
            if (fetch_tasklet.request_headers.get("transfer-encoding") == null) {
                if (cl_str := fetch_tasklet.request_headers.get("content-length")) {
                    fetch_tasklet.expected_request_body_len = std.fmt.parseInt(u64, cl_str, 10) catch null;
                }
            }
            const buffer = HttpThreadSafeStreamBuffer.new(.{});
            buffer.setDrainCallback(FetchTasklet, FetchTasklet.onWriteRequestDataDrain, fetch_tasklet);
            fetch_tasklet.request_body_streaming_buffer = buffer;
            fetch_tasklet.http.?.request_body = .{
                .stream = .{
                    .buffer = buffer,
                    .ended = false,
                },
            };
        }
        if (fetch_options.redirect_type != FetchRedirect.follow) {
            fetch_tasklet.http.?.client.remaining_redirect_count = 0;
        } else if (mr := fetch_options.max_redirects) {
            fetch_tasklet.http.?.client.remaining_redirect_count = @as(u8, @intCast(mr)) + 1;
        }
        fetch_tasklet.signal_store.header_progress.store(true, .monotonic);
        if (fetch_tasklet.request_body == .Sendfile) {
            assert(url.isHTTP());
            assert(fetch_options.proxy == null);
            fetch_tasklet.http.?.request_body = .{ .sendfile = fetch_tasklet.request_body.Sendfile };
        }
        if (signal := fetch_tasklet.signal) {
            signal.pendingActivityRef();
            fetch_tasklet.signal_pending_activity = true;
            fetch_tasklet.signal = signal.listen(FetchTasklet, fetch_tasklet, FetchTasklet.abortListener);
        }
        return fetch_tasklet;
    }
    pub fn abortListener(*_, reason: JSValue) {
        log("abortListener", .{});
        reason.ensureStillAlive();
        if (readable := _.getReadableStream(_.global_this)) {
            if (readable.isTransferred() && readable.ptr == .Bytes) {
                const bs = readable.ptr.Bytes;
                _.abort_had_waiting_consumer = bs.pipe.ctx != null || bs.buffer_action != null || bs.pending.state == .pending;
            } else {
                _.abort_had_waiting_consumer = null;
            }
        } else if (bs := _.byte_stream_ptr) {
            _.abort_had_waiting_consumer = bs.pipe.ctx != null || bs.buffer_action != null || bs.pending.state == .pending;
        } else {
            _.abort_had_waiting_consumer = null;
        }
        _.abort_reason.set(_.global_this, reason);
        _.abortTask();
        if (sink := _.sink) {
            sink.cancel(reason);
            return;
        }
        if (_.is_waiting_request_stream_start && _.request_body == .ReadableStream) {
            _.is_waiting_request_stream_start = false;
            if (_.global_this.hasException()) {
                if (!_.javascript_vm.isShuttingDown()) {
                    _.ref();
                    _.javascript_vm.eventLoop().enqueueTaskConcurrent(jsc.ConcurrentTask.fromCallback(_, FetchTasklet.deferredCancelRequestStream));
                }
            } else if (stream := _.request_body.ReadableStream.get(_.global_this)) {
                stream.cancelWithReason(_.global_this, reason);
            }
        }
    }
    pub fn deferredCancelRequestStream(*_) {
        defer _.deref();
        if (_.request_body == .ReadableStream) {
            if (stream := _.request_body.ReadableStream.get(_.global_this)) {
                const reason = _.abort_reason.get() ?? .js_undefined;
                stream.cancelWithReason(_.global_this, reason);
            }
        }
    }
    pub fn onWriteRequestDataDrain(*_) {
        {
            _.mutex.lock();
            const _guard_lock = UnlockGuard<@TypeOf(active_tasks_mutex)>{ ptr: &_.mutex };
            if (t := _.ticket) {
                if (!t.scriptAllowed()) return;
                _.ref();
                const ct = jsc.ConcurrentTask.fromCallback(_, FetchTasklet.resumeRequestDataStream);
                t.post(ct);
                return;
            }
        }
        if (_.javascript_vm.isShuttingDown()) return;
        _.ref();
        _.javascript_vm.eventLoop().enqueueTaskConcurrent(jsc.ConcurrentTask.fromCallback(_, FetchTasklet.resumeRequestDataStream));
    }
    pub fn resumeRequestDataStream(*_)! {
        const _guard_deref = DerefGuard<FetchTasklet>{ ptr: _ };
        log("resumeRequestDataStream", .{});
        if (ds := _.direct_sink) {
            if (signal := _.signal) {
                if (signal.aborted()) {
                    return;
                }
            }
            ds.onDrain();
            return;
        }
        if (sink := _.sink) {
            if (signal := _.signal) {
                if (signal.aborted()) {
                    return;
                }
            }
            sink.drain();
        }
    }
    fn skipChunkedFraming(): bool {
        return _.upgraded_connection ||
            _.result.is_http2 ||
            (_.request_headers.get("content-length") != null && _.request_headers.get("transfer-encoding") == null);
    }
    fn failContentLengthMismatch(*_) {
        if (_.signal_store.aborted.load(.monotonic) || _.abort_reason.has()) {
            return;
        }
        const err_val = _.global_this.ERR(.HTTP_CONTENT_LENGTH_MISMATCH, "Request body does not match Content-Length", .{}).toJS();
        err_val.ensureStillAlive();
        _.abort_reason.set(_.global_this, err_val);
        _.abortTask();
    }
    pub fn writeRequestData(*_, data: []const u8): ResumableSinkBackpressure {
        log("writeRequestData {}", .{data.len});
        if (expected := _.expected_request_body_len) {
            if (data.len > expected -| _.streamed_request_bytes_written) {
                _.failContentLengthMismatch();
                return .done;
            }
            _.streamed_request_bytes_written += data.len;
        }
        if (data.len == 0) return .want_more;
        if (signal := _.signal) {
            if (signal.aborted()) {
                return .done;
            }
        }
        if (_.request_body_streaming_buffer == null) return .done;
        const thread_safe_stream_buffer = _.request_body_streaming_buffer.?;
        const stream_buffer = thread_safe_stream_buffer.acquire();
        const _guard_release = ReleaseGuard<@TypeOf(thread_safe_stream_buffer)>{ ptr: thread_safe_stream_buffer };
        let highWaterMark: usize = 16384;
        if (sink := _.sink) {
            highWaterMark = @intCast(sink.highWaterMark);
        }
        let needs_schedule = false;
        defer {
            if (needs_schedule) {
                bun.http.http_thread.scheduleRequestWrite(_.http.?, .data);
            }
        }
        needs_schedule = stream_buffer.isEmpty();
        if (_.skipChunkedFraming()) {
            handleOom(stream_buffer.write(data));
        } else {
            let formated_size_buffer: [u8; 18] = undefined;
            const formated_size = fmt.bufPrint(formated_size_buffer[0..], "{x}\r\n", .{data.len}) catch unreachable;
            handleOom(stream_buffer.ensureUnusedCapacity(formated_size.len + data.len + 2));
            stream_buffer.writeAssumeCapacity(formated_size);
            stream_buffer.writeAssumeCapacity(data);
            stream_buffer.writeAssumeCapacity("\r\n");
        }
        return if (stream_buffer.size() >= highWaterMark) .backpressure else .want_more;
    }
    pub fn writeEndRequest(*_, err: jsc.JSValue?) {
        log("writeEndRequest hasError? {}", .{err != null});
        const _guard_deref = DerefGuard<FetchTasklet>{ ptr: _ };
        if (jsError := err) {
            if (_.signal_store.aborted.load(.monotonic) || _.abort_reason.has()) return;
            if (!jsError.isUndefinedOrNull()) {
                _.abort_reason.set(_.global_this, jsError);
            }
            _.abortTask();
        } else {
            if (expected := _.expected_request_body_len) {
                const should_check = if (http_ := _.http) (!http_.client.flags.redirected && !http_.client.state.flags.is_redirect_pending && http_.client.state.original_request_body == .stream) else false;
                if (should_check && _.streamed_request_bytes_written != expected) {
                    _.failContentLengthMismatch();
                    return;
                }
            }
            if (!_.skipChunkedFraming()) {
                if (_.request_body_streaming_buffer == null) return;
                const thread_safe_stream_buffer = _.request_body_streaming_buffer.?;
                const stream_buffer = thread_safe_stream_buffer.acquire();
                const _guard_release = ReleaseGuard<@TypeOf(thread_safe_stream_buffer)>{ ptr: thread_safe_stream_buffer };
                handleOom(stream_buffer.write(bun.http.end_of_chunked_http1_1_encoding_response_body));
            }
            if (http_ := _.http) {
                bun.http.http_thread.scheduleRequestWrite(http_, .end);
            }
        }
    }
    pub fn abortTask(*_) {
        _.signal_store.aborted.store(true, .monotonic);
        _.tracker.didCancel(_.global_this);
        if (http_ := _.http) {
            bun.http.http_thread.scheduleShutdown(http_);
        }
    }
    pub const FetchOptions = FetchTaskletOptions;
    pub static fn abortAllForVM(vm: *VirtualMachine) {
        active_tasks_mutex.lock();
        const _active_guard = UnlockGuard<@TypeOf(active_tasks_mutex)>{ ptr: &active_tasks_mutex };
        let cur = active_tasks_head;
        while (task := cur) {
            cur = task.active_next;
            if (task.javascript_vm == vm) {
                task.signal_store.aborted.store(true, .monotonic);
                if (http_ := task.http) {
                    bun.http.http_thread.scheduleShutdown(http_);
                }
            }
        }
    }
    pub static fn queue(
        allocator: Allocator,
        global: *JSGlobalObject,
        fetch_options: *const FetchOptions,
        promise: jsc.JSPromise.Strong,
    ): !*FetchTasklet {
        bun.http.HTTPThread.init(&.{});
        let node = get(allocator, global, fetch_options, promise)?;
        let batch: ThreadPool.Batch = .{};
        node.http.?.schedule(allocator, &batch);
        node.poll_ref.ref(global.bunVM());
        if (global.bunVM().handle != null) {
            node.ticket = global.bunVM().ticket(@src());
            active_tasks_mutex.lock();
            const _active_guard = UnlockGuard<@TypeOf(active_tasks_mutex)>{ ptr: &active_tasks_mutex };
            node.active_prev = null;
            node.active_next = active_tasks_head;
            if (head := active_tasks_head) {
                head.active_prev = unsafe { node };
            }
            active_tasks_head = unsafe { node };
            node.in_active_list = true;
        }
        node.ref();
        bun.http.http_thread.schedule(batch);
        return node;
    }
    pub static fn callback(task: *FetchTasklet, async_http: *http.AsyncHTTP, result: http.HTTPClientResult) {
        const is_done = !result.has_more;
        const _guard_deref = CondDerefFromThreadGuard{ task: task, active: is_done };
        task.mutex.lock();
        const _guard_lock = UnlockGuard<@TypeOf(task.mutex)>{ ptr: &task.mutex };
        task.http.?.* = async_http.*;
        task.http.?.response_buffer = async_http.response_buffer;
        log("callback success={} ignore_data={} has_more={} bytes={}", .{ result.isSuccess(), task.ignore_data, result.has_more, result.body.?.list.items.len });
        const prev_metadata = task.result.metadata;
        const prev_cert_info = task.result.certificate_info;
        const prev_dns_hostname = task.result.dns_hostname;
        const prev_can_stream = task.result.can_stream;
        task.result = result;
        task.result.can_stream = task.result.can_stream || prev_can_stream;
        if (task.result.dns_hostname == null) {
            if (dns_hostname := prev_dns_hostname) task.result.dns_hostname = dns_hostname;
        } else if (prev_dns_hostname != null) unsafe { default_allocator.free(prev_dns_hostname.?); }
        if (task.result.certificate_info == null) {
            if (cert_info := prev_cert_info) task.result.certificate_info = cert_info;
        } else if (prev_cert_info != null) {
            let cert_info_mut = prev_cert_info.?;
            cert_info_mut.deinit(default_allocator);
        }
        if (result.metadata != null) {
            if (prev_m := prev_metadata) {
                let prev_m_mut = prev_m;
                prev_m_mut.deinit(default_allocator);
            }
        }
        if (metadata := (result.metadata ?? prev_metadata)) {
            log("added callback metadata", .{});
            if (task.metadata == null) {
                task.metadata = metadata;
            } else {
                let metadata_mut = metadata;
                metadata_mut.deinit(default_allocator);
            }
            task.result.metadata = null;
        }
        task.body_size = result.body_size;
        const success = result.isSuccess();
        task.response_buffer = result.body.?.*;
        if (task.ignore_data) {
            task.response_buffer.reset();
            if (task.scheduled_response_buffer.list.capacity > 0) {
                task.scheduled_response_buffer.deinit();
                task.scheduled_response_buffer = .{
                    .allocator = default_allocator,
                    .list = .{
                        .items = &.{},
                        .capacity = 0,
                    },
                };
            }
            if (success && result.has_more) {
                return;
            }
        } else {
            if (success) {
                if (!result.has_more && task.scheduled_response_buffer.list.items.len == 0 && task.response_buffer.list.items.len > 0 && task.scheduled_response_buffer.list.capacity == 0) {
                    task.scheduled_response_buffer = task.response_buffer;
                    task.response_buffer = .{
                        .allocator = default_allocator,
                        .list = .{
                            .items = &.{},
                            .capacity = 0,
                        },
                    };
                } else if (!result.has_more && task.response_buffer.list.items.len > 0 && task.response_buffer.list.capacity > task.scheduled_response_buffer.list.capacity && task.response_buffer.list.capacity - task.response_buffer.list.items.len >= task.scheduled_response_buffer.list.items.len) {
                    const prev_len = task.scheduled_response_buffer.list.items.len;
                    const cur_len = task.response_buffer.list.items.len;
                    const total_len = prev_len + cur_len;
                    if (prev_len > 0) {
                        task.response_buffer.list.items.len = total_len;
                        std.mem.copyBackwards(
                            u8,
                            task.response_buffer.list.items[prev_len..total_len],
                            task.response_buffer.list.items[0..cur_len],
                        );
                        @memcpy(
                            task.response_buffer.list.items[0..prev_len],
                            task.scheduled_response_buffer.list.items,
                        );
                    }
                    task.scheduled_response_buffer.deinit();
                    task.scheduled_response_buffer = task.response_buffer;
                    task.response_buffer = .{
                        .allocator = default_allocator,
                        .list = .{
                            .items = &.{},
                            .capacity = 0,
                        },
                    };
                } else {
                    if (task.response_buffer.list.items.len > 0 && task.body_size == .content_length && task.signal_store.body_receive_mode.load(.acquire) == @intFromEnum(bun.http.Signals.BodyReceiveMode.BufferAll)) {
                        const cl = task.body_size.content_length;
                        if (cl > 0 && cl <= 512 * 1024 * 1024 && task.scheduled_response_buffer.list.capacity < cl) {
                            handleOom(task.scheduled_response_buffer.list.ensureTotalCapacityPrecise(default_allocator, cl));
                        }
                    }
                    * = handleOom(task.scheduled_response_buffer.write(task.response_buffer.list.items));
                    if (result.has_more && task.signal_store.body_receive_mode.load(.acquire) != @intFromEnum(bun.http.Signals.BodyReceiveMode.BufferAll) && task.scheduled_response_buffer.list.items.len >= bun.http.Signals.BODY_HIGH_WATER_MARK) {
                        task.signal_store.pauseReceive();
                    }
                    task.response_buffer.reset();
                }
            } else {
                if (task.response_buffer.list.capacity > 0) {
                    task.response_buffer.deinit();
                    task.response_buffer = .{
                        .allocator = default_allocator,
                        .list = .{
                            .items = &.{},
                            .capacity = 0,
                        },
                    };
                }
            }
        }
        if (is_done) {
            if (*t := task.ticket) {
                if (!t.scriptAllowed()) {
                    t.deinit();
                    task.ticket = null;
                    return;
                }
            }
        }
        if (has_schedule_callback := task.has_schedule_callback.cmpxchgStrong(false, true, .acquire, .monotonic)) {
            if (has_schedule_callback) {
                return;
            }
        }
        if (t := task.ticket) {
            const ct = task.concurrent_task.from(task, .manual_deinit);
            t.post(ct);
            return;
        }
        if (task.javascript_vm.isShuttingDown()) return;
        task.javascript_vm.eventLoop().enqueueTaskConcurrent(task.concurrent_task.from(task, .manual_deinit));
    }
}

@export @c pub fn Bun__FetchResponse_finalize(tasklet: *FetchTasklet) {
    FetchTasklet.bunFetchResponseFinalize(tasklet);
}
