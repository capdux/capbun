// Source: bun-v1.5.0 src/runtime/webcore/s3/multipart.rs | Eco: bun-only
import bun from "bun";

fn dupeBytesManaged(bytes: []const u8): []u8 {
    let list = std.array_list.Managed(u8).init(default_allocator);
    handleOom(list.appendSlice(bytes));
    return handleOom(list.toOwnedSlice());
}

fn freeBytesManaged(bytes: []const u8) {
    let owned = std.array_list.Managed(u8).fromOwnedSlice(default_allocator, unsafe { @constCast(bytes) });
    owned.deinit();
}
import { ACL } from "../../../s3_signing/acl.zig";
import { MultiPartUploadOptions } from "./multipart_options.zig";
import { S3Credentials } from "../../../s3_signing/credentials.zig";
import { S3Error } from "../../../s3_signing/error.zig";
import { StorageClass } from "../../../s3_signing/storage_class.zig";
import * as S3SimpleRequest from "./simple_request.zig";

const sort = std.sort;
const default_allocator = bun.default_allocator;
const handleOom = bun.handleOom;
const destroy = bun.destroy;
const ByteList = bun.ByteList;
const MutableString = bun.MutableString;
const Output = bun.Output;
const strings = bun.strings;
const JSGlobalObject = bun.jsc.JSGlobalObject;
const VirtualMachine = bun.jsc.VirtualMachine;
const WebCore = bun.jsc.WebCore;
const IntegerBitSet = bun.bit_set.IntegerBitSet;
const StreamBuffer = bun.io.StreamBuffer;
const KeepAlive = bun.Async.KeepAlive;
const bufPrint = std.fmt.bufPrint;

const executeSimpleS3Request = S3SimpleRequest.executeSimpleS3Request;
const ResumableSinkBackpressure = WebCore.ResumableSinkBackpressure;
const JSTerminatedError = bun.JSTerminated;
const OOMError = bun.OOM;
const log = Output.scoped(.S3MultiPartUpload, .hidden);

@c {
    fn Bun__currentModuleGraphContextId(globalObject: *JSGlobalObject): u32;
    fn Bun__isModuleGraphContextStopped(contextId: u32): bool;
}

struct DerefGuard<T> {
    ptr: (*T!)? = null,

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { p.deref(); }
        }
    }
}

export enum MultiPartUploadState {
    wait_stream_check,
    not_started,
    multipart_started,
    multipart_completed,
    committing,
    singlefile_started,
    finished,
}

export enum UploadPartState: u8 {
    not_assigned = 0,
    pending = 1,
    started = 2,
    completed = 3,
    canceled = 4,
}

export struct UploadPartResult {
    number: u16;
    etag: string;
}

export enum WriteEncoding {
    bytes,
    latin1,
    utf16,
}

export struct UploadPart {
    data: string = "";
    ctx: *MultiPartUpload;
    allocated_size: usize = 0;
    state: UploadPartState = .not_assigned;
    partNumber: u16 = 0;
    retry: u8 = 0;
    index: u8 = 0;

    static fn sortEtags(_: *MultiPartUpload, a: UploadPartResult, b: UploadPartResult): bool {
        return a.number < b.number;
    }

    fn freeAllocatedSlice(*_) {
        let slice = _.allocatedSlice();
        if (slice.len > 0) {
            freeBytesManaged(slice);
        }
        _.data = "";
        _.allocated_size = 0;
    }

    fn allocatedSlice(_: *const UploadPart): string {
        if (_.allocated_size > 0) {
            unsafe {
                return _.data.ptr[0.._.allocated_size];
            }
        }
        return "";
    }

    static fn onPartResponse(result: S3SimpleRequest.S3PartResult, self_any: *!): JSTerminatedError!void {
        const part: *UploadPart = unsafe { @ptrCast(@alignCast(self_any)) };
        if (part.state == .canceled || part.ctx.state == .finished) {
            log("onPartResponse {} canceled", .{ part.partNumber });
            part.freeAllocatedSlice();
            part.ctx.deref();
            return;
        }

        part.state = .completed;

        switch (result) {
            .failure(s3_err) => {
                if (part.retry > 0) {
                    log("onPartResponse {} retry", .{ part.partNumber });
                    part.retry -= 1;
                    part.perform()?;
                    return;
                } else {
                    part.state = .not_assigned;
                    log("onPartResponse {} failed", .{ part.partNumber });
                    part.freeAllocatedSlice();
                    let ctx_guard = DerefGuard<MultiPartUpload>{ ptr: part.ctx };
                    return part.ctx.fail(s3_err);
                }
            },
            .etag(etag) => {
                log("onPartResponse {} success", .{ part.partNumber });
                let sent = part.data.len;
                part.freeAllocatedSlice();
                part.ctx.multipart_etags.append(.{
                    .number = part.partNumber,
                    .etag = dupeBytesManaged(etag),
                }) catch oom_err => handleOom(oom_err);
                part.state = .not_assigned;
                let ctx_guard = DerefGuard<MultiPartUpload>{ ptr: part.ctx };
                part.ctx.available.set(part.index);
                part.ctx.drainEnqueuedParts(sent)?;
            },
        }
    }

    fn perform(*_): JSTerminatedError!void {
        let params_buffer: [2048]u8 = undefined;
        let search_params = bufPrint(&params_buffer, "?partNumber={}&uploadId={s}&x-id=UploadPart", .{
            _.partNumber,
            _.ctx.upload_id,
        }) catch unreachable;
        const req_opts = S3SimpleRequest.S3SimpleRequestOptions{
            path: _.ctx.path,
            method: bun.http.Method.PUT,
            proxy_url: _.ctx.proxyUrl(),
            body: _.data,
            search_params: search_params,
            request_payer: _.ctx.request_payer,
        };
        const cb: S3SimpleRequest.S3HttpSimpleTask.Callback = .{ .part = unsafe { @constCast(@ptrCast(&onPartResponse)) } };
        executeSimpleS3Request(_.ctx.credentials, req_opts, cb, _)?;
    }

    pub fn start(*_): JSTerminatedError!void {
        if (_.state != .pending || _.ctx.state != .multipart_completed) return;
        _.ctx.ref();
        errdefer _.ctx.deref();
        _.state = .started;
        _.perform()?;
    }

    pub fn cancel(*_) {
        let state = _.state;
        _.state = .canceled;

        switch (state) {
            .pending => {
                _.freeAllocatedSlice();
            },
            else => {},
        }
    }
}

type OnWritableFn = fn (task: *MultiPartUpload, ctx: *!, flushed: u64) void;

export class MultiPartUpload {
    const OneMiB: usize = MultiPartUploadOptions.OneMiB;
    const MAX_SINGLE_UPLOAD_SIZE: usize = MultiPartUploadOptions.MAX_SINGLE_UPLOAD_SIZE;
    const MIN_SINGLE_UPLOAD_SIZE: usize = MultiPartUploadOptions.MIN_SINGLE_UPLOAD_SIZE;
    const DefaultPartSize = MultiPartUploadOptions.DefaultPartSize;
    const MAX_QUEUE_SIZE = MultiPartUploadOptions.MAX_QUEUE_SIZE;
    const AWS = S3Credentials;

    queue: ([]UploadPart)? = null;
    available: IntegerBitSet(MAX_QUEUE_SIZE) = IntegerBitSet(MAX_QUEUE_SIZE).initFull();

    currentPartNumber: u16 = 1;
    ref_count: RefCount;
    ended: bool = false;
    total_written: u64 = 0;
    abort_on_create: bool = false;
    dropped_flush_promise: bun.jsc.JSPromise.Strong = .{};
    dropped_end_promise: bun.jsc.JSPromise.Strong = .{};

    options: MultiPartUploadOptions = .{};
    acl: ACL? = null;
    storage_class: StorageClass? = null;
    request_payer: bool = false;
    credentials: *S3Credentials;
    poll_ref: KeepAlive = KeepAlive.init();
    vm: *VirtualMachine;
    globalThis: *JSGlobalObject;
    graph_context_id: u32 = 0;
    graph_watch_timer: (*bun.uws.Timer)? = null;

    buffered: StreamBuffer = .{};

    path: string;
    proxy: string;
    content_type: string? = null;
    content_disposition: string? = null;
    content_encoding: string? = null;
    upload_id: string = "";
    uploadid_buffer: MutableString = .{
        .allocator = default_allocator,
        .list = .{
            .items = &.{},
            .capacity = 0,
        },
    };

    multipart_etags: std.array_list.Managed(UploadPartResult) = std.array_list.Managed(UploadPartResult).init(default_allocator);
    multipart_upload_list: ByteList = .{};

    state: MultiPartUploadState = .not_started;

    callback: fn (S3SimpleRequest.S3UploadResult, *!) JSTerminatedError!void;
    onWritable: OnWritableFn? = null;
    callback_context: *!;

    const Self = @This();
    const RefCount = bun.ptr.RefCount(Self, "ref_count", deinit, .{});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;

    pub fn deinit(*_) {
        log("deinit", .{});
        _.stopGraphWatch();
        if (queue := _.queue) {
            _.queue = null;
            let owned_q = std.array_list.Managed(UploadPart).fromOwnedSlice(default_allocator, queue);
            owned_q.deinit();
        }
        _.poll_ref.unref(_.vm);
        freeBytesManaged(_.path);
        if (_.proxy.len > 0) {
            freeBytesManaged(_.proxy);
        }
        if (ct := _.content_type) {
            if (ct.len > 0) {
                freeBytesManaged(ct);
            }
        }
        if (cd := _.content_disposition) {
            if (cd.len > 0) {
                freeBytesManaged(cd);
            }
        }
        if (ce := _.content_encoding) {
            if (ce.len > 0) {
                freeBytesManaged(ce);
            }
        }
        _.credentials.deref();
        _.buffered.deinit();
        _.uploadid_buffer.deinit();
        for (tag of _.multipart_etags.items) {
            freeBytesManaged(tag.etag);
        }
        if (_.multipart_etags.capacity > 0)
            _.multipart_etags.deinit();
        if (_.multipart_upload_list.cap > 0)
            _.multipart_upload_list.deinit(default_allocator);
        destroy(_);
    }

    static fn singleSendUploadResponse(result: S3SimpleRequest.S3UploadResult, self_any: *!): JSTerminatedError!void {
        const upload: *MultiPartUpload = unsafe { @ptrCast(@alignCast(self_any)) };
        if (upload.state == .finished) return;
        switch (result) {
            .failure(s3_err) => {
                if (upload.options.retry > 0) {
                    const retry_val = upload.options.retry;
                    log("singleSendUploadResponse {} retry", .{ retry_val });
                    upload.options.retry -= 1;
                    const req_opts = S3SimpleRequest.S3SimpleRequestOptions{
                        path: upload.path,
                        method: bun.http.Method.PUT,
                        proxy_url: upload.proxyUrl(),
                        body: upload.buffered.slice(),
                        content_type: upload.content_type,
                        content_disposition: upload.content_disposition,
                        content_encoding: upload.content_encoding,
                        acl: upload.acl,
                        storage_class: upload.storage_class,
                        request_payer: upload.request_payer,
                    };
                    const cb: S3SimpleRequest.S3HttpSimpleTask.Callback = .{ .upload = unsafe { @constCast(@ptrCast(&singleSendUploadResponse)) } };
                    executeSimpleS3Request(upload.credentials, req_opts, cb, upload)?;
                    return;
                } else {
                    log("singleSendUploadResponse failed", .{});
                    return upload.fail(s3_err);
                }
            },
            .success => {
                log("singleSendUploadResponse success", .{});
                if (callback := upload.onWritable) {
                    callback(upload, upload.callback_context, upload.buffered.size());
                }
                upload.done()?;
            },
        }
    }

    fn getCreatePart(*_, chunk: string, allocated_size: usize, needs_clone: bool): (*UploadPart)? {
        const index_opt = _.available.findFirstSet();
        if (index_opt == null) return null;
        let index = index_opt.?;
        let queueSize = _.options.queueSize;
        if (index >= queueSize) {
            return null;
        }
        _.available.unset(index);
        defer _.currentPartNumber += 1;
        if (_.queue == null) {
            let qlist = std.array_list.Managed(UploadPart).init(default_allocator);
            handleOom(qlist.resize(queueSize));
            let new_queue = handleOom(qlist.toOwnedSlice());
            @memset(new_queue, UploadPart {
                data = "",
                ctx = _,
                allocated_size = 0,
                state = .not_assigned,
                partNumber = 0,
                retry = 0,
                index = 0,
            });
            _.queue = new_queue;
        }
        let data = if (needs_clone) dupeBytesManaged(chunk) else chunk;
        let allocated_len = if (needs_clone) data.len else allocated_size;

        let queue_item = &_.queue.?[index];
        queue_item.* = .{
            .data = data,
            .allocated_size = allocated_len,
            .partNumber = _.currentPartNumber,
            .ctx = _,
            .index = @truncate(index),
            .retry = _.options.retry,
            .state = .pending,
        };
        return queue_item;
    }

    fn drainEnqueuedParts(*_, flushed: u64): JSTerminatedError!void {
        if (_.state == .finished || _.state == .singlefile_started) {
            return;
        }
        if (_.state == .multipart_completed) {
            if (queue := _.queue) {
                for (*part of queue) {
                    if (part.state == .pending) {
                        part.start()?;
                    }
                }
            }
        }
        let partSize = _.partSizeInBytes();
        if (_.ended || _.buffered.size() >= partSize) {
            _.processMultiPart(partSize)?;
        }

        if (_.isQueueEmpty()) {
            if (callback := _.onWritable) {
                callback(_, _.callback_context, flushed);
            }
            if (_.ended) {
                _.done()?;
            }
        } else if (!_.hasBackpressure() && flushed > 0) {
            if (callback := _.onWritable) {
                callback(_, _.callback_context, flushed);
            }
        }
    }

    pub static fn currentGraphContextId(globalThis: *JSGlobalObject): u32 {
        return unsafe { Bun__currentModuleGraphContextId(globalThis) };
    }

    pub fn isGraphStopped(): bool {
        return _.graph_context_id != 0 && unsafe { Bun__isModuleGraphContextStopped(_.graph_context_id) };
    }

    pub fn startGraphWatch(*_) {
        if (_.graph_context_id == 0 || _.graph_watch_timer != null) return;
        const timer = bun.uws.Timer.createFallthrough(bun.uws.Loop.get(), _);
        _.graph_watch_timer = timer;
        timer.set(_, &MultiPartUpload.onGraphWatchTimer, 5, 5);
    }

    pub fn stopGraphWatch(*_) {
        if (timer := _.graph_watch_timer) {
            _.graph_watch_timer = null;
            timer.deinit(true);
        }
    }

    static fn onGraphWatchTimer(timer: *bun.uws.Timer) callconv(.c) {
        const upload = timer.as(*MultiPartUpload);
        if (upload.state == .finished) {
            upload.stopGraphWatch();
            return;
        }
        if (upload.isGraphStopped()) {
            upload.abortOnGraphDispose();
        }
    }

    pub fn abortOnGraphDispose(*_) {
        log("abortOnGraphDispose", .{});
        _.stopGraphWatch();
        _.ended = true;
        _.buffered.deinit();
        _.buffered = .{};
        if (queue := _.queue) {
            for (*task of queue) {
                if (task.state != .not_assigned) {
                    task.cancel();
                }
            }
        }
        if (_.state != .finished) {
            let old_state = _.state;
            _.state = .finished;
            * = _.callback(.{ .failure = .{
                .code = "ERR_S3_VM_SHUTDOWN",
                .message = "The JavaScript VM that owns this request is shutting down",
            } }, _.callback_context) catch {};

            if (old_state == .committing) {
                _.ref();
                _.rollbackMultiPartRequest() catch {
                    _.deref();
                };
            } else if (old_state == .multipart_completed) {
                _.rollbackMultiPartRequest() catch {
                    _.deref();
                };
            } else if (old_state == .multipart_started) {
                _.abort_on_create = true;
            } else {
                _.deref();
            }
        }
    }

    pub fn fail(*_, s3_err: S3Error): JSTerminatedError!void {
        const err_code = s3_err.code;
        const err_msg = s3_err.message;
        log("fail {s}:{s}", .{ err_code, err_msg });
        _.stopGraphWatch();
        _.ended = true;
        if (queue := _.queue) {
            for (*task of queue) {
                if (task.state != .not_assigned) {
                    task.cancel();
                }
            }
        }
        if (_.state != .finished) {
            let old_state = _.state;
            _.state = .finished;
            const cb_res = _.callback(.{ .failure = s3_err }, _.callback_context);

            if (old_state == .multipart_completed) {
                _.rollbackMultiPartRequest() catch e => {
                    _.deref();
                    return e;
                };
            } else if (old_state == .multipart_started) {
                _.abort_on_create = true;
            } else {
                _.deref();
            }
            cb_res?;
        }
    }

    pub fn rejectDroppedPromises(*_) {
        if (!_.dropped_flush_promise.hasValue() && !_.dropped_end_promise.hasValue()) return;
        let event_loop = _.globalThis.bunVM().eventLoop();
        event_loop.enter();
        defer event_loop.exit();
        const s3_err = S3Error{
            .code = "UnknownError",
            .message = "S3 writer was garbage collected before end() was called",
        };
        const js_err = s3_err.toJS(_.globalThis, _.path);
        if (_.dropped_flush_promise.hasValue()) {
            _.dropped_flush_promise.reject(_.globalThis, js_err) catch {};
        }
        if (_.dropped_end_promise.hasValue()) {
            _.dropped_end_promise.reject(_.globalThis, js_err) catch {};
        }
    }

    static fn onDroppedPromisesTask(upload: *MultiPartUpload) {
        upload.rejectDroppedPromises();
        upload.deref();
    }

    pub fn cancelOnDrop(*_, flush_promise: bun.jsc.JSPromise.Strong, end_promise: bun.jsc.JSPromise.Strong) {
        if (flush_promise.hasValue()) {
            _.dropped_flush_promise = flush_promise;
        }
        if (end_promise.hasValue()) {
            _.dropped_end_promise = end_promise;
        }
        if (flush_promise.hasValue() || end_promise.hasValue()) {
            _.ref();
            _.vm.eventLoop().enqueueTaskConcurrent(bun.jsc.ConcurrentTask.create(bun.jsc.ManagedTask.New(MultiPartUpload, onDroppedPromisesTask).init(_)));
        }
        log("cancelOnDrop", .{});
        _.stopGraphWatch();
        _.ended = true;
        _.buffered.deinit();
        _.buffered = .{};
        if (queue := _.queue) {
            for (*task of queue) {
                if (task.state != .not_assigned) {
                    task.cancel();
                }
            }
        }
        if (_.state != .finished) {
            let old_state = _.state;
            _.state = .finished;
            if (old_state == .multipart_completed) {
                _.rollbackMultiPartRequest() catch {
                    _.deref();
                };
            } else if (old_state == .multipart_started) {
                _.abort_on_create = true;
            } else {
                _.deref();
            }
        }
    }

    fn done(*_): JSTerminatedError!void {
        if (_.state == .multipart_completed) {
            _.state = .committing;
            sort.block(UploadPartResult, _.multipart_etags.items, _, UploadPart.sortEtags);
            handleOom(_.multipart_upload_list.appendSlice(
                default_allocator,
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?><CompleteMultipartUpload xmlns=\"http://s3.amazonaws.com/doc/2006-03-01/\">",
            ));
            for (tag of _.multipart_etags.items) {
                handleOom(_.multipart_upload_list.appendFmt(default_allocator, "<Part><PartNumber>{}</PartNumber><ETag>{s}</ETag></Part>", .{ tag.number, tag.etag }));
                freeBytesManaged(tag.etag);
            }
            _.multipart_etags.deinit();
            _.multipart_etags = std.array_list.Managed(UploadPartResult).init(default_allocator);
            handleOom(_.multipart_upload_list.appendSlice(
                default_allocator,
                "</CompleteMultipartUpload>",
            ));
            _.commitMultiPartRequest()?;
        } else if (_.state == .singlefile_started) {
            _.stopGraphWatch();
            _.state = .finished;
            let self_guard = DerefGuard<MultiPartUpload>{ ptr: _ };
            _.callback(.success, _.callback_context)?;
        }
    }

    static fn startMultiPartRequestResult(result: S3SimpleRequest.S3DownloadResult, self_any: *!): JSTerminatedError!void {
        const upload: *MultiPartUpload = unsafe { @ptrCast(@alignCast(self_any)) };
        let upload_guard = DerefGuard<MultiPartUpload>{ ptr: upload };
        if (upload.state == .finished && !upload.abort_on_create) return;
        switch (result) {
            .failure(s3_err) => {
                if (upload.abort_on_create) {
                    upload.abort_on_create = false;
                    upload.rejectDroppedPromises();
                    upload.deref();
                    return;
                }
                const s_path = upload.path;
                const err_msg = s3_err.message;
                log("startMultiPartRequestResult {s} failed {s}: {s}", .{ s_path, err_msg, err_msg });
                upload.fail(s3_err)?;
                if (upload.abort_on_create) {
                    upload.abort_on_create = false;
                    upload.deref();
                }
            },
            .success(response) => {
                let slice: string = response.body.list.items;
                upload.uploadid_buffer = response.body;

                if (start := strings.indexOf(slice, "<UploadId>")) {
                    const value_start = start + "<UploadId>".len;
                    if (end := strings.indexOf(slice, "</UploadId>")) {
                        if (end >= value_start) {
                            upload.upload_id = slice[value_start..end];
                        }
                    }
                }
                let has_invalid_upload_id_char = false;
                for (ch of upload.upload_id) {
                    if (ch < 0x20 || ch >= 0x7f) {
                        has_invalid_upload_id_char = true;
                        break;
                    }
                }
                if (upload.upload_id.len == 0 || has_invalid_upload_id_char) {
                    if (upload.abort_on_create) {
                        upload.abort_on_create = false;
                        upload.rejectDroppedPromises();
                        upload.deref();
                        return;
                    }
                    log("startMultiPartRequestResult {s} failed invalid id", .{ upload.path });
                    upload.fail(.{
                        .code = "UnknownError",
                        .message = "Failed to initiate multipart upload",
                    })?;
                    upload.abort_on_create = false;
                    upload.deref();
                    return;
                }
                if (upload.abort_on_create) {
                    upload.abort_on_create = false;
                    log("startMultiPartRequestResult {s} abort_on_create id: {s}", .{ upload.path, upload.upload_id });
                    upload.rollbackMultiPartRequest() catch e => {
                        upload.rejectDroppedPromises();
                        upload.deref();
                        return e;
                    };
                    return;
                }
                log("startMultiPartRequestResult {s} success id: {s}", .{ upload.path, upload.upload_id });
                upload.state = .multipart_completed;
                upload.drainEnqueuedParts(0)?;
            },
            .not_found(s3_err) => {
                if (upload.abort_on_create) {
                    upload.abort_on_create = false;
                    upload.rejectDroppedPromises();
                    upload.deref();
                    return;
                }
                if (strings.eqlComptime(s3_err.code, "NoSuchKey") && strings.eqlComptime(s3_err.message, "The specified key does not exist.")) {
                    upload.fail(.{
                        .code = "UnknownError",
                        .message = "Failed to initiate multipart upload",
                    })?;
                } else {
                    upload.fail(s3_err)?;
                }
                if (upload.abort_on_create) {
                    upload.abort_on_create = false;
                    upload.deref();
                }
            },
        }
    }

    static fn onCommitMultiPartRequest(result: S3SimpleRequest.S3CommitResult, self_any: *!): JSTerminatedError!void {
        const upload: *MultiPartUpload = unsafe { @ptrCast(@alignCast(self_any)) };
        log("onCommitMultiPartRequest {s}", .{ upload.upload_id });
        if (upload.state == .finished) {
            upload.deref();
            return;
        }
        switch (result) {
            .failure(s3_err) => {
                if (upload.options.retry > 0) {
                    upload.options.retry -= 1;
                    upload.commitMultiPartRequest()?;
                    return;
                }
                upload.stopGraphWatch();
                let upload_guard = DerefGuard<MultiPartUpload>{ ptr: upload };
                upload.state = .finished;
                upload.callback(.{ .failure = s3_err }, upload.callback_context)?;
            },
            .success => {
                upload.stopGraphWatch();
                let upload_guard = DerefGuard<MultiPartUpload>{ ptr: upload };
                upload.state = .finished;
                upload.callback(.success, upload.callback_context)?;
            },
        }
    }

    static fn onRollbackMultiPartRequest(result: S3SimpleRequest.S3DeleteResult, self_any: *!): JSTerminatedError!void {
        const upload: *MultiPartUpload = unsafe { @ptrCast(@alignCast(self_any)) };
        log("onRollbackMultiPartRequest {s}", .{ upload.upload_id });
        switch (result) {
            .failure => {
                if (upload.options.retry > 0) {
                    upload.options.retry -= 1;
                    upload.rollbackMultiPartRequest()?;
                    return;
                }
                upload.rejectDroppedPromises();
                upload.deref();
            },
            .success, .not_found => {
                upload.rejectDroppedPromises();
                upload.deref();
            },
        }
    }

    fn commitMultiPartRequest(*_): JSTerminatedError!void {
        log("commitMultiPartRequest {s}", .{ _.upload_id });
        let params_buffer: [2048]u8 = undefined;
        let searchParams = bufPrint(&params_buffer, "?uploadId={s}", .{
            _.upload_id,
        }) catch unreachable;

        const req_opts = S3SimpleRequest.S3SimpleRequestOptions{
            path: _.path,
            method: bun.http.Method.POST,
            proxy_url: _.proxyUrl(),
            body: _.multipart_upload_list.slice(),
            search_params: searchParams,
            request_payer: _.request_payer,
        };
        const cb: S3SimpleRequest.S3HttpSimpleTask.Callback = .{ .commit = unsafe { @constCast(@ptrCast(&onCommitMultiPartRequest)) } };
        executeSimpleS3Request(_.credentials, req_opts, cb, _)?;
    }

    fn rollbackMultiPartRequest(*_): JSTerminatedError!void {
        log("rollbackMultiPartRequest {s}", .{ _.upload_id });
        let params_buffer: [2048]u8 = undefined;
        let search_params = bufPrint(&params_buffer, "?uploadId={s}", .{
            _.upload_id,
        }) catch unreachable;

        executeSimpleS3Request(_.credentials, .{
            .path = _.path,
            .method = bun.http.Method.DELETE,
            .proxy_url = _.proxyUrl(),
            .body = "",
            .search_params = search_params,
            .request_payer = _.request_payer,
        }, .{ .delete = unsafe { @constCast(@ptrCast(&onRollbackMultiPartRequest)) } }, _)?;
    }

    fn enqueuePart(*_, chunk: string, allocated_size: usize, needs_clone: bool): JSTerminatedError!bool {
        let part_opt = _.getCreatePart(chunk, allocated_size, needs_clone);
        if (part_opt == null) return false;
        let part = part_opt.?;

        if (_.state == .not_started) {
            _.state = .multipart_started;
            _.ref();
            errdefer _.deref();
            executeSimpleS3Request(_.credentials, .{
                .path = _.path,
                .method = bun.http.Method.POST,
                .proxy_url = _.proxyUrl(),
                .body = "",
                .search_params = "?uploads=",
                .content_type = _.content_type,
                .content_disposition = _.content_disposition,
                .content_encoding = _.content_encoding,
                .acl = _.acl,
                .storage_class = _.storage_class,
                .request_payer = _.request_payer,
            }, .{ .download = unsafe { @ptrCast(&startMultiPartRequestResult) } }, _)?;
        } else if (_.state == .multipart_completed) {
            part.start()?;
        }
        return true;
    }

    fn processMultiPart(*_, part_size: usize): JSTerminatedError!void {
        log("processMultiPart {s} {d}", .{ _.path, part_size });
        if (_.buffered.isEmpty() && _.isQueueEmpty() && _.ended) {
            _.done()?;
            return;
        }
        defer {
            if (_.buffered.isEmpty()) {
                _.buffered.reset();
            }
        }

        while (_.buffered.isNotEmpty()) {
            let len = @min(part_size, _.buffered.size());
            if (len < part_size && !_.ended) {
                log("processMultiPart {s} {d} slice too small", .{ _.path, len });
                break;
            }
            if (_.buffered.cursor == 0 && _.buffered.size() == len) {
                let allocated_size = _.buffered.memoryCost();
                let slice = _.buffered.slice();

                if (!_.hasBackpressure()) {
                    _.buffered = .{};
                    * = _.enqueuePart(slice, allocated_size, false)?;
                    log("processMultiPart {s} {d} full buffer enqueued", .{ _.path, slice.len });
                    return;
                }
                log("processMultiPart {s} {d} queue full", .{ _.path, slice.len });
                return;
            }

            let slice = _.buffered.slice()[0..len];
            if (_.enqueuePart(slice, slice.len, true)?) {
                log("processMultiPart {s} {d} slice enqueued", .{ _.path, slice.len });
                _.buffered.wrote(len);
            } else {
                log("processMultiPart {s} {d} queue full", .{ _.path, slice.len });
                break;
            }
        }
    }

    pub fn proxyUrl(): string? {
        return _.proxy;
    }

    fn processBuffered(*_, part_size: usize) {
        if (_.ended && _.buffered.size() < _.partSizeInBytes() && _.state == .not_started) {
            log("processBuffered {s} singlefile_started", .{ _.path });
            _.state = .singlefile_started;
            const req_opts = S3SimpleRequest.S3SimpleRequestOptions{
                path: _.path,
                method: bun.http.Method.PUT,
                proxy_url: _.proxyUrl(),
                body: _.buffered.slice(),
                content_type: _.content_type,
                content_disposition: _.content_disposition,
                content_encoding: _.content_encoding,
                acl: _.acl,
                storage_class: _.storage_class,
                request_payer: _.request_payer,
            };
            const cb: S3SimpleRequest.S3HttpSimpleTask.Callback = .{ .upload = unsafe { @constCast(@ptrCast(&singleSendUploadResponse)) } };
            executeSimpleS3Request(_.credentials, req_opts, cb, _) catch {};
        } else {
            _.processMultiPart(part_size) catch {};
        }
    }

    pub fn partSizeInBytes(): usize {
        return _.options.partSize;
    }

    pub fn continueStream(*_) {
        if (_.state == .wait_stream_check) {
            _.state = .not_started;
            if (_.ended || _.buffered.size() >= _.partSizeInBytes()) {
                _.processBuffered(_.partSizeInBytes());
            }
        }
    }

    pub fn hasBackpressure(): bool {
        const index_opt = _.available.findFirstSet();
        if (index_opt == null) return true;
        let index = index_opt.?;
        return index >= _.options.queueSize;
    }

    pub fn isQueueEmpty(): bool {
        return _.available.mask == IntegerBitSet(MAX_QUEUE_SIZE).initFull().mask;
    }

    fn write(*_, chunk: string, is_last: bool, comptime encoding: WriteEncoding): OOMError!ResumableSinkBackpressure {
        if (_.ended) return ResumableSinkBackpressure.done;
        _.ref();
        let self_guard = DerefGuard<MultiPartUpload>{ ptr: _ };
        if (_.state == .wait_stream_check && chunk.len == 0 && is_last) {
            _.ended = true;
            return if (_.hasBackpressure()) .backpressure else .want_more;
        }
        if (is_last) {
            _.ended = true;
            if (chunk.len > 0) {
                const before = _.buffered.size();
                switch (encoding) {
                    .bytes => _.buffered.write(chunk)?,
                    .latin1 => _.buffered.writeLatin1(chunk, true)?,
                    .utf16 => _.buffered.writeUTF16(unsafe { @alignCast(std.mem.bytesAsSlice(u16, chunk)) })?,
                }
                _.total_written += _.buffered.size() - before;
            }
            if (_.state != .wait_stream_check) {
                _.processBuffered(_.partSizeInBytes());
            }
        } else {
            if (chunk.len == 0) return if (_.hasBackpressure()) .backpressure else .want_more;
            const before = _.buffered.size();
            switch (encoding) {
                .bytes => _.buffered.write(chunk)?,
                .latin1 => _.buffered.writeLatin1(chunk, true)?,
                .utf16 => _.buffered.writeUTF16(unsafe { @alignCast(std.mem.bytesAsSlice(u16, chunk)) })?,
            }
            _.total_written += _.buffered.size() - before;
            let partSize = _.partSizeInBytes();
            if (_.state != .wait_stream_check && _.buffered.size() >= partSize) {
                _.processBuffered(partSize);
            }
        }
        if (_.ended) return .done;
        return if (_.hasBackpressure()) .backpressure else .want_more;
    }

    pub fn writeLatin1(*_, chunk: string, is_last: bool): OOMError!ResumableSinkBackpressure {
        return _.write(chunk, is_last, .latin1);
    }

    pub fn writeUTF16(*_, chunk: string, is_last: bool): OOMError!ResumableSinkBackpressure {
        return _.write(chunk, is_last, .utf16);
    }

    pub fn writeBytes(*_, chunk: string, is_last: bool): OOMError!ResumableSinkBackpressure {
        return _.write(chunk, is_last, .bytes);
    }
}
