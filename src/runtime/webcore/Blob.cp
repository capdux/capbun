// Source: bun-v1.5.0 src/runtime/webcore/Blob.rs | Eco: bun-only
import bun from "bun";
import { Output, default_allocator, strings, webcore, http, jsc, String, sys, JSError, FormData, Environment, ptr } from "bun";
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const CallFrame = jsc.CallFrame;
const JSPromise = jsc.JSPromise;
const VirtualMachine = jsc.VirtualMachine;
const ZigString = jsc.ZigString;
const ArrayBuffer = jsc.ArrayBuffer;
const DOMFormData = jsc.DOMFormData;
const URLSearchParams = jsc.URLSearchParams;
import * as StoreMod from "./blob/Store.zig";
import * as read_file_mod from "./blob/read_file.zig";
import * as write_file_mod from "./blob/write_file.zig";
import * as copy_file_mod from "./blob/copy_file.zig";
import Archive from "../api/Archive.zig";
import Image from "../image/Image.zig";

const BlobStore = StoreMod.Store;
const S3 = bun.S3;
const StringJoiner = bun.StringJoiner;
const invalid_fd = bun.invalid_fd;
const io = bun.io;
const libuv = bun.windows.libuv;
const MimeType = http.MimeType;
const PathOrBlob = jsc.Node.PathOrBlob;
const Request = jsc.WebCore.Request;
const Response = jsc.WebCore.Response;
const WriteFilePromise = write_file_mod.WriteFilePromise;

@c {
    fn Bun__currentModuleGraphContextId(globalObject: *JSGlobalObject): u32;
}
const WriteFileWaitFromLockedValueTask = write_file_mod.WriteFileWaitFromLockedValueTask;
const debug = Output.scoped(.Blob, .visible);
const write_permissions = 0o664;

type WriteFilePromisePtr = *WriteFilePromise;
type OpaquePtr = *!;

struct ReadBytesAdapter<Handler> {
    static fn run(c: *Handler!, r: read_file_mod.ReadFileResultType) {
        const res = switch (r) {
            .result b => BlobReadBytesResult{ ok: b.buf },
            .err e => BlobReadBytesResult{ err: e },
        };
        Handler.onReadBytes(c, res);
    }
}

struct S3ReadBytesTask<Handler> {
    ctx: *Handler!,
    blob: Blob,
    poll: bun.Async.KeepAlive = .{},
    vm: *jsc.VirtualMachine!,

    static fn create(ctx: *Handler!, blob: Blob, vm: *jsc.VirtualMachine!): *@This() {
        return bun.new(@This(), .{ .ctx = ctx, .blob = blob, .vm = vm });
    }

    static fn done(t: *@This(), r: BlobReadBytesResult) {
        t.poll.unref(t.vm);
        t.blob.deinit();
        const c = t.ctx;
        bun.destroy(t);
        Handler.onReadBytes(c, r);
    }

    static fn cb(result: bun.S3.S3DownloadResult, opaque_self: *!): void!bun.JSTerminated {
        const t: *@This() = unsafe { @ptrCast(@alignCast(opaque_self)) };
        switch (result) {
            .success response => t.done(BlobReadBytesResult{ ok: response.body.list.items }),
            .not_found e => t.done(BlobReadBytesResult{ err: .{
                .code = bun.String.cloneUTF8(e.code),
                .message = bun.String.cloneUTF8(e.message),
                .path = bun.String.cloneUTF8(t.blob.store.?.getPath() ?? ""),
                .syscall = bun.String.static("fetch"),
            } }),
            .failure e => t.done(BlobReadBytesResult{ err: .{
                .code = bun.String.cloneUTF8(e.code),
                .message = bun.String.cloneUTF8(e.message),
                .path = bun.String.cloneUTF8(t.blob.store.?.getPath() ?? ""),
                .syscall = bun.String.static("fetch"),
            } }),
        }
    }
}

struct DeinitGuard<T> {
    ptr: *T!;
    ~init() { unsafe { _.ptr.deinit(); } }
}

struct ErrDeinitGuard<T> {
    ptr: (*T!)?;
    ~init() { if (p := _.ptr) unsafe { p.deinit(); } }
    fn disarm(*_) { _.ptr = null; }
}

struct DerefGuard<T> {
    ptr: *T!;
    ~init() { unsafe { _.ptr.deref(); } }
}

struct OptDerefGuard<T> {
    ptr: (*T!)?;
    ~init() { if (p := _.ptr) unsafe { p.deref(); } }
    fn disarm(*_) { _.ptr = null; }
}

struct DetachGuard<T> {
    ptr: *T!;
    ~init() { unsafe { _.ptr.detach(); } }
}

struct CondDetachGuard<T> {
    ptr: (*T!)?;
    ~init() { if (p := _.ptr) unsafe { p.detach(); } }
}

struct DeinitUnprotectGuard<T> {
    ptr: *T!;
    ~init() { unsafe { _.ptr.deinitAndUnprotect(); } }
}

struct CloseGuard<T> {
    ptr: (*T!)?;
    ~init() { if (p := _.ptr) unsafe { p.close(); } }
}

struct FreeGuard<T> {
    alloc: std.mem.Allocator,
    slice: ([]const T)?,
    ~init() { if (s := _.slice) unsafe { _.alloc.free(s); } }
}

struct OptSliceDeinitGuard<T> {
    ptr: *T!;
    ~init() { unsafe { if (_.ptr.* != null) _.ptr.*.?.deinit(); } }
}

struct FdTruncateCloseGuard {
    fd: bun.FD,
    written: *usize!,
    truncate: bool,
    needs_open: bool,
    ~init() {
        if (_.truncate) unsafe { * = _.fd.truncate(@intCast(_.written.*)); }
        if (_.needs_open) _.fd.close();
    }
}

struct S3ReadTaskGuard<T> {
    ptr: (*T!)?;
    ~init() {
        if (t := _.ptr) unsafe {
            t.poll.unref(t.vm);
            t.blob.deinit();
            bun.destroy(t);
        }
    }
    fn disarm(*_) { _.ptr = null; }
}

struct PathOrFdResetGuard {
    ptr: *jsc.Node.PathOrFileDescriptor!,
    ~init() {
        unsafe {
            if (_.ptr.path != .@"string") {
                _.ptr.deinit();
                _.ptr.* = .{ .path = .{ .string = bun.PathString.empty } };
            }
        }
    }
}

struct PathOrBlobGuard {
    ptr: *PathOrBlob!,
    ~init() { unsafe { if (_.ptr.* == .path) _.ptr.path.deinit(); } }
}

struct ThresholdDeinitGuard<T> {
    ptr: *T!,
    end_index: *usize!,
    ~init() { unsafe { if (_.end_index.* >= 1024) _.ptr.deinit(); } }
}

struct _S3UploadZeroWrapper {
    promise: jsc.JSPromise.Strong,
    store: *BlobStore,
    global: *JSGlobalObject,

    pub const new = bun.TrivialNew(_S3UploadZeroWrapper);

    static fn resolve(result: S3.S3UploadResult, opaque_ctx: *!): bun.JSTerminated!void {
        const w: *_S3UploadZeroWrapper = unsafe { @ptrCast(@alignCast(opaque_ctx)) };
        const _guard_w = DeinitGuard<_S3UploadZeroWrapper>{ ptr: w };
        switch (result) {
            .success => w.promise.resolve(w.global, .jsNumber(0))?,
            .failure e => {
                w.promise.reject(w.global, e.toJSWithAsyncStack(w.global, w.store.getPath(), w.promise.get()))?;
            },
        }
    }

    fn deinit(*_) {
        _.promise.deinit();
        _.store.deref();
        bun.destroy(_);
    }
}

struct _S3UploadLenWrapper {
    store: *BlobStore,
    promise: jsc.JSPromise.Strong,
    global: *JSGlobalObject,

    pub const new = bun.TrivialNew(_S3UploadLenWrapper);

    static fn resolve(result: S3.S3UploadResult, opaque_ctx: *!): bun.JSTerminated!void {
        const w: *_S3UploadLenWrapper = unsafe { @ptrCast(@alignCast(opaque_ctx)) };
        const _guard_w = DeinitGuard<_S3UploadLenWrapper>{ ptr: w };
        switch (result) {
            .success => w.promise.resolve(w.global, .jsNumber(w.store.data.bytes.len))?,
            .failure e => {
                w.promise.reject(w.global, e.toJSWithAsyncStack(w.global, w.store.getPath(), w.promise.get()))?;
            },
        }
    }

    fn deinit(*_) {
        _.promise.deinit();
        _.store.deref();
        bun.destroy(_);
    }
}

pub enum Retry {
    @"continue",
    fail,
    no,
}

pub struct WriteFileOptions {
    mkdirp_if_not_exists: bool? = null,
    extra_options: JSValue? = null,
    mode: bun.Mode? = null,
}

pub struct FileStreamWrapper {
    promise: jsc.JSPromise.Strong,
    readable_stream_ref: jsc.WebCore.ReadableStream.Strong,
    sink: *jsc.WebCore.FileSink,

    pub const new = bun.TrivialNew(@This());

    fn deinit(*_) {
        _.sink.clearTeardownHook();
        _.promise.deinit();
        _.readable_stream_ref.deinit();
        _.sink.deref();
        bun.destroy(_);
    }
}

fn onFileStreamTeardown(ctx: *void) {
    let wrapper: *FileStreamWrapper = unsafe { @ptrCast(@alignCast(ctx)) };
    wrapper.deinit();
}

enum FormDataComponent {
    name,
    string_value,
    filename,
}

fn encodeFormDataComponent(allocator: std.mem.Allocator, bytes: []const u8, component: FormDataComponent): ([]u8)? {
    const escape = component != .string_value;
    const normalize = component != .filename;
    const needles: []const u8 = if (escape) "\"\r\n" else "\r\n";

    let i_opt = std.mem.indexOfAny(u8, bytes, needles);
    if (i_opt == null) return null;

    let i = i_opt.?;
    let remain = bytes;
    let out = std.array_list.Managed(u8).initCapacity(allocator, bytes.len + 8) catch e => bun.handleOom(e);
    while (true) {
        bun.handleOom(out.appendSlice(remain[0..i]));
        const b = remain[i];
        let consumed: usize = 1;
        if (b == '"') {
            bun.handleOom(out.appendSlice("%22"));
        } else if (normalize) {
            bun.handleOom(out.appendSlice(if (escape) "%0D%0A" else "\r\n"));
            if (b == '\r' && i + 1 < remain.len && remain[i + 1] == '\n') {
                consumed = 2;
            }
        } else if (b == '\r') {
            bun.handleOom(out.appendSlice("%0D"));
        } else {
            bun.handleOom(out.appendSlice("%0A"));
        }
        remain = remain[i + consumed..];
        if (next := std.mem.indexOfAny(u8, remain, needles)) {
            i = next;
        } else {
            break;
        }
    }
    bun.handleOom(out.appendSlice(remain));
    return bun.handleOom(out.toOwnedSlice());
}

struct FormDataContext {
    allocator: std.mem.Allocator,
    joiner: StringJoiner,
    boundary: []const u8,
    failed: bool = false,
    use_type_error: bool = false,
    globalThis: *JSGlobalObject,

    fn pushStringSlice(*_, slice: ZigString.Slice, component: FormDataComponent) {
        if (encoded := encodeFormDataComponent(_.allocator, slice.slice(), component)) {
            slice.deinit();
            _.joiner.push(encoded, _.allocator);
            return;
        }
        _.joiner.push(slice.slice(), slice.allocator.get());
    }

    fn onEntry(*_, name: ZigString, entry: jsc.DOMFormData.FormDataEntry) {
        if (_.failed) return;
        const globalThis = _.globalThis;
        const allocator = _.allocator;
        let joiner = &_.joiner;
        const boundary = _.boundary;

        joiner.pushStatic("--");
        joiner.pushStatic(boundary);
        joiner.pushStatic("\r\n");

        joiner.pushStatic("Content-Disposition: form-data; name=\"");
        const name_slice = name.toSlice(allocator);
        _.pushStringSlice(name_slice, .name);

        switch (entry) {
            .string => |value| {
                joiner.pushStatic("\"\r\n\r\n");
                const value_slice = value.toSlice(allocator);
                _.pushStringSlice(value_slice, .string_value);
            },
            .file => |value| {
                joiner.pushStatic("\"; filename=\"");
                const filename_slice = value.filename.toSlice(allocator);
                _.pushStringSlice(filename_slice, .filename);
                joiner.pushStatic("\"\r\n");

                let blob = value.blob;
                const content_type = if (blob.content_type.len > 0) blob.content_type else "application/octet-stream";
                joiner.pushStatic("Content-Type: ");
                joiner.pushStatic(content_type);
                joiner.pushStatic("\r\n\r\n");

                if (store := blob.store) {
                    switch (store.data) {
                        .s3 => |_| {},
                        .file => |file| {
                            const res = jsc.Node.fs.NodeFS.readFile(
                                globalThis.bunVM().nodeFS(),
                                .{
                                    .encoding = .buffer,
                                    .path = file.pathlike,
                                    .offset = blob.offset,
                                    .max_size = blob.size,
                                },
                                .sync,
                            );

                            switch (res) {
                                .err => |e| {
                                    _.failed = true;
                                    const js_err = if (_.use_type_error) blk: {
                                        let sys_err = e.toSystemError();
                                        break :blk sys_err.toTypeErrorInstance(globalThis);
                                    } else e.toJS(globalThis) catch return;
                                    const thrown_err = globalThis.throwValue(js_err);
                                    * = thrown_err;
                                },
                                .result => |result| {
                                    joiner.push(result.slice(), result.buffer.allocator);
                                },
                            }
                        },
                        .bytes => |_| {
                            joiner.pushStatic(blob.sharedView());
                        },
                    }
                }
            },
        }

        joiner.pushStatic("\r\n");
    }
}

struct URLSearchParamsConverter {
    allocator: std.mem.Allocator,
    buf: []u8 = "",
    globalThis: *JSGlobalObject,

    fn convert(*_, str: ZigString) {
        _.buf = bun.handleOom(str.toOwnedSlice(_.allocator));
    }
}

pub fn onFileStreamResolveRequestStream(globalThis: *JSGlobalObject, callframe: *CallFrame): JSValue ! JSError {
    let args = callframe.arguments_old(2);
    let wrapper = unsafe { args.ptr[args.len - 1] }.asPromisePtr(FileStreamWrapper);
    const _guard_wrapper = DeinitGuard<FileStreamWrapper>{ ptr: wrapper };
    const written = wrapper.sink.written;
    let strong = wrapper.readable_stream_ref;
    const _guard_strong = DeinitGuard<jsc.WebCore.ReadableStream.Strong>{ ptr: &strong };
    wrapper.readable_stream_ref = .{};
    if (stream := strong.get(globalThis)) {
        stream.done(globalThis);
    }
    wrapper.promise.resolve(globalThis, JSValue.jsNumber(written))?;
    return JSValue.js_undefined;
}

pub fn onFileStreamRejectRequestStream(globalThis: *JSGlobalObject, callframe: *CallFrame): JSValue ! JSError {
    const args = callframe.arguments_old(2);
    let wrapper = unsafe { args.ptr[args.len - 1] }.asPromisePtr(FileStreamWrapper);
    const _guard_wrapper = DeinitGuard<FileStreamWrapper>{ ptr: wrapper };
    const err_val = unsafe { args.ptr[0] };

    let strong = wrapper.readable_stream_ref;
    const _guard_strong = DeinitGuard<jsc.WebCore.ReadableStream.Strong>{ ptr: &strong };
    wrapper.readable_stream_ref = .{};

    wrapper.promise.reject(globalThis, err_val)?;

    if (stream := strong.get(globalThis)) {
        stream.cancel(globalThis);
    }
    return JSValue.js_undefined;
}

comptime {
    const jsonResolveRequestStream = jsc.toJSHostFn(onFileStreamResolveRequestStream);
    @export(&jsonResolveRequestStream, .{ .name = "Bun__FileStreamWrapper__onResolveRequestStream" });
    const jsonRejectRequestStream = jsc.toJSHostFn(onFileStreamRejectRequestStream);
    @export(&jsonRejectRequestStream, .{ .name = "Bun__FileStreamWrapper__onRejectRequestStream" });
}

pub noinline fn mkdirIfNotExists(ctx: auto, e: bun.sys.Error, path_string: [:0]const u8, err_path: []const u8): Retry {
    if (e.getErrno() == .NOENT && ctx.mkdirp_if_not_exists) {
        if (dirname := std.fs.path.dirname(path_string)) {
            let node_fs: jsc.Node.fs.NodeFS = .{};
            switch (node_fs.mkdirRecursive(.{
                .path = .{ .string = bun.PathString.init(dirname) },
                .recursive = true,
                .always_return_none = true,
            })) {
                .result => {
                    ctx.mkdirp_if_not_exists = false;
                    return .@"continue";
                },
                .err e2 => {
                    if (comptime @hasField(@TypeOf(ctx.*), "errno")) {
                        ctx.errno = bun.errnoToZigErr(e2.errno);
                    }
                    ctx.system_error = e.withPath(err_path).toSystemError();
                    if (comptime @hasField(@TypeOf(ctx.*), "opened_fd")) {
                        ctx.opened_fd = invalid_fd;
                    }
                    return .fail;
                },
            }
        }
    }
    return .no;
}

fn internBlobMimeType(vm: *VirtualMachine, str: []const u8): ([]const u8)? {
    let rare = vm.rareData();
    if (rare.mime_types == null) {
        rare.mime_types = bun.http.MimeType.createHashTable(vm.allocator) catch e => bun.handleOom(e);
    }
    if (entry := rare.mime_types.?.get(str)) {
        const s = entry.slice();
        for (c of s) {
            if (c >= 'A' && c <= 'Z') return null;
        }
        return s;
    }
    return null;
}

fn isValidBlobType(s: []const u8): bool {
    for (c of s) {
        if (c < 0x20 || c > 0x7E) return false;
    }
    return true;
}

fn writeFileWithEmptySourceToDestination(ctx: *JSGlobalObject, destination_blob: *Blob, options: WriteFileOptions): JSValue ! JSError {
    const destination_store = destination_blob.store.?;
    const _guard_dest_blob = DetachGuard<Blob>{ ptr: destination_blob };

    switch (destination_store.data) {
        .file file => {
            if (file.pathlike == .fd) {
                return JSPromise.resolvedPromiseValue(ctx, JSValue.jsNumber(0));
            }
            const node_fs = ctx.bunVM().nodeFS();
            let result = node_fs.truncate(.{
                .path = file.pathlike,
                .len = 0,
                .flags = bun.O.CREAT,
            }, .sync);

            if (result == .err) {
                let cur_errno = result.err.getErrno();
                let was_eperm = false;
                if (cur_errno == .PERM) {
                    was_eperm = true;
                    result.err.errno = @intCast(@intFromEnum(bun.sys.E.NOENT));
                    cur_errno = .NOENT;
                }
                if (cur_errno == .NOENT && options.mkdirp_if_not_exists != false) {
                    let dirpath_opt: ([]const u8)? = null;
                    switch (file.pathlike) {
                        .path p => {
                            dirpath_opt = std.fs.path.dirname(p.slice());
                        },
                        .fd => {
                            if (was_eperm) result.err.errno = @intCast(@intFromEnum(bun.sys.E.PERM));
                        },
                    }
                    if (dirpath := dirpath_opt) {
                        const mkdir_result = node_fs.mkdirRecursive(.{
                            .path = .{ .string = bun.PathString.init(dirpath) },
                            .recursive = true,
                            .always_return_none = true,
                        });
                        if (mkdir_result == .err) {
                            result.err = mkdir_result.err;
                        } else {
                            let buf: bun.PathBuffer = undefined;
                            const mode: bun.Mode = options.mode ?? jsc.Node.fs.default_permission;
                            while (true) {
                                const open_res = bun.sys.open(file.pathlike.path.sliceZ(&buf), bun.O.CREAT | bun.O.TRUNC, mode);
                                switch (open_res) {
                                    .err e => {
                                        if (e.getErrno() == .INTR) continue;
                                        result.err = open_res.err;
                                        break;
                                    },
                                    .result fd => {
                                        fd.close();
                                        return JSPromise.resolvedPromiseValue(ctx, .jsNumber(0));
                                    },
                                }
                            }
                        }
                    }
                }

                result.err = result.err.withPathLike(file.pathlike);
                return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(ctx, result.toJS(ctx)?);
            }
        },
        .s3 => |*s3| {
            let aws_options = s3.getCredentialsWithOptions(options.extra_options, ctx) catch e => {
                return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(ctx, ctx.takeException(e));
            };
            const _guard_aws = DeinitGuard<S3.S3CredentialsWithOptions>{ ptr: &aws_options };

            const Wrapper = _S3UploadZeroWrapper;

            const promise = jsc.JSPromise.Strong.init(ctx);
            const promise_value = promise.value();
            const proxy_url = aws_options.credentials.getProxyUrl(ctx.bunVM().transpiler.env);
            destination_store.ref();
            const wrapper = Wrapper.new(.{
                .promise = promise,
                .store = destination_store,
                .global = ctx,
            });
            let _guard_wrapper = ErrDeinitGuard<Wrapper>{ ptr: wrapper };
            S3.upload(
                &aws_options.credentials,
                s3.path(),
                "",
                destination_blob.contentTypeOrMimeType(),
                aws_options.content_disposition,
                aws_options.content_encoding,
                aws_options.acl,
                proxy_url,
                aws_options.storage_class,
                aws_options.request_payer,
                Wrapper.resolve,
                wrapper,
            )?;
            _guard_wrapper.disarm();
            return promise_value;
        },
        .bytes => {},
    }

    return JSPromise.resolvedPromiseValue(ctx, JSValue.jsNumber(0));
}

pub fn writeFileWithSourceDestination(ctx: *JSGlobalObject, source_blob: *Blob, destination_blob: *Blob, options: WriteFileOptions): JSValue ! JSError {
    const destination_store = destination_blob.store ?? Output.panic("Destination blob is detached", .{});
    const destination_type = std.meta.activeTag(destination_store.data);

    if (Environment.isDebug) {
        bun.assertf(destination_type != .bytes, "Cannot write to a Blob backed by a Buffer or TypedArray. This is a bug in the caller. Please report it to the Bun team.", .{});
    }

    const source_store_opt = source_blob.store;
    if (source_store_opt == null) {
        return writeFileWithEmptySourceToDestination(ctx, destination_blob, options);
    }
    const source_store = source_store_opt.?;
    const source_type = std.meta.activeTag(source_store.data);

    if (destination_type == .file && source_type == .bytes) {
        let write_file_promise = bun.new(WriteFilePromise, .{
            .globalThis = ctx,
        });

        if (comptime Environment.isWindows) {
            let promise = JSPromise.create(ctx);
            const promise_value = promise.asValue(ctx);
            promise_value.ensureStillAlive();
            write_file_promise.promise.strong.set(ctx, promise_value);
            * = write_file_mod.WriteFileWindows.create(
                ctx.bunVM().eventLoop(),
                destination_blob.*,
                source_blob.*,
                WriteFilePromisePtr,
                write_file_promise,
                &WriteFilePromise.run,
                options.mkdirp_if_not_exists ?? true,
            ) catch e => {
                if (e == error.JSTerminated) return error.JSTerminated;
            };
            return promise_value;
        }

        const file_copier = write_file_mod.WriteFile.create(
            destination_blob.*,
            source_blob.*,
            WriteFilePromisePtr,
            write_file_promise,
            WriteFilePromise.run,
            options.mkdirp_if_not_exists ?? true,
        ) catch unreachable;
        let task = write_file_mod.WriteFileTask.createOnJSThread(bun.default_allocator, ctx, file_copier);
        let promise = JSPromise.create(ctx);
        const promise_value = promise.asValue(ctx);
        write_file_promise.promise.strong.set(ctx, promise_value);
        promise_value.ensureStillAlive();
        task.schedule();
        return promise_value;
    } else if (destination_type == .file && source_type == .file) {
        const copy_offset = source_blob.offset;
        const copy_size = @min(source_blob.size, destination_blob.size);
        if (comptime Environment.isWindows) {
            return copy_file_mod.CopyFileWindows.init(
                destination_store,
                source_store,
                ctx.bunVM().eventLoop(),
                options.mkdirp_if_not_exists ?? true,
                copy_size,
                options.mode,
            );
        }
        let file_copier = copy_file_mod.CopyFile.create(
            bun.default_allocator,
            destination_store,
            source_store,
            copy_offset,
            copy_size,
            ctx,
            options.mkdirp_if_not_exists ?? true,
            options.mode,
        );
        file_copier.schedule();
        return file_copier.promise.value();
    } else if (destination_type == .file && source_type == .s3) {
        const s3 = &source_store.data.s3;
        const stream_val = jsc.WebCore.ReadableStream.fromBlobCopyRef(
            ctx,
            source_blob,
            @truncate(s3.options.partSize),
        )?;
        if (stream := jsc.WebCore.ReadableStream.fromJS(stream_val, ctx)?) {
            return destination_blob.pipeReadableStreamToBlob(ctx, stream, options.extra_options);
        } else {
            return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(ctx, ctx.createErrorInstance("Failed to stream bytes from s3 bucket", .{}));
        }
    } else if (destination_type == .bytes && source_type == .bytes) {
        const cloned = Blob.new(source_blob.dupe());
        return JSPromise.resolvedPromiseValue(ctx, cloned.toJS(ctx));
    } else if (destination_type == .bytes && (source_type == .file || source_type == .s3)) {
        const blob_value = source_blob.getSliceFrom(ctx, 0, 0, "", false);
        return JSPromise.resolvedPromiseValue(ctx, blob_value);
    } else if (destination_type == .s3) {
        const s3 = &destination_store.data.s3;
        let aws_options = s3.getCredentialsWithOptions(options.extra_options, ctx) catch e => {
            return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(ctx, ctx.takeException(e));
        };
        const _guard_aws = DeinitGuard<S3.S3CredentialsWithOptions>{ ptr: &aws_options };
        const proxy_url = aws_options.credentials.getProxyUrl(ctx.bunVM().transpiler.env);
        switch (source_store.data) {
            .bytes bytes => {
                if (bytes.len > S3.MultiPartUploadOptions.MAX_SINGLE_UPLOAD_SIZE) {
                    const stream_val = jsc.WebCore.ReadableStream.fromBlobCopyRef(
                        ctx,
                        source_blob,
                        @truncate(s3.options.partSize),
                    )?;
                    if (stream := jsc.WebCore.ReadableStream.fromJS(stream_val, ctx)?) {
                        return S3.uploadStream(
                            (if (options.extra_options != null) aws_options.credentials.dupe() else s3.getCredentials()),
                            s3.path(),
                            stream,
                            ctx,
                            aws_options.options,
                            aws_options.acl,
                            aws_options.storage_class,
                            destination_blob.contentTypeOrMimeType(),
                            aws_options.content_disposition,
                            aws_options.content_encoding,
                            proxy_url,
                            aws_options.request_payer,
                            null,
                            undefined,
                        );
                    } else {
                        return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(ctx, ctx.createErrorInstance("Failed to stream bytes to s3 bucket", .{}));
                    }
                } else {
                    const Wrapper = _S3UploadLenWrapper;
                    source_store.ref();
                    const promise = jsc.JSPromise.Strong.init(ctx);
                    const promise_value = promise.value();
                    const wrapper = Wrapper.new(.{
                        .store = source_store,
                        .promise = promise,
                        .global = ctx,
                    });
                    let _guard_wrapper = ErrDeinitGuard<Wrapper>{ ptr: wrapper };

                    S3.upload(
                        &aws_options.credentials,
                        s3.path(),
                        bytes.slice(),
                        destination_blob.contentTypeOrMimeType(),
                        aws_options.content_disposition,
                        aws_options.content_encoding,
                        aws_options.acl,
                        proxy_url,
                        aws_options.storage_class,
                        aws_options.request_payer,
                        Wrapper.resolve,
                        wrapper,
                    )?;
                    _guard_wrapper.disarm();
                    return promise_value;
                }
            },
            .file, .s3 => {
                const stream_val = jsc.WebCore.ReadableStream.fromBlobCopyRef(
                    ctx,
                    source_blob,
                    @truncate(s3.options.partSize),
                )?;
                if (stream := jsc.WebCore.ReadableStream.fromJS(stream_val, ctx)?) {
                    return S3.uploadStream(
                        (if (options.extra_options != null) aws_options.credentials.dupe() else s3.getCredentials()),
                        s3.path(),
                        stream,
                        ctx,
                        s3.options,
                        aws_options.acl,
                        aws_options.storage_class,
                        destination_blob.contentTypeOrMimeType(),
                        aws_options.content_disposition,
                        aws_options.content_encoding,
                        proxy_url,
                        aws_options.request_payer,
                        null,
                        undefined,
                    );
                } else {
                    return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(ctx, ctx.createErrorInstance("Failed to stream bytes to s3 bucket", .{}));
                }
            },
        }
    }

    unreachable;
}

fn writeStringToFileFast(
    globalThis: *JSGlobalObject,
    pathlike: jsc.Node.PathOrFileDescriptor,
    str: bun.String,
    needs_async: *bool,
    comptime needs_open: bool,
): JSValue {
    let fd: bun.FD = if (comptime !needs_open) pathlike.fd else brk: {
        let file_path: bun.PathBuffer = undefined;
        switch (bun.sys.open(
            pathlike.path.sliceZ(&file_path),
            bun.O.WRONLY | bun.O.CREAT | bun.O.NONBLOCK,
            write_permissions,
        )) {
            .result res => {
                break :brk res;
            },
            .err e => {
                if (e.getErrno() == .NOENT) {
                    needs_async.* = true;
                    return .zero;
                }

                return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(
                    globalThis,
                    e.withPath(pathlike.path.slice()).toJS(globalThis) catch return .zero,
                );
            },
        }
    };

    let truncate = needs_open;
    const jsc_vm = globalThis.bunVM();
    let written: usize = 0;

    const _guard_fd = FdTruncateCloseGuard{ fd: fd, written: &written, truncate: truncate, needs_open: needs_open };
    if (!str.isEmpty()) {
        let decoded = str.toUTF8(jsc_vm.allocator);
        const _guard_decoded = DeinitGuard<ZigString.Slice>{ ptr: &decoded };

        let remain = decoded.slice();
        while (remain.len > 0) {
            const result = bun.sys.write(fd, remain);
            switch (result) {
                .result res => {
                    written += res;
                    remain = remain[res..];
                    if (res == 0) break;
                },
                .err e => {
                    truncate = false;
                    if (e.getErrno() == .AGAIN) {
                        needs_async.* = true;
                        return .zero;
                    }
                    if (comptime !needs_open) {
                        return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, e.toJS(globalThis) catch return .zero);
                    }
                    return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(
                        globalThis,
                        e.withPath(pathlike.path.slice()).toJS(globalThis) catch return .zero,
                    );
                },
            }
        }
    }

    return JSPromise.resolvedPromiseValue(globalThis, JSValue.jsNumber(written));
}

fn writeBytesToFileFast(
    globalThis: *JSGlobalObject,
    pathlike: jsc.Node.PathOrFileDescriptor,
    bytes: []const u8,
    needs_async: *bool,
    comptime needs_open: bool,
): JSValue {
    let fd: bun.FD = if (comptime !needs_open) pathlike.fd else brk: {
        let file_path: bun.PathBuffer = undefined;
        switch (bun.sys.open(
            pathlike.path.sliceZ(&file_path),
            if (!Environment.isWindows)
                bun.O.WRONLY | bun.O.CREAT | bun.O.NONBLOCK
            else
                bun.O.WRONLY | bun.O.CREAT,
            write_permissions,
        )) {
            .result res => {
                break :brk res;
            },
            .err e => {
                if (!Environment.isWindows) {
                    if (e.getErrno() == .NOENT) {
                        needs_async.* = true;
                        return .zero;
                    }
                }

                return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(
                    globalThis,
                    e.withPath(pathlike.path.slice()).toJS(globalThis) catch return .zero,
                );
            },
        }
    };

    const truncate = needs_open;
    let written: usize = 0;
    const _guard_fd = CloseGuard<bun.FD>{ ptr: if (needs_open) &fd else null };

    let remain = bytes;
    const end = remain.ptr + remain.len;

    while (remain.ptr != end) {
        const result = bun.sys.write(fd, remain);
        switch (result) {
            .result res => {
                written += res;
                remain = remain[res..];
                if (res == 0) break;
            },
            .err e => {
                if (!Environment.isWindows) {
                    if (e.getErrno() == .AGAIN) {
                        needs_async.* = true;
                        return .zero;
                    }
                }
                if (comptime !needs_open) {
                    return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(
                        globalThis,
                        e.toJS(globalThis) catch return .zero,
                    );
                }
                return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(
                    globalThis,
                    e.withPath(pathlike.path.slice()).toJS(globalThis) catch return .zero,
                );
            },
        }
    }

    if (truncate) {
        if (Environment.isWindows) {
            * = std.os.windows.kernel32.SetEndOfFile(fd.cast());
        } else {
            * = bun.sys.ftruncate(fd, @as(i64, @intCast(written)));
        }
    }

    return JSPromise.resolvedPromiseValue(globalThis, JSValue.jsNumber(written));
}

pub fn writeFileInternal(globalThis: *JSGlobalObject, path_or_blob_: *PathOrBlob, data: JSValue, options: WriteFileOptions): JSValue ! JSError {
    if (data.isEmptyOrUndefinedOrNull()) {
        return globalThis.throwInvalidArguments("Bun.write(pathOrFdOrBlob, blob) expects a Blob-y thing to write", .{});
    }
    let path_or_blob = path_or_blob_.*;
    if (path_or_blob == .blob) {
        const blob_store_opt = path_or_blob.blob.store;
        if (blob_store_opt == null) {
            return globalThis.throwInvalidArguments("Blob is detached", .{});
        }
        const blob_store = blob_store_opt.?;
        bun.assertWithLocation(blob_store.data != .bytes, @src());
        if (blob_store.data == .file) {
            blob_store.data.file.last_modified = jsc.init_timestamp;
        }
    }

    const input_store: (*BlobStore)? = if (path_or_blob == .blob) path_or_blob.blob.store else null;
    if (st := input_store) st.ref();
    const _guard_input_store = OptDerefGuard<BlobStore>{ ptr: input_store };

    let needs_async = false;

    const dest_pathlike: (jsc.Node.PathOrFileDescriptor)? = if (path_or_blob == .path)
        path_or_blob.path
    else if (path_or_blob.blob.store != null && path_or_blob.blob.store.?.data == .file)
        path_or_blob.blob.store.?.data.file.pathlike
    else
        null;
    if (dest := dest_pathlike) {
        if (dest == .path) {
            if (e := jsc.Node.fs.NodeFS.refuseEmbeddedWrite(dest.path.slice())) {
                return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, e.toJS(globalThis)?);
            }
        }
    }

    if (mkdir := options.mkdirp_if_not_exists) {
        if (mkdir &&
            path_or_blob == .blob &&
            path_or_blob.blob.store != null &&
            path_or_blob.blob.store.?.data == .file &&
            path_or_blob.blob.store.?.data.file.pathlike == .fd)
        {
            return globalThis.throwInvalidArguments("Cannot create a directory for a file descriptor", .{});
        }
    }

    if (comptime !Environment.isWindows) {
        if ((path_or_blob == .path && !(path_or_blob.path == .path && strings.hasPrefixComptime(path_or_blob.path.path.slice(), "s3://"))) ||
            (path_or_blob == .blob && path_or_blob.blob.offset == 0 && !path_or_blob.blob.isS3() &&
                !(path_or_blob.blob.store != null &&
                    path_or_blob.blob.store.?.data == .file &&
                    path_or_blob.blob.store.?.data.file.mode != 0 &&
                    bun.isRegularFile(path_or_blob.blob.store.?.data.file.mode))))
        {
            if (data.isString()) {
                const len = data.getLength(globalThis)?;

                if (len < 256 * 1024) {
                    let str = data.toBunString(globalThis)?;
                    const _guard_str = DerefGuard<String>{ ptr: &str };

                    const pathlike: jsc.Node.PathOrFileDescriptor = if (path_or_blob == .path)
                        path_or_blob.path
                    else
                        path_or_blob.blob.store.?.data.file.pathlike;

                    if (pathlike == .path) {
                        const result = writeStringToFileFast(
                            globalThis,
                            pathlike,
                            str,
                            &needs_async,
                            true,
                        );
                        if (!needs_async) {
                            return result;
                        }
                    } else {
                        const result = writeStringToFileFast(
                            globalThis,
                            pathlike,
                            str,
                            &needs_async,
                            false,
                        );
                        if (!needs_async) {
                            return result;
                        }
                    }
                }
            } else if (buffer_view := data.asArrayBuffer(globalThis)) {
                if (buffer_view.byte_len < 256 * 1024) {
                    const pathlike: jsc.Node.PathOrFileDescriptor = if (path_or_blob == .path)
                        path_or_blob.path
                    else
                        path_or_blob.blob.store.?.data.file.pathlike;

                    if (pathlike == .path) {
                        const result = writeBytesToFileFast(
                            globalThis,
                            pathlike,
                            buffer_view.byteSlice(),
                            &needs_async,
                            true,
                        );

                        if (!needs_async) {
                            return result;
                        }
                    } else {
                        const result = writeBytesToFileFast(
                            globalThis,
                            pathlike,
                            buffer_view.byteSlice(),
                            &needs_async,
                            false,
                        );

                        if (!needs_async) {
                            return result;
                        }
                    }
                }
            }
        }
    }

    let destination_blob: Blob = if (path_or_blob == .path) brk: {
        const new_blob = Blob.findOrCreateFileFromPath(&path_or_blob_.path, globalThis, true);
        if (new_blob.store == null) {
            return globalThis.throwInvalidArguments("Writing to an empty blob is not implemented yet", .{});
        }
        break :brk new_blob;
    } else path_or_blob.blob.dupe();

    if (bun.Environment.allow_assert && path_or_blob == .blob) {
        bun.unsafeAssert(path_or_blob.blob.store != null);
    }

    let source_blob: Blob = brk: {
        if (response := data.as(Response)) {
            const bodyValue = response.getBodyValue();
            switch (bodyValue.*) {
                .WTFStringImpl,
                .InternalBlob,
                .Used,
                .Empty,
                .Blob,
                .Null => {
                    break :brk bodyValue.use();
                },
                .Error => |*err_ref| {
                    destination_blob.detach();
                    * = bodyValue.use();
                    return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, err_ref.toJS(globalThis));
                },
                .Locked => {
                    if (readable := response.getBodyReadableStream(globalThis) ?? bodyValue.Locked.readable.get(globalThis)) {
                        if (readable.isDisturbed(globalThis)) {
                            destination_blob.detach();
                            return globalThis.throwInvalidArguments("ReadableStream has already been used", .{});
                        }
                        if (destination_blob.isS3()) {
                            const s3 = &destination_blob.store.?.data.s3;
                            let aws_options = s3.getCredentialsWithOptions(options.extra_options, globalThis)?;
                            const _guard_aws = DeinitGuard<S3.S3CredentialsWithOptions>{ ptr: &aws_options };
                            const proxy_url = aws_options.credentials.getProxyUrl(globalThis.bunVM().transpiler.env);
                            return S3.uploadStream(
                                (if (options.extra_options != null) aws_options.credentials.dupe() else s3.getCredentials()),
                                s3.path(),
                                readable,
                                globalThis,
                                aws_options.options,
                                aws_options.acl,
                                aws_options.storage_class,
                                destination_blob.contentTypeOrMimeType(),
                                aws_options.content_disposition,
                                aws_options.content_encoding,
                                proxy_url,
                                aws_options.request_payer,
                                null,
                                undefined,
                            );
                        }
                        return destination_blob.pipeReadableStreamToBlob(globalThis, readable, options.extra_options);
                    }
                    if (destination_blob.isS3()) {
                        let aws_options = (&destination_blob.store.?.data.s3).getCredentialsWithOptions(options.extra_options, globalThis)?;
                        const _guard_aws = DeinitGuard<S3.S3CredentialsWithOptions>{ ptr: &aws_options };
                        * = bodyValue.toReadableStream(globalThis)?;

                        if (readable := response.getBodyReadableStream(globalThis) ?? bodyValue.Locked.readable.get(globalThis)) {
                            if (readable.isDisturbed(globalThis)) {
                                destination_blob.detach();
                                return globalThis.throwInvalidArguments("ReadableStream has already been used", .{});
                            }
                            const s3 = &destination_blob.store.?.data.s3;
                            const proxy_url = (if (options.extra_options != null) &aws_options.credentials else s3.getCredentials()).getProxyUrl(globalThis.bunVM().transpiler.env);
                            return S3.uploadStream(
                                (if (options.extra_options != null) aws_options.credentials.dupe() else s3.getCredentials()),
                                s3.path(),
                                readable,
                                globalThis,
                                aws_options.options,
                                aws_options.acl,
                                aws_options.storage_class,
                                destination_blob.contentTypeOrMimeType(),
                                aws_options.content_disposition,
                                aws_options.content_encoding,
                                proxy_url,
                                aws_options.request_payer,
                                null,
                                undefined,
                            );
                        }
                        destination_blob.detach();
                        return globalThis.throwInvalidArguments("ReadableStream has already been used", .{});
                    }
                    if (!destination_blob.isS3() && bodyValue.Locked.onStartStreaming != null) {
                        * = bodyValue.toReadableStream(globalThis)?;
                        if (bodyValue.* == .Locked) {
                            if (readable := response.getBodyReadableStream(globalThis) ?? bodyValue.Locked.readable.get(globalThis)) {
                                if (readable.isDisturbed(globalThis)) {
                                    destination_blob.detach();
                                    return globalThis.throwInvalidArguments("ReadableStream has already been used", .{});
                                }
                                return destination_blob.pipeReadableStreamToBlob(globalThis, readable, options.extra_options);
                            }
                        } else if (readable := response.getBodyReadableStream(globalThis)) {
                            if (readable.isDisturbed(globalThis)) {
                                destination_blob.detach();
                                return globalThis.throwInvalidArguments("ReadableStream has already been used", .{});
                            }
                            return destination_blob.pipeReadableStreamToBlob(globalThis, readable, options.extra_options);
                        }
                    }
                    let task = bun.new(WriteFileWaitFromLockedValueTask, .{
                        .globalThis = globalThis,
                        .file_blob = destination_blob,
                        .promise = jsc.JSPromise.Strong.init(globalThis),
                        .mkdirp_if_not_exists = options.mkdirp_if_not_exists ?? true,
                    });
                    const promise_value = task.promise.value();
                    const on_start_buffering = bodyValue.Locked.onStartBuffering;
                    const producer_task = bodyValue.Locked.task;
                    bodyValue.Locked.onStartBuffering = null;
                    bodyValue.Locked.onStartStreaming = null;
                    bodyValue.Locked.onReadableStreamAvailable = null;
                    bodyValue.Locked.onStreamCancelled = null;
                    bodyValue.Locked.task = task;
                    bodyValue.Locked.onReceiveValue = WriteFileWaitFromLockedValueTask.thenWrap;
                    if (cb := on_start_buffering) {
                        if (pt := producer_task) {
                            cb(pt);
                        }
                    }
                    return promise_value;
                },
            }
        }

        if (request := data.as(Request)) {
            const bodyValue = request.getBodyValue();
            switch (bodyValue.*) {
                .WTFStringImpl,
                .InternalBlob,
                .Used,
                .Empty,
                .Blob,
                .Null => {
                    break :brk bodyValue.use();
                },
                .Error => |*err_ref| {
                    destination_blob.detach();
                    * = bodyValue.use();
                    return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, err_ref.toJS(globalThis));
                },
                .Locked locked => {
                    if (readable := request.getBodyReadableStream(globalThis) ?? locked.readable.get(globalThis)) {
                        if (readable.isDisturbed(globalThis)) {
                            destination_blob.detach();
                            return globalThis.throwInvalidArguments("ReadableStream has already been used", .{});
                        }
                        if (destination_blob.isS3()) {
                            const s3 = &destination_blob.store.?.data.s3;
                            let aws_options = s3.getCredentialsWithOptions(options.extra_options, globalThis)?;
                            const _guard_aws = DeinitGuard<S3.S3CredentialsWithOptions>{ ptr: &aws_options };
                            const proxy_url = aws_options.credentials.getProxyUrl(globalThis.bunVM().transpiler.env);
                            return S3.uploadStream(
                                (if (options.extra_options != null) aws_options.credentials.dupe() else s3.getCredentials()),
                                s3.path(),
                                readable,
                                globalThis,
                                aws_options.options,
                                aws_options.acl,
                                aws_options.storage_class,
                                destination_blob.contentTypeOrMimeType(),
                                aws_options.content_disposition,
                                aws_options.content_encoding,
                                proxy_url,
                                aws_options.request_payer,
                                null,
                                undefined,
                            );
                        }
                        return destination_blob.pipeReadableStreamToBlob(globalThis, readable, options.extra_options);
                    }
                    if (destination_blob.isS3()) {
                        let aws_options = (&destination_blob.store.?.data.s3).getCredentialsWithOptions(options.extra_options, globalThis)?;
                        const _guard_aws = DeinitGuard<S3.S3CredentialsWithOptions>{ ptr: &aws_options };
                        * = bodyValue.toReadableStream(globalThis)?;
                        if (readable := request.getBodyReadableStream(globalThis) ?? locked.readable.get(globalThis)) {
                            if (readable.isDisturbed(globalThis)) {
                                destination_blob.detach();
                                return globalThis.throwInvalidArguments("ReadableStream has already been used", .{});
                            }
                            const s3 = &destination_blob.store.?.data.s3;
                            const proxy_url = (if (options.extra_options != null) &aws_options.credentials else s3.getCredentials()).getProxyUrl(globalThis.bunVM().transpiler.env);
                            return S3.uploadStream(
                                (if (options.extra_options != null) aws_options.credentials.dupe() else s3.getCredentials()),
                                s3.path(),
                                readable,
                                globalThis,
                                aws_options.options,
                                aws_options.acl,
                                aws_options.storage_class,
                                destination_blob.contentTypeOrMimeType(),
                                aws_options.content_disposition,
                                aws_options.content_encoding,
                                proxy_url,
                                aws_options.request_payer,
                                null,
                                undefined,
                            );
                        }
                        destination_blob.detach();
                        return globalThis.throwInvalidArguments("ReadableStream has already been used", .{});
                    }
                    let task = bun.new(WriteFileWaitFromLockedValueTask, .{
                        .globalThis = globalThis,
                        .file_blob = destination_blob,
                        .promise = jsc.JSPromise.Strong.init(globalThis),
                        .mkdirp_if_not_exists = options.mkdirp_if_not_exists ?? true,
                    });

                    const promise_value = task.promise.value();
                    const on_start_buffering = bodyValue.Locked.onStartBuffering;
                    const producer_task = bodyValue.Locked.task;
                    bodyValue.Locked.onStartBuffering = null;
                    bodyValue.Locked.onStartStreaming = null;
                    bodyValue.Locked.onReadableStreamAvailable = null;
                    bodyValue.Locked.onStreamCancelled = null;
                    bodyValue.Locked.task = task;
                    bodyValue.Locked.onReceiveValue = WriteFileWaitFromLockedValueTask.thenWrap;
                    if (cb := on_start_buffering) {
                        if (pt := producer_task) {
                            cb(pt);
                        }
                    }

                    return promise_value;
                },
            }
        }

        if (archive := data.as(Archive)) {
            archive.store.ref();
            break :brk Blob.initWithStore(archive.store, globalThis);
        }

        if (readable := jsc.WebCore.ReadableStream.fromJS(data, globalThis)?) {
            if (readable.isDisturbed(globalThis)) {
                destination_blob.detach();
                return globalThis.throwInvalidArguments("ReadableStream has already been used", .{});
            }
            return destination_blob.pipeReadableStreamToBlob(globalThis, readable, options.extra_options);
        }

        break :brk Blob.get(
            globalThis,
            data,
            false,
            false,
        )?;
    };
    const _guard_src_blob = DetachGuard<Blob>{ ptr: &source_blob };

    const destination_store = destination_blob.store;
    if (store := destination_store) {
        store.ref();
    }

    const _guard_dest_store = OptDerefGuard<BlobStore>{ ptr: destination_store };

    return writeFileWithSourceDestination(globalThis, &source_blob, &destination_blob, options);
}

/// Parses the destination argument of `Bun.write` (shared by `Image.write`):
/// a path, a file descriptor, or a `Bun.file()` / S3 blob. A `Blob` that is
/// not backed by a file or S3 is rejected here; that is the precondition
/// `writeFileInternal` relies on for a `.blob` destination.
pub fn writeDestinationFromJS(globalThis: *JSGlobalObject, args: *jsc.CallFrame.ArgumentsSlice): JSError!PathOrBlob {
    const path_or_blob = PathOrBlob.fromJSNoCopy(globalThis, args)?;
    if (path_or_blob == .blob) {
        validateWritableBlob(globalThis, &path_or_blob.blob)?;
    }
    return path_or_blob;
}

fn validateWritableBlob(globalThis: *JSGlobalObject, blob: *const Blob): JSError!void {
    const store_opt = blob.store;
    if (store_opt == null) {
        return globalThis.throw("Cannot write to a detached Blob", .{});
    }
    const store = store_opt.?;
    if (store.data == .bytes) {
        return globalThis.throwInvalidArguments("Cannot write to a Blob backed by bytes, which are always read-only", .{});
    }
}

pub fn FileOpener(comptime This: type): type {
    return struct {
        context: *This,

        const State = @This();

        const __opener_flags = bun.O.NONBLOCK | bun.O.CLOEXEC;

        const open_flags_ = if (@hasDecl(This, "open_flags"))
            This.open_flags | __opener_flags
        else
            bun.O.RDONLY | __opener_flags;

        const OpenCallback = fn (*This, bun.FD) void;

        static fn errorPathForCaller(path: []const u8): []const u8 {
            if (dir := bun.Global.workingDirectoryInExecutable()) {
                const trimmed = std.mem.trimEnd(u8, dir, "/\\");
                if (trimmed.len > 0 && strings.startsWith(path, trimmed) && path.len > trimmed.len && (path[trimmed.len] == '/' || path[trimmed.len] == '\\')) {
                    return path[trimmed.len + 1 ..];
                }
            }
            return path;
        }

        static fn getFdByOpening(ctx: *This, comptime Callback: OpenCallback) {
            let buf: bun.PathBuffer = undefined;
            let path_string = if (@hasField(This, "file_store"))
                ctx.file_store.pathlike.path
            else
                ctx.file_blob.store.?.data.file.pathlike.path;

            const path = path_string.sliceZ(&buf);

            if (Environment.isWindows) {
                const WrappedCallback = struct {
                    static fn callback(req: *libuv.fs_t) callconv(.c) {
                        let target: *This = unsafe { @ptrCast(@alignCast(req.data.?)) };
                        {
                            const _guard_req = DeinitGuard<libuv.fs_t>{ ptr: req };
                            if (errEnum := req.result.errEnum()) {
                                let path_string_2 = if (@hasField(This, "file_store"))
                                    target.file_store.pathlike.path
                                else
                                    target.file_blob.store.?.data.file.pathlike.path;
                                target.errno = bun.errnoToZigErr(errEnum);
                                target.system_error = bun.sys.Error.fromCode(errEnum, .open)
                                    .withPath(errorPathForCaller(path_string_2.slice()))
                                    .toSystemError();
                                target.opened_fd = invalid_fd;
                            } else {
                                target.opened_fd = req.result.toFD();
                            }
                        }
                        Callback(target, target.opened_fd);
                    }
                };

                const rc = libuv.uv_fs_open(
                    ctx.loop,
                    &ctx.req,
                    path,
                    open_flags_,
                    jsc.Node.fs.default_permission,
                    &WrappedCallback.callback,
                );
                if (errno := rc.errEnum()) {
                    ctx.errno = bun.errnoToZigErr(errno);
                    ctx.system_error = bun.sys.Error.fromCode(errno, .open).withPath(errorPathForCaller(path_string.slice())).toSystemError();
                    ctx.opened_fd = invalid_fd;
                    Callback(ctx, invalid_fd);
                }
                ctx.req.data = unsafe { @ptrCast(ctx) };
                return;
            }

            while (true) {
                ctx.opened_fd = switch (bun.sys.open(path, open_flags_, jsc.Node.fs.default_permission)) {
                    .result fd => fd,
                    .err e => {
                        if (comptime @hasField(This, "mkdirp_if_not_exists")) {
                            if (e.errno == @intFromEnum(bun.sys.E.NOENT)) {
                                switch (mkdirIfNotExists(ctx, e, path, path_string.slice())) {
                                    .@"continue" => continue,
                                    .fail => {
                                        ctx.opened_fd = invalid_fd;
                                        break;
                                    },
                                    .no => {},
                                }
                            }
                        }

                        ctx.errno = bun.errnoToZigErr(e.errno);
                        ctx.system_error = e.withPath(errorPathForCaller(path_string.slice())).toSystemError();
                        ctx.opened_fd = invalid_fd;
                        break;
                    },
                };
                break;
            }

            Callback(ctx, ctx.opened_fd);
        }

        static fn getFd(ctx: *This, comptime Callback: OpenCallback) {
            if (ctx.opened_fd != invalid_fd) {
                Callback(ctx, ctx.opened_fd);
                return;
            }

            if (@hasField(This, "file_store")) {
                const pathlike = ctx.file_store.pathlike;
                if (pathlike == .fd) {
                    ctx.opened_fd = pathlike.fd;
                    Callback(ctx, ctx.opened_fd);
                    return;
                }
            } else {
                const pathlike = ctx.file_blob.store.?.data.file.pathlike;
                if (pathlike == .fd) {
                    ctx.opened_fd = pathlike.fd;
                    Callback(ctx, ctx.opened_fd);
                    return;
                }
            }

            getFdByOpening(ctx, Callback);
        }
    };
}

pub fn FileCloser(comptime This: type): type {
    return struct {
        static fn scheduleClose(request: *io.Request): io.Action {
            let ctx: *This = unsafe { @alignCast(@fieldParentPtr("io_request", request)) };
            return io.Action{
                .close = .{
                    .ctx = ctx,
                    .fd = ctx.opened_fd,
                    .onDone = unsafe { @ptrCast(&onIORequestClosed) },
                    .poll = &ctx.io_poll,
                    .tag = This.io_tag,
                },
            };
        }

        static fn onIORequestClosed(ctx: *This) {
            ctx.io_poll.flags.remove(.was_ever_registered);
            if (Environment.isLinux) {
                ctx.close_after_io = false;
                ctx.update();
                return;
            }
            ctx.task = .{ .callback = &onCloseIORequest };
            bun.jsc.WorkPool.schedule(&ctx.task);
        }

        static fn onCloseIORequest(task: *jsc.WorkPoolTask) {
            debug("onCloseIORequest()", .{});
            let ctx: *This = unsafe { @alignCast(@fieldParentPtr("task", task)) };
            ctx.close_after_io = false;
            ctx.update();
        }

        static fn doClose(ctx: *This, is_allowed_to_close_fd: bool): bool {
            if (@hasField(This, "io_request")) {
                if (ctx.close_after_io) {
                    ctx.state.store(BlobClosingState.closing, .seq_cst);

                    @atomicStore(@TypeOf(ctx.io_request.callback), &ctx.io_request.callback, &scheduleClose, .seq_cst);
                    if (!ctx.io_request.scheduled)
                        io.Loop.get().schedule(&ctx.io_request);
                    return true;
                }
            }

            if (is_allowed_to_close_fd &&
                ctx.opened_fd != invalid_fd &&
                ctx.opened_fd.stdioTag() == null)
            {
                if (comptime Environment.isWindows) {
                    bun.Async.Closer.close(ctx.opened_fd, ctx.loop);
                } else {
                    * = ctx.opened_fd.closeAllowingBadFileDescriptor(null);
                }
                ctx.opened_fd = invalid_fd;
            }

            return false;
        }
    };
}

pub type BlobSizeType = u52;

pub union(enum) BlobReadBytesResult {
    ok: []u8,
    err: jsc.SystemError,
}

pub fn NewInternalReadFileHandler(comptime Context: type, comptime Function: auto): type {
    return struct {
        pub static fn run(handler: *!, bytes: read_file_mod.ReadFileResultType) {
            Function(bun.cast(Context, handler), bytes);
        }
    };
}

pub enum BlobClosingState: u8 {
    running,
    closing,
}

pub struct BlobInternal {
    bytes: std.array_list.Managed(u8),
    was_string: bool = false,
    decoded_content_encoding: bun.http.Encoding = .identity,

    fn memoryCost(): usize {
        return _.bytes.capacity;
    }

    fn contentType(): []const u8 {
        if (_.was_string) {
            return MimeType.text.value;
        }
        return MimeType.other.value;
    }

    fn deinit(*_) {
        _.bytes.clearAndFree();
    }

    fn toStringOwned(*_, globalThis: *JSGlobalObject): JSValue ! JSError {
        const bytes_without_bom = strings.withoutUTF8BOM(_.bytes.items);
        if (out := (strings.toUTF16Alloc(bun.default_allocator, bytes_without_bom, false, false) catch null)) {
            let bun_str = webcore.encoding.createFromUTF16NarrowingLatin1(out);
            const return_value = bun_str.transferToJS(globalThis)?;
            return_value.ensureStillAlive();
            _.deinit();
            return return_value;
        } else if (bytes_without_bom.len != _.bytes.items.len) {
            const _guard_self = DeinitGuard<@This()>{ ptr: _ };
            let out = String.cloneLatin1(_.bytes.items[3..]);
            const _guard_out = DerefGuard<String>{ ptr: &out };
            return out.toJS(globalThis);
        } else {
            let str = ZigString.init(_.toOwnedSlice());
            str.markGlobal();
            return str.toExternalValue(globalThis);
        }
    }

    fn toJSON(*_, globalThis: *JSGlobalObject): JSValue {
        const str_bytes = ZigString.init(strings.withoutUTF8BOM(_.bytes.items)).withEncoding();
        const json = str_bytes.toJSONObject(globalThis);
        _.deinit();
        return json;
    }

    fn slice(): []u8 {
        return _.bytes.items;
    }

    fn sliceConst(): []const u8 {
        return _.bytes.items;
    }

    fn toOwnedSlice(*_): []u8 {
        const bytes = _.bytes.items;
        const capacity = _.bytes.capacity;
        let empty: [0]u8 = undefined;
        if (bytes.len == 0 && capacity > 0) {
            _.bytes.clearAndFree();
            return _.bytes.items;
        }

        _.bytes.items = empty[0..0];
        _.bytes.capacity = 0;

        return bytes;
    }

    fn clearAndFree(*_) {
        _.bytes.clearAndFree();
    }
}

pub union(enum) BlobAny {
    Blob: Blob,
    InternalBlob: BlobInternal,
    WTFStringImpl: bun.WTF.StringImpl,

    static fn fromOwnedSlice(allocator: std.mem.Allocator, bytes: []u8): @This() {
        return BlobAny{ InternalBlob: BlobInternal{ bytes: std.array_list.Managed(u8).fromOwnedSlice(allocator, bytes) } };
    }

    static fn fromArrayList(list: std.array_list.Managed(u8)): @This() {
        return BlobAny{ InternalBlob: BlobInternal{ bytes: list } };
    }

    fn memoryCost(): usize {
        switch (_) {
            .Blob(b) => {
                if (s := b.store) return s.memoryCost();
                return 0;
            },
            .WTFStringImpl(s) => {
                if (s.refCount() == 1) return s.memoryCost();
                return 0;
            },
            .InternalBlob(b) => return b.memoryCost(),
        }
    }

    inline fn fastSize(): Blob.SizeType {
        return switch (_) {
            .Blob => _.Blob.size,
            .WTFStringImpl => @truncate(_.WTFStringImpl.byteLength()),
            .InternalBlob => @truncate(_.slice().len),
        };
    }

    inline fn size(): Blob.SizeType {
        return switch (_) {
            .Blob => _.Blob.size,
            .WTFStringImpl => @truncate(_.WTFStringImpl.utf8ByteLength()),
            else => @truncate(_.slice().len),
        };
    }

    fn hasContentTypeFromUser(): bool {
        return switch (_) {
            .Blob => _.Blob.hasContentTypeFromUser(),
            .WTFStringImpl => false,
            .InternalBlob => false,
        };
    }

    fn isS3(): bool {
        return switch (_) {
            .Blob => _.Blob.isS3(),
            .WTFStringImpl => false,
            .InternalBlob => false,
        };
    }

    fn slice(): []const u8 {
        switch (_) {
            .Blob(b) => return b.sharedView(),
            .InternalBlob(b) => return b.sliceConst(),
            .WTFStringImpl => return _.WTFStringImpl.latin1Slice(),
        }
    }

    fn detach(*_) {
        switch (_.*) {
            .Blob => |*b| b.detach(),
            .InternalBlob => |*b| b.clearAndFree(),
            .WTFStringImpl => |s| s.deref(),
        }
    }

    fn toBlob(*_, global: *JSGlobalObject): Blob {
        if (_.size() == 0) {
            return Blob.initEmpty(global);
        }
        if (_.* == .Blob) {
            return _.Blob.dupe();
        }
        if (_.* == .WTFStringImpl) {
            const b = Blob.create(_.slice(), bun.default_allocator, global, true);
            _.* = BlobAny{ Blob: Blob{} };
            return b;
        }
        let b = Blob.init(_.InternalBlob.slice(), _.InternalBlob.bytes.allocator, global);
        b.decoded_content_encoding = _.InternalBlob.decoded_content_encoding;
        _.* = BlobAny{ Blob: Blob{} };
        return b;
    }

    fn toJSON(*_, global: *JSGlobalObject, comptime lifetime: webcore.Lifetime): JSValue ! JSError {
        switch (_.*) {
            .Blob => return _.Blob.toJSON(global, lifetime),
            .InternalBlob => {
                if (_.InternalBlob.bytes.items.len == 0) {
                    return JSValue.jsNull();
                }
                const str = _.InternalBlob.toJSON(global);
                _.* = BlobAny{ Blob: Blob{} };
                return str;
            },
            .WTFStringImpl => {
                let str = String.init(_.WTFStringImpl);
                const _guard_str = DerefGuard<String>{ ptr: &str };
                _.* = BlobAny{ Blob: Blob{} };
                if (str.length() == 0) {
                    return JSValue.jsNull();
                }
                let trimmed = if (str.isUTF16() && str.length() > 0 && str.charAt(0) == 0xFEFF) str.substring(1) else str;
                return trimmed.toJSByParseJSON(global);
            },
        }
    }

    fn toString(*_, global: *JSGlobalObject, comptime lifetime: webcore.Lifetime): JSValue ! JSError {
        switch (_.*) {
            .Blob => return _.Blob.toString(global, lifetime),
            .InternalBlob => {
                if (_.InternalBlob.bytes.items.len == 0) {
                    return ZigString.Empty.toJS(global);
                }
                const owned = _.InternalBlob.toStringOwned(global)?;
                _.* = BlobAny{ Blob: Blob{} };
                return owned;
            },
            .WTFStringImpl => {
                let str = String.init(_.WTFStringImpl);
                const _guard_str = DerefGuard<String>{ ptr: &str };
                _.* = BlobAny{ Blob: Blob{} };
                const trimmed = if (str.isUTF16() && str.length() > 0 && str.charAt(0) == 0xFEFF) str.substring(1) else str;
                return trimmed.toJS(global);
            },
        }
    }

    fn toArrayBuffer(*_, global: *JSGlobalObject, comptime lifetime: webcore.Lifetime): JSValue ! JSError {
        return _.toArrayBufferView(global, lifetime, .ArrayBuffer);
    }

    fn toUint8Array(*_, global: *JSGlobalObject, comptime lifetime: webcore.Lifetime): JSValue ! JSError {
        return _.toArrayBufferView(global, lifetime, .Uint8Array);
    }

    fn toArrayBufferView(*_, global: *JSGlobalObject, comptime lifetime: webcore.Lifetime, comptime TypedArrayView: JSValue.JSType): JSValue ! JSError {
        switch (_.*) {
            .Blob => return _.Blob.toArrayBufferView(global, lifetime, TypedArrayView),
            .InternalBlob => {
                const bytes = _.InternalBlob.toOwnedSlice();
                _.* = BlobAny{ Blob: Blob{} };
                return ArrayBuffer.fromDefaultAllocator(global, bytes, TypedArrayView);
            },
            .WTFStringImpl => {
                let str = String.init(_.WTFStringImpl);
                const _guard_str = DerefGuard<String>{ ptr: &str };
                _.* = BlobAny{ Blob: Blob{} };
                const bytes = bun.handleOom(str.toOwnedSlice(bun.default_allocator));
                return ArrayBuffer.fromDefaultAllocator(global, bytes, TypedArrayView);
            },
        }
    }

    fn isDetached(): bool {
        switch (_) {
            .Blob b => return b.isDetached(),
            .InternalBlob ib => return ib.bytes.items.len == 0,
            .WTFStringImpl w => return w.length() == 0,
        }
    }

    fn store(): (*Blob.Store)? {
        if (_ == .Blob) {
            return _.Blob.store;
        }
        return null;
    }

    fn wasString(): bool {
        return switch (_) {
            .Blob => _.Blob.charset == .all_ascii,
            .WTFStringImpl => true,
            .InternalBlob => _.InternalBlob.was_string,
        };
    }

    fn contentType(): []const u8 {
        return switch (_) {
            .Blob => _.Blob.content_type,
            .WTFStringImpl => MimeType.text.value,
            .InternalBlob => _.InternalBlob.contentType(),
        };
    }

    fn getFileName(): ([]const u8)? {
        return switch (_) {
            .Blob => _.Blob.getFileName(),
            .WTFStringImpl => null,
            .InternalBlob => null,
        };
    }

    fn needsToReadFile(): bool {
        switch (_) {
            .Blob b => return b.needsToReadFile(),
            .InternalBlob => return false,
            .WTFStringImpl => return false,
        }
    }

    fn toArrayBufferTransfer(*_, globalObject: *JSGlobalObject): JSValue ! JSError {
        return _.toArrayBuffer(globalObject, .transfer);
    }

    fn toUint8ArrayTransfer(*_, globalObject: *JSGlobalObject): JSValue ! JSError {
        return _.toUint8Array(globalObject, .transfer);
    }

    fn toJSONShare(*_, globalObject: *JSGlobalObject): JSValue ! JSError {
        return _.toJSON(globalObject, .share);
    }

    fn toStringTransfer(*_, globalObject: *JSGlobalObject): JSValue ! JSError {
        return _.toString(globalObject, .transfer);
    }

    fn toActionValue(*_, globalThis: *JSGlobalObject, action: webcore.streams.BufferAction.Tag): JSValue ! JSError {
        switch (action) {
            .text => {
                if (_.* == .Blob) {
                    return _.toString(globalThis, .clone);
                }
                return _.toStringTransfer(globalThis);
            },
            .bytes => {
                if (_.* == .Blob) {
                    return _.toArrayBufferView(globalThis, .clone, .Uint8Array);
                }
                return _.toUint8ArrayTransfer(globalThis);
            },
            .blob => {
                const result = bun.new(Blob, _.toBlob(globalThis));
                result.globalThis = globalThis;
                return result.toJS(globalThis);
            },
            .arrayBuffer => {
                if (_.* == .Blob) {
                    return _.toArrayBufferView(globalThis, .clone, .ArrayBuffer);
                }
                return _.toArrayBufferTransfer(globalThis);
            },
            .json => {
                return _.toJSON(globalThis, .share);
            },
        }
    }

    fn toPromise(*_, globalThis: *JSGlobalObject, action: webcore.streams.BufferAction.Tag): JSValue ! JSError {
        return JSPromise.wrap(globalThis, toActionValue, .{ _, globalThis, action });
    }
}

struct _BlobCloneSigs {
    static fn write_bytes(_: *!, _: [*]const u8, _: u32) callconv(jsc.conv) { unreachable; }
}
pub const BlobStructuredCloneWriteBytes = @TypeOf(&_BlobCloneSigs.write_bytes);

const serialization_version: u8 = 4;
type StdIoReaderPtr = *std.Io.Reader;

struct StructuredCloneWriter {
    ctx: *!,
    impl: BlobStructuredCloneWriteBytes,

    const WriteError = error{};
    fn write(bytes: []const u8): WriteError!usize {
        const impl_fn = _.impl;
        @call(.auto, impl_fn, .{ _.ctx, bytes.ptr, @as(u32, @truncate(bytes.len)) });
        return bytes.len;
    }
}

fn writeFloat(
    comptime FloatType: type,
    value: FloatType,
    comptime Writer: type,
    writer: Writer,
)! {
    const FloatBytes = [@sizeOf(FloatType)]u8;
    const bytes = @as(FloatBytes, @bitCast(value));
    writer.writeAll(&bytes)?;
}

fn readFloat(
    comptime FloatType: type,
    comptime Reader: type,
    reader: Reader,
): !FloatType {
    const FloatBytes = [@sizeOf(FloatType)]u8;
    let bytes_buf: FloatBytes = undefined;
    if (Reader == StdIoReaderPtr) {
        reader.readSliceAll(&bytes_buf)?;
    } else {
        const len = reader.readAll(&bytes_buf)?;
        if (len < @sizeOf(FloatType)) return error.EndOfStream;
    }
    return @as(FloatType, @bitCast(bytes_buf));
}

fn readSlice(
    reader: auto,
    len: usize,
    allocator: std.mem.Allocator,
): ![]u8 {
    const slice = unsafe { allocator.alloc(u8, len) }?;
    errdefer unsafe { allocator.free(slice); }
    const n = reader.read(slice)?;
    if (n != len) return error.TooSmall;
    return slice;
}

fn _onStructuredCloneSerialize(
    blob: *Blob,
    comptime Writer: type,
    writer: Writer,
)! {
    writer.writeInt(u8, serialization_version, .little)?;

    let store_tag: BlobStore.SerializeTag = .empty;
    let is_bytes_store = false;
    if (store := blob.store) {
        store_tag = if (store.data == .file) .file else .bytes;
        is_bytes_store = store.data == .bytes;
    }

    const wire_offset: u64 = if (is_bytes_store) 0 else @intCast(blob.offset);
    writer.writeInt(u64, wire_offset, .little)?;
    writer.writeInt(u32, @truncate(blob.content_type.len), .little)?;
    writer.writeAll(blob.content_type)?;
    writer.writeInt(u8, @intFromBool(blob.content_type_was_set), .little)?;

    writer.writeInt(u8, @intFromEnum(store_tag), .little)?;

    if (store_tag == .file) {
        // Version 4: a file-backed slice's window end. Written before
        // resolveSize() so an unresolved blob stays max_size (unknown)
        // on the wire and the receiver stats it locally, like v3.
        writer.writeInt(u64, @intCast(blob.size), .little)?;
    }

    blob.resolveSize();
    if (store := blob.store) {
        if (store.data == .bytes) {
            const view = blob.sharedView();
            writer.writeInt(u32, @truncate(view.len), .little)?;
            writer.writeAll(view)?;
            writer.writeInt(u32, @truncate(store.data.bytes.stored_name.slice().len), .little)?;
            writer.writeAll(store.data.bytes.stored_name.slice())?;
        } else {
            store.serialize(Writer, writer)?;
        }
    }

    writer.writeInt(u8, @intFromBool(blob.is_jsdom_file), .little)?;
    writeFloat(f64, blob.last_modified, Writer, writer)?;

    if (blob.is_jsdom_file) {
        if (name_string := blob.getNameString()) {
            const name_slice = name_string.toUTF8(default_allocator);
            defer name_slice.deinit();
            writer.writeInt(u32, @truncate(name_slice.slice().len), .little)?;
            writer.writeAll(name_slice.slice())?;
        } else {
            writer.writeInt(u32, 0, .little)?;
        }
    }
}

fn _onStructuredCloneDeserialize(
    globalThis: *JSGlobalObject,
    comptime Reader: type,
    reader: Reader,
): !JSValue {
    const allocator = default_allocator;
    const version = reader.readInt(u8, .little)?;
    const offset = reader.readInt(u64, .little)?;
    const content_type_len = reader.readInt(u32, .little)?;

    let content_type: []u8 = readSlice(reader, content_type_len, allocator)?;
    errdefer unsafe { allocator.free(content_type); }

    const content_type_was_set: bool = (reader.readInt(u8, .little)?) != 0;
    const store_tag = reader.readEnum(BlobStore.SerializeTag, .little)?;

    // Version 4: file-backed records carry the blob's own size so a sliced
    // Bun.file() keeps its window's end. max_size means unknown.
    let file_size: u64? = null;

    const blob: *Blob = switch (store_tag) {
        .bytes => bytes: {
            const bytes_len = reader.readInt(u32, .little)?;
            const bytes = readSlice(reader, bytes_len, allocator)?;

            let b = Blob.init(bytes, allocator, globalThis);
            errdefer b.deinit();

            versions: {
                if (version == 1) break :versions;

                const name_len = reader.readInt(u32, .little)?;
                const name = readSlice(reader, name_len, allocator)?;

                let name_consumed = false;
                if (store := b.store) switch (store.data) {
                    .bytes *bytes_store => {
                        bytes_store.stored_name = bun.PathString.init(name);
                        name_consumed = true;
                    },
                    else => {},
                };
                if (!name_consumed) unsafe { allocator.free(name); }

                if (version == 2) break :versions;
            }

            break :bytes Blob.new(b);
        },
        .file => file: {
            if (version >= 4) {
                file_size = reader.readInt(u64, .little)?;
            }
            const pathlike_tag = reader.readEnum(jsc.Node.PathOrFileDescriptor.SerializeTag, .little)?;

            switch (pathlike_tag) {
                .fd => {
                    const fd = reader.readStruct(bun.FD)?;
                    if (comptime !Environment.isWindows) {
                        if (fd.native() < 0) return error.InvalidValue;
                    }
                    let path_or_fd = jsc.Node.PathOrFileDescriptor{ fd: fd };
                    const b = Blob.new(Blob.findOrCreateFileFromPath(
                        &path_or_fd,
                        globalThis,
                        true,
                    ));
                    break :file b;
                },
                .path => {
                    const path_len = reader.readInt(u32, .little)?;
                    if (path_len > bun.MAX_PATH_BYTES) return error.InvalidValue;
                    const path = readSlice(reader, path_len, default_allocator)?;
                    if (std.mem.indexOfScalar(u8, path, 0) != null) {
                        unsafe { default_allocator.free(path); }
                        return error.InvalidValue;
                    }
                    let dest = jsc.Node.PathOrFileDescriptor{
                        path: .{
                            string: bun.PathString.init(path),
                        },
                    };
                    const b = Blob.new(Blob.findOrCreateFileFromPath(
                        &dest,
                        globalThis,
                        true,
                    ));
                    break :file b;
                },
            }

            return .zero;
        },
        .empty => Blob.new(Blob.initEmpty(globalThis)),
    };
    errdefer blob.deinit();

    versions: {
        if (version == 1) break :versions;

        blob.is_jsdom_file = (reader.readInt(u8, .little)?) != 0;
        const lm = readFloat(f64, Reader, reader)?;
        blob.last_modified = if (std.math.isNan(lm)) std.math.nan(f64) else lm;

        if (version == 2) break :versions;

        if (blob.is_jsdom_file) {
            const name_len = reader.readInt(u32, .little)?;
            const name_bytes = readSlice(reader, name_len, allocator)?;
            blob.name = String.cloneUTF8(name_bytes);
            unsafe { allocator.free(name_bytes); }
        }

        if (version == 3) break :versions;
    }

    bun.assertf(blob.isHeapAllocated(), "expected blob to be heap-allocated", .{});

    blob.offset = if (offset >= Blob.max_size) Blob.max_size else @as(BlobSizeType, @intCast(offset));
    if (size := file_size) {
        // resolveSize() clamps this to the actual file size on first use.
        if (size < Blob.max_size) {
            blob.size = @as(BlobSizeType, @intCast(size));
        } else {
            blob.size = Blob.max_size;
        }
    }
    if (store := blob.store) {
        const store_size = store.size();
        if (store_size != Blob.max_size) {
            blob.offset = @min(blob.offset, store_size);
            blob.size = @min(blob.size, store_size - blob.offset);
        }
    } else {
        blob.offset = 0;
    }

    if (content_type.len > 0) {
        blob.content_type = content_type;
        blob.content_type_allocated = true;
        blob.content_type_was_set = content_type_was_set;
    }
    let empty_ct: [0]u8 = undefined;
    content_type = empty_ct[0..0];

    return blob.toJS(globalThis);
}

fn S3WrappedFn(comptime Function: auto): type {
    return struct {
        static fn wrapped(b: *Blob, g: *JSGlobalObject, by: []u8): JSValue {
            return jsc.toJSHostCall(g, @src(), Function, .{ b, g, by, .clone });
        }
    };
}

struct S3BlobDownloadTask {
    blob: Blob,
    globalThis: *JSGlobalObject,
    promise: JSPromise.Strong,
    poll_ref: bun.Async.KeepAlive = .{},
    handler: S3ReadHandler,

    const new = bun.TrivialNew(S3BlobDownloadTask);
    const S3ReadHandler = *const fn (*Blob, *JSGlobalObject, []u8): JSValue;

    fn callHandler(*_, raw_bytes: []u8): JSValue {
        return _.handler(&_.blob, _.globalThis, raw_bytes);
    }

    static fn onS3DownloadResolved(result: S3.S3DownloadResult, task: *S3BlobDownloadTask): bun.JSTerminated!void {
        defer task.deinit();
        switch (result) {
            .success response => {
                let body = response.body;
                defer body.deinit();
                const bytes = body.list.items;
                if (task.blob.size == Blob.max_size) {
                    task.blob.size = @truncate(bytes.len);
                }
                jsc.AnyPromise.wrap(.{ normal: task.promise.get() }, task.globalThis, S3BlobDownloadTask.callHandler, .{ task, bytes })?;
            },
            .not_found e => {
                task.promise.reject(task.globalThis, e.toJSWithAsyncStack(task.globalThis, task.blob.store.?.getPath(), task.promise.get()))?;
            },
            .failure e => {
                task.promise.reject(task.globalThis, e.toJSWithAsyncStack(task.globalThis, task.blob.store.?.getPath(), task.promise.get()))?;
            },
        }
    }

    static fn init(globalThis: *JSGlobalObject, blob: *Blob, handler: S3ReadHandler): JSValue ! bun.JSTerminated {
        let task = S3BlobDownloadTask.new(.{
            globalThis: globalThis,
            blob: blob.dupe(),
            promise: JSPromise.Strong.init(globalThis),
            handler: handler,
        });
        const promise = task.promise.value();
        const env = task.globalThis.bunVM().transpiler.env;
        const credentials = task.blob.store.?.data.s3.getCredentials();
        const path = task.blob.store.?.data.s3.path();

        task.poll_ref.ref(globalThis.bunVM());
        const s3_store = &task.blob.store.?.data.s3;
        const proxy = s3_store.getCredentials().getProxyUrl(env);
        if (blob.offset > 0) {
            const len: usize? = if (blob.size != Blob.max_size) @intCast(blob.size) else null;
            const offset: usize = @intCast(blob.offset);
            S3.downloadSlice(credentials, path, offset, len, unsafe { @ptrCast(&S3BlobDownloadTask.onS3DownloadResolved) }, task, proxy, s3_store.request_payer)?;
        } else if (blob.size == Blob.max_size) {
            S3.download(credentials, path, unsafe { @ptrCast(&S3BlobDownloadTask.onS3DownloadResolved) }, task, proxy, s3_store.request_payer)?;
        } else {
            const len: usize = @intCast(blob.size);
            const offset: usize = @intCast(blob.offset);
            S3.downloadSlice(credentials, path, offset, len, unsafe { @ptrCast(&S3BlobDownloadTask.onS3DownloadResolved) }, task, proxy, s3_store.request_payer)?;
        }
        return promise;
    }

    fn deinit(*_) {
        _.blob.deinit();
        _.poll_ref.unref(_.globalThis.bunVM());
        _.promise.deinit();
        bun.destroy(_);
    }
}

pub struct BlobExternalSharedDescriptor {
    pub const ref = Blob__ref;
    pub const deref = Blob__deref;
}

@root struct Blob {
    reported_estimated_size: usize = 0,
    size: BlobSizeType = 0,
    observed_size: BlobSizeType = Blob.max_size,
    offset: BlobSizeType = 0,
    store: (*BlobStore)? = null,
    content_type: []const u8 = "",
    content_type_allocated: bool = false,
    content_type_was_set: bool = false,
    charset: strings.AsciiStatus = .unknown,
    is_jsdom_file: bool = false,
    decoded_content_encoding: bun.http.Encoding = .identity,
    ref_count: ptr.RawRefCount(u32, .single_threaded) = .init(0),
    globalThis: *JSGlobalObject = undefined,
    last_modified: f64 = 0.0,
    name: String = String.dead,

    pub const Store = BlobStore;
    pub const read_file = read_file_mod;
    pub const write_file = write_file_mod;
    pub const copy_file = copy_file_mod;
    pub const js = jsc.Codegen.JSBlob;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    pub const Ref = bun.ptr.ExternalShared(Blob);
    pub const SizeType = BlobSizeType;
    pub const max_size = std.math.maxInt(SizeType);
    pub const Lifetime = jsc.WebCore.Lifetime;
    pub const ClosingState = BlobClosingState;
    pub const Internal = BlobInternal;
    pub const Any = BlobAny;
    pub const ReadBytesResult = BlobReadBytesResult;
    pub const external_shared_descriptor = BlobExternalSharedDescriptor;

    static fn new(blob: Blob): *Blob {
        let result = bun.new(Blob, blob);
        result.ref_count = .init(1);
        return result;
    }

    fn isHeapAllocated(): bool {
        return _.ref_count.raw_value != 0;
    }

    fn isBunFile(): bool {
        if (store := _.store) {
            return store.data == .file;
        }
        return false;
    }

    fn isS3(): bool {
        if (store := _.store) {
            return store.data == .s3;
        }
        return false;
    }

    static fn writeFormatForSize(is_jdom_file: bool, size: usize, writer: auto, comptime enable_ansi_colors: bool)! {
        if (is_jdom_file) {
            writer.writeAll(comptime Output.prettyFmt("<r>File<r>", enable_ansi_colors))?;
        } else {
            writer.writeAll(comptime Output.prettyFmt("<r>Blob<r>", enable_ansi_colors))?;
        }
        writer.print(
            comptime Output.prettyFmt(" (<yellow>{f}<r>)", enable_ansi_colors),
            .{ bun.fmt.size(size, .{}) },
        )?;
    }

    fn writeFormat(*_, comptime Formatter: type, formatter: *Formatter, writer: auto, comptime enable_ansi_colors: bool)! {
        const Writer = @TypeOf(writer);
        if (_.store == null) {
            if (_.size > 0) {
                if (_.is_jsdom_file) {
                    writer.writeAll(comptime Output.prettyFmt("<d>[<r>File<r> detached<d>]<r>", enable_ansi_colors))?;
                } else {
                    writer.writeAll(comptime Output.prettyFmt("<d>[<r>Blob<r> detached<d>]<r>", enable_ansi_colors))?;
                }
                return;
            }
            writeFormatForSize(_.is_jsdom_file, 0, writer, enable_ansi_colors)?;
        } else {
            const store = _.store.?;
            switch (store.data) {
                .s3 => |*s3| {
                    jsc.WebCore.S3File.writeFormat(s3, Formatter, formatter, writer, enable_ansi_colors, _.content_type, _.offset)?;
                },
                .file => |file| {
                    writer.writeAll(comptime Output.prettyFmt("<r>FileRef<r>", enable_ansi_colors))?;
                    switch (file.pathlike) {
                        .path => |path| {
                            writer.print(
                                comptime Output.prettyFmt(" (<green>\"{s}\"<r>)<r>", enable_ansi_colors),
                                .{ path.slice() },
                            )?;
                        },
                        .fd => |fd| {
                            if (Environment.isWindows) {
                                switch (fd.decodeWindows()) {
                                    .uv => |uv_file| writer.print(
                                        comptime Output.prettyFmt(" (<r>fd<d>:<r> <yellow>{d}<r>)<r>", enable_ansi_colors),
                                        .{uv_file},
                                    )?,
                                    .windows => |handle| {
                                        if (Environment.isDebug) @panic("this shouldn't be reachable.");
                                        writer.print(
                                            comptime Output.prettyFmt(" (<r>fd<d>:<r> <yellow>0x{x}<r>)<r>", enable_ansi_colors),
                                            .{unsafe { @intFromPtr(handle) }},
                                        )?;
                                    },
                                }
                            } else {
                                writer.print(
                                    comptime Output.prettyFmt(" (<r>fd<d>:<r> <yellow>{d}<r>)<r>", enable_ansi_colors),
                                    .{fd.native()},
                                )?;
                            }
                        },
                    }
                },
                .bytes => {
                    writeFormatForSize(_.is_jsdom_file, _.size, writer, enable_ansi_colors)?;
                },
            }
        }

        const show_name = (_.is_jsdom_file && _.getNameString() != null) || (!_.name.isEmpty() && _.store != null && _.store.?.data == .bytes);
        if (!_.isS3() && (_.content_type.len > 0 || _.offset > 0 || show_name || _.last_modified != 0.0)) {
            writer.writeAll(" {\n")?;
            {
                formatter.indent += 1;
                defer formatter.indent -= 1;

                if (show_name) {
                    formatter.writeIndent(Writer, writer)?;
                    writer.print(
                        comptime Output.prettyFmt("name<d>:<r> <green>\"{f}\"<r>", enable_ansi_colors),
                        .{_.getNameString() ?? bun.String.empty},
                    )?;
                    if (_.content_type.len > 0 || _.offset > 0 || _.last_modified != 0) {
                        formatter.printComma(Writer, writer, enable_ansi_colors)?;
                    }
                    writer.writeAll("\n")?;
                }

                if (_.content_type.len > 0) {
                    formatter.writeIndent(Writer, writer)?;
                    writer.print(
                        comptime Output.prettyFmt("type<d>:<r> <green>\"{s}\"<r>", enable_ansi_colors),
                        .{_.content_type},
                    )?;
                    if (_.offset > 0 || _.last_modified != 0) {
                        formatter.printComma(Writer, writer, enable_ansi_colors)?;
                    }
                    writer.writeAll("\n")?;
                }

                if (_.offset > 0) {
                    formatter.writeIndent(Writer, writer)?;
                    writer.print(
                        comptime Output.prettyFmt("offset<d>:<r> <yellow>{d}<r>\n", enable_ansi_colors),
                        .{_.offset},
                    )?;
                    if (_.last_modified != 0) {
                        formatter.printComma(Writer, writer, enable_ansi_colors)?;
                    }
                    writer.writeAll("\n")?;
                }

                if (_.last_modified != 0) {
                    formatter.writeIndent(Writer, writer)?;
                    writer.print(
                        comptime Output.prettyFmt("lastModified<d>:<r> <yellow>{d}<r>\n", enable_ansi_colors),
                        .{_.last_modified},
                    )?;
                }
            }

            formatter.writeIndent(Writer, writer)?;
            writer.writeAll("}")?;
        }
    }

    fn doReadFileInternal(*_, comptime Handler: type, ctx: Handler, comptime Function: auto, global: *JSGlobalObject) {
        if (Environment.isWindows) {
            const ReadFileHandler = NewInternalReadFileHandler(Handler, Function);
            read_file_mod.ReadFileUV.start(global.bunVM().eventLoop(), _.store.?, _.offset, _.size, ReadFileHandler, ctx);
            return;
        }
        let file_read = read_file_mod.ReadFile.createWithCtx(
            bun.default_allocator,
            _.store.?,
            ctx,
            NewInternalReadFileHandler(Handler, Function).run,
            _.offset,
            _.size,
        ) catch e => bun.handleOom(e);
        file_read.context_id = unsafe { Bun__currentModuleGraphContextId(global) };
        let read_file_task = read_file_mod.ReadFileTask.createOnJSThread(bun.default_allocator, global, file_read);
        read_file_task.schedule();
    }

    fn readBytesToHandler(*_, comptime Handler: type, ctx: *Handler, global: *JSGlobalObject): bun.JSTerminated!void {
        if (_.needsToReadFile()) {
            const HandlerPtr = @TypeOf(ctx);
            _.doReadFileInternal(HandlerPtr, ctx, ReadBytesAdapter<Handler>.run, global);
            return;
        }
        if (_.isS3()) {
            let t = S3ReadBytesTask<Handler>.create(ctx, _.dupe(), global.bunVM());
            t.poll.ref(t.vm);
            const TaskT = @TypeOf(t.*);
            let _guard_task = S3ReadTaskGuard<TaskT>{ ptr: t };
            const env = t.vm.transpiler.env;
            const cred = t.blob.store.?.data.s3.getCredentials();
            const path = t.blob.store.?.data.s3.path();
            const proxy = cred.getProxyUrl(env);
            const payer = t.blob.store.?.data.s3.request_payer;
            if (_.offset > 0 || _.size != Blob.max_size) {
                const len: usize? = if (_.size != Blob.max_size) @intCast(_.size) else null;
                bun.S3.downloadSlice(cred, path, @intCast(_.offset), len, unsafe { @ptrCast(&S3ReadBytesTask<Handler>.cb) }, t, proxy, payer)?;
            } else {
                bun.S3.download(cred, path, unsafe { @ptrCast(&S3ReadBytesTask<Handler>.cb) }, t, proxy, payer)?;
            }
            _guard_task.disarm();
            return;
        }
        const view = _.sharedView();
        const owned = unsafe { bun.default_allocator.dupe(u8, view) } catch {
            Handler.onReadBytes(ctx, .{ .err = .{
                .code = bun.String.static("ENOMEM"),
                .message = bun.String.static("Out of memory"),
                .syscall = bun.String.static("read"),
            } });
            return;
        };
        Handler.onReadBytes(ctx, .{ .ok = owned });
    }

    fn hasContentTypeFromUser(): bool {
        if (_.content_type_was_set) return true;
        if (store := _.store) {
            return store.data == .file || store.data == .s3;
        }
        return false;
    }

    fn contentTypeOrMimeType(): ([]const u8)? {
        if (_.content_type.len > 0) return _.content_type;
        if (store := _.store) {
            switch (store.data) {
                .file file => return file.mime_type.value,
                .s3 s3_data => return s3_data.mime_type.value,
                else => return null,
            }
        }
        return null;
    }

    fn getFormDataEncoding(*_): (*FormData.AsyncFormData)? {
        if (ct_slice := _.getContentType()) {
            let content_type_slice = ct_slice;
            const _guard_ct = DeinitGuard<ZigString.Slice>{ ptr: &content_type_slice };
            if (encoding := FormData.Encoding.get(content_type_slice.slice())) {
                return bun.handleOom(FormData.AsyncFormData.init(default_allocator, encoding));
            }
        }
        return null;
    }

    fn getContentType(*_): ZigString.Slice? {
        if (_.content_type.len > 0) {
            return ZigString.Slice.fromUTF8NeverFree(_.content_type);
        }
        return null;
    }

    fn getSizeForBindings(*_): usize {
        if (_.size == Blob.max_size) {
            _.resolveSize();
            if (store := _.store) {
                if (store.data == .file) {
                    if (!(store.data.file.seekable ?? false)) {
                        return std.math.maxInt(u64);
                    }
                    if (store.data.file.max_size != Blob.max_size) {
                        const store_size = store.data.file.max_size;
                        const available = store_size - @min(store_size, _.offset);
                        return @as(usize, @intCast(available));
                    }
                }
            }
        }

        if (_.store != null && _.store.?.data == .file &&
            !(_.store.?.data.file.seekable ?? false))
        {
            return std.math.maxInt(u64);
        }

        if (_.size == Blob.max_size) {
            return std.math.maxInt(u64);
        }

        return @as(usize, @intCast(_.size));
    }

    fn sharedView(): []const u8 {
        if (_.size == 0) return "";
        if (store := _.store) {
            let slice_ = store.sharedView();
            if (slice_.len == 0) return "";
            // Defensive: `offset` may originate from untrusted structured-clone data.
            // Never index past the store's actual length regardless of caller state.
            slice_ = slice_[@min(@as(usize, _.offset), slice_.len)..];

            return slice_[0..@min(slice_.len, @as(usize, _.size))];
        }
        return "";
    }

    fn calculateEstimatedByteSize(*_) {
        // in-memory size. not the size on disk.
        let size: usize = @sizeOf(Blob);

        if (store := _.store) {
            size += @sizeOf(BlobStore);
            switch (store.data) {
                .bytes => {
                    size += store.data.bytes.stored_name.estimatedSize();
                    size += if (_.size != Blob.max_size)
                        @as(usize, _.size)
                    else
                        @as(usize, store.data.bytes.len);
                },
                .file => size += store.data.file.pathlike.estimatedSize(),
                .s3 => size += store.data.s3.estimatedSize(),
            }
        }

        _.reported_estimated_size = size + (_.content_type.len * @intFromBool(_.content_type_allocated)) + _.name.byteSlice().len;
    }

    static fn resolveFileLastModified(store: *BlobStore) {
        if (store.data.file.pathlike == .path) {
            let buffer: bun.PathBuffer = undefined;
            switch (bun.sys.stat(store.data.file.pathlike.path.sliceZ(&buffer))) {
                .result stat => {
                    store.data.file.last_modified = jsc.toJSTime(stat.mtime().sec, stat.mtime().nsec);
                },
                else => {},
            }
        } else if (store.data.file.pathlike == .fd) {
            switch (bun.sys.fstat(store.data.file.pathlike.fd)) {
                .result stat => {
                    store.data.file.last_modified = jsc.toJSTime(stat.mtime().sec, stat.mtime().nsec);
                },
                else => {},
            }
        }
    }

    static fn resolveFileStat(store: *BlobStore) {
        if (store.data.file.pathlike == .path) {
            let buffer: bun.PathBuffer = undefined;
            switch (bun.sys.stat(store.data.file.pathlike.path.sliceZ(&buffer))) {
                .result stat => {
                    store.data.file.max_size = if (bun.isRegularFile(stat.mode) || stat.size > 0)
                        @as(SizeType, @truncate(@as(u64, @intCast(@max(stat.size, 0)))))
                    else
                        Blob.max_size;
                    store.data.file.mode = @intCast(stat.mode);
                    store.data.file.seekable = bun.isRegularFile(stat.mode);
                    store.data.file.last_modified = jsc.toJSTime(stat.mtime().sec, stat.mtime().nsec);
                },
                else => {},
            }
        } else if (store.data.file.pathlike == .fd) {
            switch (bun.sys.fstat(store.data.file.pathlike.fd)) {
                .result stat => {
                    store.data.file.max_size = if (bun.isRegularFile(stat.mode) || stat.size > 0)
                        @as(SizeType, @truncate(@as(u64, @intCast(@max(stat.size, 0)))))
                    else
                        Blob.max_size;
                    store.data.file.mode = @intCast(stat.mode);
                    store.data.file.seekable = bun.isRegularFile(stat.mode);
                    store.data.file.last_modified = jsc.toJSTime(stat.mtime().sec, stat.mtime().nsec);
                },
                else => {},
            }
        }
    }

    static fn windowSize(current: Blob.SizeType, available: Blob.SizeType): Blob.SizeType {
        return if (current == Blob.max_size) available else @min(current, available);
    }

    fn resolveSize(*_) {
        if (store := _.store) {
            if (store.data == .bytes) {
                const offset = _.offset;
                const store_size = store.size();
                if (store_size != Blob.max_size) {
                    _.offset = @min(store_size, offset);
                    const available = store_size - _.offset;
                    _.size = Blob.windowSize(_.size, available);
                }
                return;
            } else if (store.data == .file) {
                if (store.data.file.seekable == null || _.size == Blob.max_size) {
                    resolveFileStat(store);
                }

                if (store.data.file.seekable != null && store.data.file.max_size != Blob.max_size) {
                    if (_.offset == 0 && _.size == Blob.max_size) {
                        return;
                    }
                    const store_size = store.data.file.max_size;
                    const offset = _.offset;

                    _.offset = @min(store_size, offset);
                    const available = store_size - _.offset;
                    _.size = Blob.windowSize(_.size, available);
                    return;
                }

                if (store.data.file.seekable == null || !store.data.file.seekable.?) {
                    return;
                }
            }

            _.size = 0;
        } else {
            _.size = 0;
        }
    }

    fn detach(*_) {
        if (store := _.store) {
            store.deref();
            _.store = null;
        }
    }

    fn releaseInternal(*_) {
        _.detach();
        if (_.content_type_allocated && _.content_type.len > 0) {
            unsafe { default_allocator.free(_.content_type); }
            _.content_type = "";
            _.content_type_allocated = false;
        }
        _.name.deref();
    }

    fn deinit(*_) {
        _.releaseInternal();
    }

    fn dupe(): Blob {
        if (store := _.store) {
            * = store.ref();
        }
        const content_type = if (_.content_type_allocated)
            bun.handleOom(unsafe { default_allocator.dupe(u8, _.content_type) })
        else
            _.content_type;
        return Blob{
            reported_estimated_size: _.reported_estimated_size,
            size: _.size,
            offset: _.offset,
            store: _.store,
            content_type: content_type,
            content_type_allocated: _.content_type_allocated,
            content_type_was_set: _.content_type_was_set,
            charset: _.charset,
            is_jsdom_file: _.is_jsdom_file,
            decoded_content_encoding: _.decoded_content_encoding,
            ref_count: .init(0),
            globalThis: _.globalThis,
            last_modified: _.last_modified,
            name: _.name.dupeRef(),
        };
    }

    fn dupeWithContentType(preserve_type: bool): Blob {
        if (store := _.store) {
            * = store.ref();
        }
        const content_type = if (preserve_type)
            (if (_.content_type_allocated) bun.handleOom(unsafe { default_allocator.dupe(u8, _.content_type) }) else _.content_type)
        else
            "";
        return Blob{
            reported_estimated_size: _.reported_estimated_size,
            size: _.size,
            offset: _.offset,
            store: _.store,
            content_type: content_type,
            content_type_allocated: if (preserve_type) _.content_type_allocated else false,
            content_type_was_set: if (preserve_type) _.content_type_was_set else false,
            charset: _.charset,
            is_jsdom_file: _.is_jsdom_file,
            decoded_content_encoding: _.decoded_content_encoding,
            ref_count: .init(0),
            globalThis: _.globalThis,
            last_modified: _.last_modified,
            name: _.name.dupeRef(),
        };
    }

    static fn init(data: []u8, allocator: std.mem.Allocator, globalThis: *JSGlobalObject): Blob {
        const store = BlobStore.init(data, allocator);
        return Blob{
            size: @as(SizeType, @truncate(data.len)),
            store: store,
            globalThis: globalThis,
        };
    }

    static fn initWithStore(store: *BlobStore, globalThis: *JSGlobalObject): Blob {
        let blob = Blob{
            size: store.size(),
            store: store,
            content_type: if (store.data == .file) store.data.file.mime_type.value else "",
            globalThis: globalThis,
        };
        blob.calculateEstimatedByteSize();
        return blob;
    }

    static fn constructBunFile(globalObject: *JSGlobalObject, callframe: *CallFrame): JSError!JSValue {
        const vm = globalObject.bunVM();
        const arguments = callframe.arguments_old(2).slice();
        let args = CallFrame.ArgumentsSlice.init(vm, arguments);
        const _guard_args = DeinitGuard<CallFrame.ArgumentsSlice>{ ptr: &args };

        const path_opt = jsc.Node.PathOrFileDescriptor.fromJS(globalObject, &args, default_allocator)?;
        if (path_opt == null) {
            return globalObject.throwInvalidArguments("Expected file path string or file descriptor", .{});
        }
        let path = path_opt.?;
        const options: JSValue? = if (arguments.len >= 2) arguments[1] else null;

        if (path == .path) {
            if (strings.hasPrefixComptime(path.path.slice(), "s3://")) {
                return jsc.WebCore.S3File.constructInternalJS(globalObject, path.path, options);
            }
        }
        const _guard_path = DeinitUnprotectGuard<jsc.Node.PathOrFileDescriptor>{ ptr: &path };

        let blob = Blob.findOrCreateFileFromPath(&path, globalObject, false);
        errdefer blob.deinit();

        if (opts := options) {
            if (opts.isObject()) {
                if (file_type := opts.getTruthy(globalObject, "type")?) {
                    if (file_type.isString()) {
                        let str = file_type.toSlice(globalObject, default_allocator)?;
                        const _guard_str = DeinitGuard<ZigString.Slice>{ ptr: &str };
                        const slice = str.slice();
                        if (isValidBlobType(slice)) {
                            if (blob.content_type_allocated) {
                                unsafe { bun.default_allocator.free(blob.content_type); }
                                blob.content_type_allocated = false;
                            }
                            blob.content_type_was_set = true;
                            if (slice.len > 0) {
                                if (mime := internBlobMimeType(vm, slice)) {
                                    blob.content_type = mime;
                                } else {
                                    const buf = bun.handleOom(unsafe { default_allocator.alloc(u8, slice.len) });
                                    blob.content_type = strings.copyLowercase(slice, buf);
                                    blob.content_type_allocated = true;
                                }
                            } else {
                                blob.content_type = "";
                            }
                        }
                    }
                }
                if (last_modified := opts.getTruthy(globalObject, "lastModified")?) {
                    blob.last_modified = last_modified.coerce(f64, globalObject)?;
                }
            }
        }

        const ptr_ = Blob.new(blob);
        return ptr_.toJS(globalObject);
    }

    static fn initEmpty(globalThis: *JSGlobalObject): Blob {
        return Blob{
            size: 0,
            store: null,
            globalThis: globalThis,
        };
    }

    static fn fromDOMFormData(globalThis: *JSGlobalObject, allocator: std.mem.Allocator, form_data: *DOMFormData): Blob {
        return Blob.fromDOMFormDataImpl(globalThis, allocator, form_data, false);
    }

    static fn fromDOMFormDataWithTypeError(globalThis: *JSGlobalObject, allocator: std.mem.Allocator, form_data: *DOMFormData): Blob {
        return Blob.fromDOMFormDataImpl(globalThis, allocator, form_data, true);
    }

    static fn fromDOMFormDataImpl(globalThis: *JSGlobalObject, allocator: std.mem.Allocator, form_data: *DOMFormData, use_type_error: bool): Blob {
        let arena_alloc = bun.ArenaAllocator.init(allocator);
        const _guard_arena = DeinitGuard<bun.ArenaAllocator>{ ptr: &arena_alloc };
        let stack_allocator = std.heap.stackFallback(1024, arena_alloc.allocator());
        const stack_mem_all = stack_allocator.get();

        let hex_buf: [70]u8 = undefined;
        const boundary = brk: {
            let random = globalThis.bunVM().rareData().nextUUID().bytes;
            break :brk std.fmt.bufPrint(&hex_buf, "----WebKitFormBoundary{x}", .{&random}) catch unreachable;
        };

        let context = FormDataContext{
            allocator: allocator,
            joiner: .{ .allocator = stack_mem_all },
            boundary: boundary,
            use_type_error: use_type_error,
            globalThis: globalThis,
        };

        form_data.forEach(FormDataContext, &context, FormDataContext.onEntry);
        if (context.failed) {
            context.joiner.deinit();
            return Blob.initEmpty(globalThis);
        }

        context.joiner.pushStatic("--");
        context.joiner.pushStatic(boundary);
        context.joiner.pushStatic("--\r\n");

        const store = BlobStore.init(bun.handleOom(context.joiner.done(allocator)), allocator);
        let blob = Blob.initWithStore(store, globalThis);
        blob.content_type = std.fmt.allocPrint(bun.default_allocator, "multipart/form-data; boundary={s}", .{boundary}) catch e => bun.handleOom(e);
        blob.content_type_allocated = true;
        blob.content_type_was_set = true;
        return blob;
    }

    static fn fromURLSearchParams(globalThis: *JSGlobalObject, allocator: std.mem.Allocator, search_params: *URLSearchParams): Blob {
        let converter = URLSearchParamsConverter{
            allocator: allocator,
            globalThis: globalThis,
        };
        search_params.toString(URLSearchParamsConverter, &converter, URLSearchParamsConverter.convert);
        const url_store = BlobStore.init(converter.buf, allocator);
        url_store.mime_type = MimeType.Compact.from(.@"application/x-www-form-urlencoded").toMimeType();

        let blob = Blob.initWithStore(url_store, globalThis);
        blob.content_type = url_store.mime_type.value;
        blob.content_type_was_set = true;
        return blob;
    }

    static fn findOrCreateFileFromPath(path_or_fd: *jsc.Node.PathOrFileDescriptor, globalThis: *JSGlobalObject, comptime check_s3: bool): Blob {
        let vm = globalThis.bunVM();
        const allocator = default_allocator;
        if (check_s3) {
            if (path_or_fd.* == .path) {
                if (strings.startsWith(path_or_fd.path.slice(), "s3://")) {
                    const credentials = globalThis.bunVM().transpiler.env.getS3Credentials();
                    const copy = path_or_fd.*;
                    path_or_fd.* = .{ .path = .{ .string = bun.PathString.empty } };
                    return Blob.initWithStore(bun.handleOom(BlobStore.initS3(copy.path, null, credentials, allocator)), globalThis);
                }
            }
        }

        const path: jsc.Node.PathOrFileDescriptor = brk: {
            if (path_or_fd.* == .path) {
                let s = path_or_fd.path.slice();

                if (Environment.isWindows && bun.strings.eqlComptime(s, "/dev/null")) {
                    path_or_fd.deinit();
                    path_or_fd.* = .{
                        .path = .{
                            .string = bun.PathString.init(bun.handleOom(unsafe { allocator.dupe(u8, "\\\\.\\NUL") })),
                        },
                    };
                    s = path_or_fd.path.slice();
                }

                if (graph := vm.standalone_module_graph) {
                    if (file := graph.find(s)) {
                        const _guard_pofd = PathOrFdResetGuard{ ptr: path_or_fd };

                        return file.blob(globalThis).dupe();
                    }
                }

                path_or_fd.toThreadSafe();
                const copy = path_or_fd.*;
                path_or_fd.* = .{ .path = .{ .string = bun.PathString.empty } };
                break :brk copy;
            } else {
                if (tag := path_or_fd.fd.stdioTag()) {
                    const store: *BlobStore = switch (tag) {
                        .std_in => vm.rareData().stdin(),
                        .std_err => vm.rareData().stderr(),
                        .std_out => vm.rareData().stdout(),
                    };
                    store.ref();
                    return Blob.initWithStore(store, globalThis);
                }
                break :brk path_or_fd.*;
            }
        };

        return Blob.initWithStore(bun.handleOom(BlobStore.initFile(path, null, allocator)), globalThis);
    }

    fn toJS(*_, globalThis: *JSGlobalObject): JSValue {
        _.calculateEstimatedByteSize();
        if (_.isS3()) {
            return jsc.WebCore.S3File.toJSUnchecked(globalThis, _);
        }
        return jsc.Codegen.JSBlob.toJSUnchecked(globalThis, _);
    }

    fn estimatedSize(*_): usize {
        return _.reported_estimated_size;
    }

    fn finalize(*_) {
        _.deinit();
        bun.destroy(_);
    }

    static fn constructor(globalThis: *JSGlobalObject, callframe: *CallFrame): JSError!*Blob {
        const allocator = default_allocator;
        let blob: Blob = undefined;
        let arguments = callframe.arguments_old(2);
        const args = arguments.slice();

        switch (args.len) {
            0 => {
                let empty: [0]u8 = undefined;
                blob = Blob.init(empty[0..0], allocator, globalThis);
            },
            else => {
                blob = Blob.get(globalThis, args[0], false, true)?;
                errdefer blob.deinit();

                if (args.len > 1) {
                    const options = args[1];
                    if (options.isObject()) {
                        // type, the ASCII-encoded string in lower case
                        // representing the media type of the Blob.
                        if (content_type := options.get(globalThis, "type")?) {
                            inner: {
                                if (content_type.isString()) {
                                    let content_type_str = content_type.toSlice(globalThis, default_allocator)?;
                                    const _guard_ct = DeinitGuard<ZigString.Slice>{ ptr: &content_type_str };
                                    const slice = content_type_str.slice();
                                    if (!isValidBlobType(slice)) {
                                        break :inner;
                                    }
                                    if (blob.content_type_allocated) {
                                        unsafe { bun.default_allocator.free(blob.content_type); }
                                        blob.content_type_allocated = false;
                                    }
                                    blob.content_type_was_set = true;

                                    if (slice.len > 0) {
                                        if (mime := internBlobMimeType(globalThis.bunVM(), slice)) {
                                            blob.content_type = mime;
                                        } else {
                                            const content_type_buf = bun.handleOom(unsafe { allocator.alloc(u8, slice.len) });
                                            blob.content_type = strings.copyLowercase(slice, content_type_buf);
                                            blob.content_type_allocated = true;
                                        }
                                    } else {
                                        blob.content_type = "";
                                    }
                                }
                            }
                        }
                    }
                }

                if (blob.content_type.len == 0) {
                    blob.content_type = "";
                    blob.content_type_was_set = false;
                }
            },
        }

        blob.calculateEstimatedByteSize();
        return Blob.new(blob);
    }

    fn getArrayBuffer(*_, globalThis: *JSGlobalObject, _: *CallFrame): JSError!JSValue {
        if (_.needsToReadFile()) {
            return _.doReadFile(toArrayBufferWithBytes, globalThis);
        }
        if (_.isS3()) {
            return _.doReadFromS3(toArrayBufferWithBytes, globalThis);
        }
        return JSPromise.resolvedPromiseValue(globalThis, jsc.ArrayBuffer.create(globalThis, _.sharedView(), .ArrayBuffer)?);
    }

    static fn lifetimeWrap(comptime Fn: auto, comptime lifetime: webcore.Lifetime): *const fn (*Blob, *JSGlobalObject): JSValue {
        return &struct {
            static fn wrap(blob: *Blob, globalObject: *JSGlobalObject): JSValue {
                return jsc.toJSHostCall(globalObject, @src(), Fn, .{ blob, globalObject, lifetime });
            }
        }.wrap;
    }

    fn getBytes(*_, globalThis: *JSGlobalObject, _: *CallFrame): JSError!JSValue {
        if (store := _.store) {
            store.ref();
        }
        const _guard_store = OptDerefGuard<BlobStore>{ ptr: _.store };
        return JSPromise.wrap(globalThis, lifetimeWrap(toUint8Array, .clone), .{ _, globalThis });
    }

    fn doUnlink(*_, globalThis: *JSGlobalObject, callframe: *CallFrame): JSError!JSValue {
        const arguments = callframe.arguments_old(1).slice();
        let args = CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments);
        const _guard_args = DeinitGuard<CallFrame.ArgumentsSlice>{ ptr: &args };

        validateWritableBlob(globalThis, _)?;

        const store = _.store.?;
        if (store.data == .s3) {
            const s3 = &store.data.s3;
            return s3.unlink(store, globalThis, args.nextEat())?;
        } else if (store.data == .file) {
            const file = store.data.file;
            return file.unlink(globalThis);
        } else {
            unreachable;
        }
    }

    fn getExistsSync(*_): JSValue {
        if (_.size == Blob.max_size) {
            _.resolveSize();
        }
        if (_.store == null) return .true;
        const store = _.store.?;
        if (store.data == .bytes) {
            return .true;
        }
        if (store.data == .file && store.data.file.seekable == null) {
            resolveFileStat(store);
        }
        return JSValue.jsBoolean(
            bun.isRegularFile(store.data.file.mode) || bun.sys.S.ISFIFO(store.data.file.mode),
        );
    }

    fn getExists(*_, globalThis: *JSGlobalObject, _: *CallFrame): JSError!JSValue {
        if (_.isS3()) {
            return jsc.WebCore.S3File.S3BlobStatTask.exists(globalThis, _);
        }
        return JSPromise.resolvedPromiseValue(globalThis, _.getExistsSync());
    }

    fn getFormData(*_, globalThis: *JSGlobalObject, _: *CallFrame): JSError!JSValue {
        if (store := _.store) {
            store.ref();
        }
        const _guard_store = OptDerefGuard<BlobStore>{ ptr: _.store };
        return JSPromise.wrap(globalThis, lifetimeWrap(toFormData, .temporary), .{ _, globalThis });
    }

    static fn toFormDataWithBytes(blob: *Blob, global: *JSGlobalObject, buf: []u8, comptime lifetime: webcore.Lifetime): JSValue {
        const _guard_buf = FreeGuard<u8>{ alloc: default_allocator, slice: if (comptime lifetime == .temporary) buf else null };
        const encoder = blob.getFormDataEncoding() ?? return ZigString.init("Invalid encoding").toErrorInstance(global);
        defer encoder.deinit();

        return bun.FormData.toJS(global, buf, encoder.encoding) catch e => {
            if (e == error.JSError) {
                if (exc := global.tryTakeException()) {
                    return exc.toError() ?? exc;
                }
            }
            return global.createErrorInstance("FormData encoding failed: {s}", .{@errorName(e)});
        };
    }

    static fn toFormData(blob: *Blob, global: *JSGlobalObject, comptime lifetime: webcore.Lifetime): JSValue ! bun.JSTerminated {
        if (blob.needsToReadFile()) {
            return blob.doReadFile(toFormDataWithBytes, global);
        }
        if (blob.isS3()) {
            return blob.doReadFromS3(toFormDataWithBytes, global);
        }

        const view_ = blob.sharedView();
        if (view_.len == 0) {
            return jsc.DOMFormData.create(global);
        }

        return toFormDataWithBytes(blob, global, unsafe { @constCast(view_) }, if (comptime lifetime == .temporary) .clone else lifetime);
    }

    fn doImage(*_, global: *JSGlobalObject, cf: *CallFrame): JSError!JSValue {
        return Image.fromBlobJS(global, cf.this(), cf.argument(0));
    }

    fn isDetached(): bool {
        return _.store == null;
    }

    static fn create(bytes_: []const u8, allocator_: std.mem.Allocator, globalThis: *JSGlobalObject, was_string: bool): Blob {
        return bun.handleOom(Blob.tryCreate(bytes_, allocator_, globalThis, was_string));
    }

    fn takeOwnership(*_): Blob {
        let result = _.*;
        _.* = undefined;
        result.ref_count = .init(0);
        return result;
    }

    fn doReadFromS3(*_, comptime Function: auto, global: *JSGlobalObject): JSValue ! bun.JSTerminated {
        debug("doReadFromS3", .{});
        const WrappedFn = S3WrappedFn(Function);
        return S3BlobDownloadTask.init(global, _, WrappedFn.wrapped);
    }

    fn doReadFile(*_, comptime Function: auto, global: *JSGlobalObject): JSValue {
        const Handler = read_file_mod.NewReadFileHandler(Function);
        let handler = bun.new(Handler, .{
            .context = _.dupe(),
            .globalThis = global,
        });

        if (Environment.isWindows) {
            let promise = JSPromise.create(global);
            const promise_value = promise.toJS();
            promise_value.ensureStillAlive();
            handler.promise.strong.set(global, promise_value);
            read_file_mod.ReadFileUV.start(handler.globalThis.bunVM().eventLoop(), _.store.?, _.offset, _.size, Handler, handler);
            return promise_value;
        }

        let file_read = read_file_mod.ReadFile.create(
            default_allocator,
            _.store.?,
            _.offset,
            _.size,
            @TypeOf(handler),
            handler,
            Handler.run,
        ) catch e => bun.handleOom(e);
        file_read.context_id = unsafe { Bun__currentModuleGraphContextId(global) };
        let read_file_task = read_file_mod.ReadFileTask.createOnJSThread(default_allocator, global, file_read);

        let promise = JSPromise.create(global);
        const promise_value = promise.toJS();
        promise_value.ensureStillAlive();
        handler.promise.strong.set(global, promise_value);

        read_file_task.schedule();
        return promise_value;
    }

    static fn cloneUTF16LE(buf: []const u8): String {
        if (unsafe { @intFromPtr(buf.ptr) } % @alignOf(u16) == 0) {
            return String.cloneUTF16(bun.reinterpretSlice(u16, buf));
        }
        const u16_len = buf.len / 2;
        if (u16_len == 0) {
            return String.empty;
        }
        const aligned_buf = bun.handleOom(unsafe { default_allocator.alloc(u16, u16_len) });
        const _guard_aligned = FreeGuard<u16>{ alloc: default_allocator, slice: aligned_buf };
        @memcpy(std.mem.sliceAsBytes(aligned_buf), buf[0 .. u16_len * 2]);
        return String.cloneUTF16(aligned_buf);
    }

    static fn toStringWithBytes(blob: *Blob, global: *JSGlobalObject, raw_bytes: []const u8, comptime lifetime: webcore.Lifetime): JSError!JSValue {
        const bom_split = strings.BOM.detectAndSplit(raw_bytes);
        const bom = bom_split[0];
        const buf = bom_split[1];

        if (buf.len == 0) {
            if (lifetime == .temporary) unsafe { default_allocator.free(raw_bytes); }
            return ZigString.Empty.toJS(global);
        }

        if (bom == .utf16_le) {
            const _guard_raw = FreeGuard<u8>{ alloc: default_allocator, slice: if (lifetime == .temporary) raw_bytes else null };
            let out = cloneUTF16LE(buf);
            const _guard_out = DerefGuard<String>{ ptr: &out };
            return out.toJS(global);
        }

        const blob_ascii: bool? = switch (blob.charset) {
            .all_ascii => true,
            .non_ascii => false,
            .unknown => null,
        };
        const could_be_all_ascii = blob_ascii ?? blob.store.?.is_all_ascii;

        if (could_be_all_ascii == null || !could_be_all_ascii.?) {
            if (external := strings.toUTF16Alloc(default_allocator, buf, false, false) catch return global.throwOutOfMemory()) {
                if (lifetime != .temporary) blob.charset = .fromBool(false);
                if (lifetime == .transfer) blob.detach();
                if (lifetime == .temporary) unsafe { default_allocator.free(raw_bytes); }
                let bun_str = webcore.encoding.createFromUTF16NarrowingLatin1(external);
                return bun_str.transferToJS(global);
            }
            if (lifetime != .temporary) blob.charset = .fromBool(true);
        }

        switch (comptime lifetime) {
            .clone, .share => {
                if (blob.store.?.data != .bytes) {
                    let out = String.cloneLatin1(buf);
                    const _guard_out = DerefGuard<String>{ ptr: &out };
                    return out.toJS(global);
                }
                blob.store.?.ref();
                return ZigString.init(buf).external(global, blob.store.?, BlobStore.external);
            },
            .transfer => {
                const store = blob.store.?;
                bun.assert(store.data == .bytes);
                blob.transfer();
                return ZigString.init(buf).external(global, store, BlobStore.external);
            },
            .temporary => {
                if (buf.len != raw_bytes.len) {
                    const _guard_raw = FreeGuard<u8>{ alloc: default_allocator, slice: raw_bytes };
                    let out = String.cloneLatin1(buf);
                    const _guard_out = DerefGuard<String>{ ptr: &out };
                    return out.toJS(global);
                }
                return ZigString.init(buf).toExternalValue(global);
            },
        }
    }

    static fn toJSONWithBytes(blob: *Blob, global: *JSGlobalObject, raw_bytes: []const u8, comptime lifetime: webcore.Lifetime): JSError!JSValue {
        const bom_split = strings.BOM.detectAndSplit(raw_bytes);
        const bom = bom_split[0];
        const buf = bom_split[1];

        if (buf.len == 0) {
            if (lifetime == .temporary) unsafe { default_allocator.free(raw_bytes); }
            return global.createSyntaxErrorInstance("Unexpected end of JSON input", .{});
        }

        if (bom == .utf16_le) {
            const _guard_raw = FreeGuard<u8>{ alloc: default_allocator, slice: if (lifetime == .temporary) raw_bytes else null };
            const _guard_blob = CondDetachGuard<Blob>{ ptr: if (lifetime == .transfer) blob else null };
            let out = cloneUTF16LE(buf);
            const _guard_out = DerefGuard<String>{ ptr: &out };
            return out.toJSByParseJSON(global);
        }

        const blob_ascii: bool? = switch (blob.charset) {
            .all_ascii => true,
            .non_ascii => false,
            .unknown => null,
        };
        const could_be_all_ascii = blob_ascii ?? blob.store.?.is_all_ascii;
        const _guard_raw = FreeGuard<u8>{ alloc: default_allocator, slice: if (comptime lifetime == .temporary) raw_bytes else null };

        if (could_be_all_ascii == null || !could_be_all_ascii.?) {
            let stack_fallback = std.heap.stackFallback(4096, default_allocator);
            const allocator = stack_fallback.get();
            if (external := strings.toUTF16Alloc(allocator, buf, false, false) catch null) {
                if (comptime lifetime != .temporary) blob.charset = .fromBool(false);
                const result = ZigString.initUTF16(external).toJSONObject(global);
                unsafe { allocator.free(external); }
                return result;
            }
            if (comptime lifetime != .temporary) blob.charset = .fromBool(true);
        }

        return ZigString.init(buf).toJSONObject(global);
    }

    static fn toArrayBufferWithBytes(blob: *Blob, global: *JSGlobalObject, buf: []u8, comptime lifetime: webcore.Lifetime): JSError!JSValue {
        return toArrayBufferViewWithBytes(blob, global, buf, lifetime, .ArrayBuffer);
    }

    static fn toUint8ArrayWithBytes(blob: *Blob, global: *JSGlobalObject, buf: []u8, comptime lifetime: webcore.Lifetime): JSError!JSValue {
        return toArrayBufferViewWithBytes(blob, global, buf, lifetime, .Uint8Array);
    }

    static fn toArrayBufferViewWithBytes(blob: *Blob, global: *JSGlobalObject, buf: []u8, comptime lifetime: webcore.Lifetime, comptime TypedArrayView: JSValue.JSType): JSError!JSValue {
        switch (comptime lifetime) {
            .clone => {
                if (TypedArrayView != .ArrayBuffer && buf.len > jsc.VirtualMachine.synthetic_allocation_limit) {
                    blob.detach();
                    return global.throwOutOfMemory();
                }
                return jsc.ArrayBuffer.create(global, buf, TypedArrayView);
            },
            .share => {
                if (buf.len > jsc.VirtualMachine.synthetic_allocation_limit && TypedArrayView != .ArrayBuffer) {
                    return global.throwOutOfMemory();
                }
                blob.store.?.ref();
                let ab = jsc.ArrayBuffer.fromBytes(buf, TypedArrayView);
                return ab.toJSWithContext(
                    global,
                    blob.store.?,
                    jsc.array_buffer.BlobArrayBuffer_deallocator,
                );
            },
            .transfer => {
                if (buf.len > jsc.VirtualMachine.synthetic_allocation_limit && TypedArrayView != .ArrayBuffer) {
                    blob.detach();
                    return global.throwOutOfMemory();
                }
                const store = blob.store.?;
                if (!store.hasOneRef()) {
                    defer blob.detach();
                    return jsc.ArrayBuffer.create(global, buf, TypedArrayView);
                }
                blob.transfer();
                let ab = jsc.ArrayBuffer.fromBytes(buf, TypedArrayView);
                return ab.toJSWithContext(
                    global,
                    store,
                    jsc.array_buffer.BlobArrayBuffer_deallocator,
                );
            },
            .temporary => {
                if (buf.len > jsc.VirtualMachine.synthetic_allocation_limit && TypedArrayView != .ArrayBuffer) {
                    unsafe { default_allocator.free(buf); }
                    return global.throwOutOfMemory();
                }
                let ab = jsc.ArrayBuffer.fromBytes(buf, TypedArrayView);
                return ab.toJS(global);
            },
        }
    }

    fn toString(*_, global: *JSGlobalObject, comptime lifetime: webcore.Lifetime): JSError!JSValue {
        if (_.needsToReadFile()) {
            return _.doReadFile(toStringWithBytes, global);
        }
        if (_.isS3()) {
            return _.doReadFromS3(toStringWithBytes, global);
        }
        const view = _.sharedView();
        if (view.len == 0) {
            return ZigString.Empty.toJS(global);
        }
        return toStringWithBytes(_, global, view, lifetime);
    }

    fn toJSON(*_, global: *JSGlobalObject, comptime lifetime: webcore.Lifetime): JSError!JSValue {
        if (_.needsToReadFile()) {
            return _.doReadFile(toJSONWithBytes, global);
        }
        if (_.isS3()) {
            return _.doReadFromS3(toJSONWithBytes, global);
        }
        return toJSONWithBytes(_, global, _.sharedView(), lifetime);
    }

    fn toUint8Array(*_, global: *JSGlobalObject, comptime lifetime: webcore.Lifetime): JSError!JSValue {
        return _.toArrayBufferView(global, lifetime, .Uint8Array);
    }

    fn toArrayBufferView(*_, global: *JSGlobalObject, comptime lifetime: webcore.Lifetime, comptime TypedArrayView: JSValue.JSType): JSError!JSValue {
        const WithBytesFn = comptime if (TypedArrayView == .Uint8Array)
            toUint8ArrayWithBytes
        else
            toArrayBufferWithBytes;
        if (_.needsToReadFile()) {
            return _.doReadFile(WithBytesFn, global);
        }
        if (_.isS3()) {
            return _.doReadFromS3(WithBytesFn, global);
        }
        const view = _.sharedView();
        if (view.len == 0) {
            return jsc.ArrayBuffer.create(global, "", TypedArrayView);
        }
        return toArrayBufferViewWithBytes(_, global, unsafe { @constCast(view) }, lifetime, TypedArrayView);
    }

    fn getFileName(): ([]const u8)? {
        if (store := _.store) {
            if (store.data == .file) {
                if (store.data.file.pathlike == .path) {
                    return store.data.file.pathlike.path.slice();
                }
            } else if (store.data == .bytes) {
                if (store.data.bytes.stored_name.slice().len > 0) {
                    return store.data.bytes.stored_name.slice();
                }
            } else if (store.data == .s3) {
                return store.data.s3.path();
            }
        }
        return null;
    }

    fn getMimeTypeOrContentType(): bun.http.MimeType? {
        if (_.content_type_was_set) {
            return bun.http.MimeType.init(_.content_type, null, null);
        }
        if (store := _.store) {
            return store.mime_type;
        }
        return null;
    }

    fn getLoader(jsc_vm: *VirtualMachine): bun.options.Loader? {
        if (filename := _.getFileName()) {
            const current_path = bun.fs.Path.init(filename);
            return current_path.loader(&jsc_vm.transpiler.options.loaders) ?? .tsx;
        } else if (mime_type := _.getMimeTypeOrContentType()) {
            return .fromMimeType(mime_type);
        } else {
            return .tsx;
        }
    }

    fn needsToReadFile(): bool {
        if (store := _.store) {
            return store.data == .file;
        }
        return false;
    }

    fn getJSON(*_, globalThis: *JSGlobalObject, _: *CallFrame): JSError!JSValue {
        if (store := _.store) {
            store.ref();
        }
        const _guard_store = OptDerefGuard<BlobStore>{ ptr: _.store };
        return JSPromise.wrap(globalThis, lifetimeWrap(toJSON, .share), .{ _, globalThis });
    }

    fn getLastModified(*_, _: *JSGlobalObject): JSValue {
        if (store := _.store) {
            if (store.data == .file) {
                // last_modified can be already set during read.
                if (store.data.file.last_modified == jsc.init_timestamp && !_.isS3()) {
                    resolveFileLastModified(store);
                }
                return JSValue.jsNumber(store.data.file.last_modified);
            }
        }

        if (_.is_jsdom_file) {
            const lm = _.last_modified;
            return JSValue.jsNumber(if (std.math.isNan(lm)) std.math.nan(f64) else lm);
        }

        return JSValue.jsNumber(jsc.init_timestamp);
    }

    fn getNameString(*_): String? {
        if (_.name.tag != .Dead) return _.name;

        if (path := _.getFileName()) {
            _.name = String.cloneUTF8(path);
            return _.name;
        }

        return null;
    }

    fn getName(*_, _: JSValue, globalThis: *JSGlobalObject): JSError!JSValue {
        if (name := _.getNameString()) {
            return name.toJS(globalThis);
        }
        return JSValue.js_undefined;
    }

    fn setName(*_, jsThis: JSValue, globalThis: *JSGlobalObject, value: JSValue): JSError!void {
        if (value.isEmptyOrUndefinedOrNull()) {
            _.name.deref();
            _.name = String.dead;
            js.nameSetCached(jsThis, globalThis, value);
            return;
        }
        if (value.isString()) {
            let old_name = _.name;
            const _guard_old_name = DerefGuard<String>{ ptr: &old_name };
            _.name = value.toBunString(globalThis)?;
            js.nameSetCached(jsThis, globalThis, value);
        }
    }

    fn getSize(*_, _: *JSGlobalObject): JSValue {
        if (_.isS3() && _.size == Blob.max_size) {
            return JSValue.jsNumber(std.math.nan(f64));
        }
        if (store := _.store) {
            if (store.data == .file) {
                if (_.size == Blob.max_size || store.data.file.seekable == null) {
                    resolveFileStat(store);
                }
                if (store.data.file.seekable != null && store.data.file.max_size != Blob.max_size) {
                    const store_size = store.data.file.max_size;
                    const clamped_offset = @min(store_size, _.offset);
                    const available = store_size - clamped_offset;
                    const resolved_size = Blob.windowSize(_.size, available);
                    _.observed_size = resolved_size;
                    return JSValue.jsNumber(resolved_size);
                }
                if ((store.data.file.seekable ?? false) && store.data.file.max_size == Blob.max_size) {
                    return JSValue.jsNumber(0);
                }
                if (store.data.file.seekable == null) {
                    return JSValue.jsNumber(0);
                }
                return .jsNumber(std.math.inf(f64));
            }
        }
        if (_.size == Blob.max_size && _.store != null) {
            return .jsNumber(std.math.inf(f64));
        }
        return JSValue.jsNumber(_.size);
    }

    fn getSlice(*_, globalThis: *JSGlobalObject, callframe: *CallFrame): JSError!JSValue {
        const allocator = default_allocator;
        let arguments_ = callframe.arguments_old(3);
        let args = unsafe { arguments_.ptr[0..arguments_.len] };

        if (_.size == 0) {
            const empty = Blob.initEmpty(globalThis);
            let slice_blob = Blob.new(empty);
            return slice_blob.toJS(globalThis);
        }

        let current_size: SizeType = _.size;
        if (_.observed_size != Blob.max_size) {
            current_size = Blob.windowSize(current_size, _.observed_size);
        }

        unsafe {
            if (args.ptr[0].isString()) {
                args.ptr[2] = args.ptr[0];
                args.ptr[1] = .zero;
                args.ptr[0] = .zero;
                args.len = 3;
            } else if (args.ptr[1].isString()) {
                args.ptr[2] = args.ptr[1];
                args.ptr[1] = .zero;
                args.len = 3;
            }
        }

        let args_iter = CallFrame.ArgumentsSlice.init(globalThis.bunVM(), args);
        const start_arg = args_iter.nextEat();
        const end_arg = args_iter.nextEat();
        const content_type_arg = args_iter.nextEat();

        const start_is_num = start_arg != null && start_arg.?.isNumber();
        const end_is_num = end_arg != null && end_arg.?.isNumber();
        const start_val: i64 = if (start_is_num) start_arg.?.toInt64() else 0;
        const end_val: i64 = if (end_is_num) end_arg.?.toInt64() else 0;

        if ((start_is_num && start_val < 0) || (end_is_num && end_val < 0)) {
            if (current_size == Blob.max_size) {
                if (store := _.store) {
                    if (store.data == .file) {
                        resolveFileStat(store);
                        if (store.data.file.max_size != Blob.max_size) {
                            const clamped_offset = @min(store.data.file.max_size, _.offset);
                            const available = store.data.file.max_size - clamped_offset;
                            current_size = Blob.windowSize(current_size, available);
                        }
                    }
                }
            }
        }

        const max_i64: i64 = std.math.maxInt(i64);
        const size_i64: i64 = @as(i64, @intCast(current_size));

        let relativeStart: i64 = 0;
        let relativeEnd: i64 = size_i64;

        if (start_is_num) {
            if (start_val < 0) {
                relativeStart = @max(start_val +| size_i64, 0);
            } else {
                relativeStart = @min(start_val, size_i64);
            }
        }

        if (end_is_num) {
            if (end_val < 0) {
                relativeEnd = @max(end_val +| size_i64, 0);
            } else {
                relativeEnd = @min(end_val, size_i64);
            }
        }

        let content_type: []const u8 = "";
        let content_type_was_allocated = false;
        if (content_type_ := content_type_arg) {
            if (content_type_.isString()) {
                let zig_str = content_type_.getZigString(globalThis)?;
                let slicer = zig_str.toSlice(default_allocator);
                const _guard_slicer = DeinitGuard<ZigString.Slice>{ ptr: &slicer };
                const s = slicer.slice();
                if (isValidBlobType(s)) {
                    if (s.len > 0) {
                        content_type_was_allocated = true;
                        const content_type_buf = bun.handleOom(unsafe { allocator.alloc(u8, s.len) });
                        content_type = strings.copyLowercase(s, content_type_buf);
                    }
                }
            }
        }

        return _.getSliceFrom(globalThis, relativeStart, relativeEnd, content_type, content_type_was_allocated);
    }

    fn getStat(*_, globalThis: *JSGlobalObject, callframe: *CallFrame): JSError!JSValue {
        if (_.store == null) {
            return JSValue.js_undefined;
        }
        const store = _.store.?;
        if (store.data == .file) {
            const file = &store.data.file;
            if (file.pathlike == .path) {
                const path_like = file.pathlike.path;
                const encoded = if (path_like == .encoded_slice)
                    path_like.encoded_slice.toOwned(default_allocator)?
                else
                    ZigString.fromUTF8(path_like.slice()).toSliceClone(default_allocator)?;
                return bun.api.node.fs.Async.stat.create(globalThis, undefined, .{
                    .path = .{ .encoded_slice = encoded },
                }, globalThis.bunVM());
            } else {
                const fd = file.pathlike.fd;
                return bun.api.node.fs.Async.fstat.create(globalThis, undefined, .{ .fd = fd }, globalThis.bunVM());
            }
        } else if (store.data == .s3) {
            return jsc.WebCore.S3File.getStat(_, globalThis, callframe);
        } else {
            return JSValue.js_undefined;
        }
    }

    fn getStream(*_, globalThis: *JSGlobalObject, callframe: *CallFrame): JSError!JSValue {
        const this_value = callframe.this();
        if (cached := js.streamGetCached(this_value)) {
            return cached;
        }
        let recommended_chunk_size: SizeType = @as(SizeType, 0);
        const recommended_chunk_size_value = callframe.argument(0);
        if (!recommended_chunk_size_value.isUndefinedOrNull()) {
            if (!recommended_chunk_size_value.isNumber()) {
                return globalThis.throwInvalidArguments("chunkSize must be a number", .{});
            }

            recommended_chunk_size = @intCast(@max(0, @as(i52, @truncate(recommended_chunk_size_value.toInt64()))));
        }
        const stream = webcore.ReadableStream.fromBlobCopyRef(
            globalThis,
            _,
            recommended_chunk_size,
        )?;

        if (_.decoded_content_encoding != .identity) {
            if (rs := webcore.ReadableStream.fromJS(stream, globalThis) catch null) {
                rs.setDecodedContentEncoding(_.decoded_content_encoding);
            }
        }

        if (store := _.store) {
            switch (store.data) {
                .file f => switch (f.pathlike) {
                    .fd => {
                        js.streamSetCached(this_value, globalThis, stream);
                    },
                    else => {},
                },
                else => {},
            }
        }

        return stream;
    }

    static fn toStreamWithOffset(globalThis: *JSGlobalObject, callframe: *CallFrame): JSError!JSValue {
        const blob = callframe.this().as(Blob) ?? @panic("this is not a Blob");
        const args = callframe.arguments_old(1).slice();

        return webcore.ReadableStream.fromFileBlobWithOffset(
            globalThis,
            blob,
            @intCast(args[0].toInt64()),
        );
    }

    fn getText(*_, globalThis: *JSGlobalObject, _: *CallFrame): JSError!JSValue {
        if (store := _.store) {
            store.ref();
        }
        const _guard_store = OptDerefGuard<BlobStore>{ ptr: _.store };
        return JSPromise.wrap(globalThis, lifetimeWrap(toString, .clone), .{ _, globalThis });
    }

    fn getType(*_, globalThis: *JSGlobalObject): JSValue {
        if (_.content_type.len > 0) {
            return ZigString.init(_.content_type).toJS(globalThis);
        }
        return ZigString.Empty.toJS(globalThis);
    }

    fn doWrite(*_, globalThis: *JSGlobalObject, callframe: *CallFrame): JSError!JSValue {
        const arguments = callframe.arguments_old(3).slice();
        let args = CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments);
        const _guard_args = DeinitGuard<CallFrame.ArgumentsSlice>{ ptr: &args };

        validateWritableBlob(globalThis, _)?;

        const data_opt = args.nextEat();
        if (data_opt == null) {
            return globalThis.throwInvalidArguments("blob.write(pathOrFdOrBlob, blob) expects a Blob-y thing to write", .{});
        }
        const data = data_opt.?;
        if (data.isEmptyOrUndefinedOrNull()) {
            return globalThis.throwInvalidArguments("blob.write(pathOrFdOrBlob, blob) expects a Blob-y thing to write", .{});
        }
        let mkdirp_if_not_exists: bool? = null;
        const options = args.nextEat();
        if (options_object := options) {
            if (options_object.isObject()) {
                if (create_directory := options_object.getTruthy(globalThis, "createPath")?) {
                    if (!create_directory.isBoolean()) {
                        return globalThis.throwInvalidArgumentType("write", "options.createPath", "boolean");
                    }
                    mkdirp_if_not_exists = create_directory.toBoolean();
                }
                if (content_type := options_object.getTruthy(globalThis, "type")?) {
                    if (!content_type.isString()) {
                        return globalThis.throwInvalidArgumentType("write", "options.type", "string");
                    }
                    let content_type_str = content_type.toSlice(globalThis, default_allocator)?;
                    const _guard_ct = DeinitGuard<ZigString.Slice>{ ptr: &content_type_str };
                    const s = content_type_str.slice();
                    if (isValidBlobType(s)) {
                        if (_.content_type_allocated) {
                            unsafe { default_allocator.free(_.content_type); }
                            _.content_type_allocated = false;
                        }
                        _.content_type_was_set = true;

                        if (mime := globalThis.bunVM().mimeType(s)) {
                            _.content_type = mime.value;
                        } else {
                            const content_type_buf = bun.handleOom(unsafe { default_allocator.alloc(u8, s.len) });
                            _.content_type = strings.copyLowercase(s, content_type_buf);
                            _.content_type_allocated = true;
                        }
                    }
                }
            } else if (!options_object.isEmptyOrUndefinedOrNull()) {
                return globalThis.throwInvalidArgumentType("write", "options", "object");
            }
        }
        let blob_internal = PathOrBlob{ .blob = _.* };
        return writeFileInternal(globalThis, &blob_internal, data, .{ .mkdirp_if_not_exists = mkdirp_if_not_exists, .extra_options = options });
    }

    fn getWriter(*_, globalThis: *JSGlobalObject, callframe: *CallFrame): JSError!JSValue {
        const arguments_ = callframe.arguments_old(1);
        const arguments = arguments_.slice();

        if (arguments.len > 0 && !arguments[0].isEmptyOrUndefinedOrNull() && !arguments[0].isObject()) {
            return globalThis.throwInvalidArguments("options must be an object or undefined", .{});
        }

        validateWritableBlob(globalThis, _)?;

        const store = _.store.?;
        if (_.isS3()) {
            const s3 = &_.store.?.data.s3;
            const path = s3.path();
            const proxy_url = s3.getCredentials().getProxyUrl(globalThis.bunVM().transpiler.env);
            if (arguments.len > 0) {
                const options = arguments[0];
                if (options.isObject()) {
                    if (content_type := options.getTruthy(globalThis, "type")?) {
                        if (!content_type.isString()) {
                            return globalThis.throwInvalidArgumentType("write", "options.type", "string");
                        }
                        let content_type_str = content_type.toSlice(globalThis, default_allocator)?;
                        const _guard_ct = DeinitGuard<ZigString.Slice>{ ptr: &content_type_str };
                        const slice = content_type_str.slice();
                        if (isValidBlobType(slice)) {
                            if (_.content_type_allocated) {
                                unsafe { default_allocator.free(_.content_type); }
                                _.content_type_allocated = false;
                            }
                            _.content_type_was_set = true;

                            if (mime := globalThis.bunVM().mimeType(slice)) {
                                _.content_type = mime.value;
                            } else {
                                const content_type_buf = bun.handleOom(unsafe { default_allocator.alloc(u8, slice.len) });
                                _.content_type = strings.copyLowercase(slice, content_type_buf);
                                _.content_type_allocated = true;
                            }
                        }
                    }
                    let content_disposition_str: ZigString.Slice? = null;
                    const _guard_cd = OptSliceDeinitGuard<ZigString.Slice?>{ ptr: &content_disposition_str };
                    if (content_disposition := options.getTruthy(globalThis, "contentDisposition")?) {
                        if (!content_disposition.isString()) {
                            return globalThis.throwInvalidArgumentType("write", "options.contentDisposition", "string");
                        }
                        content_disposition_str = content_disposition.toSlice(globalThis, default_allocator)?;
                    }
                    let content_encoding_str: ZigString.Slice? = null;
                    const _guard_ce = OptSliceDeinitGuard<ZigString.Slice?>{ ptr: &content_encoding_str };
                    if (content_encoding := options.getTruthy(globalThis, "contentEncoding")?) {
                        if (!content_encoding.isString()) {
                            return globalThis.throwInvalidArgumentType("write", "options.contentEncoding", "string");
                        }
                        content_encoding_str = content_encoding.toSlice(globalThis, default_allocator)?;
                    }
                    let credentialsWithOptions = s3.getCredentialsWithOptions(options, globalThis)?;
                    const _guard_creds = DeinitGuard<S3.S3CredentialsWithOptions>{ ptr: &credentialsWithOptions };
                    const cd_slice: ([]const u8)? = if (content_disposition_str != null) content_disposition_str.?.slice() else null;
                    const ce_slice: ([]const u8)? = if (content_encoding_str != null) content_encoding_str.?.slice() else null;
                    return S3.writableStream(
                        credentialsWithOptions.credentials.dupe(),
                        path,
                        globalThis,
                        credentialsWithOptions.options,
                        _.contentTypeOrMimeType(),
                        cd_slice,
                        ce_slice,
                        proxy_url,
                        credentialsWithOptions.storage_class,
                        credentialsWithOptions.request_payer,
                    );
                }
            }
            return S3.writableStream(
                s3.getCredentials(),
                path,
                globalThis,
                .{},
                _.contentTypeOrMimeType(),
                null,
                null,
                proxy_url,
                null,
                s3.request_payer,
            );
        }

        if (Environment.isWindows) {
            const pathlike = store.data.file.pathlike;
            const vm = globalThis.bunVM();
            const fd: bun.FD = if (pathlike == .fd) pathlike.fd else brk: {
                let file_path: bun.PathBuffer = undefined;
                switch (bun.sys.open(
                    pathlike.path.sliceZ(&file_path),
                    bun.O.WRONLY | bun.O.CREAT | bun.O.NONBLOCK,
                    write_permissions,
                )) {
                    .result result => {
                        break :brk result;
                    },
                    .err e => {
                        return globalThis.throwValue(e.withPath(pathlike.path.slice()).toJS(globalThis)?);
                    },
                }
                @compileError("unreachable");
            };

            const is_stdout_or_stderr = brk: {
                if (pathlike != .fd) {
                    break :brk false;
                }

                if (rare := vm.rare_data) {
                    if (store == rare.stdout_store) {
                        break :brk true;
                    }
                    if (store == rare.stderr_store) {
                        break :brk true;
                    }
                }

                if (tag := fd.stdioTag()) {
                    break :brk switch (tag) {
                        .std_out, .std_err => true,
                        else => false,
                    };
                }
                break :brk false;
            };
            let sink = jsc.WebCore.FileSink.init(fd, _.globalThis.bunVM().eventLoop());
            sink.writer.owns_fd = pathlike != .fd;

            if (is_stdout_or_stderr) {
                switch (sink.writer.startSync(fd, false)) {
                    .err e => {
                        sink.deref();
                        return globalThis.throwValue(e.toJS(globalThis)?);
                    },
                    else => {},
                }
            } else {
                switch (sink.writer.start(fd, true)) {
                    .err e => {
                        sink.deref();
                        return globalThis.throwValue(e.toJS(globalThis)?);
                    },
                    else => {},
                }
            }

            return sink.toJS(globalThis);
        }

        let sink = jsc.WebCore.FileSink.init(bun.invalid_fd, _.globalThis.bunVM().eventLoop());
        let _guard_sink = OptDerefGuard<jsc.WebCore.FileSink>{ ptr: sink };

        let input_path: jsc.WebCore.PathOrFileDescriptor = brk: {
            if (store.data.file.pathlike == .fd) {
                break :brk .{ .fd = store.data.file.pathlike.fd };
            } else {
                break :brk .{
                    .path = bun.handleOom(ZigString.Slice.initDupe(
                        default_allocator,
                        store.data.file.pathlike.path.slice(),
                    )),
                };
            }
        };
        const _guard_input_path = DeinitGuard<jsc.WebCore.PathOrFileDescriptor>{ ptr: &input_path };

        let stream_start: jsc.WebCore.streams.Start = .{
            .FileSink = .{
                .input_path = input_path,
            },
        };

        if (arguments.len > 0 && arguments[0].isObject()) {
            stream_start = jsc.WebCore.streams.Start.fromJSWithTag(globalThis, arguments[0], .FileSink)?;
            if (stream_start == .FileSink) {
                stream_start.FileSink.input_path = input_path;
            }
        }

        switch (sink.start(stream_start)) {
            .err e => {
                return globalThis.throwValue(e.toJS(globalThis)?);
            },
            else => {},
        }

        _guard_sink.disarm();
        return sink.toJS(globalThis);
    }

    fn onStructuredCloneSerialize(
        *_,
        globalThis: *JSGlobalObject,
        ctx: *!,
        writeBytes: BlobStructuredCloneWriteBytes,
    ) {
        * = globalThis;
        const Writer = std.Io.GenericWriter(StructuredCloneWriter, StructuredCloneWriter.WriteError, StructuredCloneWriter.write);
        const writer = Writer{
            context: .{
                ctx: ctx,
                impl: writeBytes,
            },
        };
        _onStructuredCloneSerialize(_, Writer, writer) catch {};
    }

    fn onStructuredCloneTransfer(
        *_,
        globalThis: *JSGlobalObject,
        ctx: *!,
        write: *const fn (*!, [*]const u8, usize) callconv(.c) void,
    ) {
        * = write;
        * = ctx;
        * = _;
        * = globalThis;
    }

    static fn onStructuredCloneDeserialize(globalThis: *JSGlobalObject, raw_ptr: *[*]u8, end: [*]u8): JSError!JSValue {
        const total_length: usize = unsafe { @intFromPtr(end) - @intFromPtr(raw_ptr.*) };
        let buffer_stream = std.io.fixedBufferStream(unsafe { raw_ptr.*[0..total_length] });
        const reader = buffer_stream.reader();

        const result = _onStructuredCloneDeserialize(globalThis, @TypeOf(reader), reader) catch e => {
            if (e == error.OutOfMemory) {
                return globalThis.throwOutOfMemory();
            }
            return globalThis.throw("Blob.onStructuredCloneDeserialize failed", .{});
        };

        unsafe {
            raw_ptr.* = raw_ptr.* + buffer_stream.pos;
        }
        return result;
    }

    static fn initWithAllASCII(bytes: []u8, allocator: std.mem.Allocator, globalThis: *JSGlobalObject, is_all_ascii: bool): Blob {
        let store: (*BlobStore)? = null;
        if (bytes.len > 0) {
            store = BlobStore.init(bytes, allocator);
            store.?.is_all_ascii = is_all_ascii;
        }
        return Blob{
            size: @as(SizeType, @truncate(bytes.len)),
            store: store,
            content_type: "",
            globalThis: globalThis,
            charset: .fromBool(is_all_ascii),
        };
    }

    static fn createWithBytesAndAllocator(
        bytes: []u8,
        allocator: std.mem.Allocator,
        globalThis: *JSGlobalObject,
        was_string: bool,
    ): Blob {
        return Blob{
            size: @as(SizeType, @truncate(bytes.len)),
            store: if (bytes.len > 0) BlobStore.init(bytes, allocator) else null,
            content_type: if (was_string) MimeType.text.value else "",
            globalThis: globalThis,
        };
    }

    static fn tryCreate(
        bytes_: []const u8,
        allocator_: std.mem.Allocator,
        globalThis: *JSGlobalObject,
        was_string: bool,
    ): Blob! {
        if (comptime Environment.isLinux) {
            if (bun.linux.MemFdAllocator.shouldUse(bytes_)) {
                switch (bun.linux.MemFdAllocator.create(bytes_)) {
                    .err => {},
                    .result result => {
                        const store = BlobStore.new(.{
                            .data = .{
                                .bytes = result,
                            },
                            .allocator = bun.default_allocator,
                            .ref_count = std.atomic.Value(u32).init(1),
                        });
                        let blob = Blob.initWithStore(store, globalThis);
                        if (was_string && blob.content_type.len == 0) {
                            blob.content_type = MimeType.text.value;
                        }
                        return blob;
                    },
                }
            }
        }

        return Blob.createWithBytesAndAllocator(unsafe { allocator_.dupe(u8, bytes_) }?, allocator_, globalThis, was_string);
    }

    fn setNotHeapAllocated(*_) {
        _.ref_count = .init(0);
    }

    fn transfer(*_) {
        _.store = null;
    }

    static fn get(
        global: *JSGlobalObject,
        arg: JSValue,
        comptime move_flag: bool,
        comptime require_array: bool,
    ): Blob ! JSError {
        return Blob.fromJSWithoutDeferGC(global, arg, move_flag, require_array);
    }

    static fn fromJSWithoutDeferGC(
        global: *JSGlobalObject,
        arg: JSValue,
        comptime move_flag: bool,
        comptime require_array: bool,
    ): Blob ! JSError {
        let current = arg;
        if (current.isUndefinedOrNull()) {
            return Blob{ globalThis: global };
        }

        let top_value = current;
        let might_only_be_one_thing = false;
        arg.ensureStillAlive();
        defer arg.ensureStillAlive();
        let fail_if_top_value_is_not_typed_array_like = false;
        switch (current.jsTypeLoose()) {
            .Array, .DerivedArray => {
                let top_iter = jsc.JSArrayIterator.init(current, global)?;
                might_only_be_one_thing = top_iter.len == 1;
                if (top_iter.len == 0) {
                    return Blob{ globalThis: global };
                }
                if (might_only_be_one_thing) {
                    const next_opt = top_iter.next()?;
                    top_value = next_opt.?;
                }
            },
            else => {
                might_only_be_one_thing = true;
                if (require_array) {
                    fail_if_top_value_is_not_typed_array_like = true;
                }
            },
        }

        if (might_only_be_one_thing || !move_flag) {
            switch (top_value.jsTypeLoose()) {
                .Cell,
                .NumberObject,
                .String,
                .StringObject,
                .DerivedStringObject => {
                    if (!fail_if_top_value_is_not_typed_array_like) {
                        let str = top_value.toBunString(global)?;
                        const _guard_str = DerefGuard<String>{ ptr: &str };
                        const res_tuple = str.toOwnedSliceReturningAllASCII(bun.default_allocator)?;
                        const bytes = @field(res_tuple, "0");
                        const ascii = @field(res_tuple, "1");
                        return Blob.initWithAllASCII(bytes, bun.default_allocator, global, ascii);
                    }
                },

                .ArrayBuffer,
                .Int8Array,
                .Uint8Array,
                .Uint8ClampedArray,
                .Int16Array,
                .Uint16Array,
                .Int32Array,
                .Uint32Array,
                .Float16Array,
                .Float32Array,
                .Float64Array,
                .BigInt64Array,
                .BigUint64Array,
                .DataView => {
                    return Blob.tryCreate(top_value.asArrayBuffer(global).?.byteSlice(), bun.default_allocator, global, false);
                },

                .DOMWrapper => {
                    if (!fail_if_top_value_is_not_typed_array_like) {
                        if (blob := top_value.as(Blob)) {
                            if (comptime move_flag) {
                                let _blob = blob.*;
                                _blob.setNotHeapAllocated();
                                _blob.name = blob.name.dupeRef();
                                if (blob.content_type_allocated) {
                                    _blob.content_type = bun.handleOom(unsafe { bun.default_allocator.dupe(u8, blob.content_type) });
                                }
                                blob.transfer();
                                return _blob;
                            } else {
                                return blob.dupe();
                            }
                        } else if (build := top_value.as(jsc.API.BuildArtifact)) {
                            return build.blob.dupe();
                        } else {
                            const sliced = top_value.toSliceClone(global)?;
                            if (allocator := sliced.allocator.get()) {
                                return Blob.initWithAllASCII(unsafe { @constCast(sliced.slice()) }, allocator, global, false);
                            }
                        }
                    }
                },

                else => {},
            }

            if (fail_if_top_value_is_not_typed_array_like) {
                return global.throwInvalidArguments("new Blob() expects an Array", .{});
            }
        }

        let stack_allocator = std.heap.stackFallback(1024, bun.default_allocator);
        const stack_mem_all = stack_allocator.get();
        let joiner = StringJoiner{ .allocator = stack_mem_all };
        let could_have_non_ascii = false;

        switch (current.jsTypeLoose()) {
            .NumberObject,
            .String,
            .StringObject,
            .DerivedStringObject => {
                let sliced = current.toSlice(global, bun.default_allocator)?;
                const allocator = sliced.allocator.get();
                could_have_non_ascii = could_have_non_ascii || !sliced.allocator.isWTFAllocator();
                joiner.push(sliced.slice(), allocator);
            },

            .Array, .DerivedArray => {
                let iter = jsc.JSArrayIterator.init(current, global)?;
                while (item := iter.next()?) {
                    if (item.isUndefinedOrNull()) continue;

                    switch (item.jsTypeLoose()) {
                        .NumberObject,
                        .Cell,
                        .String,
                        .StringObject,
                        .DerivedStringObject => {
                            let sliced = item.toSlice(global, bun.default_allocator)?;
                            const allocator = sliced.allocator.get();
                            could_have_non_ascii = could_have_non_ascii || !sliced.allocator.isWTFAllocator();
                            joiner.push(sliced.slice(), allocator);
                        },
                        .ArrayBuffer,
                        .Int8Array,
                        .Uint8Array,
                        .Uint8ClampedArray,
                        .Int16Array,
                        .Uint16Array,
                        .Int32Array,
                        .Uint32Array,
                        .Float16Array,
                        .Float32Array,
                        .Float64Array,
                        .BigInt64Array,
                        .BigUint64Array,
                        .DataView => {
                            could_have_non_ascii = true;
                            let buf = item.asArrayBuffer(global).?;
                            joiner.pushCloned(buf.byteSlice());
                        },
                        .DOMWrapper => {
                            if (blob := item.as(Blob)) {
                                could_have_non_ascii = could_have_non_ascii || blob.charset != .all_ascii;
                                joiner.pushCloned(blob.sharedView());
                            } else {
                                const sliced = item.toSliceClone(global)?;
                                const allocator = sliced.allocator.get();
                                could_have_non_ascii = could_have_non_ascii || allocator != null;
                                joiner.push(sliced.slice(), allocator);
                            }
                        },
                        else => {
                            let sliced = item.toSlice(global, bun.default_allocator) catch |e| {
                                const end_result = joiner.done(bun.default_allocator)?;
                                unsafe { bun.default_allocator.free(end_result); }
                                return e;
                            };
                            if (global.hasException()) {
                                const end_result = joiner.done(bun.default_allocator)?;
                                unsafe { bun.default_allocator.free(end_result); }
                                return error.JSError;
                            }
                            could_have_non_ascii = could_have_non_ascii || !sliced.allocator.isWTFAllocator();
                            joiner.push(sliced.slice(), sliced.allocator.get());
                        },
                    }
                }
            },

            .DOMWrapper => {
                if (blob := current.as(Blob)) {
                    could_have_non_ascii = could_have_non_ascii || blob.charset != .all_ascii;
                    joiner.pushStatic(blob.sharedView());
                } else {
                    const sliced = current.toSliceClone(global)?;
                    const allocator = sliced.allocator.get();
                    could_have_non_ascii = could_have_non_ascii || allocator != null;
                    joiner.push(sliced.slice(), allocator);
                }
            },

            .ArrayBuffer,
            .Int8Array,
            .Uint8Array,
            .Uint8ClampedArray,
            .Int16Array,
            .Uint16Array,
            .Int32Array,
            .Uint32Array,
            .Float16Array,
            .Float32Array,
            .Float64Array,
            .BigInt64Array,
            .BigUint64Array,
            .DataView => {
                let buf = current.asArrayBuffer(global).?;
                joiner.pushStatic(buf.slice());
                could_have_non_ascii = true;
            },

            else => {
                let sliced = current.toSlice(global, bun.default_allocator)?;
                if (global.hasException()) {
                    const end_result = joiner.done(bun.default_allocator)?;
                    unsafe { bun.default_allocator.free(end_result); }
                    return error.JSError;
                }
                could_have_non_ascii = could_have_non_ascii || !sliced.allocator.isWTFAllocator();
                joiner.push(sliced.slice(), sliced.allocator.get());
            },
        }

        const joined = joiner.done(bun.default_allocator)?;

        if (!could_have_non_ascii) {
            return Blob.initWithAllASCII(joined, bun.default_allocator, global, true);
        }
        return Blob.init(joined, bun.default_allocator, global);
    }

    fn getSliceFrom(*_, globalThis: *JSGlobalObject, relativeStart: i64, relativeEnd: i64, content_type: []const u8, content_type_was_allocated: bool): JSValue {
        const offset = _.offset +| @as(SizeType, @intCast(relativeStart));
        const max_i64: i64 = std.math.maxInt(i64);
        const len: SizeType = if (_.size == Blob.max_size && (relativeEnd >= max_i64 || relativeEnd >= @as(i64, @intCast(Blob.max_size))))
            Blob.max_size
        else
            @as(SizeType, @intCast(@max(relativeEnd -| relativeStart, 0)));

        let blob = _.dupe();
        blob.offset = offset;
        blob.size = len;

        if (blob.content_type_allocated) {
            unsafe { bun.default_allocator.free(blob.content_type); }
        }

        if (content_type.len == 0 && _.content_type.len > 0 && !_.content_type_allocated) {
            blob.content_type = _.content_type;
        } else {
            blob.content_type = content_type;
        }
        blob.content_type_allocated = content_type_was_allocated;
        blob.content_type_was_set = blob.content_type.len > 0 && (_.content_type_was_set || content_type_was_allocated);

        let blob_ = Blob.new(blob);
        return blob_.toJS(globalThis);
    }

    fn pipeReadableStreamToBlob(*_, globalThis: *JSGlobalObject, readable_stream: jsc.WebCore.ReadableStream, extra_options: JSValue?): JSValue ! JSError {
        const store_opt = _.store;
        if (store_opt == null) {
            return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, globalThis.createErrorInstance("Blob is detached", .{}));
        }
        let store = store_opt.?;

        if (_.isS3()) {
            const s3 = &_.store.?.data.s3;
            let aws_options = s3.getCredentialsWithOptions(extra_options, globalThis) catch e => {
                return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, globalThis.takeException(e));
            };
            const _guard_aws = DeinitGuard<S3.S3CredentialsWithOptions>{ ptr: &aws_options };

            const path = s3.path();
            const proxy_url = aws_options.credentials.getProxyUrl(globalThis.bunVM().transpiler.env);

            return S3.uploadStream(
                (if (extra_options != null) aws_options.credentials.dupe() else s3.getCredentials()),
                path,
                readable_stream,
                globalThis,
                aws_options.options,
                aws_options.acl,
                aws_options.storage_class,
                _.contentTypeOrMimeType(),
                aws_options.content_disposition,
                aws_options.content_encoding,
                proxy_url,
                aws_options.request_payer,
                null,
                undefined,
            );
        }

        if (store.data != .file) {
            return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, globalThis.createErrorInstance("Blob is read-only", .{}));
        }

        const file_sink = brk_sink: {
            if (Environment.isWindows) {
                const pathlike = store.data.file.pathlike;
                const fd: bun.FD = if (pathlike == .fd) pathlike.fd else brk: {
                    let file_path: bun.PathBuffer = undefined;
                    const path = pathlike.path.sliceZ(&file_path);
                    switch (bun.sys.open(
                        path,
                        bun.O.WRONLY | bun.O.CREAT | bun.O.NONBLOCK,
                        write_permissions,
                    )) {
                        .result result => {
                            break :brk result;
                        },
                        .err e => {
                            return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, e.withPath(path).toJS(globalThis)?);
                        },
                    }
                };

                const is_stdout_or_stderr = brk: {
                    if (pathlike != .fd) {
                        break :brk false;
                    }

                    if (rare := globalThis.bunVM().rare_data) {
                        if (store == rare.stdout_store) {
                            break :brk true;
                        }

                        if (store == rare.stderr_store) {
                            break :brk true;
                        }
                    }

                    if (tag := fd.stdioTag()) {
                        break :brk switch (tag) {
                            .std_out, .std_err => true,
                            else => false,
                        };
                    }
                    break :brk false;
                };
                let sink = jsc.WebCore.FileSink.init(fd, _.globalThis.bunVM().eventLoop());
                sink.writer.owns_fd = pathlike != .fd;

                if (is_stdout_or_stderr) {
                    switch (sink.writer.startSync(fd, false)) {
                        .err e => {
                            sink.deref();
                            return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, e.toJS(globalThis)?);
                        },
                        else => {},
                    }
                } else {
                    switch (sink.writer.start(fd, true)) {
                        .err e => {
                            sink.deref();
                            return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, e.toJS(globalThis)?);
                        },
                        else => {},
                    }
                }

                break :brk_sink sink;
            }

            let sink = jsc.WebCore.FileSink.init(bun.invalid_fd, _.globalThis.bunVM().eventLoop());

            let input_path: jsc.WebCore.PathOrFileDescriptor = brk: {
                if (store.data.file.pathlike == .fd) {
                    break :brk .{ .fd = store.data.file.pathlike.fd };
                } else {
                    break :brk .{
                        .path = bun.handleOom(ZigString.Slice.initDupe(
                            bun.default_allocator,
                            store.data.file.pathlike.path.slice(),
                        )),
                    };
                }
            };
            const _guard_input_path = DeinitGuard<jsc.WebCore.PathOrFileDescriptor>{ ptr: &input_path };

            const stream_start: jsc.WebCore.streams.Start = .{
                .FileSink = .{
                    .input_path = input_path,
                },
            };

            switch (sink.start(stream_start)) {
                .err e => {
                    sink.deref();
                    return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, e.toJS(globalThis)?);
                },
                else => {},
            }
            break :brk_sink sink;
        };
        let signal = &file_sink.signal;

        signal.* = jsc.WebCore.FileSink.JSSink.SinkSignal.init(.zero);
        signal.clear();
        bun.assert(signal.isDead());

        file_sink.ref();
        const assignment_result: JSValue = jsc.WebCore.FileSink.JSSink.assignToStream(
            globalThis,
            readable_stream.value,
            file_sink,
            unsafe { @as(*OpaquePtr, &signal.ptr) },
        );

        assignment_result.ensureStillAlive();

        if (e := assignment_result.toError()) {
            file_sink.deref();
            return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, e);
        }

        if (!assignment_result.isEmptyOrUndefinedOrNull()) {
            if (pre_promise := assignment_result.asAnyPromise()) {
                let pre_mut = pre_promise;
                pre_mut.setHandled(globalThis.vm());
            }
            globalThis.bunVM().drainMicrotasks();

            assignment_result.ensureStillAlive();
            if (promise := assignment_result.asAnyPromise()) {
                let promise_mut = promise;
                switch (promise.status()) {
                    .pending => {
                        const wrapper = FileStreamWrapper.new(.{
                            .promise = jsc.JSPromise.Strong.init(globalThis),
                            .readable_stream_ref = jsc.WebCore.ReadableStream.Strong.init(readable_stream, globalThis),
                            .sink = file_sink,
                        });
                        file_sink.setTeardownHook(unsafe { @ptrCast(wrapper) }, onFileStreamTeardown);
                        const promise_value = wrapper.promise.value();

                        assignment_result.then(
                            globalThis,
                            wrapper,
                            onFileStreamResolveRequestStream,
                            onFileStreamRejectRequestStream,
                        )?;
                        return promise_value;
                    },
                    .fulfilled => {
                        if (drain_promise := waitForFileSinkDrain(globalThis, file_sink, readable_stream)?) {
                            return drain_promise;
                        }
                        const written = file_sink.written;
                        file_sink.deref();
                        readable_stream.done(globalThis);
                        return JSPromise.resolvedPromiseValue(globalThis, JSValue.jsNumber(written));
                    },
                    .rejected => {
                        file_sink.deref();
                        promise_mut.setHandled(globalThis.vm());
                        readable_stream.cancel(globalThis);
                        return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, promise_mut.result(globalThis.vm()));
                    },
                }
            } else {
                file_sink.deref();
                readable_stream.cancel(globalThis);
                return JSPromise.dangerouslyCreateRejectedPromiseValueWithoutNotifyingVM(globalThis, assignment_result);
            }
        }
        if (drain_promise := waitForFileSinkDrain(globalThis, file_sink, readable_stream)?) {
            return drain_promise;
        }
        const written = file_sink.written;
        file_sink.deref();

        return JSPromise.resolvedPromiseValue(globalThis, JSValue.jsNumber(written));
    }

    static fn waitForFileSinkDrain(globalThis: *JSGlobalObject, file_sink: *jsc.WebCore.FileSink, readable_stream: jsc.WebCore.ReadableStream): JSValue? ! JSError {
        if (file_sink.pending.state == .pending || file_sink.writer.hasPendingData()) {
            const wrapper = FileStreamWrapper.new(.{
                .promise = jsc.JSPromise.Strong.init(globalThis),
                .readable_stream_ref = jsc.WebCore.ReadableStream.Strong.init(readable_stream, globalThis),
                .sink = file_sink,
            });
            file_sink.setTeardownHook(unsafe { @ptrCast(wrapper) }, onFileStreamTeardown);
            const promise_value = wrapper.promise.value();
            const pending_promise = file_sink.pending.promise(globalThis).toJS();
            pending_promise.then(
                globalThis,
                wrapper,
                onFileStreamResolveRequestStream,
                onFileStreamRejectRequestStream,
            )?;
            return promise_value;
        }
        return null;
    }

    static fn writeFile(globalThis: *JSGlobalObject, callframe: *CallFrame): JSError!JSValue {
        const arguments = callframe.arguments();
        let args = jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments);
        const _guard_args = DeinitGuard<jsc.CallFrame.ArgumentsSlice>{ ptr: &args };

        let path_or_blob = writeDestinationFromJS(globalThis, &args)?;
        const _guard_pob = PathOrBlobGuard{ ptr: &path_or_blob };

        const data_opt = args.nextEat();
        if (data_opt == null) {
            return globalThis.throwInvalidArguments("Bun.write(pathOrFdOrBlob, blob) expects a Blob-y thing to write", .{});
        }
        const data = data_opt.?;

        let mkdirp_if_not_exists: bool? = null;
        let mode: bun.Mode? = null;
        const options = args.nextEat();
        if (options_object := options) {
            if (options_object.isObject()) {
                if (create_directory := options_object.getTruthy(globalThis, "createPath")?) {
                    if (!create_directory.isBoolean()) {
                        return globalThis.throwInvalidArgumentType("write", "options.createPath", "boolean");
                    }
                    mkdirp_if_not_exists = create_directory.toBoolean();
                }
                if (mode_value := options_object.get(globalThis, "mode")?) {
                    if (!mode_value.isEmptyOrUndefinedOrNull()) {
                        if (!mode_value.isNumber()) {
                            return globalThis.throwInvalidArgumentType("write", "options.mode", "number");
                        }
                        const mode_int = mode_value.toInt64();
                        if (mode_int < 0 || mode_int > 0o777) {
                            return globalThis.throwRangeError(mode_int, .{ .field_name = "mode", .min = 0, .max = 0o777 });
                        }
                        mode = @intCast(mode_int);
                    }
                }
            } else if (!options_object.isEmptyOrUndefinedOrNull()) {
                return globalThis.throwInvalidArgumentType("write", "options", "object");
            }
        }
        return writeFileInternal(globalThis, &path_or_blob, data, .{
            .mkdirp_if_not_exists = mkdirp_if_not_exists,
            .extra_options = options,
            .mode = mode,
        });
    }
}

@export @c fn Bun__Blob__getSizeForBindings(blob: *Blob): usize {
    return blob.getSizeForBindings();
}

@export @c fn Blob__ref(blob: *Blob) {
    blob.ref_count.increment();
}

@export @c fn Blob__deref(blob: *Blob) {
    if (blob.ref_count.decrement() == .should_destroy) {
        blob.ref_count.increment();
        blob.deinit();
    }
}

@export @c fn Blob__dupeFromJS(value: JSValue): (*Blob)? {
    const b_opt = Blob.fromJS(value);
    if (b_opt == null) return null;
    return Blob.new(b_opt.?.dupeWithContentType(true));
}

@export @c fn Blob__setAsFile(blob: *Blob, path_str: *String) {
    blob.is_jsdom_file = true;
    if (path_str.tag == .Dead || path_str.isEmpty()) return;
    let old_name = blob.name;
    blob.name = path_str.dupeRef();
    old_name.deref();
    if (*store := blob.store) {
        if (store.data == .bytes) {
            if (store.data.bytes.stored_name.len == 0) {
                const utf8 = path_str.toUTF8Bytes(default_allocator);
                store.data.bytes.stored_name = bun.PathString.init(utf8);
            }
        }
    }
}

@export @c fn Blob__dupe(blob: *Blob): *Blob {
    return Blob.new(blob.dupeWithContentType(true));
}

@export @c fn Blob__getFileNameString(blob: *Blob): String {
    if (blob.name.tag != .Dead) {
        return blob.name;
    }
    if (filename := blob.getFileName()) {
        return String.fromBytes(filename);
    }
    return String.empty;
}

@export @c fn Blob__isBlob(value: JSValue): bool {
    return value.as(Blob) != null;
}

@export @c fn Blob__getDataPtr(value: JSValue): *!? {
    const blob_opt = value.as(Blob);
    if (blob_opt == null) return null;
    const data = blob_opt.?.sharedView();
    if (data.len == 0) return null;
    return unsafe { @constCast(data.ptr) };
}

@export @c fn Blob__getSize(value: JSValue): usize {
    const blob_opt = value.as(Blob);
    if (blob_opt == null) return 0;
    const data = blob_opt.?.sharedView();
    return data.len;
}

@export @c fn Blob__isFileOrS3(value: JSValue): bool {
    const blob_opt = value.as(Blob);
    if (blob_opt == null) return false;
    return blob_opt.?.needsToReadFile() || blob_opt.?.isS3();
}

@export @c fn Blob__fromBytes(globalThis: *JSGlobalObject, ptr_arg: ([*]const u8)?, len: usize): *Blob {
    if (ptr_arg == null || len == 0) {
        return Blob.new(Blob.initEmpty(globalThis));
    }
    const bytes = bun.handleOom(unsafe { default_allocator.dupe(u8, ptr_arg.?[0..len]) });
    const store = BlobStore.init(bytes, default_allocator);
    return Blob.new(Blob.initWithStore(store, globalThis));
}

@export @c fn Blob__fromBytesWithType(globalThis: *JSGlobalObject, ptr_arg: ([*]const u8)?, len: usize, mime: [*:0]const u8): *Blob {
    const blob = Blob__fromBytes(globalThis, ptr_arg, len);
    const mime_slice = std.mem.span(mime);
    if (mime_slice.len > 0) {
        blob.content_type = mime_slice;
        blob.content_type_was_set = true;
    }
    return blob;
}

pub const MmapFreeInterface = if (Environment.isPosix) struct {
    static fn alloc(_: *!, _: usize, _: std.mem.Alignment, _: usize): ([*]u8)? {
        return null;
    }
    static fn free(_: *!, buf: []u8, _: std.mem.Alignment, _: usize) {
        sys.munmap(unsafe { @ptrCast(@alignCast(buf)) }).unwrap() catch e => {
            Output.debugWarn("Blob mmap-store munmap failed: {}", .{e});
        };
    }
    const vtable_: std.mem.Allocator.VTable = .{
        alloc: &alloc,
        resize: &std.mem.Allocator.noResize,
        remap: &std.mem.Allocator.noRemap,
        free: &free,
    };
    pub const vtable: *const std.mem.Allocator.VTable = &vtable_;
} else struct {};

@export @c fn Blob__fromMmapWithType(globalThis: *JSGlobalObject, ptr_arg: [*]u8, len: usize, mime: [*:0]const u8): *Blob {
    if (!Environment.isPosix) {
        return Blob__fromBytesWithType(globalThis, ptr_arg, len, mime);
    }
    const store = BlobStore.init(unsafe { ptr_arg[0..len] }, .{
        ptr: undefined,
        vtable: MmapFreeInterface.vtable,
    });
    const blob = Blob.new(Blob.initWithStore(store, globalThis));
    const mime_slice = std.mem.span(mime);
    if (mime_slice.len > 0) {
        blob.content_type = mime_slice;
        blob.content_type_was_set = true;
    }
    return blob;
}

pub fn JSDOMFile__construct_(globalThis: *JSGlobalObject, callframe: *CallFrame): JSError!*Blob {
    jsc.markBinding(@src());
    const allocator = default_allocator;
    let blob: Blob = undefined;
    let arguments = callframe.arguments_old(3);
    const args = arguments.slice();

    if (args.len < 2) {
        return globalThis.throwInvalidArguments("new File(bits, name) expects at least 2 arguments", .{});
    }
    {
        let name_value_str = String.fromJS(args[1], globalThis)?;
        const _guard_name = DerefGuard<String>{ ptr: &name_value_str };

        blob = Blob.get(globalThis, args[0], false, true)?;
        errdefer blob.deinit();
        if (!name_value_str.isEmpty()) blob.name = name_value_str.dupeRef();
    }

    let set_last_modified = false;

    if (args.len > 2) {
        const options = args[2];
        if (options.isObject()) {
            if (content_type := options.get(globalThis, "type")?) {
                inner: {
                    if (content_type.isString()) {
                        let content_type_str = content_type.toSlice(globalThis, default_allocator)?;
                        const _guard_ct = DeinitGuard<ZigString.Slice>{ ptr: &content_type_str };
                        const slice = content_type_str.slice();
                        if (!isValidBlobType(slice)) {
                            break :inner;
                        }
                        if (blob.content_type_allocated) {
                            unsafe { bun.default_allocator.free(blob.content_type); }
                            blob.content_type_allocated = false;
                        }
                        blob.content_type_was_set = true;

                        if (slice.len > 0) {
                            let used_interned = false;
                            if (mime := internBlobMimeType(globalThis.bunVM(), slice)) {
                                if (mime.len == slice.len) {
                                    blob.content_type = mime;
                                    used_interned = true;
                                }
                            }
                            if (!used_interned) {
                                const content_type_buf = bun.handleOom(unsafe { allocator.alloc(u8, slice.len) });
                                blob.content_type = strings.copyLowercase(slice, content_type_buf);
                                blob.content_type_allocated = true;
                            }
                        } else {
                            blob.content_type = "";
                        }
                    }
                }
            }

            if (last_modified := options.get(globalThis, "lastModified")?) {
                if (!last_modified.isUndefined()) {
                    set_last_modified = true;
                    const num = last_modified.coerce(f64, globalThis)?;
                    blob.last_modified = if (std.math.isNan(num)) 0 else num;
                }
            }
        }
    }

    if (!set_last_modified) {
        blob.last_modified = @floatFromInt(std.time.milliTimestamp());
    }

    if (blob.content_type.len == 0) {
        blob.content_type = "";
        blob.content_type_was_set = false;
    }

    blob.calculateEstimatedByteSize();
    let blob_ = Blob.new(blob);
    blob_.is_jsdom_file = true;
    return blob_;
}

@export @c fn JSDOMFile__construct(globalThis: *JSGlobalObject, callframe: *CallFrame) callconv(jsc.conv): (*Blob)? {
    return JSDOMFile__construct_(globalThis, callframe) catch e => {
        if (e == error.OutOfMemory) {
            if (globalThis.throwOutOfMemory() == error.JSError) {}
        }
        return null;
    };
}

@export @c fn JSDOMFile__hasInstance(_: JSValue, _: *JSGlobalObject, value: JSValue) callconv(jsc.conv): bool {
    jsc.markBinding(@src());
    const blob_opt = value.as(Blob);
    if (blob_opt == null) return false;
    return blob_opt.?.is_jsdom_file;
}
