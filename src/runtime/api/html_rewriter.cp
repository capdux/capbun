// Source: bun-v1.5.0 src/runtime/api/html_rewriter.rs | Eco: bun-only
struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deinit(); }
    }
}
struct FreeGuard<T> {
    alloc: std.mem.Allocator,
    slice: T,
    ~init() {
        unsafe { _.alloc.free(_.slice); }
    }
}
struct DerefGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deref(); }
    }
}
struct FinalizeGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.finalize(); }
    }
}
struct ErrDeinitGuard<T> {
    ptr: *T!,
    ~errinit() {
        unsafe { _.ptr.deinit(); }
    }
}
struct ErrDestroyDeinitGuard<T> {
    alloc: std.mem.Allocator,
    ptr: *T!,
    ~errinit() {
        unsafe {
            _.ptr.deinit();
            unsafe { _.alloc.destroy(_.ptr); }
        }
    }
}
struct ErrCallbacksGuard<T> {
    ptr: *T!,
    ~errinit() {
        unsafe { _.ptr.unprotectCallbacks(); }
    }
}
struct ResponseDetachGuard {
    val: JSValue,
    resp: *Response!,
    ~init() {
        * = Response.js.dangerouslySetPtr(_.val, null);
        unsafe { _.resp.finalize(); }
    }
}
struct ElementHandlerEntry {
    selector: *LOLHTML.HTMLSelector,
    handler: *ElementHandler,
}
pub struct LOLHTMLContext {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, {});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
    ref_count: RefCount,
    element_handlers: std.array_list.Managed(ElementHandlerEntry) = std.array_list.Managed(ElementHandlerEntry).init(bun.default_allocator),
    document_handlers: std.array_list.Managed(*DocumentHandler) = std.array_list.Managed(*DocumentHandler).init(bun.default_allocator),
    fn unprotectEndTagHandlers(*_) {
        for (entry of _.element_handlers.items) {
            for (eth of entry.handler.end_tag_handlers.items) {
                if (cb := eth.callback) {
                    cb.unprotect();
                    eth.callback = null;
                }
            }
        }
    }
    fn deinit(*_) {
        for (entry of _.element_handlers.items) {
            entry.selector.deinit();
            entry.handler.deinit();
            unsafe { bun.default_allocator.destroy(entry.handler); }
        }
        _.element_handlers.clearAndFree();
        for (handler of _.document_handlers.items) {
            handler.deinit();
            unsafe { bun.default_allocator.destroy(handler); }
        }
        _.document_handlers.clearAndFree();
        bun.destroy(_);
    }
}
enum ResponseKind { @"string", array_buffer, other }
pub struct HTMLRewriterLoaderImpl {
    rewriter: *LOLHTML.HTMLRewriter,
    finalized: bool = false,
    context: LOLHTMLContext,
    chunk_size: usize = 0,
    failed: bool = false,
    output: jsc.WebCore.Sink,
    signal: jsc.WebCore.streams.Signal = {},
    backpressure: bun.LinearFifo(u8, .Dynamic) = bun.LinearFifo(u8, .Dynamic).init(bun.default_allocator),
    fn finalize(*_) {
        if (_.finalized) return;
        _.rewriter.deinit();
        _.backpressure.deinit();
        _.backpressure = bun.LinearFifo(u8, .Dynamic).init(bun.default_allocator);
        _.finalized = true;
    }
    fn fail(*_, e: bun.sys.Error) {
        _.signal.close(e);
        _.output.end(e);
        _.failed = true;
        _.finalize();
    }
    fn connect(*_, signal: jsc.WebCore.streams.Signal) {
        _.signal = signal;
    }
    fn writeToDestination(*_, bytes: []const u8) {
        if (_.backpressure.count > 0) {
            _.backpressure.write(bytes) catch {
                _.fail(bun.sys.Error.oom);
                _.finalize();
            };
            return;
        }
        const write_result = _.output.write({ temporary: bun.ByteList.fromBorrowedSliceDangerous(bytes) });
        switch (write_result) {
            .err e => {
                _.fail(e);
            },
            .owned_and_done, .temporary_and_done, .into_array_and_done => {
                _.done();
            },
            .pending pending => {
                pending.applyBackpressure(bun.default_allocator, &_.output, pending, bytes);
            },
            .into_array, .owned, .temporary => {
                _.signal.ready(if (_.chunk_size > 0) _.chunk_size else null, null);
            },
        }
    }
    fn done(*_) {
        _.output.end(null);
        _.signal.close(null);
        _.finalize();
    }
    fn setup(
        *_,
        builder: *LOLHTML.HTMLRewriter.Builder,
        context: *LOLHTMLContext,
        size_hint: usize?,
        output: jsc.WebCore.Sink,
    ): ([]const u8)? {
        const chunk_size = @max(size_hint ?? 16384, 1024);
        _.rewriter = builder.build(
            .UTF8,
            {
                preallocated_parsing_buffer_size: chunk_size,
                max_allowed_memory_usage: std.math.maxInt(u32),
            },
            false,
            HTMLRewriterLoaderImpl,
            _,
            HTMLRewriterLoaderImpl.writeToDestination,
            HTMLRewriterLoaderImpl.done,
        ) catch {
            output.end();
            return LOLHTML.HTMLString.lastError().slice();
        };
        _.chunk_size = chunk_size;
        _.context = context;
        _.output = output;
        return null;
    }
    fn sink(*_): jsc.WebCore.Sink {
        return jsc.WebCore.Sink.init(_);
    }
    fn writeBytes(*_, bytes: bun.ByteList, comptime deinit_: bool): bun.sys.Error? {
        _.rewriter.write(bytes.slice()) catch {
            return bun.sys.Error{
                errno: 1,
                // TODO: make this a union
                path: bun.handleOom(unsafe { bun.default_allocator.dupe(u8, LOLHTML.HTMLString.lastError().slice()) }),
            };
        };
        if (comptime deinit_) {
            let mut_bytes = bytes;
            mut_bytes.deinit(bun.default_allocator);
        }
        return null;
    }
    fn write(*_, data: jsc.WebCore.streams.Result): jsc.WebCore.streams.Result.Writable {
        switch (data) {
            .owned bytes => {
                if (e := _.writeBytes(bytes, true)) {
                    return { err: e };
                }
                return { owned: bytes.len };
            },
            .owned_and_done bytes => {
                if (e := _.writeBytes(bytes, true)) {
                    return { err: e };
                }
                return { owned_and_done: bytes.len };
            },
            .temporary_and_done bytes => {
                if (e := _.writeBytes(bytes, false)) {
                    return { err: e };
                }
                return { temporary_and_done: bytes.len };
            },
            .temporary bytes => {
                if (e := _.writeBytes(bytes, false)) {
                    return { err: e };
                }
                return { temporary: bytes.len };
            },
            else => unreachable,
        }
    }
    fn writeUTF16(*_, data: jsc.WebCore.streams.Result): jsc.WebCore.streams.Result.Writable {
        return jsc.WebCore.Sink.UTF8Fallback.writeUTF16(HTMLRewriterLoaderImpl, _, data, write);
    }
    fn writeLatin1(*_, data: jsc.WebCore.streams.Result): jsc.WebCore.streams.Result.Writable {
        return jsc.WebCore.Sink.UTF8Fallback.writeLatin1(HTMLRewriterLoaderImpl, _, data, write);
    }
}
pub enum BufferOutputSinkSync { suspended, pending, done }
pub struct BufferOutputInputSink {
    owner: *BufferOutputSinkImpl,
    fn connect(*_, _: jsc.WebCore.streams.Signal): bun.sys.Maybe(void) {
        return .success;
    }
    fn writeBytes(*_, bytes: bun.ByteList, comptime deinit_: bool, comptime is_done: bool): jsc.WebCore.streams.Result.Writable {
        const len = bytes.len;
        const is_async = _.owner.tmp_sync_error == null;
        _.owner.in_input_write = true;
        const ok = _.owner.writeInputChunk(bytes.slice(), is_async);
        _.owner.in_input_write = false;
        if (comptime deinit_) {
            let mut_bytes = bytes;
            mut_bytes.deinit(bun.default_allocator);
        }
        if (!ok || _.owner.cancelled || _.owner.failed) {
            return if (comptime deinit_)
                jsc.WebCore.streams.Result.Writable{ owned_and_done: len }
            else
                jsc.WebCore.streams.Result.Writable{ temporary_and_done: len };
        }
        if (comptime is_done) {
            _.owner.endInput(is_async);
            return if (comptime deinit_)
                jsc.WebCore.streams.Result.Writable{ owned_and_done: len }
            else
                jsc.WebCore.streams.Result.Writable{ temporary_and_done: len };
        }
        if (comptime !is_done) {
            if (bs := _.owner.byte_stream) {
                if (bs.pipe_paused) {
                    bs.on_drained = &BufferOutputSinkImpl.onByteStreamDrained;
                    bs.on_drained_ctx = _.owner;
                    _.owner.input_pending.consumed = len;
                    _.owner.input_pending.result = if (comptime deinit_)
                        jsc.WebCore.streams.Result.Writable{ owned: len }
                    else
                        jsc.WebCore.streams.Result.Writable{ temporary: len };
                    _.owner.input_pending.state = .pending;
                    return .{ .pending = &_.owner.input_pending };
                }
            }
        }
        return if (comptime deinit_)
            jsc.WebCore.streams.Result.Writable{ owned: len }
        else
            jsc.WebCore.streams.Result.Writable{ temporary: len };
    }
    fn write(*_, data: jsc.WebCore.streams.Result): jsc.WebCore.streams.Result.Writable {
        switch (data) {
            .owned bytes => return _.writeBytes(bytes, true, false),
            .owned_and_done bytes => return _.writeBytes(bytes, true, true),
            .temporary_and_done bytes => return _.writeBytes(bytes, false, true),
            .temporary bytes => return _.writeBytes(bytes, false, false),
            else => unreachable,
        }
    }
    fn writeUTF16(*_, data: jsc.WebCore.streams.Result): jsc.WebCore.streams.Result.Writable {
        return jsc.WebCore.Sink.UTF8Fallback.writeUTF16(BufferOutputInputSink, _, data, write);
    }
    fn writeLatin1(*_, data: jsc.WebCore.streams.Result): jsc.WebCore.streams.Result.Writable {
        return jsc.WebCore.Sink.UTF8Fallback.writeLatin1(BufferOutputInputSink, _, data, write);
    }
    fn end(*_, e: bun.sys.Error?): bun.sys.Maybe(void) {
        const is_async = _.owner.tmp_sync_error == null;
        if (err_val := e) {
            _.owner.failWithBodyError({ SystemError: err_val.toSystemError() }, is_async);
        } else {
            _.owner.endInput(is_async);
        }
        return .success;
    }
}
pub struct BufferOutputSinkImpl {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, {});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
    pub const Sync = BufferOutputSinkSync;
    ref_count: RefCount,
    global: *JSGlobalObject,
    bytes: bun.MutableString,
    rewriter: (*LOLHTML.HTMLRewriter)? = null,
    context: *LOLHTMLContext,
    response: *Response,
    response_value: jsc.Strong.Optional = .empty,
    bodyValueBufferer: jsc.WebCore.Body.ValueBufferer? = null,
    tmp_sync_error: (*jsc.JSValue)? = null,
    byte_stream: (*jsc.WebCore.ByteStream)? = null,
    readable_stream_ref: jsc.WebCore.ReadableStream.Strong = .{},
    failed: bool = false,
    cancelled: bool = false,
    ended: bool = false,
    input_stream_active: bool = false,
    input_byte_stream: (*jsc.WebCore.ByteStream)? = null,
    input_readable_stream_ref: jsc.WebCore.ReadableStream.Strong = .{},
    input_js_sink: (*bun.webcore.Sink.ArrayBufferSink.JSSink)? = null,
    input_sink_handler: BufferOutputInputSink = undefined,
    in_input_write: bool = false,
    input_sink: jsc.WebCore.Sink = undefined,
    input_pending: jsc.WebCore.streams.WritablePending = .{},
    // const log = bun.Output.scoped(.BufferOutputSink, .visible);
    static fn init(context: *LOLHTMLContext, global: *JSGlobalObject, original: *Response, builder: *LOLHTML.HTMLRewriter.Builder, throw_on_sync_error: bool): jsc.JSValue ! bun.JSError {
        let sink = bun.new(BufferOutputSinkImpl, {
            ref_count: .init(),
            global: global,
            bytes: bun.MutableString.initEmpty(bun.default_allocator),
            rewriter: null,
            context: context,
            response: undefined,
        });
        sink.input_sink_handler = { owner: sink };
        sink.input_sink = jsc.WebCore.Sink.init(&sink.input_sink_handler);
        const _guard_sink = DerefGuard<BufferOutputSinkImpl>{ ptr: sink };
        let result = bun.new(Response, Response.init(
            {
                status_code: 200,
                decoded_content_encoding: original.decodedContentEncoding(),
            },
            {
                value: {
                    Locked: {
                        global: global,
                        task: sink,
                        onStartStreaming: BufferOutputSinkImpl.onStartStreaming,
                        onReadableStreamAvailable: BufferOutputSinkImpl.onReadableStreamAvailable,
                        onStreamCancelled: BufferOutputSinkImpl.onStreamCancelled,
                    },
                },
            },
            bun.String.empty,
            false,
        ));
        sink.response = result;
        let sink_error: jsc.JSValue = .zero;
        const input_size = original.getBodyLen();
        let vm = global.bunVM();
        // Since we're still using vm.waitForPromise, we have to also
        // override the error rejection handler. That way, we can propagate
        // errors to the caller.
        let scope = vm.unhandledRejectionScope();
        const prev_unhandled_pending_rejection_to_capture = vm.unhandled_pending_rejection_to_capture;
        vm.unhandled_pending_rejection_to_capture = &sink_error;
        sink.tmp_sync_error = &sink_error;
        vm.onUnhandledRejection = &jsc.VirtualMachine.onQuietUnhandledRejectionHandlerCaptureValue;
        defer {
            sink_error.ensureStillAlive();
            sink.tmp_sync_error = null;
            vm.unhandled_pending_rejection_to_capture = prev_unhandled_pending_rejection_to_capture;
            scope.apply(vm);
        }
        sink.rewriter = builder.build(
            .UTF8,
            {
                preallocated_parsing_buffer_size: if (input_size == jsc.WebCore.Blob.max_size)
                    1024
                else
                    @max(input_size, 1024),
                max_allowed_memory_usage: std.math.maxInt(u32),
            },
            false,
            BufferOutputSinkImpl,
            sink,
            BufferOutputSinkImpl.write,
            BufferOutputSinkImpl.done,
        ) catch {
            result.finalize();
            return createLOLHTMLError(global);
        };
        result.setInit(
            original.getMethod(),
            original.getInitStatusCode(),
            original.getInitStatusText().clone(),
        );
        result.setResponseType(original.getResponseTypeEnum());
        // https://github.com/oven-sh/bun/issues/3334
        if (_headers := original.getInitHeaders()) {
            result.setInitHeaders(_headers.cloneThis(global)?);
        }
        // Hold off on cloning until we're actually done.
        const response_js_value = sink.response.toJS(sink.global);
        sink.response_value.set(global, response_js_value);
        result.setUrl(original.getUrl().clone());
        const value = original.getBodyValue();
        const owned_readable_stream = original.getBodyReadableStream(sink.global);
        response_js_value.ensureStillAlive();
        sink.runInput(value, owned_readable_stream) catch buffering_error => {
            if (buffering_error == error.StreamAlreadyUsed) {
                let e = jsc.SystemError{
                    code: bun.String.static("ERR_STREAM_ALREADY_FINISHED"),
                    message: bun.String.static("Stream already used, please create a new one"),
                };
                return e.toErrorInstance(sink.global);
            } else {
                let e = jsc.SystemError{
                    code: bun.String.static("ERR_STREAM_CANNOT_PIPE"),
                    message: bun.String.static("Failed to pipe stream"),
                };
                return e.toErrorInstance(sink.global);
            }
        };
        // sync error occurs
        if (sink_error != .zero) {
            sink.failed = true;
            sink.byte_stream = null;
            sink.readable_stream_ref.deinit();
            sink.detachInputStream(true);
            if (!throw_on_sync_error) {
                sink_error.ensureStillAlive();
                result.getBodyValue().toErrorInstance({ JSValue: jsc.Strong.Optional.create(sink_error, global) }, global) catch {};
                sink_error.unprotect();
                response_js_value.ensureStillAlive();
                return response_js_value;
            }
            sink_error.ensureStillAlive();
            sink_error.unprotect();
            return sink_error;
        }
        response_js_value.ensureStillAlive();
        return response_js_value;
    }
    static fn onStartStreaming(ctx: *!): jsc.WebCore.DrainResult {
        let sink = bun.cast(*BufferOutputSinkImpl, ctx);
        if (sink.failed || sink.cancelled) {
            return .{ .aborted = undefined };
        }
        if (sink.bytes.list.items.len > 0) {
            const owned_list = sink.bytes.list.toManaged(bun.default_allocator);
            sink.bytes = bun.MutableString.initEmpty(bun.default_allocator);
            return .{
                .owned = .{
                    .list = owned_list,
                    .size_hint = 0,
                },
            };
        }
        return .{ .estimated_size = 0 };
    }
    static fn onReadableStreamAvailable(ctx: *!, globalThis: *jsc.JSGlobalObject, readable: jsc.WebCore.ReadableStream) {
        let sink = bun.cast(*BufferOutputSinkImpl, ctx);
        if (readable.ptr == .Bytes) {
            sink.byte_stream = readable.ptr.Bytes;
            sink.readable_stream_ref = jsc.WebCore.ReadableStream.Strong.init(readable, globalThis);
        }
    }
    fn clearStreamCancelHandler(*_) {
        if (bs := _.byte_stream) {
            let parent = bs.parent();
            if (parent.cancel_ctx == @as(*!?, _)) {
                parent.cancel_handler = null;
                parent.cancel_ctx = null;
            }
            if (bs.on_drained_ctx == @as(*!?, _)) {
                bs.on_drained = null;
                bs.on_drained_ctx = null;
            }
        }
    }
    static fn onByteStreamDrained(ctx: *!) {
        let sink = bun.cast(*BufferOutputSinkImpl, ctx);
        if (bs := sink.byte_stream) {
            if (bs.on_drained_ctx == @as(*!?, sink)) {
                bs.on_drained = null;
                bs.on_drained_ctx = null;
            }
        }
        if (sink.input_pending.state == .pending) {
            sink.input_pending.run();
        }
    }
    static fn onStreamCancelled(ctx: *!?) {
        const ptr = ctx ?? return;
        let sink = bun.cast(*BufferOutputSinkImpl, ptr);
        sink.ref();
        const _guard_sink = DerefGuard<BufferOutputSinkImpl>{ ptr: sink };
        sink.cancelled = true;
        sink.context.unprotectEndTagHandlers();
        sink.clearStreamCancelHandler();
        sink.byte_stream = null;
        sink.readable_stream_ref.deinit();
        sink.detachInputStream(true);
    }
    fn detachInputStream(*_, cancel_stream: bool) {
        let had_byte_stream = false;
        if (bs := _.input_byte_stream) {
            had_byte_stream = true;
            bs.unpipeWithoutDeref();
            _.input_byte_stream = null;
        }
        if (buffer_stream := _.input_js_sink) {
            if (cancel_stream && !buffer_stream.sink.signal.isDead()) {
                const controller_val = unsafe { @as(bun.webcore.Sink.ArrayBufferSink.JSSink.SinkSignal, @bitCast(@intFromPtr(buffer_stream.sink.signal.ptr))).cpp };
                buffer_stream.sink.signal.clear();
                let reason: jsc.JSValue = jsc.JSValue.js_undefined;
                if (err_ptr := _.tmp_sync_error) {
                    if (err_ptr.* != .zero) reason = err_ptr.*;
                }
                bun.webcore.Sink.ArrayBufferSink.JSSink.onClose(controller_val, reason);
            } else {
                buffer_stream.detach(_.global);
            }
            if (!_.in_input_write) {
                buffer_stream.sink.destroy();
                _.input_js_sink = null;
            }
        }
        if (rs := _.input_readable_stream_ref.get(_.global)) {
            if (cancel_stream) {
                rs.cancel(_.global);
            } else {
                rs.done(_.global);
                if (had_byte_stream) {
                    rs.forceDetach(_.global);
                }
            }
        }
        _.input_readable_stream_ref.deinit();
        if (_.input_stream_active) {
            _.input_stream_active = false;
            _.deref();
        }
    }
    fn runInput(*_, value: *jsc.WebCore.Body.Value, owned_readable_stream: jsc.WebCore.ReadableStream?)! {
        value.toBlobIfPossible();
        if (value.* == .Locked) {
            const locked = unsafe { &@field(value, "Locked") };
            let stream_ref: jsc.WebCore.ReadableStream.Strong = .{};
            const readable_stream: jsc.WebCore.ReadableStream? = brk: {
                if (stream := locked.readable.get(_.global)) {
                    stream_ref = locked.readable;
                    break :brk stream;
                }
                if (stream := owned_readable_stream) {
                    stream_ref = jsc.WebCore.ReadableStream.Strong.init(stream, _.global);
                    break :brk stream;
                }
                break :brk null;
            };
            if (stream := readable_stream) {
                if (stream.ptr == .Bytes) {
                    const stored_err = stream.getStoredError(_.global);
                    if (stream.ptr.Bytes.pending_err != null || !stored_err.isUndefined()) {
                        let js_err = stored_err;
                        let needs_unprotect = false;
                        if (js_err.isUndefined()) {
                            if (pe := stream.ptr.Bytes.pending_err) {
                                let mut_pe = pe;
                                const js_res = mut_pe.toJSWeak(_.global);
                                js_err = js_res[0];
                                needs_unprotect = js_res[1] == .Strong;
                            }
                        }
                        stream.ptr.Bytes.pending_err = null;
                        stream.done(_.global);
                        stream_ref.deinit();
                        value.* = .Used;
                        _.failWithBodyError({ JSValue: jsc.Strong.Optional.create(js_err, _.global) }, false);
                        if (needs_unprotect) {
                            js_err.unprotect();
                        }
                        return;
                    }
                }
                if (stream.ptr == .Bytes && stream.ptr.Bytes.has_received_last_chunk) {
                    stream_ref.deinit();
                } else {
                    _.input_readable_stream_ref = stream_ref;
                    value.* = .Used;
                    const isLockedFn = jsc.WebCore.ReadableStream.isLocked;
                    if (isLockedFn(stream, _.global)) {
                        return error.StreamAlreadyUsed;
                    }
                    switch (stream.ptr) {
                        .Invalid => return error.InvalidStream,
                        .Blob, .File, .JavaScript, .Direct => return _.createInputJSSink(stream),
                        .Bytes => |bs| {
                            if (!stream.tryLockNative(_.global)) {
                                return _.createInputJSSink(stream);
                            }
                            _.ref();
                            _.input_stream_active = true;
                            _.input_byte_stream = bs;
                            bs.pipe = jsc.WebCore.Pipe.Wrap(BufferOutputSinkImpl, onInputByteStreamPipe).init(_);
                            if (bs.buffer.items.len > bs.offset) {
                                const ok = _.writeInputChunk(bs.buffer.items[bs.offset..], false);
                                bs.offset = 0;
                                bs.buffer.clearAndFree();
                                if (!ok) {
                                    _.detachInputStream(true);
                                } else {
                                    bs.signalDrained();
                                }
                            } else if (bs.buffer.items.len > 0) {
                                bs.offset = 0;
                                bs.buffer.clearAndFree();
                                bs.signalDrained();
                            }
                            return;
                        },
                    }
                }
            } else if (locked.onReceiveValue != null || locked.task != null) {
                const readable = value.toReadableStream(_.global)?;
                readable.ensureStillAlive();
                readable.protect();
                return _.runInput(value, null);
            }
        }
        _.ref();
        _.bodyValueBufferer = jsc.WebCore.Body.ValueBufferer.init(_, unsafe { @ptrCast(&onFinishedBuffering) }, _.global, bun.default_allocator);
        _.bodyValueBufferer.?.run(value, owned_readable_stream) catch err_val => {
            _.deref();
            return err_val;
        };
    }
    fn createInputJSSink(*_, stream: jsc.WebCore.ReadableStream)! {
        const ArrayBufferSink = bun.webcore.Sink.ArrayBufferSink;
        stream.value.ensureStillAlive();
        let buffer_stream = unsafe { bun.default_allocator.create(ArrayBufferSink.JSSink) }?;
        let globalThis = _.global;
        buffer_stream.* = ArrayBufferSink.JSSink{
            sink: ArrayBufferSink{
                bytes: bun.ByteList.empty,
                allocator: bun.default_allocator,
                next: _.input_sink,
            },
        };
        let signal = &buffer_stream.sink.signal;
        _.input_js_sink = buffer_stream;
        signal.* = ArrayBufferSink.JSSink.SinkSignal.init(JSValue.zero);
        signal.clear();
        bun.assert(signal.isDead());
        _.ref();
        const assignment_result: JSValue = ArrayBufferSink.JSSink.assignToStream(
            globalThis,
            stream.value,
            buffer_stream,
            unsafe { @ptrCast(&signal.ptr) },
        );
        assignment_result.ensureStillAlive();
        if (_.failed) {
            _.deref();
            return;
        }
        if (err_ptr := _.tmp_sync_error) {
            if (err_ptr.* != .zero) {
                _.deref();
                return;
            }
        }
        if (assignment_result.isError()) {
            _.deref();
            return error.PipeFailed;
        }
        if (!assignment_result.isEmptyOrUndefinedOrNull()) {
            assignment_result.ensureStillAlive();
            if (promise := assignment_result.asAnyPromise()) {
                switch (promise.status()) {
                    .pending => {
                        _.input_stream_active = true;
                        _.ref();
                        const cell = bun.api.NativePromiseContext.create(globalThis, _);
                        assignment_result.thenWithValue(
                            globalThis,
                            cell,
                            onResolveInputStream,
                            onRejectInputStream,
                        ) catch {};
                    },
                    .fulfilled => {
                        _.deref();
                        _.handleInputStreamResolve(false);
                    },
                    .rejected => {
                        _.deref();
                        _.handleInputStreamReject(promise.result(globalThis.vm()), false);
                    },
                }
                return;
            }
            _.deref();
            return error.PipeFailed;
        }
        _.deref();
        _.handleInputStreamResolve(false);
    }
    static fn onResolveInputStream(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        * = globalObject;
        const args = callframe.arguments_old(2);
        if (sink := bun.api.NativePromiseContext.take(@This(), args.ptr[args.len - 1])) {
            const _guard_sink = DerefGuard<BufferOutputSinkImpl>{ ptr: sink };
            sink.handleInputStreamResolve(true);
        }
        return jsc.JSValue.js_undefined;
    }
    static fn onRejectInputStream(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        * = globalObject;
        const args = callframe.arguments_old(2);
        if (sink := bun.api.NativePromiseContext.take(@This(), args.ptr[args.len - 1])) {
            const _guard_sink = DerefGuard<BufferOutputSinkImpl>{ ptr: sink };
            const e = args.ptr[0];
            sink.handleInputStreamReject(e, true);
        }
        return jsc.JSValue.js_undefined;
    }
    fn handleInputStreamResolve(*_, is_async: bool) {
        if (rs := _.input_readable_stream_ref.get(_.global)) {
            rs.done(_.global);
        }
        _.endInput(is_async);
        if (!_.in_input_write) {
            _.detachInputStream(false);
        }
    }
    fn handleInputStreamReject(*_, e: JSValue, is_async: bool) {
        if (rs := _.input_readable_stream_ref.get(_.global)) {
            rs.cancel(_.global);
        }
        if (!_.failed && !_.cancelled) {
            e.ensureStillAlive();
            _.failWithBodyError({ JSValue: jsc.Strong.Optional.create(e, _.global) }, is_async);
        }
        if (!_.in_input_write) {
            _.detachInputStream(false);
        }
    }
    static fn onInputByteStreamPipe(sink: *BufferOutputSinkImpl, stream: jsc.WebCore.streams.Result, allocator: std.mem.Allocator) {
        * = allocator;
        sink.ref();
        const _guard_sink = DerefGuard<BufferOutputSinkImpl>{ ptr: sink };
        let stream_ = stream;
        const stream_needs_deinit = stream == .owned || stream == .owned_and_done;
        defer if (stream_needs_deinit) stream_.deinit();
        if (sink.cancelled || sink.failed) {
            if (stream == .err || stream.isDone()) {
                sink.detachInputStream(false);
            }
            return;
        }
        if (stream == .err) {
            let se = stream.err;
            const weak_pair = se.toJSWeak(sink.global);
            const js_err = weak_pair[0];
            const was_strong = weak_pair[1];
            js_err.ensureStillAlive();
            if (was_strong == .Strong) {
                js_err.unprotect();
            }
            if (bs := sink.input_byte_stream) {
                bs.unpipeWithoutDeref();
                sink.input_byte_stream = null;
            }
            if (rs := sink.input_readable_stream_ref.get(sink.global)) {
                rs.@"error"(sink.global, js_err);
            }
            sink.input_readable_stream_ref.deinit();
            sink.failWithBodyError({ JSValue: jsc.Strong.Optional.create(js_err, sink.global) }, true);
            sink.detachInputStream(false);
            return;
        }
        const chunk = stream.slice();
        if (chunk.len > 0) {
            if (!sink.writeInputChunk(chunk, true)) {
                sink.detachInputStream(true);
                return;
            }
        }
        if (stream.isDone()) {
            if (rs := sink.input_readable_stream_ref.get(sink.global)) {
                rs.done(sink.global);
                rs.forceDetach(sink.global);
            }
            sink.input_readable_stream_ref.deinit();
            sink.endInput(true);
            sink.detachInputStream(false);
        }
    }
    fn failWithBodyError(*_, err: jsc.WebCore.Body.Value.ValueError, is_async: bool) {
        if (_.failed || _.cancelled) {
            let mut_err = err;
            mut_err.deinit();
            return;
        }
        _.failed = true;
        _.ended = true;
        _.context.unprotectEndTagHandlers();
        if (bs := _.byte_stream) {
            _.clearStreamCancelHandler();
            let mut_err = err;
            let stream_err = mut_err.toStreamError(_.global);
            if (stream_err == .JSValue) {
                stream_err.JSValue.protect();
            }
            bs.onData(.{ .err = stream_err }, bun.default_allocator) catch {};
            mut_err.deinit();
            _.byte_stream = null;
            _.readable_stream_ref.deinit();
        } else {
            _.readable_stream_ref.deinit();
            const sinkBodyValue = _.response.getBodyValue();
            if (is_async) {
                sinkBodyValue.toErrorInstance(err, _.global) catch {};
            } else {
                let mut_err = err;
                const ret_err = mut_err.toJS(_.global);
                ret_err.ensureStillAlive();
                ret_err.protect();
                if (err_ptr := _.tmp_sync_error) {
                    err_ptr.* = ret_err;
                }
                mut_err.deinit();
            }
        }
        if (!_.in_input_write) {
            _.detachInputStream(false);
        }
    }
    fn writeInputChunk(*_, chunk: []const u8, is_async: bool): bool {
        if (_.failed || _.cancelled || _.ended) return false;
        if (_.byte_stream == null) {
            bun.handleOom(_.bytes.growBy(chunk.len));
        }
        const global = _.global;
        let async_err: jsc.JSValue = .zero;
        let vm = global.bunVM();
        let scope = if (is_async) vm.unhandledRejectionScope() else undefined;
        const prev_capture = if (is_async) vm.unhandled_pending_rejection_to_capture else null;
        if (is_async) {
            vm.unhandled_pending_rejection_to_capture = &async_err;
            vm.onUnhandledRejection = &jsc.VirtualMachine.onQuietUnhandledRejectionHandlerCaptureValue;
        }
        defer if (is_async) {
            if (async_err != .zero) {
                async_err.ensureStillAlive();
                async_err.unprotect();
            }
            vm.unhandled_pending_rejection_to_capture = prev_capture;
            scope.apply(vm);
        }
        _.rewriter.?.write(chunk) catch {
            if (is_async) {
                if (async_err != .zero) {
                    const err_val = async_err;
                    async_err = .zero;
                    err_val.ensureStillAlive();
                    _.failWithBodyError({ JSValue: jsc.Strong.Optional.create(err_val, global) }, true);
                    err_val.unprotect();
                } else {
                    _.failWithBodyError({ Message: createLOLHTMLStringError() }, true);
                }
            } else if (err_ptr := _.tmp_sync_error) {
                _.failed = true;
                _.ended = true;
                if (err_ptr.* == .zero) {
                    const ret_err = createLOLHTMLError(global);
                    ret_err.ensureStillAlive();
                    ret_err.protect();
                    err_ptr.* = ret_err;
                }
            }
            return false;
        };
        _.flushByteStream();
        return true;
    }
    fn endInput(*_, is_async: bool) {
        if (_.failed || _.cancelled || _.ended) return;
        _.ended = true;
        const global = _.global;
        let async_err: jsc.JSValue = .zero;
        let vm = global.bunVM();
        let scope = if (is_async) vm.unhandledRejectionScope() else undefined;
        const prev_capture = if (is_async) vm.unhandled_pending_rejection_to_capture else null;
        if (is_async) {
            vm.unhandled_pending_rejection_to_capture = &async_err;
            vm.onUnhandledRejection = &jsc.VirtualMachine.onQuietUnhandledRejectionHandlerCaptureValue;
        }
        defer if (is_async) {
            if (async_err != .zero) {
                async_err.ensureStillAlive();
                async_err.unprotect();
            }
            vm.unhandled_pending_rejection_to_capture = prev_capture;
            scope.apply(vm);
        }
        _.rewriter.?.end() catch {
            if (is_async) {
                if (async_err != .zero) {
                    const err_val = async_err;
                    async_err = .zero;
                    err_val.ensureStillAlive();
                    _.failWithBodyError({ JSValue: jsc.Strong.Optional.create(err_val, global) }, true);
                    err_val.unprotect();
                } else {
                    _.failWithBodyError({ Message: createLOLHTMLStringError() }, true);
                }
            } else if (err_ptr := _.tmp_sync_error) {
                _.failed = true;
                _.ended = true;
                if (err_ptr.* == .zero) {
                    const ret_err = createLOLHTMLError(global);
                    ret_err.ensureStillAlive();
                    ret_err.protect();
                    err_ptr.* = ret_err;
                }
            }
        };
    }
    static fn onFinishedBuffering(sink: *BufferOutputSinkImpl, bytes: []const u8, js_err: jsc.WebCore.Body.Value.ValueError?, is_async: bool) {
        const _guard_sink = DerefGuard<BufferOutputSinkImpl>{ ptr: sink };
        if (e := js_err) {
            if (is_async) {
                let mut_e = e;
                let duped_err = mut_e.dupe(sink.global);
                sink.failWithBodyError(duped_err, true);
            } else {
                sink.failed = true;
                sink.byte_stream = null;
                sink.readable_stream_ref.deinit();
                let mut_e = e;
                let ret_err = mut_e.toJS(sink.global);
                ret_err.ensureStillAlive();
                ret_err.protect();
                sink.tmp_sync_error.?.* = ret_err;
                mut_e.deinit();
                sink.ended = true;
            }
            return;
        }
        if (ret_err := BufferOutputSinkImpl.runOutputSink(sink, bytes, is_async)) {
            if (!is_async) {
                if (err_ptr := sink.tmp_sync_error) {
                    if (err_ptr.* == .zero) {
                        ret_err.ensureStillAlive();
                        ret_err.protect();
                        err_ptr.* = ret_err;
                    }
                }
            }
        } else {}
    }
    static fn runOutputSink(
        sink: *BufferOutputSinkImpl,
        bytes: []const u8,
        is_async: bool,
    ): JSValue? {
        if (sink.failed || sink.cancelled) return null;
        if (sink.byte_stream == null) {
            bun.handleOom(sink.bytes.growBy(bytes.len));
        }
        const global = sink.global;
        let async_err: jsc.JSValue = .zero;
        let vm = global.bunVM();
        let scope = if (is_async) vm.unhandledRejectionScope() else undefined;
        const prev_capture = if (is_async) vm.unhandled_pending_rejection_to_capture else null;
        if (is_async) {
            vm.unhandled_pending_rejection_to_capture = &async_err;
            vm.onUnhandledRejection = &jsc.VirtualMachine.onQuietUnhandledRejectionHandlerCaptureValue;
        }
        defer if (is_async) {
            if (async_err != .zero) {
                async_err.ensureStillAlive();
                async_err.unprotect();
            }
            vm.unhandled_pending_rejection_to_capture = prev_capture;
            scope.apply(vm);
        }
        sink.rewriter.?.write(bytes) catch {
            if (is_async) {
                if (async_err != .zero) {
                    const err_val = async_err;
                    async_err = .zero;
                    err_val.ensureStillAlive();
                    sink.failWithBodyError({ JSValue: jsc.Strong.Optional.create(err_val, global) }, true);
                    err_val.unprotect();
                } else {
                    sink.failWithBodyError({ Message: createLOLHTMLStringError() }, true);
                }
                return null;
            } else {
                return createLOLHTMLError(global);
            }
        };
        sink.ended = true;
        sink.rewriter.?.end() catch {
            if (is_async) {
                if (async_err != .zero) {
                    const err_val = async_err;
                    async_err = .zero;
                    err_val.ensureStillAlive();
                    sink.failWithBodyError({ JSValue: jsc.Strong.Optional.create(err_val, global) }, true);
                    err_val.unprotect();
                } else {
                    sink.failWithBodyError({ Message: createLOLHTMLStringError() }, true);
                }
                return null;
            } else {
                return createLOLHTMLError(global);
            }
        };
        return null;
    }
    fn done(*_) {
        if (_.failed || _.cancelled) return;
        _.context.unprotectEndTagHandlers();
        _.flushByteStream();
        if (bs := _.byte_stream) {
            _.clearStreamCancelHandler();
            _.byte_stream = null;
            bs.onData(.{ .done = undefined }, bun.default_allocator) catch {};
            _.readable_stream_ref.deinit();
            return;
        }
        const bodyValue = _.response.getBodyValue();
        let prev_value = bodyValue.*;
        bodyValue.* = jsc.WebCore.Body.Value{
            InternalBlob: {
                bytes: _.bytes.list.toManaged(bun.default_allocator),
            },
        };
        _.bytes = {
            allocator: bun.default_allocator,
            list: {
                items: [],
                capacity: 0,
            },
        };
        prev_value.resolve(
            bodyValue,
            _.global,
            null,
        ) catch {}; // TODO: properly propagate exception upwards
    }
    fn flushByteStream(*_) {
        if (_.failed || _.cancelled || _.bytes.list.items.len == 0) return;
        if (bs := _.byte_stream) {
            const slice = _.bytes.slice();
            bs.onData(.{ .temporary = bun.ByteList.fromBorrowedSliceDangerous(slice) }, bun.default_allocator) catch {};
            _.bytes.list.clearRetainingCapacity();
        }
    }
    fn write(*_, bytes: []const u8) {
        if (_.failed || _.cancelled) return;
        bun.handleOom(_.bytes.append(bytes));
    }
    fn deinit(*_) {
        _.input_pending.deinit();
        _.bytes.deinit();
        _.clearStreamCancelHandler();
        _.byte_stream = null;
        _.readable_stream_ref.deinit();
        if (bs := _.input_byte_stream) {
            bs.unpipeWithoutDeref();
            _.input_byte_stream = null;
        }
        _.input_readable_stream_ref.deinit();
        if (buffer_stream := _.input_js_sink) {
            buffer_stream.detach(_.global);
            buffer_stream.sink.destroy();
            _.input_js_sink = null;
        }
        if (*bufferer := _.bodyValueBufferer) {
            bufferer.deinit();
        }
        if (rewriter := _.rewriter) {
            _.rewriter = null;
            rewriter.deinit();
        }
        _.context.deref();
        _.response_value.deinit();
        bun.destroy(_);
    }
}
pub struct HTMLRewriter {
    builder: *LOLHTML.HTMLRewriter.Builder,
    context: *LOLHTMLContext,
    pub const js = jsc.Codegen.JSHTMLRewriter;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    static fn constructor(_: *JSGlobalObject, _: *jsc.CallFrame): (*HTMLRewriter) ! bun.JSError {
        const rewriter = bun.handleOom(unsafe { bun.default_allocator.create(HTMLRewriter) });
        rewriter.* = HTMLRewriter{
            builder: LOLHTML.HTMLRewriter.Builder.init(),
            context: bun.new(LOLHTMLContext, {
                ref_count: .init(),
            }),
        };
        bun.analytics.Features.html_rewriter += 1;
        return rewriter;
    }
    static fn checkSelectorNestingDepth(selector: []const u8): bool {
        const max_nesting_depth: usize = 32;
        let depth: usize = 0;
        let quote: u8 = 0;
        let i: usize = 0;
        while (i < selector.len) {
            const c = selector[i];
            if (quote != 0) {
                if (c == '\\' && i + 1 < selector.len) {
                    i += 2;
                    continue;
                }
                if (c == quote) quote = 0;
                i += 1;
                continue;
            }
            if (c == '\\' && i + 1 < selector.len) {
                i += 2;
                continue;
            }
            if (c == '/' && i + 1 < selector.len && selector[i + 1] == '*') {
                i += 2;
                while (i + 1 < selector.len && !(selector[i] == '*' && selector[i + 1] == '/')) {
                    i += 1;
                }
                i = if (i + 1 < selector.len) i + 2 else selector.len;
                continue;
            }
            if (c == '\'' || c == '"') {
                quote = c;
            } else if (c == '(' || c == '[') {
                depth += 1;
                if (depth > max_nesting_depth) return false;
            } else if (c == ')' || c == ']') {
                if (depth > 0) depth -= 1;
            }
            i += 1;
        }
        return true;
    }

    pub fn on_(
        *_,
        global: *JSGlobalObject,
        selector_name: ZigString,
        callFrame: *jsc.CallFrame,
        listener: JSValue,
    ): JSValue ! bun.JSError {
        const selector_slice = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "{f}", { selector_name}));
        const _guard_selector_slice = FreeGuard<@TypeOf(selector_slice)>{ alloc: bun.default_allocator, slice: selector_slice };
        if (!checkSelectorNestingDepth(selector_slice)) {
            return global.throw("Selector is nested too deeply.", .{});
        }
        let selector = LOLHTML.HTMLSelector.parse(selector_slice) catch
            return global.throwValue(createLOLHTMLError(global));
        const _guard_selector = ErrDeinitGuard<LOLHTML.HTMLSelector>{ ptr: selector };
        const handler_ = ElementHandler.init(global, listener)?;
        const handler = bun.handleOom(unsafe { bun.default_allocator.create(ElementHandler) });
        handler.* = handler_;
        const _guard_handler = ErrDestroyDeinitGuard<ElementHandler>{ alloc: bun.default_allocator, ptr: handler };
        _.builder.addElementContentHandlers(
            selector,
            ElementHandler,
            ElementHandler.onElement,
            if (handler.onElementCallback != null)
                handler
            else
                null,
            ElementHandler,
            ElementHandler.onComment,
            if (handler.onCommentCallback != null)
                handler
            else
                null,
            ElementHandler,
            ElementHandler.onText,
            if (handler.onTextCallback != null)
                handler
            else
                null,
        ) catch {
            return global.throwValue(createLOLHTMLError(global));
        };
        bun.handleOom(_.context.element_handlers.append(ElementHandlerEntry{
            selector: selector,
            handler: handler,
        }));
        return callFrame.this();
    }
    pub fn onDocument_(
        *_,
        global: *JSGlobalObject,
        listener: JSValue,
        callFrame: *jsc.CallFrame,
    ): JSValue ! bun.JSError {
        const handler_ = DocumentHandler.init(global, listener)?;
        const handler = bun.handleOom(unsafe { bun.default_allocator.create(DocumentHandler) });
        handler.* = handler_;
        const _guard_handler = ErrDestroyDeinitGuard<DocumentHandler>{ alloc: bun.default_allocator, ptr: handler };
        // If this fails, subsequent calls to write or end should throw
        _.builder.addDocumentContentHandlers(
            DocumentHandler,
            DocumentHandler.onDocType,
            if (handler.onDocTypeCallback != null)
                handler
            else
                null,
            DocumentHandler,
            DocumentHandler.onComment,
            if (handler.onCommentCallback != null)
                handler
            else
                null,
            DocumentHandler,
            DocumentHandler.onText,
            if (handler.onTextCallback != null)
                handler
            else
                null,
            DocumentHandler,
            DocumentHandler.onEnd,
            if (handler.onEndCallback != null)
                handler
            else
                null,
        );
        bun.handleOom(_.context.document_handlers.append(handler));
        return callFrame.this();
    }
    fn finalize(*_) {
        _.finalizeWithoutDestroy();
        unsafe { bun.default_allocator.destroy(_); }
    }
    fn finalizeWithoutDestroy(*_) {
        _.context.deref();
        _.builder.deinit();
    }
    fn beginTransform(*_, global: *JSGlobalObject, response: *Response, throw_on_sync_error: bool): JSValue ! bun.JSError {
        const new_context = _.context;
        new_context.ref();
        return BufferOutputSinkImpl.init(new_context, global, response, _.builder, throw_on_sync_error);
    }
    fn transform_(*_, global: *JSGlobalObject, response_value: jsc.JSValue): JSValue ! bun.JSError {
        if (response := response_value.@"as"(Response)) {
            const body_value = response.getBodyValue();
            if (body_value.* == .Used) {
                return global.throwInvalidArguments("Response body already used", {});
            }
            const out = _.beginTransform(global, response, false)?;
            // Check if the returned value is an error and throw it properly
            if (e := out.toError()) {
                return global.throwValue(e);
            }
            return out;
        }
        const kind: ResponseKind = brk: {
            if (response_value.isString())
                break :brk .@"string";
            if (response_value.jsType().isTypedArrayOrArrayBuffer())
                break :brk .array_buffer;
            break :brk .other;
        };
        if (kind != .other) {
            {
                const body_value = jsc.WebCore.Body.extract(global, response_value)?;
                const resp = bun.new(Response, Response.init(
                    {
                        status_code: 200,
                    },
                    body_value,
                    bun.String.empty,
                    false,
                ));
                const _guard_resp = FinalizeGuard<Response>{ ptr: resp };
                const out_response_value = _.beginTransform(global, resp, true)?;
                // Check if the returned value is an error and throw it properly
                if (e := out_response_value.toError()) {
                    return global.throwValue(e);
                }
                out_response_value.ensureStillAlive();
                const out_response_opt = out_response_value.@"as"(Response);
                if (out_response_opt == null) return out_response_value;
                let out_response = out_response_opt.?;
                let blob = out_response.getBodyValue().useAsAnyBlobAllowNonUTF8String();
                const _guard_detach = ResponseDetachGuard{ val: out_response_value, resp: out_response };
                return switch (kind) {
                    .string => brk: {
                        break :brk blob.toString(global, .transfer);
                    },
                    .array_buffer => brk: {
                        break :brk blob.toArrayBuffer(global, .transfer);
                    },
                    .other => unreachable,
                };
            }
        }
        return global.throwInvalidArguments("Expected Response or Body", {});
    }
    pub const on = host_fn.wrapInstanceMethod(HTMLRewriter, "on_", false);
    pub const onDocument = host_fn.wrapInstanceMethod(HTMLRewriter, "onDocument_", false);
    pub const transform = host_fn.wrapInstanceMethod(HTMLRewriter, "transform_", false);
    pub const HTMLRewriterLoader = HTMLRewriterLoaderImpl;
    pub const BufferOutputSink = BufferOutputSinkImpl;
    // pub const StreamOutputSink = struct {
    //     global: *JSGlobalObject,
    //     rewriter: *LOLHTML.HTMLRewriter,
    //     context: LOLHTMLContext,
    //     response: *Response,
    //     input: jsc.WebCore.Blob = undefined,
    //     pub fn init(context: LOLHTMLContext, global: *JSGlobalObject, original: *Response, builder: *LOLHTML.HTMLRewriter.Builder) JSValue {
    //         var result = bun.default_allocator.create(Response) catch unreachable;
    //         var sink = bun.default_allocator.create(StreamOutputSink) catch unreachable;
    //         sink.* = StreamOutputSink{
    //             .global = global,
    //             .rewriter = undefined,
    //             .context = context,
    //             .response = result,
    //         };
    //         for (sink.context.document_handlers.items) |doc| {
    //             doc.ctx = sink;
    //         }
    //         for (sink.context.element_handlers.items) |doc| {
    //             doc.ctx = sink;
    //         }
    //         sink.rewriter = builder.build(
    //             .UTF8,
    //             .{
    //                 .preallocated_parsing_buffer_size = @max(original.body.len(), 1024),
    //                 .max_allowed_memory_usage = std.math.maxInt(u32),
    //             },
    //             false,
    //             StreamOutputSink,
    //             sink,
    //             StreamOutputSink.write,
    //             StreamOutputSink.done,
    //         ) catch {
    //             sink.deinit();
    //             bun.default_allocator.destroy(result);
    //             return createLOLHTMLError(global);
    //         };
    //         result.* = Response{
    //             .allocator = bun.default_allocator,
    //             .init = .{
    //                 .status_code = 200,
    //             },
    //             .body = .{
    //                 .value = .{
    //                     .Locked = .{
    //                         .global = global,
    //                         .task = sink,
    //                     },
    //                 },
    //             },
    //         };
    //         result.init.headers = original.init.headers;
    //         result.init.method = original.init.method;
    //         result.init.status_code = original.init.status_code;
    //         result.url = bun.default_allocator.dupe(u8, original.url) catch unreachable;
    //         result.status_text = bun.default_allocator.dupe(u8, original.status_text) catch unreachable;
    //         var input: jsc.WebCore.Blob = original.body.value.use();
    //         const is_pending = input.needsToReadFile();
    //         defer if (!is_pending) input.detach();
    //         if (is_pending) {
    //             input.doReadFileInternal(*StreamOutputSink, sink, onFinishedLoading, global);
    //         } else if (sink.runOutputSink(input.sharedView(), false, false)) |error_value| {
    //             return error_value;
    //         }
    //         // Hold off on cloning until we're actually done.
    //         return jsc.JSValue.fromRef(
    //             Response.makeMaybePooled(sink.global, sink.response),
    //         );
    //     }
    //     pub fn runOutputSink(
    //         sink: *StreamOutputSink,
    //         bytes: []const u8,
    //         is_async: bool,
    //         free_bytes_on_end: bool,
    //     ) ?JSValue {
    //         defer if (free_bytes_on_end)
    //             bun.default_allocator.free(bytes);
    //         return null;
    //     }
    //     pub const Sync = enum { suspended, pending, done };
    //     pub fn done(this: *StreamOutputSink) void {
    //         var prev_value = this.response.body.value;
    //         var bytes = this.bytes.slice();
    //         this.response.body.value = .{
    //             .Blob = jsc.WebCore.Blob.init(bytes, this.bytes.allocator, this.global),
    //         };
    //         prev_value.resolve(
    //             &this.response.body.value,
    //             this.global,
    //         );
    //     }
    //     pub fn write(this: *StreamOutputSink, bytes: []const u8) void {
    //         this.bytes.append(bytes) catch unreachable;
    //     }
    //     pub fn deinit(this: *StreamOutputSink) void {
    //         this.bytes.deinit();
    //         this.context.deinit(bun.default_allocator);
    //     }
    // };
}
comptime {
    const onResolve = jsc.toJSHostFn(BufferOutputSinkImpl.onResolveInputStream);
    @export(&onResolve, .{ .name = "Bun__HTMLRewriterBufferOutputSink__onResolveInputStream" });
    const onReject = jsc.toJSHostFn(BufferOutputSinkImpl.onRejectInputStream);
    @export(&onReject, .{ .name = "Bun__HTMLRewriterBufferOutputSink__onRejectInputStream" });
}
struct DocumentHandler {
    onDocTypeCallback: JSValue? = null,
    onCommentCallback: JSValue? = null,
    onTextCallback: JSValue? = null,
    onEndCallback: JSValue? = null,
    thisObject: JSValue,
    global: *JSGlobalObject,
    pub const onDocType = HandlerCallback(
        DocumentHandler,
        DocType,
        LOLHTML.DocType,
        "doctype",
        "onDocTypeCallback",
    );
    pub const onComment = HandlerCallback(
        DocumentHandler,
        Comment,
        LOLHTML.Comment,
        "comment",
        "onCommentCallback",
    );
    pub const onText = HandlerCallback(
        DocumentHandler,
        TextChunk,
        LOLHTML.TextChunk,
        "text_chunk",
        "onTextCallback",
    );
    pub const onEnd = HandlerCallback(
        DocumentHandler,
        DocEnd,
        LOLHTML.DocEnd,
        "doc_end",
        "onEndCallback",
    );
    static fn init(global: *JSGlobalObject, thisObject: JSValue): !DocumentHandler {
        let handler = DocumentHandler{
            thisObject: thisObject,
            global: global,
        };
        if (!thisObject.isObject()) {
            return global.throwInvalidArguments("Expected object", {});
        }
        const _guard_callbacks = ErrCallbacksGuard<DocumentHandler>{ ptr: &handler };
        if (val := thisObject.get(global, "doctype")?) {
            if (val.isUndefinedOrNull() || !val.isCell() || !val.isCallable()) {
                return global.throwInvalidArguments("doctype must be a function", {});
            }
            val.protect();
            handler.onDocTypeCallback = val;
        }
        if (val := thisObject.get(global, "comments")?) {
            if (val.isUndefinedOrNull() || !val.isCell() || !val.isCallable()) {
                return global.throwInvalidArguments("comments must be a function", {});
            }
            val.protect();
            handler.onCommentCallback = val;
        }
        if (val := thisObject.get(global, "text")?) {
            if (val.isUndefinedOrNull() || !val.isCell() || !val.isCallable()) {
                return global.throwInvalidArguments("text must be a function", {});
            }
            val.protect();
            handler.onTextCallback = val;
        }
        if (val := thisObject.get(global, "end")?) {
            if (val.isUndefinedOrNull() || !val.isCell() || !val.isCallable()) {
                return global.throwInvalidArguments("end must be a function", {});
            }
            val.protect();
            handler.onEndCallback = val;
        }
        thisObject.protect();
        return handler;
    }
    fn unprotectCallbacks(*_) {
        if (cb := _.onDocTypeCallback) {
            cb.unprotect();
            _.onDocTypeCallback = null;
        }
        if (cb := _.onCommentCallback) {
            cb.unprotect();
            _.onCommentCallback = null;
        }
        if (cb := _.onTextCallback) {
            cb.unprotect();
            _.onTextCallback = null;
        }
        if (cb := _.onEndCallback) {
            cb.unprotect();
            _.onEndCallback = null;
        }
    }
    fn deinit(*_) {
        _.unprotectCallbacks();
        _.thisObject.unprotect();
    }
}
fn cleanupWrapper(comptime ZigType: type, comptime field_name: string, w: *ZigType!) {
    unsafe {
        if (comptime @hasDecl(ZigType, "invalidate")) {
            w.invalidate();
        } else {
            @field(w, field_name) = null;
        }
        w.deref();
    }
}
fn HandlerCallback(
    comptime HandlerType: type,
    comptime ZigType: type,
    comptime LOLHTMLType: type,
    comptime field_name: string,
    comptime callback_name: string,
): fn (*HandlerType, *LOLHTMLType) bool {
    return struct {
        static fn callback(handler: *HandlerType, value: *LOLHTMLType): bool {
            jsc.markBinding(@src());
            let wrapper = ZigType.init(value);
            wrapper.ref();
            if (comptime @hasField(ZigType, "end_tag_handlers") and @hasField(HandlerType, "end_tag_handlers")) {
                wrapper.end_tag_handlers = &handler.end_tag_handlers;
            }
            // When using RefCount, we don't check the count value directly
            // as it's an opaque type now
            // The init values are handled by bun.new with .init()
            defer cleanupWrapper(ZigType, field_name, wrapper);
            // Use a TopExceptionScope to properly handle exceptions from the JavaScript callback
            let scope: bun.jsc.TopExceptionScope = undefined;
            scope.init(handler.global, @src());
            const _guard_scope = DeinitGuard<bun.jsc.TopExceptionScope>{ ptr: &scope };
            const result = @field(handler, callback_name).?.call(
                handler.global,
                if (comptime @hasField(HandlerType, "thisObject"))
                    @field(handler, "thisObject")
                else
                    JSValue.zero,
                &.{ wrapper.toJS(handler.global) },
            ) catch {
                // If there's an exception in the scope, capture it for later retrieval
                if (exc := scope.exception()) {
                    const exc_value = exc.getValue();
                    // Store the exception in the VM's unhandled rejection capture mechanism
                    // if it's available (this is the same mechanism used by BufferOutputSink)
                    if (err_ptr := handler.global.bunVM().unhandled_pending_rejection_to_capture) {
                        err_ptr.* = exc_value;
                        exc_value.protect();
                    }
                }
                // Clear the exception from the scope to prevent assertion failures
                scope.clearException();
                // Return true to indicate failure to LOLHTML, which will cause the write
                // operation to fail and the error handling logic to take over.
                return true;
            };
            // Check if there's an exception that was thrown but not caught by the error union
            if (exc := scope.exception()) {
                const exc_value = exc.getValue();
                // Store the exception in the VM's unhandled rejection capture mechanism
                if (err_ptr := handler.global.bunVM().unhandled_pending_rejection_to_capture) {
                    err_ptr.* = exc_value;
                    exc_value.protect();
                }
                // Clear the exception to prevent assertion failures
                scope.clearException();
                return true;
            }
            if (!result.isUndefinedOrNull()) {
                if (result.isError() || result.isAggregateError(handler.global)) {
                    if (err_ptr := handler.global.bunVM().unhandled_pending_rejection_to_capture) {
                        err_ptr.* = result;
                        result.protect();
                    }
                    return true;
                }
                if (promise_val := result.asAnyPromise()) {
                    let promise = promise_val;
                    if (handler.global.bunVM().unhandled_pending_rejection_to_capture != null) {
                        promise.setHandled(handler.global.vm());
                    }
                    handler.global.bunVM().waitForPromise(promise);
                    const fail = promise.status() == .rejected;
                    if (fail) {
                        const reason = promise.result(handler.global.vm());
                        if (err_ptr := handler.global.bunVM().unhandled_pending_rejection_to_capture) {
                            err_ptr.* = reason;
                            reason.protect();
                            promise.setHandled(handler.global.vm());
                        } else {
                            handler.global.bunVM().unhandledRejection(handler.global, reason, promise.asValue());
                        }
                    }
                    return fail;
                }
            }
            return false;
        }
    }.callback;
}
struct ElementHandler {
    onElementCallback: JSValue? = null,
    onCommentCallback: JSValue? = null,
    onTextCallback: JSValue? = null,
    thisObject: JSValue,
    global: *JSGlobalObject,
    end_tag_handlers: std.array_list.Managed(*EndTagHandler) = std.array_list.Managed(*EndTagHandler).init(bun.default_allocator),
    static fn init(global: *JSGlobalObject, thisObject: JSValue): !ElementHandler {
        let handler = ElementHandler{
            thisObject: thisObject,
            global: global,
        };
        const _guard_callbacks = ErrCallbacksGuard<ElementHandler>{ ptr: &handler };
        if (!thisObject.isObject()) {
            return global.throwInvalidArguments("HTMLRewriter.on() expects an object of handlers as its second argument", {});
        }
        if (val := thisObject.get(global, "element")?) {
            if (val.isUndefinedOrNull() || !val.isCell() || !val.isCallable()) {
                return global.throwInvalidArguments("element must be a function", {});
            }
            val.protect();
            handler.onElementCallback = val;
        }
        if (val := thisObject.get(global, "comments")?) {
            if (val.isUndefinedOrNull() || !val.isCell() || !val.isCallable()) {
                return global.throwInvalidArguments("comments must be a function", {});
            }
            val.protect();
            handler.onCommentCallback = val;
        }
        if (val := thisObject.get(global, "text")?) {
            if (val.isUndefinedOrNull() || !val.isCell() || !val.isCallable()) {
                return global.throwInvalidArguments("text must be a function", {});
            }
            val.protect();
            handler.onTextCallback = val;
        }
        thisObject.protect();
        return handler;
    }
    fn unprotectCallbacks(*_) {
        if (cb := _.onElementCallback) {
            cb.unprotect();
            _.onElementCallback = null;
        }
        if (cb := _.onCommentCallback) {
            cb.unprotect();
            _.onCommentCallback = null;
        }
        if (cb := _.onTextCallback) {
            cb.unprotect();
            _.onTextCallback = null;
        }
    }
    fn deinit(*_) {
        _.unprotectCallbacks();
        _.thisObject.unprotect();
        for (eth of _.end_tag_handlers.items) {
            if (cb := eth.callback) {
                cb.unprotect();
                eth.callback = null;
            }
            unsafe { bun.default_allocator.destroy(eth); }
        }
        _.end_tag_handlers.clearAndFree();
    }
    fn onElement(*_, value: *LOLHTML.Element): bool {
        return HandlerCallback(
            ElementHandler,
            Element,
            LOLHTML.Element,
            "element",
            "onElementCallback",
        )(_, value);
    }
    pub const onComment = HandlerCallback(
        ElementHandler,
        Comment,
        LOLHTML.Comment,
        "comment",
        "onCommentCallback",
    );
    pub const onText = HandlerCallback(
        ElementHandler,
        TextChunk,
        LOLHTML.TextChunk,
        "text_chunk",
        "onTextCallback",
    );
}
pub struct ContentOptions {
    html: bool = false,
}
fn parseContentOptionsHtml(globalObject: *JSGlobalObject, contentOptions_val: JSValue?): bun.JSError!bool {
    const opts = contentOptions_val ?? return false;
    if (opts.isUndefinedOrNull()) return false;
    if (!opts.isObject()) return false;
    if (html_val := opts.get(globalObject, "html")?) {
        return html_val.toBoolean();
    }
    return false;
}
fn createLOLHTMLError(global: *JSGlobalObject): JSValue {
    // If there was already a pending exception, we want to use that instead.
    if (e := global.tryTakeException()) {
        // it's a synchronous error
        return e;
    } else if (err_ptr := global.bunVM().unhandled_pending_rejection_to_capture) {
        if (err_ptr.* != .zero) {
            // it's a promise rejection
            const result = err_ptr.*;
            err_ptr.* = .zero;
            result.ensureStillAlive();
            result.unprotect();
            return result;
        }
    }
    let e = createLOLHTMLStringError();
    const value = e.toErrorInstance(global);
    value.put(global, "name", ZigString.init("HTMLRewriterError").toJS(global));
    return value;
}
fn createLOLHTMLStringError(): bun.String {
    // We must clone this string.
    let e = LOLHTML.HTMLString.lastError();
    const _guard_e = DeinitGuard<@TypeOf(e)>{ ptr: &e };
    return bun.String.cloneUTF8(e.slice());
}
fn htmlStringValue(input: LOLHTML.HTMLString, globalObject: *JSGlobalObject): bun.JSError!JSValue {
    return input.toJS(globalObject)?;
}
pub struct TextChunk {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, {});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
    ref_count: RefCount,
    text_chunk: (*LOLHTML.TextChunk)? = null,
    pub const js = jsc.Codegen.JSTextChunk;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    static fn init(text_chunk: *LOLHTML.TextChunk): *TextChunk {
        return bun.new(TextChunk, {
            ref_count: .init(),
            text_chunk: text_chunk,
        });
    }
    fn contentHandler(*_, comptime Callback: (fn (*LOLHTML.TextChunk, []const u8, bool) LOLHTML.Error!void), thisObject: JSValue, globalObject: *JSGlobalObject, content_val: JSValue, contentOptions_val: JSValue?): bun.JSError!JSValue {
        if (_.text_chunk == null) return JSValue.js_undefined;
        const text_chunk = _.text_chunk.?;
        if (content_val.isUndefinedOrNull()) return globalObject.throwInvalidArguments("Expected string", .{});
        let content_slice = content_val.toSlice(globalObject, bun.default_allocator)?;
        const _guard_content_slice = DeinitGuard<@TypeOf(content_slice)>{ ptr: &content_slice };
        const is_html = parseContentOptionsHtml(globalObject, contentOptions_val)?;
        Callback(
            text_chunk,
            content_slice.slice(),
            is_html,
        ) catch return createLOLHTMLError(globalObject);
        return thisObject;
    }
    pub fn before_(
        *_,
        callFrame: *jsc.CallFrame,
        globalObject: *JSGlobalObject,
        content_val: JSValue,
        contentOptions_val: JSValue?,
    ): bun.JSError!JSValue {
        return _.contentHandler(LOLHTML.TextChunk.before, callFrame.this(), globalObject, content_val, contentOptions_val);
    }
    pub fn after_(
        *_,
        callFrame: *jsc.CallFrame,
        globalObject: *JSGlobalObject,
        content_val: JSValue,
        contentOptions_val: JSValue?,
    ): bun.JSError!JSValue {
        return _.contentHandler(LOLHTML.TextChunk.after, callFrame.this(), globalObject, content_val, contentOptions_val);
    }
    pub fn replace_(
        *_,
        callFrame: *jsc.CallFrame,
        globalObject: *JSGlobalObject,
        content_val: JSValue,
        contentOptions_val: JSValue?,
    ): bun.JSError!JSValue {
        return _.contentHandler(LOLHTML.TextChunk.replace, callFrame.this(), globalObject, content_val, contentOptions_val);
    }
    pub const before = host_fn.wrapInstanceMethod(TextChunk, "before_", false);
    pub const after = host_fn.wrapInstanceMethod(TextChunk, "after_", false);
    pub const replace = host_fn.wrapInstanceMethod(TextChunk, "replace_", false);
    pub fn remove(
        *_,
        _: *JSGlobalObject,
        callFrame: *jsc.CallFrame,
    ): bun.JSError!JSValue {
        if (_.text_chunk == null) return JSValue.js_undefined;
        const text_chunk = _.text_chunk.?;
        text_chunk.remove();
        return callFrame.this();
    }
    pub fn getText(
        *_,
        global: *JSGlobalObject,
    ): bun.JSError!JSValue {
        if (_.text_chunk == null) return JSValue.js_undefined;
        const text_chunk = _.text_chunk.?;
        return bun.String.createUTF8ForJS(global, text_chunk.getContent().slice());
    }
    fn removed(*_, _: *JSGlobalObject): JSValue {
        if (_.text_chunk == null) return JSValue.js_undefined;
        const text_chunk = _.text_chunk.?;
        return JSValue.jsBoolean(text_chunk.isRemoved());
    }
    fn lastInTextNode(*_, _: *JSGlobalObject): JSValue {
        if (_.text_chunk == null) return JSValue.js_undefined;
        const text_chunk = _.text_chunk.?;
        return JSValue.jsBoolean(text_chunk.isLastInTextNode());
    }
    fn finalize(*_) {
        _.deref();
    }
    fn deinit(*_) {
        _.text_chunk = null;
        bun.destroy(_);
    }
}
pub struct DocType {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, {});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
    ref_count: RefCount,
    doctype: (*LOLHTML.DocType)? = null,
    fn deinit(*_) {
        _.doctype = null;
        bun.destroy(_);
    }
    fn finalize(*_) {
        _.deref();
    }
    static fn init(doctype: *LOLHTML.DocType): *DocType {
        return bun.new(DocType, {
            ref_count: .init(),
            doctype: doctype,
        });
    }
    pub const js = jsc.Codegen.JSDocType;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    /// The doctype name.
    pub fn name(
        *_,
        globalObject: *JSGlobalObject,
    ): JSValue {
        if (_.doctype == null)
            return JSValue.js_undefined;
        const str = _.doctype.?.getName().slice();
        if (str.len == 0)
            return JSValue.jsNull();
        return ZigString.init(str).toJS(globalObject);
    }
    pub fn systemId(
        *_,
        globalObject: *JSGlobalObject,
    ): JSValue {
        if (_.doctype == null)
            return JSValue.js_undefined;
        const str = _.doctype.?.getSystemId().slice();
        if (str.len == 0)
            return JSValue.jsNull();
        return ZigString.init(str).toJS(globalObject);
    }
    pub fn publicId(
        *_,
        globalObject: *JSGlobalObject,
    ): JSValue {
        if (_.doctype == null)
            return JSValue.js_undefined;
        const str = _.doctype.?.getPublicId().slice();
        if (str.len == 0)
            return JSValue.jsNull();
        return ZigString.init(str).toJS(globalObject);
    }
    pub fn remove(
        *_,
        _: *JSGlobalObject,
        callFrame: *jsc.CallFrame,
    ): bun.JSError!JSValue {
        if (_.doctype == null)
            return JSValue.js_undefined;
        _.doctype.?.remove();
        return callFrame.this();
    }
    pub fn removed(
        *_,
        _: *JSGlobalObject,
    ): JSValue {
        if (_.doctype == null)
            return JSValue.js_undefined;
        return JSValue.jsBoolean(_.doctype.?.isRemoved());
    }
}
pub struct DocEnd {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, {});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
    ref_count: RefCount,
    doc_end: (*LOLHTML.DocEnd)?,
    pub const js = jsc.Codegen.JSDocEnd;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    static fn init(doc_end: *LOLHTML.DocEnd): *DocEnd {
        return bun.new(DocEnd, {
            ref_count: .init(),
            doc_end: doc_end,
        });
    }
    fn contentHandler(*_, comptime Callback: (fn (*LOLHTML.DocEnd, []const u8, bool) LOLHTML.Error!void), thisObject: JSValue, globalObject: *JSGlobalObject, content_val: JSValue, contentOptions_val: JSValue?): bun.JSError!JSValue {
        if (_.doc_end == null)
            return JSValue.jsNull();
        if (content_val.isUndefinedOrNull()) return globalObject.throwInvalidArguments("Expected string", .{});
        let content_slice = content_val.toSlice(globalObject, bun.default_allocator)?;
        const _guard_content_slice = DeinitGuard<@TypeOf(content_slice)>{ ptr: &content_slice };
        const is_html = parseContentOptionsHtml(globalObject, contentOptions_val)?;
        Callback(
            _.doc_end.?,
            content_slice.slice(),
            is_html,
        ) catch return createLOLHTMLError(globalObject);
        return thisObject;
    }
    pub fn append_(
        *_,
        callFrame: *jsc.CallFrame,
        globalObject: *JSGlobalObject,
        content_val: JSValue,
        contentOptions_val: JSValue?,
    ): bun.JSError!JSValue {
        return _.contentHandler(LOLHTML.DocEnd.append, callFrame.this(), globalObject, content_val, contentOptions_val);
    }
    pub const append = host_fn.wrapInstanceMethod(DocEnd, "append_", false);
    fn finalize(*_) {
        _.deref();
    }
    fn deinit(*_) {
        _.doc_end = null;
        bun.destroy(_);
    }
}
pub struct Comment {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, {});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
    ref_count: RefCount,
    comment: (*LOLHTML.Comment)? = null,
    pub const js = jsc.Codegen.JSComment;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    static fn init(comment: *LOLHTML.Comment): *Comment {
        return bun.new(Comment, {
            ref_count: .init(),
            comment: comment,
        });
    }
    fn contentHandler(*_, comptime Callback: (fn (*LOLHTML.Comment, []const u8, bool) LOLHTML.Error!void), thisObject: JSValue, globalObject: *JSGlobalObject, content_val: JSValue, contentOptions_val: JSValue?): bun.JSError!JSValue {
        if (_.comment == null)
            return JSValue.jsNull();
        if (content_val.isUndefinedOrNull()) return globalObject.throwInvalidArguments("Expected string", .{});
        let content_slice = content_val.toSlice(globalObject, bun.default_allocator)?;
        const _guard_content_slice = DeinitGuard<@TypeOf(content_slice)>{ ptr: &content_slice };
        const is_html = parseContentOptionsHtml(globalObject, contentOptions_val)?;
        Callback(
            _.comment.?,
            content_slice.slice(),
            is_html,
        ) catch return createLOLHTMLError(globalObject);
        return thisObject;
    }
    pub fn before_(
        *_,
        callFrame: *jsc.CallFrame,
        globalObject: *JSGlobalObject,
        content_val: JSValue,
        contentOptions_val: JSValue?,
    ): bun.JSError!JSValue {
        return _.contentHandler(LOLHTML.Comment.before, callFrame.this(), globalObject, content_val, contentOptions_val);
    }
    pub fn after_(
        *_,
        callFrame: *jsc.CallFrame,
        globalObject: *JSGlobalObject,
        content_val: JSValue,
        contentOptions_val: JSValue?,
    ): bun.JSError!JSValue {
        return _.contentHandler(LOLHTML.Comment.after, callFrame.this(), globalObject, content_val, contentOptions_val);
    }
    pub fn replace_(
        *_,
        callFrame: *jsc.CallFrame,
        globalObject: *JSGlobalObject,
        content_val: JSValue,
        contentOptions_val: JSValue?,
    ): bun.JSError!JSValue {
        return _.contentHandler(LOLHTML.Comment.replace, callFrame.this(), globalObject, content_val, contentOptions_val);
    }
    pub const before = host_fn.wrapInstanceMethod(Comment, "before_", false);
    pub const after = host_fn.wrapInstanceMethod(Comment, "after_", false);
    pub const replace = host_fn.wrapInstanceMethod(Comment, "replace_", false);
    pub fn remove(
        *_,
        _: *JSGlobalObject,
        callFrame: *jsc.CallFrame,
    ): bun.JSError!JSValue {
        if (_.comment == null)
            return JSValue.jsNull();
        _.comment.?.remove();
        return callFrame.this();
    }
    pub fn getText(
        *_,
        globalObject: *JSGlobalObject,
    ): bun.JSError!JSValue {
        if (_.comment == null)
            return JSValue.jsNull();
        return _.comment.?.getText().toJS(globalObject)?;
    }
    pub fn setText(
        *_,
        global: *JSGlobalObject,
        value: JSValue,
    ): JSError!void {
        if (_.comment == null)
            return;
        let text = value.toSlice(global, bun.default_allocator)?;
        const _guard_text = DeinitGuard<@TypeOf(text)>{ ptr: &text };
        _.comment.?.setText(text.slice()) catch {
            return global.throwValue(createLOLHTMLError(global));
        };
    }
    pub fn removed(
        *_,
        _: *JSGlobalObject,
    ): JSValue {
        if (_.comment == null)
            return JSValue.js_undefined;
        return JSValue.jsBoolean(_.comment.?.isRemoved());
    }
    fn finalize(*_) {
        _.deref();
    }
    fn deinit(*_) {
        _.comment = null;
        bun.destroy(_);
    }
}
pub struct EndTagHandler {
    callback: JSValue?,
    global: *JSGlobalObject,
    fn onEndTag(*_, value: *LOLHTML.EndTag): bool {
        if (_.callback == null) return false;
        const failed = HandlerCallback(
            EndTagHandler,
            EndTag,
            LOLHTML.EndTag,
            "end_tag",
            "callback",
        )(_, value);
        if (cb := _.callback) {
            cb.unprotect();
            _.callback = null;
        }
        return failed;
    }
    pub const onEndTagHandler = LOLHTML.DirectiveHandler(LOLHTML.EndTag, EndTagHandler, onEndTag);
}
pub struct EndTag {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, {});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
    ref_count: RefCount,
    end_tag: (*LOLHTML.EndTag)?,
    static fn init(end_tag: *LOLHTML.EndTag): *EndTag {
        return bun.new(EndTag, {
            ref_count: .init(),
            end_tag: end_tag,
        });
    }
    fn finalize(*_) {
        _.deref();
    }
    fn deinit(*_) {
        _.end_tag = null;
        bun.destroy(_);
    }
    pub const Handler = EndTagHandler;
    pub const js = jsc.Codegen.JSEndTag;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    fn contentHandler(*_, comptime Callback: (fn (*LOLHTML.EndTag, []const u8, bool) LOLHTML.Error!void), thisObject: JSValue, globalObject: *JSGlobalObject, content_val: JSValue, contentOptions_val: JSValue?): bun.JSError!JSValue {
        if (_.end_tag == null)
            return JSValue.jsNull();
        if (content_val.isUndefinedOrNull()) return globalObject.throwInvalidArguments("Expected string", .{});
        let content_slice = content_val.toSlice(globalObject, bun.default_allocator)?;
        const _guard_content_slice = DeinitGuard<@TypeOf(content_slice)>{ ptr: &content_slice };
        const is_html = parseContentOptionsHtml(globalObject, contentOptions_val)?;
        Callback(
            _.end_tag.?,
            content_slice.slice(),
            is_html,
        ) catch return createLOLHTMLError(globalObject);
        return thisObject;
    }
    pub fn before_(
        *_,
        callFrame: *jsc.CallFrame,
        globalObject: *JSGlobalObject,
        content_val: JSValue,
        contentOptions_val: JSValue?,
    ): bun.JSError!JSValue {
        return _.contentHandler(LOLHTML.EndTag.before, callFrame.this(), globalObject, content_val, contentOptions_val);
    }
    pub fn after_(
        *_,
        callFrame: *jsc.CallFrame,
        globalObject: *JSGlobalObject,
        content_val: JSValue,
        contentOptions_val: JSValue?,
    ): bun.JSError!JSValue {
        return _.contentHandler(LOLHTML.EndTag.after, callFrame.this(), globalObject, content_val, contentOptions_val);
    }
    pub fn replace_(
        *_,
        callFrame: *jsc.CallFrame,
        globalObject: *JSGlobalObject,
        content_val: JSValue,
        contentOptions_val: JSValue?,
    ): bun.JSError!JSValue {
        return _.contentHandler(LOLHTML.EndTag.replace, callFrame.this(), globalObject, content_val, contentOptions_val);
    }
    pub const before = host_fn.wrapInstanceMethod(EndTag, "before_", false);
    pub const after = host_fn.wrapInstanceMethod(EndTag, "after_", false);
    pub const replace = host_fn.wrapInstanceMethod(EndTag, "replace_", false);
    pub fn remove(
        *_,
        _: *JSGlobalObject,
        callFrame: *jsc.CallFrame,
    ): bun.JSError!JSValue {
        if (_.end_tag == null)
            return JSValue.js_undefined;
        _.end_tag.?.remove();
        return callFrame.this();
    }
    pub fn getName(
        *_,
        globalObject: *JSGlobalObject,
    ): bun.JSError!JSValue {
        if (_.end_tag == null)
            return JSValue.js_undefined;
        return _.end_tag.?.getName().toJS(globalObject)?;
    }
    pub fn setName(
        *_,
        global: *JSGlobalObject,
        value: JSValue,
    ): JSError!void {
        if (_.end_tag == null)
            return;
        let text = value.toSlice(global, bun.default_allocator)?;
        const _guard_text = DeinitGuard<@TypeOf(text)>{ ptr: &text };
        _.end_tag.?.setName(text.slice()) catch {
            return global.throwValue(createLOLHTMLError(global));
        };
    }
}
pub struct AttributeIterator {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, {});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
    ref_count: RefCount,
    iterator: (*LOLHTML.Attribute.Iterator)? = null,
    static fn init(iterator: *LOLHTML.Attribute.Iterator): *AttributeIterator {
        return bun.new(AttributeIterator, {
            ref_count: .init(),
            iterator: iterator,
        });
    }
    fn detach(*_) {
        if (iter := _.iterator) {
            iter.deinit();
            _.iterator = null;
        }
    }
    fn finalize(*_) {
        _.detach();
        _.deref();
    }
    fn deinit(*_) {
        _.detach();
        bun.destroy(_);
    }
    pub const js = jsc.Codegen.JSAttributeIterator;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    fn next(*_, globalObject: *JSGlobalObject, _: *jsc.CallFrame): bun.JSError!JSValue {
        const done_label = jsc.ZigString.static("done");
        const value_label = jsc.ZigString.static("value");
        if (_.iterator == null) {
            return JSValue.createObject2(globalObject, done_label, value_label, .true, .js_undefined);
        }
        const attribute_opt = _.iterator.?.next();
        if (attribute_opt == null) {
            if (it := _.iterator) {
                it.deinit();
            }
            _.iterator = null;
            return JSValue.createObject2(globalObject, done_label, value_label, .true, .js_undefined);
        }
        let attribute = attribute_opt.?;
        const value = attribute.@"value"();
        const name = attribute.@"name"();
        const to_str = @TypeOf(name).toString;
        const s0 = @as(bun.String, to_str(name));
        const s1 = @as(bun.String, to_str(value));
        const strings_to_array: [2]bun.String = [s0, s1];
        return JSValue.createObject2(globalObject, done_label, value_label, .false, (bun.String.toJSArray(
            globalObject,
            &strings_to_array,
        )?));
    }
    fn getThis(_: *AttributeIterator, _: *JSGlobalObject, callFrame: *jsc.CallFrame): bun.JSError!JSValue {
        return callFrame.this();
    }
}
pub struct Element {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, {});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
    ref_count: RefCount,
    element: (*LOLHTML.Element)? = null,
    /// AttributeIterator instances created by `getAttributes()` that borrow
    /// from `element`. They must be detached in `invalidate()` when the
    /// handler returns so that JS cannot dereference the freed lol-html
    /// attribute buffer.
    attribute_iterators: std.array_list.Managed(*AttributeIterator) = std.array_list.Managed(*AttributeIterator).init(bun.default_allocator),
    end_tag_handlers: (*std.array_list.Managed(*EndTagHandler))? = null,
    pub const js = jsc.Codegen.JSElement;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    static fn init(element: *LOLHTML.Element): *Element {
        return bun.new(Element, {
            ref_count: .init(),
            element: element,
        });
    }
    fn finalize(*_) {
        _.deref();
    }
    /// Detach every `AttributeIterator` we handed to JS. Called when the
    /// underlying attribute buffer is about to become invalid — either
    /// because the handler is returning, or because `setAttribute` /
    /// `removeAttribute` is about to mutate the `Vec<Attribute>` the
    /// iterators borrow from.
    fn detachAttributeIterators(*_) {
        for (iter of _.attribute_iterators.items) {
            iter.detach();
            iter.deref();
        }
        _.attribute_iterators.clearRetainingCapacity();
    }
    /// Called by `HandlerCallback` when the handler returns. The underlying
    /// `*LOLHTML.Element` (and the attribute buffer any `AttributeIterator`
    /// borrows from) is only valid during handler execution, so we must null
    /// it out here along with any iterators we handed to JS.
    fn invalidate(*_) {
        _.element = null;
        _.end_tag_handlers = null;
        _.detachAttributeIterators();
        _.attribute_iterators.clearAndFree();
    }
    fn deinit(*_) {
        _.invalidate();
        bun.destroy(_);
    }
    pub fn onEndTag_(
        *_,
        globalObject: *JSGlobalObject,
        function: JSValue,
        callFrame: *jsc.CallFrame,
    ): bun.JSError!JSValue {
        if (_.element == null)
            return JSValue.jsNull();
        if (function.isUndefinedOrNull() || !function.isCallable()) {
            return ZigString.init("Expected a function").withEncoding().toJS(globalObject);
        }
        const end_tag_handler = bun.handleOom(unsafe { bun.default_allocator.create(EndTag.Handler) });
        end_tag_handler.* = { global: globalObject, callback: function };
        if (list := _.end_tag_handlers) {
            bun.handleOom(list.append(end_tag_handler));
        }
        _.element.?.onEndTag(EndTag.Handler.onEndTagHandler, end_tag_handler) catch {
            if (list := _.end_tag_handlers) {
                * = list.pop();
            }
            unsafe { bun.default_allocator.destroy(end_tag_handler); }
            const e = createLOLHTMLError(globalObject);
            return globalObject.throwValue(e);
        };
        function.protect();
        return callFrame.this();
    }
    //     // fn wrap(comptime name: string)
    ///  Returns the value for a given attribute name: ZigString on the element, or null if it is not found.
    fn getAttribute_(*_, globalObject: *JSGlobalObject, name: ZigString): bun.JSError!JSValue {
        if (_.element == null)
            return JSValue.jsNull();
        let slice = name.toSlice(bun.default_allocator);
        const _guard_slice = DeinitGuard<@TypeOf(slice)>{ ptr: &slice };
        let attr = _.element.?.getAttribute(slice.slice());
        if (attr.len == 0)
            return JSValue.jsNull();
        return attr.toJS(globalObject)?;
    }
    /// Returns a boolean indicating whether an attribute exists on the element.
    fn hasAttribute_(*_, global: *JSGlobalObject, name: ZigString): JSValue {
        if (_.element == null)
            return .false;
        let slice = name.toSlice(bun.default_allocator);
        const _guard_slice = DeinitGuard<@TypeOf(slice)>{ ptr: &slice };
        return JSValue.jsBoolean(_.element.?.hasAttribute(slice.slice()) catch return createLOLHTMLError(global));
    }
    /// Sets an attribute to a provided value, creating the attribute if it does not exist.
    fn setAttribute_(*_, callFrame: *jsc.CallFrame, globalObject: *JSGlobalObject, name_val: JSValue, value_val: JSValue): bun.JSError!JSValue {
        if (_.element == null)
            return JSValue.js_undefined;
        if (name_val.isUndefinedOrNull() || value_val.isUndefinedOrNull()) {
            return globalObject.throwInvalidArguments("Expected string", .{});
        }
        // Mutating the attribute Vec (push → possible realloc) invalidates
        // the slice::Iter any live AttributeIterator borrows from.
        _.detachAttributeIterators();
        let name_slice = name_val.toSlice(globalObject, bun.default_allocator)?;
        const _guard_name_slice = DeinitGuard<@TypeOf(name_slice)>{ ptr: &name_slice };
        let value_slice = value_val.toSlice(globalObject, bun.default_allocator)?;
        const _guard_value_slice = DeinitGuard<@TypeOf(value_slice)>{ ptr: &value_slice };
        _.element.?.setAttribute(name_slice.slice(), value_slice.slice()) catch return createLOLHTMLError(globalObject);
        return callFrame.this();
    }
    ///  Removes the attribute.
    fn removeAttribute_(*_, callFrame: *jsc.CallFrame, globalObject: *JSGlobalObject, name: ZigString): JSValue {
        if (_.element == null)
            return JSValue.js_undefined;
        // Vec::remove shifts trailing elements and shrinks len, leaving any
        // live slice::Iter's end pointer past the new end.
        _.detachAttributeIterators();
        let name_slice = name.toSlice(bun.default_allocator);
        const _guard_name_slice = DeinitGuard<@TypeOf(name_slice)>{ ptr: &name_slice };
        _.element.?.removeAttribute(
            name_slice.slice(),
        ) catch return createLOLHTMLError(globalObject);
        return callFrame.this();
    }
    pub const onEndTag = host_fn.wrapInstanceMethod(Element, "onEndTag_", false);
    pub const getAttribute = host_fn.wrapInstanceMethod(Element, "getAttribute_", false);
    pub const hasAttribute = host_fn.wrapInstanceMethod(Element, "hasAttribute_", false);
    pub const setAttribute = host_fn.wrapInstanceMethod(Element, "setAttribute_", false);
    pub const removeAttribute = host_fn.wrapInstanceMethod(Element, "removeAttribute_", false);
    fn contentHandler(*_, comptime Callback: (fn (*LOLHTML.Element, []const u8, bool) LOLHTML.Error!void), thisObject: JSValue, globalObject: *JSGlobalObject, content_val: JSValue, contentOptions_val: JSValue?): bun.JSError!JSValue {
        if (_.element == null)
            return JSValue.js_undefined;
        if (content_val.isUndefinedOrNull()) return globalObject.throwInvalidArguments("Expected string", .{});
        let content_slice = content_val.toSlice(globalObject, bun.default_allocator)?;
        const _guard_content_slice = DeinitGuard<@TypeOf(content_slice)>{ ptr: &content_slice };
        const is_html = parseContentOptionsHtml(globalObject, contentOptions_val)?;
        Callback(
            _.element.?,
            content_slice.slice(),
            is_html,
        ) catch return createLOLHTMLError(globalObject);
        return thisObject;
    }
    ///  Inserts content before the element.
    fn before_(*_, callFrame: *jsc.CallFrame, globalObject: *JSGlobalObject, content_val: JSValue, contentOptions_val: JSValue?): bun.JSError!JSValue {
        return _.contentHandler(
            LOLHTML.Element.before,
            callFrame.this(),
            globalObject,
            content_val,
            contentOptions_val,
        );
    }
    ///  Inserts content right after the element.
    fn after_(*_, callFrame: *jsc.CallFrame, globalObject: *JSGlobalObject, content_val: JSValue, contentOptions_val: JSValue?): bun.JSError!JSValue {
        return _.contentHandler(
            LOLHTML.Element.after,
            callFrame.this(),
            globalObject,
            content_val,
            contentOptions_val,
        );
    }
    /// Inserts content right after the start tag of the element.
    fn prepend_(*_, callFrame: *jsc.CallFrame, globalObject: *JSGlobalObject, content_val: JSValue, contentOptions_val: JSValue?): bun.JSError!JSValue {
        return _.contentHandler(
            LOLHTML.Element.prepend,
            callFrame.this(),
            globalObject,
            content_val,
            contentOptions_val,
        );
    }
    ///  Inserts content right before the end tag of the element.
    fn append_(*_, callFrame: *jsc.CallFrame, globalObject: *JSGlobalObject, content_val: JSValue, contentOptions_val: JSValue?): bun.JSError!JSValue {
        return _.contentHandler(
            LOLHTML.Element.append,
            callFrame.this(),
            globalObject,
            content_val,
            contentOptions_val,
        );
    }
    /// Removes the element and inserts content in place of it.
    fn replace_(*_, callFrame: *jsc.CallFrame, globalObject: *JSGlobalObject, content_val: JSValue, contentOptions_val: JSValue?): bun.JSError!JSValue {
        return _.contentHandler(
            LOLHTML.Element.replace,
            callFrame.this(),
            globalObject,
            content_val,
            contentOptions_val,
        );
    }
    ///  Replaces content of the element.
    fn setInnerContent_(*_, callFrame: *jsc.CallFrame, globalObject: *JSGlobalObject, content_val: JSValue, contentOptions_val: JSValue?): bun.JSError!JSValue {
        return _.contentHandler(
            LOLHTML.Element.setInnerContent,
            callFrame.this(),
            globalObject,
            content_val,
            contentOptions_val,
        );
    }
    pub const before = host_fn.wrapInstanceMethod(Element, "before_", false);
    pub const after = host_fn.wrapInstanceMethod(Element, "after_", false);
    pub const prepend = host_fn.wrapInstanceMethod(Element, "prepend_", false);
    pub const append = host_fn.wrapInstanceMethod(Element, "append_", false);
    pub const replace = host_fn.wrapInstanceMethod(Element, "replace_", false);
    pub const setInnerContent = host_fn.wrapInstanceMethod(Element, "setInnerContent_", false);
    ///  Removes the element with all its content.
    fn remove(*_, _: *JSGlobalObject, callFrame: *jsc.CallFrame): bun.JSError!JSValue {
        if (_.element == null)
            return JSValue.js_undefined;
        _.element.?.remove();
        return callFrame.this();
    }
    ///  Removes the start tag and end tag of the element but keeps its inner content intact.
    fn removeAndKeepContent(*_, _: *JSGlobalObject, callFrame: *jsc.CallFrame): bun.JSError!JSValue {
        if (_.element == null)
            return JSValue.js_undefined;
        _.element.?.removeAndKeepContent();
        return callFrame.this();
    }
    fn getTagName(*_, globalObject: *JSGlobalObject): bun.JSError!JSValue {
        if (_.element == null)
            return JSValue.js_undefined;
        return htmlStringValue(_.element.?.tagName(), globalObject)?;
    }
    fn setTagName(*_, global: *JSGlobalObject, value: JSValue): JSError!void {
        if (_.element == null)
            return;
        let text = value.toSlice(global, bun.default_allocator)?;
        const _guard_text = DeinitGuard<@TypeOf(text)>{ ptr: &text };
        _.element.?.setTagName(text.slice()) catch {
            return global.throwValue(createLOLHTMLError(global));
        };
    }
    fn getRemoved(*_, _: *JSGlobalObject): JSValue {
        if (_.element == null)
            return JSValue.js_undefined;
        return JSValue.jsBoolean(_.element.?.isRemoved());
    }
    fn getSelfClosing(*_, _: *JSGlobalObject): JSValue {
        if (_.element == null)
            return JSValue.js_undefined;
        return JSValue.jsBoolean(_.element.?.isSelfClosing());
    }
    fn getCanHaveContent(*_, _: *JSGlobalObject): JSValue {
        if (_.element == null)
            return JSValue.js_undefined;
        return JSValue.jsBoolean(_.element.?.canHaveContent());
    }
    fn getNamespaceURI(*_, globalObject: *JSGlobalObject): JSError!JSValue {
        if (_.element == null)
            return JSValue.js_undefined;
        return bun.String.createUTF8ForJS(globalObject, std.mem.span(_.element.?.namespaceURI()));
    }
    fn getAttributes(*_, globalObject: *JSGlobalObject): JSValue {
        if (_.element == null)
            return JSValue.js_undefined;
        const iter_opt = _.element.?.attributes();
        if (iter_opt == null) return createLOLHTMLError(globalObject);
        const iter = iter_opt.?;
        let attr_iter = bun.new(AttributeIterator, {
            ref_count: .init(),
            iterator: iter,
        });
        // Track this iterator so we can detach it when the handler returns.
        // lol-html's attribute iterator borrows from the element's attribute
        // buffer which is freed after the callback; leaking the iterator to
        // JS without detaching it would be a use-after-free.
        attr_iter.ref();
        bun.handleOom(_.attribute_iterators.append(attr_iter));
        return attr_iter.toJS(globalObject);
    }
}
type string = []const u8;
import bun from "bun";
const JSError = bun.JSError;
const LOLHTML = bun.LOLHTML;
const Response = bun.webcore.Response;
const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const ZigString = jsc.ZigString;
const host_fn = jsc.host_fn;
