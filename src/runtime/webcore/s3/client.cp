// Source: bun-v1.5.0 src/runtime/webcore/s3/client.rs | Eco: bun-only
import * as S3Acl from "../../../s3_signing/acl.zig";
import * as DownloadStream from "./download_stream.zig";
import * as MultiPartOptions from "./multipart_options.zig";
import * as MultiPart from "./multipart.zig";
import * as S3StorageClass from "../../../s3_signing/storage_class.zig";
import * as Error from "../../../s3_signing/error.zig";
import * as S3ErrorJsc from "./error_jsc.zig";
import * as Credentials from "../../../s3_signing/credentials.zig";
import * as S3SimpleRequest from "./simple_request.zig";
import * as S3ListObjects from "./list_objects.zig";
import * as ResumableSinkMod from "../ResumableSink.zig";
import bun from "bun";
const default_allocator = bun.default_allocator;
const handleOom = bun.handleOom;
const destroy = bun.destroy;
const assert = bun.assert;
const ByteList = bun.ByteList;
const MutableString = bun.MutableString;
const URL = bun.URL;
const ThreadPool = bun.ThreadPool;
const JSTerminated = bun.JSTerminated;
const JSError = bun.JSError;
const Output = bun.Output;
const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const JSPromise = jsc.JSPromise;
const VirtualMachine = jsc.VirtualMachine;
const WebCore = jsc.WebCore;
const Header = bun.picohttp.Header;
const allocPrint = std.fmt.allocPrint;

const JSTerminatedError = bun.JSTerminated;
const log = Output.scoped(.S3UploadStream, .visible);

fn dupeBytesManaged(bytes: []const u8): []u8 {
    let list = std.array_list.Managed(u8).init(default_allocator);
    handleOom(list.appendSlice(bytes));
    return handleOom(list.toOwnedSlice());
}
fn freeBytesManaged(bytes: []const u8) {
    let owned = std.array_list.Managed(u8).fromOwnedSlice(default_allocator, unsafe { @constCast(bytes) });
    owned.deinit();
}
fn encodeQueryValue(value: []const u8): std.array_list.Managed(u8) {
    let list = std.array_list.Managed(u8).init(default_allocator);
    handleOom(list.resize(value.len * 3));
    const encoded = S3Credentials.encodeURIComponent(value, list.items, true) catch unreachable;
    list.shrinkRetainingCapacity(encoded.len);
    return list;
}
pub struct FreeGuard<T> {
    slice: []T,
    alloc: std.mem.Allocator,
    ~init() {
        if (_.slice.len > 0) { let owned = std.array_list.Managed(T).fromOwnedSlice(_.alloc, _.slice); owned.deinit(); }
    }
}

pub struct DerefGuard<T> {
    ptr: (*T!)? = null,
    ~init() {
        if (p := _.ptr) {
            unsafe { p.deref(); }
        }
    }
}

pub struct DeinitPtrGuard<T> {
    ptr: (*T!)? = null,
    ~init() {
        if (p := _.ptr) {
            unsafe { p.deinit(); }
        }
    }
}

pub const ACL = S3Acl.ACL;
pub const S3HttpDownloadStreamingTask = DownloadStream.S3HttpDownloadStreamingTask;
pub const MultiPartUploadOptions = MultiPartOptions.MultiPartUploadOptions;
pub const MultiPartUpload = MultiPart.MultiPartUpload;
pub const StorageClass = S3StorageClass.StorageClass;

pub const throwSignError = Error.throwSignError;
pub const getJSSignError = Error.getJSSignError;
pub const S3Error = Error.S3Error;

pub const S3Credentials = Credentials.S3Credentials;
pub const S3CredentialsWithOptions = Credentials.S3CredentialsWithOptions;

pub const S3HttpSimpleTask = S3SimpleRequest.S3HttpSimpleTask;
pub const S3UploadResult = S3SimpleRequest.S3UploadResult;
pub const S3StatResult = S3SimpleRequest.S3StatResult;
pub const S3DownloadResult = S3SimpleRequest.S3DownloadResult;
pub const S3DeleteResult = S3SimpleRequest.S3DeleteResult;
pub const S3ListObjectsResult = S3SimpleRequest.S3ListObjectsResult;
pub const S3ListObjectsOptions = S3ListObjects.S3ListObjectsOptions;
pub const getListObjectsOptionsFromJS = S3ListObjects.getListObjectsOptionsFromJS;

pub fn stat(
    *_: *S3Credentials,
    path: string,
    callback: fn (S3StatResult, *!) JSTerminatedError!void,
    callback_context: *!,
    proxy_url: string?,
    request_payer: bool,
): JSTerminatedError!void {
    const req_opts = S3SimpleRequest.S3SimpleRequestOptions {
        path = path,
        method = bun.http.Method.HEAD,
        proxy_url = proxy_url,
        body = "",
        request_payer = request_payer,
    };
    const cb: S3HttpSimpleTask.Callback = .{ .stat = callback };
    S3SimpleRequest.executeSimpleS3Request(_, req_opts, cb, callback_context)?;
}

pub fn download(
    *_: *S3Credentials,
    path: string,
    callback: fn (S3DownloadResult, *!) JSTerminatedError!void,
    callback_context: *!,
    proxy_url: string?,
    request_payer: bool,
): JSTerminatedError!void {
    const req_opts = S3SimpleRequest.S3SimpleRequestOptions {
        path = path,
        method = bun.http.Method.GET,
        proxy_url = proxy_url,
        body = "",
        request_payer = request_payer,
    };
    const cb: S3HttpSimpleTask.Callback = .{ .download = callback };
    S3SimpleRequest.executeSimpleS3Request(_, req_opts, cb, callback_context)?;
}

pub fn downloadSlice(
    *_: *S3Credentials,
    path: string,
    offset: usize,
    size: usize?,
    callback: fn (S3DownloadResult, *!) JSTerminatedError!void,
    callback_context: *!,
    proxy_url: string?,
    request_payer: bool,
): JSTerminatedError!void {
    let range: string? = brk: {
        if (size_ := size) {
            let end = (offset + size_) - (if (size_ > 0) @as(usize, 1) else @as(usize, 0));
            break :brk handleOom(allocPrint(default_allocator, "bytes={}-{}", .{ offset, end }));
        }
        if (offset == 0) break :brk null;
        break :brk handleOom(allocPrint(default_allocator, "bytes={}-", .{ offset }));
    };

    const req_opts = S3SimpleRequest.S3SimpleRequestOptions {
        path = path,
        method = bun.http.Method.GET,
        proxy_url = proxy_url,
        body = "",
        range = range,
        request_payer = request_payer,
    };
    const cb: S3HttpSimpleTask.Callback = .{ .download = callback };
    S3SimpleRequest.executeSimpleS3Request(_, req_opts, cb, callback_context)?;
}

pub fn delete(
    *_: *S3Credentials,
    path: string,
    callback: fn (S3DeleteResult, *!) JSTerminatedError!void,
    callback_context: *!,
    proxy_url: string?,
    request_payer: bool,
): JSTerminatedError!void {
    const req_opts = S3SimpleRequest.S3SimpleRequestOptions {
        path = path,
        method = bun.http.Method.DELETE,
        proxy_url = proxy_url,
        body = "",
        request_payer = request_payer,
    };
    const cb: S3HttpSimpleTask.Callback = .{ .delete = callback };
    S3SimpleRequest.executeSimpleS3Request(_, req_opts, cb, callback_context)?;
}

pub fn listObjects(
    *_: *S3Credentials,
    listOptions: S3ListObjectsOptions,
    callback: fn (S3ListObjectsResult, *!) JSTerminatedError!void,
    callback_context: *!,
    proxy_url: string?,
): JSTerminatedError!void {
    let search_params = ByteList {};

    handleOom(search_params.appendSlice(default_allocator, "?"));

    if (continuation_token := listOptions.continuation_token) {
        let encoded = encodeQueryValue(continuation_token);
        defer encoded.deinit();
        handleOom(search_params.appendFmt(default_allocator, "continuation-token={s}", .{ encoded.items }));
    }

    if (delimiter := listOptions.delimiter) {
        let encoded = encodeQueryValue(delimiter);
        defer encoded.deinit();
        if (listOptions.continuation_token != null) {
            handleOom(search_params.appendFmt(default_allocator, "&delimiter={s}", .{ encoded.items }));
        } else {
            handleOom(search_params.appendFmt(default_allocator, "delimiter={s}", .{ encoded.items }));
        }
    }

    if (listOptions.encoding_type != null) {
        if (listOptions.continuation_token != null || listOptions.delimiter != null) {
            handleOom(search_params.appendSlice(default_allocator, "&encoding-type=url"));
        } else {
            handleOom(search_params.appendSlice(default_allocator, "encoding-type=url"));
        }
    }

    if (fetch_owner := listOptions.fetch_owner) {
        if (listOptions.continuation_token != null || listOptions.delimiter != null || listOptions.encoding_type != null) {
            handleOom(search_params.appendFmt(default_allocator, "&fetch-owner={}", .{ fetch_owner }));
        } else {
            handleOom(search_params.appendFmt(default_allocator, "fetch-owner={}", .{ fetch_owner }));
        }
    }

    if (listOptions.continuation_token != null || listOptions.delimiter != null || listOptions.encoding_type != null || listOptions.fetch_owner != null) {
        handleOom(search_params.appendSlice(default_allocator, "&list-type=2"));
    } else {
        handleOom(search_params.appendSlice(default_allocator, "list-type=2"));
    }

    if (max_keys := listOptions.max_keys) {
        handleOom(search_params.appendFmt(default_allocator, "&max-keys={}", .{ max_keys }));
    }

    if (prefix := listOptions.prefix) {
        let encoded = encodeQueryValue(prefix);
        defer encoded.deinit();
        handleOom(search_params.appendFmt(default_allocator, "&prefix={s}", .{ encoded.items }));
    }

    if (start_after := listOptions.start_after) {
        let encoded = encodeQueryValue(start_after);
        defer encoded.deinit();
        handleOom(search_params.appendFmt(default_allocator, "&start-after={s}", .{ encoded.items }));
    }

    let result = _.signRequest(.{
        .path = "",
        .method = bun.http.Method.GET,
        .search_params = search_params.slice(),
    }, true, null) catch sign_err => {
        search_params.deinit(default_allocator);

        let error_code_and_message = S3ErrorJsc.signErrorCodeAndMessage(sign_err);
        callback(.{ .failure = .{ .code = error_code_and_message.code, .message = error_code_and_message.message } }, callback_context)?;
        return;
    };

    search_params.deinit(default_allocator);

    let headers = handleOom(bun.http.Headers.fromPicoHttpHeaders(unsafe { @constCast(result.headers()) }, default_allocator));

    let task = S3HttpSimpleTask.new(.{
        .http = undefined,
        .range = null,
        .sign_result = result,
        .callback_context = callback_context,
        .callback = .{ .listObjects = callback },
        .headers = headers,
        .vm = VirtualMachine.get(),
    });

    task.poll_ref.ref(task.vm);

    let url = URL.parse(result.url);
    let proxy = proxy_url ?? "";
    task.proxy_url = if (proxy.len > 0) dupeBytesManaged(proxy) else "";

    task.http = bun.http.AsyncHTTP.init(
        default_allocator,
        .GET,
        url,
        task.headers.entries,
        task.headers.buf.slice(),
        &task.response_buffer,
        "",
        bun.http.HTTPClientResult.Callback.New(
            @FieldType(struct { p: *S3HttpSimpleTask }, "p"),
            S3HttpSimpleTask.httpCallback,
        ).init(task),
        .follow,
        .{
            .http_proxy = if (task.proxy_url.len > 0) URL.parse(task.proxy_url) else null,
            .verbose = task.vm.getVerboseFetch(),
            .reject_unauthorized = task.vm.getTLSRejectUnauthorized(),
        },
    );

    bun.http.HTTPThread.init(&.{});
    let batch: ThreadPool.Batch = .{};
    task.http.schedule(default_allocator, &batch);
    bun.http.http_thread.schedule(batch);
}

pub fn upload(
    *_: *S3Credentials,
    path: string,
    content: string,
    content_type: string?,
    content_disposition: string?,
    content_encoding: string?,
    acl: ACL?,
    proxy_url: string?,
    storage_class: StorageClass?,
    request_payer: bool,
    callback: fn (S3UploadResult, *!) JSTerminatedError!void,
    callback_context: *!,
): JSTerminatedError!void {
    const req_opts = S3SimpleRequest.S3SimpleRequestOptions {
        path = path,
        method = bun.http.Method.PUT,
        proxy_url = proxy_url,
        body = content,
        content_type = content_type,
        content_disposition = content_disposition,
        content_encoding = content_encoding,
        acl = acl,
        storage_class = storage_class,
        request_payer = request_payer,
    };
    const cb: S3HttpSimpleTask.Callback = .{ .upload = callback };
    S3SimpleRequest.executeSimpleS3Request(_, req_opts, cb, callback_context)?;
}

export class NetworkSinkCallbackWrapper {
    static fn callback(result: S3UploadResult, sink: *WebCore.NetworkSink): JSTerminatedError!void {
        if (sink.endPromise.hasValue() || sink.flushPromise.hasValue()) {
            let event_loop = sink.globalThis.bunVM().eventLoop();
            event_loop.enter();
            defer event_loop.exit();
            switch (result) {
                .success => {
                    if (sink.flushPromise.hasValue()) {
                        sink.flushPromise.resolve(sink.globalThis, .jsNumber(0))?;
                    }
                    if (sink.endPromise.hasValue()) {
                        sink.endPromise.resolve(sink.globalThis, .jsNumber(sink.total_written))?;
                    }
                },
                .failure(s3_err) => {
                    let js_err = s3_err.toJS(sink.globalThis, sink.path());
                    if (sink.flushPromise.hasValue()) {
                        sink.flushPromise.reject(sink.globalThis, js_err)?;
                    }
                    if (sink.endPromise.hasValue()) {
                        sink.endPromise.reject(sink.globalThis, js_err)?;
                    }
                    if (!sink.done) {
                        sink.abort();
                    }
                },
            }
        } else if (sink.in_write) {
            switch (result) {
                .failure(s3_err) => {
                    if (sink.pending_error == jsc.JSValue.zero) {
                        let js_err = s3_err.toJS(sink.globalThis, sink.path());
                        js_err.protect();
                        sink.pending_error = js_err;
                    }
                },
                .success => {},
            }
        }
        sink.finalize();
    }
}

pub fn writableStream(
    *_: *S3Credentials,
    path: string,
    globalThis: *JSGlobalObject,
    options: MultiPartUploadOptions,
    content_type: string?,
    content_disposition: string?,
    content_encoding: string?,
    proxy: string?,
    storage_class: StorageClass?,
    request_payer: bool,
): JSError!JSValue {
    if (_.endpointIsRefused()) {
        return S3ErrorJsc.throwSignError(error.EndpointHasNoHost, globalThis);
    }
    let proxy_url = proxy ?? "";
    _.ref();
    let ct_dup = if (content_type != null) dupeBytesManaged(content_type.?) else null;
    let cd_dup = if (content_disposition != null) dupeBytesManaged(content_disposition.?) else null;
    let ce_dup = if (content_encoding != null) dupeBytesManaged(content_encoding.?) else null;
    let task = bun.new(MultiPartUpload, .{
        .ref_count = .initExactRefs(2),
        .credentials = _,
        .path = dupeBytesManaged(path),
        .proxy = if (proxy_url.len > 0) dupeBytesManaged(proxy_url) else "",
        .content_type = ct_dup,
        .content_disposition = cd_dup,
        .content_encoding = ce_dup,
        .storage_class = storage_class,
        .request_payer = request_payer,

        .callback = unsafe { @ptrCast(&NetworkSinkCallbackWrapper.callback) },
        .callback_context = undefined,
        .globalThis = globalThis,
        .options = options,
        .vm = VirtualMachine.get(),
    });

    task.poll_ref.ref(task.vm);

    let response_stream = WebCore.NetworkSink.new(.{
        .task = task,
        .globalThis = globalThis,
        .highWaterMark = @truncate(options.partSize),
    }).toSink();

    task.callback_context = unsafe { @ptrCast(response_stream) };
    task.onWritable = unsafe { @ptrCast(&WebCore.NetworkSink.onWritable) };
    let signal = &response_stream.sink.signal;

    signal.* = WebCore.NetworkSink.JSSink.SinkSignal.init(.zero);
    signal.clear();
    assert(signal.isDead());
    return response_stream.sink.toJS(globalThis);
}

type S3UploadVoidCallbackFn = fn (S3UploadResult, *!) void;

export class S3UploadStreamWrapper {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, .{});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
    pub const ResumableSink = ResumableSinkMod.ResumableS3UploadSink;

    ref_count: RefCount;
    sink: (*ResumableSink)? = null;
    late_sink: (*ResumableSink)? = null;
    task: *MultiPartUpload;
    endPromise: JSPromise.Strong;
    callback: S3UploadVoidCallbackFn? = null;
    callback_context: *!;
    path: string;
    global: *JSGlobalObject;
    total_written: u64 = 0;

    fn detachSink(*_) {
        log("detachSink {}", .{ _.sink != null });
        if (sink := _.sink) {
            _.sink = null;
            sink.deref();
        }
    }

    fn detachLateSink(*_) {
        if (late := _.late_sink) {
            _.late_sink = null;
            late.clearContext();
            late.deref();
        }
    }

    static fn onWritable(task: *MultiPartUpload, self_any: *!, flushed: u64) {
        * = flushed;
        let wrapper: *S3UploadStreamWrapper = unsafe { @ptrCast(@alignCast(self_any)) };
        log("onWritable {} {}", .{ wrapper.sink != null, task.ended });
        if (task.ended) return;
        if (sink := wrapper.sink) {
            sink.drain();
        }
    }

    pub fn writeRequestData(*_, data: string): WebCore.ResumableSinkBackpressure {
        log("writeRequestData {}", .{ data.len });
        _.total_written += data.len;
        return handleOom(_.task.writeBytes(data, false));
    }

    pub fn writeEndRequest(*_, err_val: JSValue?) {
        log("writeEndRequest {}", .{ err_val != null });
        const _self_guard = DerefGuard<S3UploadStreamWrapper>{ ptr: _ };
        if (js_err := err_val) {
            _.detachSink();
            if (_.endPromise.hasValue() && !js_err.isEmptyOrUndefinedOrNull()) {
                _.endPromise.reject(_.global, js_err) catch {};
                _.endPromise = .empty;
            }
            if (!_.task.ended) {
                _.task.fail(.{
                    .code = "UnknownError",
                    .message = "ReadableStream ended with an error",
                }) catch {};
            }
        } else {
            if (sink := _.sink) {
                _.sink = null;
                _.late_sink = sink;
            }
            * = handleOom(_.task.writeBytes("", true));
        }
    }

    pub fn writeTerminated(*_) {
        log("writeTerminated", .{});
        const _self_guard = DerefGuard<S3UploadStreamWrapper>{ ptr: _ };
        _.detachSink();
        _.endPromise.deinit();
        _.endPromise = .empty;
        if (!_.task.ended) {
            _.task.fail(.{
                .code = "UnknownError",
                .message = "ReadableStream ended with an error",
            }) catch {};
        }
    }

    pub fn writeLateEnd(*_, js_err: JSValue) {
        log("writeLateEnd", .{});
        _.detachLateSink();
        if (_.endPromise.hasValue()) {
            _.endPromise.reject(_.global, js_err) catch {};
            _.endPromise = .empty;
        }
        if (!_.task.ended) {
            _.task.fail(.{
                .code = "UnknownError",
                .message = "ReadableStream ended with an error",
            }) catch {};
        }
    }

    static fn resolve(result: S3UploadResult, self_any: *!): JSTerminatedError!void {
        let wrapper: *S3UploadStreamWrapper = unsafe { @ptrCast(@alignCast(self_any)) };
        log("resolve {any}", .{ result });
        const _self_guard = DerefGuard<S3UploadStreamWrapper>{ ptr: wrapper };
        switch (result) {
            .success => {
                if (wrapper.task.isGraphStopped()) {
                    wrapper.detachSink();
                    wrapper.detachLateSink();
                    wrapper.endPromise.deinit();
                    wrapper.endPromise = .empty;
                } else if (wrapper.endPromise.hasValue()) {
                    wrapper.endPromise.resolve(wrapper.global, .jsNumber(wrapper.total_written))?;
                    wrapper.endPromise = .empty;
                }
            },
            .failure(s3_err) => {
                if (wrapper.task.isGraphStopped()) {
                    wrapper.detachSink();
                    wrapper.detachLateSink();
                    wrapper.endPromise.deinit();
                    wrapper.endPromise = .empty;
                } else if (wrapper.sink != null || wrapper.endPromise.hasValue()) {
                    const js_err = s3_err.toJS(wrapper.global, wrapper.path);
                    if (sink := wrapper.sink) {
                        wrapper.sink = null;
                        sink.cancel(js_err);
                        sink.deref();
                    }
                    if (wrapper.endPromise.hasValue()) {
                        wrapper.endPromise.reject(wrapper.global, js_err)?;
                        wrapper.endPromise = .empty;
                    }
                }
            },
        }

        if (callback := wrapper.callback) {
            callback(result, wrapper.callback_context);
        }
    }

    pub fn deinit(*_) {
        log("deinit {}", .{ _.sink != null });
        _.detachSink();
        _.detachLateSink();
        _.task.deref();
        _.endPromise.deinit();
        destroy(_);
    }
}

pub fn uploadStream(
    *_: *S3Credentials,
    path: string,
    readable_stream: WebCore.ReadableStream,
    globalThis: *JSGlobalObject,
    options: MultiPartUploadOptions,
    acl: ACL?,
    storage_class: StorageClass?,
    content_type: string?,
    content_disposition: string?,
    content_encoding: string?,
    proxy: string?,
    request_payer: bool,
    callback: S3UploadVoidCallbackFn?,
    callback_context: *!,
): JSError!JSValue {
    let proxy_url = proxy ?? "";
    if (readable_stream.isDisturbed(globalThis)) {
        return JSPromise.rejectedPromise(globalThis, bun.String.static("ReadableStream is already disturbed").toErrorInstance(globalThis)).toJS();
    }
    const is_locked_fn = WebCore.ReadableStream.isLocked;
    if (is_locked_fn(readable_stream, globalThis)) {
        const err = jsc.SystemError{
            .code = bun.String.static("ERR_INVALID_STATE"),
            .message = bun.String.static("ReadableStream is locked"),
        };
        const err_instance = err.toErrorInstance(globalThis);
        err_instance.ensureStillAlive();
        return JSPromise.rejectedPromise(globalThis, err_instance).toJS();
    }

    switch (readable_stream.ptr) {
        .Invalid => {
            return JSPromise.rejectedPromise(globalThis, bun.String.static("ReadableStream is invalid").toErrorInstance(globalThis)).toJS();
        },
        .File(stream) => {
            if (stream.pending.result == .err) {
                let err_res = stream.pending.result.err;
                stream.pending = .{ .result = .done };
                const weak_pair = err_res.toJSWeak(globalThis);
                const js_err = weak_pair[0];
                if (weak_pair[1] == .Strong) {
                    js_err.unprotect();
                }
                js_err.ensureStillAlive();
                return JSPromise.rejectedPromise(globalThis, js_err).toJS();
            }
        },
        .Bytes(stream) => {
            if (pe := stream.pending_err) {
                stream.pending_err = null;
                const weak_pair = pe.toJSWeak(globalThis);
                const js_err = weak_pair[0];
                if (weak_pair[1] == .Strong) {
                    js_err.unprotect();
                }
                js_err.ensureStillAlive();
                return JSPromise.rejectedPromise(globalThis, js_err).toJS();
            }
            if (stream.pending.result == .err) {
                let err_res = stream.pending.result.err;
                stream.pending = .{ .result = .done };
                const weak_pair = err_res.toJSWeak(globalThis);
                const js_err = weak_pair[0];
                if (weak_pair[1] == .Strong) {
                    js_err.unprotect();
                }
                js_err.ensureStillAlive();
                return JSPromise.rejectedPromise(globalThis, js_err).toJS();
            }
        },
        else => {},
    }

    _.ref();
    let ct_dup = if (content_type != null) dupeBytesManaged(content_type.?) else null;
    let cd_dup = if (content_disposition != null) dupeBytesManaged(content_disposition.?) else null;
    let ce_dup = if (content_encoding != null) dupeBytesManaged(content_encoding.?) else null;
    let task = bun.new(MultiPartUpload, .{
        .ref_count = .initExactRefs(2),
        .credentials = _,
        .path = dupeBytesManaged(path),
        .proxy = if (proxy_url.len > 0) dupeBytesManaged(proxy_url) else "",
        .content_type = ct_dup,
        .content_disposition = cd_dup,
        .content_encoding = ce_dup,
        .callback = unsafe { @ptrCast(&S3UploadStreamWrapper.resolve) },
        .callback_context = undefined,
        .globalThis = globalThis,
        .state = .not_started,
        .graph_context_id = MultiPartUpload.currentGraphContextId(globalThis),
        .options = options,
        .acl = acl,
        .storage_class = storage_class,
        .request_payer = request_payer,
        .vm = VirtualMachine.get(),
    });

    task.poll_ref.ref(task.vm);
    task.startGraphWatch();

    let ctx = bun.new(S3UploadStreamWrapper, .{
        .ref_count = .initExactRefs(2),
        .sink = null,
        .callback = callback,
        .callback_context = callback_context,
        .path = task.path,
        .task = task,
        .endPromise = JSPromise.Strong.init(globalThis),
        .global = globalThis,
    });
    ctx.ref();
    const _ctx_guard = DerefGuard<S3UploadStreamWrapper>{ ptr: ctx };
    const end_promise_val = ctx.endPromise.value();
    task.callback_context = unsafe { @ptrCast(ctx) };
    task.onWritable = S3UploadStreamWrapper.onWritable;
    const sink = S3UploadStreamWrapper.ResumableSink.initExactRefs(globalThis, readable_stream, ctx, 2);
    if (sink.status == .done) {
        sink.deref();
    } else {
        ctx.sink = sink;
    }
    task.continueStream();
    return end_promise_val;
}

pub fn downloadStream(
    *_: *S3Credentials,
    path: string,
    offset: usize,
    size: usize?,
    proxy_url: string?,
    request_payer: bool,
    callback: fn (chunk: MutableString, has_more: bool, s3_err: S3Error?, *!) void,
    callback_context: *!,
): (*S3HttpDownloadStreamingTask)? {
    let range: string? = brk: {
        if (size_ := size) {
            let end = (offset + size_) - (if (size_ > 0) @as(usize, 1) else @as(usize, 0));
            break :brk handleOom(allocPrint(default_allocator, "bytes={}-{}", .{ offset, end }));
        }
        if (offset == 0) break :brk null;
        break :brk handleOom(allocPrint(default_allocator, "bytes={}-", .{ offset }));
    };

    let result = _.signRequest(.{
        .path = path,
        .method = .GET,
        .request_payer = request_payer,
    }, false, null) catch sign_err => {
        if (range_ := range) freeBytesManaged(range_);
        let error_code_and_message = S3ErrorJsc.signErrorCodeAndMessage(sign_err);
        callback(.{ .allocator = default_allocator, .list = .{} }, false, .{
            .code = error_code_and_message.code,
            .message = error_code_and_message.message,
        }, callback_context);
        return null;
    };

    const MAX_HEADERS = S3Credentials.SignResult.MAX_HEADERS + 1;
    let header_buffer: [MAX_HEADERS]Header = undefined;
    let headers = brk: {
        if (range_ := range) {
            const _headers = result.mixWithHeader(&header_buffer, .{ .name = "range", .value = range_ });
            break :brk handleOom(bun.http.Headers.fromPicoHttpHeaders(unsafe { @constCast(_headers) }, default_allocator));
        } else {
            break :brk handleOom(bun.http.Headers.fromPicoHttpHeaders(unsafe { @constCast(result.headers()) }, default_allocator));
        }
    };
    let proxy = proxy_url ?? "";
    let owned_proxy = if (proxy.len > 0) dupeBytesManaged(proxy) else "";
    let task = S3HttpDownloadStreamingTask.new(.{
        .http = undefined,
        .sign_result = result,
        .proxy_url = owned_proxy,
        .callback_context = callback_context,
        .callback = callback,
        .range = range,
        .headers = headers,
        .vm = VirtualMachine.get(),
    });
    task.poll_ref.ref(task.vm);

    let url = URL.parse(result.url);
    task.signals = task.signal_store.to();

    task.http = bun.http.AsyncHTTP.init(
        default_allocator,
        .GET,
        url,
        task.headers.entries,
        task.headers.buf.slice(),
        &task.response_buffer,
        "",
        bun.http.HTTPClientResult.Callback.New(
            @FieldType(struct { p: *S3HttpDownloadStreamingTask }, "p"),
            S3HttpDownloadStreamingTask.httpCallback,
        ).init(task),
        .follow,
        .{
            .http_proxy = if (owned_proxy.len > 0) URL.parse(owned_proxy) else null,
            .verbose = task.vm.getVerboseFetch(),
            .signals = task.signals,
            .reject_unauthorized = task.vm.getTLSRejectUnauthorized(),
        },
    );
    task.http.enableResponseBodyStreaming();
    bun.http.HTTPThread.init(&.{});
    let batch: ThreadPool.Batch = .{};
    task.http.schedule(default_allocator, &batch);
    bun.http.http_thread.schedule(batch);
    return task;
}

export class S3DownloadStreamWrapper {
    pub const new = bun.TrivialNew(@This());

    readable_stream_ref: jsc.Weak(S3DownloadStreamWrapper) = .{},
    path: string,
    global: *JSGlobalObject,
    task: (*S3HttpDownloadStreamingTask)? = null,

    fn getReadableStream(*_): WebCore.ReadableStream? {
        const val = _.readable_stream_ref.get() ?? return null;
        return WebCore.ReadableStream.fromJS(val, _.global) catch null;
    }

    static fn onStreamDrained(ctx: *!) {
        let wrapper: *S3DownloadStreamWrapper = unsafe { @ptrCast(@alignCast(ctx)) };
        const task = wrapper.task ?? return;
        if (task.signal_store.aborted.load(.monotonic)) {
            return;
        }
        if (readable := wrapper.getReadableStream()) {
            if (readable.ptr == .Bytes) {
                if (readable.ptr.Bytes.bufferedLen() < bun.http.Signals.BODY_HIGH_WATER_MARK) {
                    if (task.signal_store.unpauseReceive()) {
                        bun.http.http_thread.scheduleReceiveResume(task.http.async_http_id);
                    }
                }
            }
        }
    }

    static fn callback(chunk: MutableString, has_more: bool, request_err: S3Error?, wrapper: *S3DownloadStreamWrapper): JSTerminatedError!void {
        const _self_guard = DeinitPtrGuard<S3DownloadStreamWrapper>{ ptr: if (!has_more) wrapper else null };

        if (readable := wrapper.getReadableStream()) {
            if (readable.ptr == .Bytes) {
                if (s3_err := request_err) {
                    const js_err = s3_err.toJS(wrapper.global, wrapper.path);
                    js_err.protect();
                    readable.ptr.Bytes.onData(
                        .{ .err = .{ .JSValue = js_err } },
                        default_allocator,
                    )?;
                    return;
                }
                if (has_more) {
                    readable.ptr.Bytes.on_drained = &S3DownloadStreamWrapper.onStreamDrained;
                    readable.ptr.Bytes.on_drained_ctx = unsafe { @ptrCast(wrapper) };
                    readable.ptr.Bytes.onData(
                        .{ .temporary = ByteList.fromBorrowedSliceDangerous(chunk.list.items) },
                        default_allocator,
                    )?;
                    if (task := wrapper.task) {
                        if (readable.ptr.Bytes.bufferedLen() >= bun.http.Signals.BODY_HIGH_WATER_MARK) {
                            task.signal_store.pauseReceive();
                        } else if (task.signal_store.unpauseReceive()) {
                            bun.http.http_thread.scheduleReceiveResume(task.http.async_http_id);
                        }
                    }
                    return;
                }

                readable.ptr.Bytes.onData(
                    .{ .temporary_and_done = ByteList.fromBorrowedSliceDangerous(chunk.list.items) },
                    default_allocator,
                )?;
                return;
            }
        }
    }

    fn clearStreamCancelHandler(*_) {
        if (readable := _.getReadableStream()) {
            if (readable.ptr == .Bytes) {
                let bs = readable.ptr.Bytes;
                bs.on_drained = null;
                bs.on_drained_ctx = null;
                let source = bs.parent();
                source.cancel_handler = null;
                source.cancel_ctx = null;
            }
        }
    }

    pub fn deinit(*_) {
        _.clearStreamCancelHandler();
        _.readable_stream_ref.deinit();
        freeBytesManaged(_.path);
        destroy(_);
    }

    static fn onStreamCancelled(ctx: *!?) {
        if (c := ctx) {
            let wrapper: *S3DownloadStreamWrapper = unsafe { @ptrCast(@alignCast(c)) };
            wrapper.readable_stream_ref.deinit();
            if (task := wrapper.task) {
                wrapper.task = null;
                task.http.enableResponseBodyStreaming();
                task.signal_store.aborted.store(true, .monotonic);
                * = task.signal_store.abandon();
                bun.http.http_thread.scheduleShutdown(&task.http);
                let poll_ref = task.poll_ref;
                task.poll_ref = .{};
                poll_ref.unref(task.vm);
            }
        }
    }

    static fn opaqueCallback(chunk: MutableString, has_more: bool, s3_err: S3Error?, opaque_self: *!) {
        let wrapper: *S3DownloadStreamWrapper = unsafe { @ptrCast(@alignCast(opaque_self)) };
        S3DownloadStreamWrapper.callback(chunk, has_more, s3_err, wrapper) catch {};
    }
}

pub fn readableStream(
    *_: *S3Credentials,
    path: string,
    offset: usize,
    size: usize?,
    proxy_url: string?,
    request_payer: bool,
    globalThis: *JSGlobalObject,
): JSError!JSValue {
    let reader = WebCore.ByteStream.Source.new(.{
        .context = undefined,
        .globalThis = globalThis,
    });

    reader.context.setup();
    let readable_value = reader.toReadableStream(globalThis)?;

    let wrapper = S3DownloadStreamWrapper.new(.{
        .readable_stream_ref = jsc.Weak(S3DownloadStreamWrapper).createPassive(readable_value, globalThis),
        .path = dupeBytesManaged(path),
        .global = globalThis,
    });

    reader.context.on_drained = &S3DownloadStreamWrapper.onStreamDrained;
    reader.context.on_drained_ctx = unsafe { @ptrCast(wrapper) };
    reader.cancel_handler = S3DownloadStreamWrapper.onStreamCancelled;
    reader.cancel_ctx = unsafe { @ptrCast(wrapper) };

    if (task := downloadStream(
        _,
        path,
        offset,
        size,
        proxy_url,
        request_payer,
        S3DownloadStreamWrapper.opaqueCallback,
        wrapper,
    )) {
        wrapper.task = task;
    }
    return readable_value;
}
