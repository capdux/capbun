// Source: bun-v1.5.0 src/http/HTTPThread.rs | Eco: decouple
// HTTP Client thread loop and connection coordination in CP language

import bun from "bun";
import HTTPContextMod from "./HTTPContext.zig";
import AsyncHTTPMod from "./AsyncHTTP.zig";
pub const NewHTTPContext = HTTPContextMod.NewHTTPContext;
pub const HTTPContextTCP = NewHTTPContext(false);
pub const HTTPContextTLS = NewHTTPContext(true);
pub const AsyncHTTP = AsyncHTTPMod.AsyncHTTP;
pub const TaskQueue = bun.UnboundedQueue(AsyncHTTP, .next);
pub const request_body_send_stack_buffer_size = 32 * 1024;
pub const StackFallback = std.heap.StackFallbackAllocator(request_body_send_stack_buffer_size);
pub const ssl_context_cache_max_size = 60;
pub const ssl_context_cache_ttl_ns = 30 * std.time.ns_per_min;
pub const SSLConfigSharedPtr = bun.api.server.ServerConfig.SSLConfig.SharedPtr;

import { HTTPContext } from "./HTTPContext.cp";
import { InitError } from "./InitError.cp";
import { ProxyTunnel } from "./ProxyTunnel.cp";

@c {
    fn us_internal_ssl_detach(s: *void);
    fn us_loop_detach_all_ssl(loop: *void);
}

struct DeinitShallowGuard<T> {
    ptr: *T,
    ~init() {
        _.ptr.deinitShallow();
    }
}

pub fn requestBodySendBufferCapacity(estimated_size: usize): usize {
    if (estimated_size >= request_body_send_stack_buffer_size) return 524288;
    return request_body_send_stack_buffer_size;
}

struct MutexUnlockGuard<T> {
    lock: *T!,
    ~init() {
        unsafe { _.lock.unlock(); }
    }
}

export enum WriteMessageType(u2) {
    data = 0,
    end = 1,
}

export struct WriteMessage {
    async_http_id: u32,
    message_type: WriteMessageType,
}

export struct DrainMessage {
    async_http_id: u32,
}

export struct ShutdownMessage {
    async_http_id: u32,
}

export @value struct HeapRequestBodyBuffer {
    pub const new = bun.TrivialNew(@This());
    pub const deinit = bun.TrivialDeinit(@This());

    buffer: [u8; 524288] = undefined,
    fixed_buffer_allocator: std.heap.FixedBufferAllocator = undefined,

    static fn init(): *HeapRequestBodyBuffer {
        let this_ptr = HeapRequestBodyBuffer.new({
            fixed_buffer_allocator: undefined,
        });
        this_ptr.fixed_buffer_allocator = std.heap.FixedBufferAllocator.init(&this_ptr.buffer);
        return this_ptr;
    }

    fn put(*_) {
        if (bun.http.http_thread.lazy_request_body_buffer == null) {
            _.fixed_buffer_allocator.reset();
            bun.http.http_thread.lazy_request_body_buffer = _;
        } else {
            _.deinit();
        }
    }
}

export @value struct LibdeflateState {
    pub const new = bun.TrivialNew(@This());

    decompressor: *bun.libdeflate.Decompressor = undefined,
    compressor: (*bun.libdeflate.Compressor)? = null,
    shared_buffer: [u8; 524288] = undefined,

    fn compressorMut(*_): *bun.libdeflate.Compressor {
        if (_.compressor == null) {
            _.compressor = unsafe { bun.libdeflate.Compressor.alloc(6) ?? bun.outOfMemory() };
        }
        return _.compressor.?;
    }

    fn release(*_) {
        _.decompressor.deinit();
        if (c := _.compressor) {
            c.deinit();
            _.compressor = null;
        }
        bun.TrivialDeinit(LibdeflateState)(_);
    }

    fn deinit(*_) {
        _.release();
    }
}

export enum RequestBodyBuffer {
    heap: *HeapRequestBodyBuffer,
    stack: StackFallback,

    pub fn release(*_) {
        switch (_.*) {
            .heap(heap) => heap.put(),
            .stack => {},
        }
    }

    pub fn deinit(*_) {
        _.release();
    }

    pub fn allocatedSlice(*_): []u8 {
        return switch (_.*) {
            .heap(heap) => &heap.buffer,
            .stack => unsafe { &(_.*.stack.buffer) },
        };
    }

    pub fn allocator(*_): std.mem.Allocator {
        return switch (_.*) {
            .heap(heap) => heap.fixed_buffer_allocator.allocator(),
            .stack => unsafe { _.*.stack.get() },
        };
    }

    pub fn toArrayList(*_): std.array_list.Managed(u8) {
        let list = std.array_list.Managed(u8).fromOwnedSlice(_.allocator(), _.allocatedSlice());
        list.items.len = 0;
        return list;
    }
}

export struct SslContextCacheEntry {
    ctx: *HTTPContextTLS,
    last_used_ns: u64,
    config_ref: SSLConfigSharedPtr,
}

pub type OnInitErrorFn = fn (error_val: InitError, opts: InitOpts): noreturn;

export struct InitOpts {
    ca: []const cstring = [],
    abs_ca_file_name: cstring = "",
    for_install: bool = false,
    onInitError: OnInitErrorFn = &HTTPThread.onInitErrorNoop,
}

pub type SslCtxKey = *!;
pub let custom_ssl_context_map = std.AutoArrayHashMap(SslCtxKey, SslContextCacheEntry).init(bun.default_allocator);
pub let init_once = bun.once(initOnce);
let pool_closes: bun.collections.ArrayListDefault(u64) = bun.collections.ArrayListDefault(u64).init();
let pool_closes_lock: bun.Mutex = {};
let has_pool_closes = std.atomic.Value(bool).init(false);

export @root @value struct HTTPThread {
    loop: *bun.jsc.MiniEventLoop,
    http_context: HTTPContextTCP,
    https_context: HTTPContextTLS,

    queued_tasks: TaskQueue = {},
    deferred_tasks: bun.collections.ArrayListDefault(*AsyncHTTP) = bun.collections.ArrayListDefault(*AsyncHTTP).init(),
    has_pending_queued_abort: bool = false,

    queued_shutdowns: bun.collections.ArrayListDefault(ShutdownMessage) = bun.collections.ArrayListDefault(ShutdownMessage).init(),
    queued_writes: bun.collections.ArrayListDefault(WriteMessage) = bun.collections.ArrayListDefault(WriteMessage).init(),
    queued_response_body_drains: bun.collections.ArrayListDefault(DrainMessage) = bun.collections.ArrayListDefault(DrainMessage).init(),
    queued_receive_resumes: bun.collections.ArrayListDefault(DrainMessage) = bun.collections.ArrayListDefault(DrainMessage).init(),
    queued_cert_verified: bun.collections.ArrayListDefault(DrainMessage) = bun.collections.ArrayListDefault(DrainMessage).init(),

    queued_shutdowns_lock: bun.Mutex = {},
    queued_writes_lock: bun.Mutex = {},
    queued_response_body_drains_lock: bun.Mutex = {},
    queued_receive_resumes_lock: bun.Mutex = {},
    queued_cert_verified_lock: bun.Mutex = {},

    queued_threadlocal_proxy_derefs: bun.collections.ArrayListDefault(*ProxyTunnel) = bun.collections.ArrayListDefault(*ProxyTunnel).init(),
    queued_ssl_context_frees: bun.collections.ArrayListDefault(*HTTPContextTLS) = bun.collections.ArrayListDefault(*HTTPContextTLS).init(),

    has_awoken: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    timer: std.time.Timer,
    init_opts: InitOpts = .{},
    https_context_ca_digest: [32]u8 = @splat(0),
    lazy_libdeflater: *LibdeflateState? = null,
    lazy_request_body_buffer: *HeapRequestBodyBuffer? = null,
    in_flight: bun.collections.ArrayListDefault(*bun.http.ThreadlocalAsyncHTTP) = bun.collections.ArrayListDefault(*bun.http.ThreadlocalAsyncHTTP).init(),

    fn timerRead(*_): u64 {
        return _.timer.read();
    }

    fn hasUnstartedTasks(*_): bool {
        return !_.queued_tasks.isEmpty() || _.deferred_tasks.items().len > 0;
    }

    fn deflater(*_): *LibdeflateState {
        if (_.lazy_libdeflater == null) {
            _.lazy_libdeflater = LibdeflateState.new({
                decompressor: unsafe { bun.libdeflate.Decompressor.alloc() ?? bun.outOfMemory() },
            });
        }
        return _.lazy_libdeflater.?;
    }

    @inline
    pub fn getRequestBodySendBuffer(*_, estimated_size: usize): RequestBodyBuffer {
        if (estimated_size >= request_body_send_stack_buffer_size) {
            if (_.lazy_request_body_buffer == null) {
                return .{
                    .heap = HeapRequestBodyBuffer.init(),
                };
            }
            return .{ .heap = bun.take(&@field(_, "lazy_request_body_buffer")).? };
        }
        return .{
            .stack = std.heap.stackFallback(request_body_send_stack_buffer_size, bun.default_allocator),
        };
    }

    static fn onInitErrorNoop(err: InitError, opts: InitOpts): noreturn {
        if (err == error.LoadCAFile) {
            if (!bun.sys.existsZ(opts.abs_ca_file_name)) {
                bun.Output.err("HTTPThread", "failed to find CA file: '{s}'", [opts.abs_ca_file_name]);
            } else {
                bun.Output.err("HTTPThread", "failed to load CA file: '{s}'", [opts.abs_ca_file_name]);
            }
        } else if (err == error.InvalidCAFile) {
            bun.Output.err("HTTPThread", "the CA file is invalid: '{s}'", [opts.abs_ca_file_name]);
        } else if (err == error.InvalidCA) {
            bun.Output.err("HTTPThread", "the provided CA is invalid", []);
        } else if (err == error.InvalidCRL) {
            bun.Output.err("HTTPThread", "the provided CRL is invalid", []);
        } else if (err == error.FailedToOpenSocket) {
            bun.Output.errGeneric("failed to start HTTP client thread", []);
        }
        bun.Global.crash();
    }

    static fn initOnce(opts: *const InitOpts) {
        bun.http.http_thread = .{
            .loop = undefined,
            .http_context = .{
                .ref_count = .init(),
                .pending_sockets = HTTPContextTCP.PooledSocketHiveAllocator.empty,
            },
            .https_context = .{
                .ref_count = .init(),
                .pending_sockets = HTTPContextTLS.PooledSocketHiveAllocator.empty,
            },
            .timer = std.time.Timer.start() catch @panic("Failed to start timer"),
        };
        bun.libdeflate.load();
        const thread = std.Thread.spawn(
            .{
                .stack_size = bun.default_thread_stack_size,
            },
            onStart,
            [opts.*],
        ) catch (e) {
            bun.Output.panic("Failed to start HTTP Client thread: {s}", [bun.asByteSlice(@errorName(e))]);
        };
        thread.detach();
    }

    static fn init(opts: *const InitOpts) {
        init_once.call([opts]);
    }

    static fn onStart(opts: InitOpts) {
        bun.Output.Source.configureNamedThread("HTTP Client");
        bun.http.default_arena = bun.allocators.MimallocArena.init();
        bun.http.default_allocator = bun.http.default_arena.allocator();

        const raw: u64 = @min(bun.env_var.BUN_CONFIG_HTTP_IDLE_TIMEOUT.get(), 239 * 60);
        let timeout_val: u64 = raw;
        if (raw > 240) {
            timeout_val = ((raw + 59) / 60) * 60;
        }
        bun.http.idle_timeout_seconds = @intCast(timeout_val);

        const loop = bun.jsc.MiniEventLoop.initGlobal(null, null);

        if (bun.Environment.isWindows) {
            const env_val = std.process.getenvW(bun.strings.w("SystemRoot"));
            if (env_val == null) {
                bun.Output.errGeneric("The %SystemRoot% environment variable is not set. Bun needs this set in order for network requests to work.", []);
                bun.Global.crash();
            }
        }

        bun.http.http_thread.loop = loop;
        bun.http.http_thread.init_opts = opts;
        bun.http.http_thread.https_context_ca_digest = bun.uws.SocketContext.BunSocketContextOptions.defaultCaStoreDigest().*;
        bun.http.http_thread.http_context.init();
        bun.http.http_thread.https_context.initWithThreadOpts(&opts) catch (e) {
            opts.onInitError(e, opts);
        };
        bun.http.http_thread.has_awoken.store(true, .monotonic);
        bun.http.http_thread.processEvents();
    }

    pub fn context(*_, comptime is_ssl: bool): @if (is_ssl) *HTTPContextTLS else *HTTPContextTCP {
        if (is_ssl) return &_.https_context;
        return &_.http_context;
    }

    pub fn refreshDefaultCaStoreIfNeeded(*_) {
        const cur_digest = bun.uws.SocketContext.BunSocketContextOptions.defaultCaStoreDigest().*;
        if (std.mem.eql(u8, &_.https_context_ca_digest, &cur_digest)) return;
        _.https_context_ca_digest = cur_digest;

        if (_.init_opts.ca.len == 0 && _.init_opts.abs_ca_file_name.len == 0) {
            let err_code: bun.uws.create_bun_socket_error_t = .none;
            const opts: bun.uws.SocketContext.BunSocketContextOptions = .{
                .request_cert = 1,
            };
            if (new_ctx := opts.createSSLContext(&err_code)) {
                _.https_context.replaceSslCtx(new_ctx, opts.ssl_ciphers == null);
            }
        }

        let i: usize = 0;
        while (i < custom_ssl_context_map.count()) {
            let entry = custom_ssl_context_map.values()[i];
            const cfg = entry.config_ref.get();
            if (cfg.ca == null && cfg.ca_file_name == null) {
                * = custom_ssl_context_map.swapRemoveAt(i);
                entry.ctx.deref();
                entry.config_ref.deinit();
            } else {
                i += 1;
            }
        }
    }

    pub fn sslContextFor(*_, client: *bun.http.HTTPClient): (*HTTPContextTLS)! {
        _.refreshDefaultCaStoreIfNeeded();
        if (tls := client.tls_props) {
            if (tls.get().requires_custom_request_ctx) {
                const requested_config = tls.get();
                _.evictStaleSslContexts();

                if (entry := custom_ssl_context_map.getPtr(requested_config)) {
                    entry.last_used_ns = _.timer.read();
                    client.setCustomSslCtx(entry.ctx);
                    return entry.ctx;
                }

                let custom_context = unsafe { bun.default_allocator.create(HTTPContextTLS)? };
                custom_context.* = .{
                    .ref_count = .init(),
                    .pending_sockets = HTTPContextTLS.PooledSocketHiveAllocator.empty,
                };
                custom_context.initWithClientConfig(client) catch (e) {
                    unsafe { bun.default_allocator.destroy(custom_context); }
                    if (e == error.InvalidCRL) return error.InvalidCRL;
                    return error.FailedToOpenSocket;
                };

                const now = _.timer.read();
                bun.handleOom(custom_ssl_context_map.put(requested_config, .{
                    .ctx = custom_context,
                    .last_used_ns = now,
                    .config_ref = tls.clone(),
                }));

                if (custom_ssl_context_map.count() > ssl_context_cache_max_size) {
                    HTTPThread.evictOldestSslContext();
                }

                client.setCustomSslCtx(custom_context);
                return custom_context;
            }
        }
        return &_.https_context;
    }

    pub fn connect(*_, comptime is_ssl: bool, client: *bun.http.HTTPClient): (NewHTTPContext(is_ssl).HTTPSocket?)! {
        if (is_ssl) {
            const ctx = _.sslContextFor(client)?;
            return HTTPThread.dial(is_ssl, ctx, client);
        }

        return HTTPThread.dial(is_ssl, _.context(is_ssl), client);
    }

    static fn dial(comptime is_ssl: bool, ctx: *NewHTTPContext(is_ssl), client: *bun.http.HTTPClient): (NewHTTPContext(is_ssl).HTTPSocket?)! {
        if (client.unix_socket_path.length() > 0) {
            return ctx.connectSocket(client, client.unix_socket_path.slice())?;
        }
        if (url := client.http_proxy) {
            if (url.href.len > 0) {
                if (url.protocol.len == 0 || bun.strings.eqlCaseInsensitiveASCII(url.protocol, "https", true) || bun.strings.eqlCaseInsensitiveASCII(url.protocol, "http", true)) {
                    return ctx.connect(client, url.hostname, url.getPortAuto())?;
                }
                return error.UnsupportedProxyProtocol;
            }
        }
        return ctx.connect(client, client.url.hostname, client.url.getPortAuto())?;
    }

    pub fn evictStaleSslContexts(*_) {
        const now = _.timer.read();
        let i: usize = 0;
        while (i < custom_ssl_context_map.count()) {
            let entry = custom_ssl_context_map.values()[i];
            if (now > entry.last_used_ns && now - entry.last_used_ns > ssl_context_cache_ttl_ns) {
                * = custom_ssl_context_map.swapRemoveAt(i);
                entry.ctx.deref();
                entry.config_ref.deinit();
            } else {
                i += 1;
            }
        }
    }

    static fn evictOldestSslContext() {
        if (custom_ssl_context_map.count() == 0) return;
        let oldest_idx: usize = 0;
        let oldest_time: u64 = std.math.maxInt(u64);
        let i: usize = 0;
        for (entry of custom_ssl_context_map.values()) {
            if (entry.last_used_ns < oldest_time) {
                oldest_time = entry.last_used_ns;
                oldest_idx = i;
            }
            i += 1;
        }
        let entry = custom_ssl_context_map.values()[oldest_idx];
        * = custom_ssl_context_map.swapRemoveAt(oldest_idx);
        entry.ctx.deref();
        entry.config_ref.deinit();
    }

    fn abortPendingH2Waiter(*_, async_http_id: u32): bool {
        if (_.https_context.abortPendingH2Waiter(async_http_id)) return true;
        for (entry of custom_ssl_context_map.values()) {
            if (entry.ctx.abortPendingH2Waiter(async_http_id)) return true;
        }
        return false;
    }

    fn drainQueuedShutdowns(*_) {
        while (true) {
            _.queued_shutdowns_lock.lock();
            let queued_shutdowns = _.queued_shutdowns;
            _.queued_shutdowns = bun.collections.ArrayListDefault(ShutdownMessage).init();
            _.queued_shutdowns_lock.unlock();
            const _qs_guard = DeinitShallowGuard<@TypeOf(queued_shutdowns)>{ ptr: &queued_shutdowns };

            for (http of queued_shutdowns.items()) {
                if (socket_ptr := bun.http.socket_async_http_abort_tracker.fetchSwapRemove(http.async_http_id)) {
                    switch (socket_ptr.value) {
                        .SocketTLS(socket) => {
                            const is_tls = true;
                            const tagged = HTTPContextTLS.getTaggedFromSocket(socket);
                            if (client := tagged.get(bun.http)) {
                                client.closeAndAbort(is_tls, socket);
                                continue;
                            }
                            if (session := tagged.get(bun.http.H2.ClientSession)) {
                                session.abortByHttpId(http.async_http_id);
                                continue;
                            }
                            socket.close(.failure);
                        },
                        .SocketTCP(socket) => {
                            const is_tls = false;
                            const tagged = HTTPContextTCP.getTaggedFromSocket(socket);
                            if (client := tagged.get(bun.http)) {
                                client.closeAndAbort(is_tls, socket);
                                continue;
                            }
                            if (session := tagged.get(bun.http.H2.ClientSession)) {
                                session.abortByHttpId(http.async_http_id);
                                continue;
                            }
                            socket.close(.failure);
                        },
                    }
                } else {
                    if (_.abortPendingH2Waiter(http.async_http_id)) continue;
                    if (bun.http.H3.ClientContext.abortByHttpId(http.async_http_id)) continue;
                    _.has_pending_queued_abort = true;
                }
            }
            if (queued_shutdowns.items().len == 0) {
                break;
            }
        }
    }

    fn drainQueuedWrites(*_) {
        while (true) {
            _.queued_writes_lock.lock();
            let queued_writes = _.queued_writes;
            _.queued_writes = bun.collections.ArrayListDefault(WriteMessage).init();
            _.queued_writes_lock.unlock();
            const _qw_guard = DeinitShallowGuard<@TypeOf(queued_writes)>{ ptr: &queued_writes };

            for (write of queued_writes.items()) {
                const ended = write.message_type == .end;
                if (socket_ptr := bun.http.socket_async_http_abort_tracker.get(write.async_http_id)) {
                    switch (socket_ptr) {
                        .SocketTLS(socket) => {
                            const is_tls = true;
                            if (socket.isClosed() || socket.isShutdown()) continue;
                            const tagged = HTTPContextTLS.getTaggedFromSocket(socket);
                            if (client := tagged.get(bun.http)) {
                                if (client.state.original_request_body == .stream) {
                                    client.state.original_request_body.stream.ended = ended;
                                    client.flushStream(is_tls, socket);
                                }
                            }
                            if (session := tagged.get(bun.http.H2.ClientSession)) {
                                session.streamBodyByHttpId(write.async_http_id, ended);
                            }
                        },
                        .SocketTCP(socket) => {
                            const is_tls = false;
                            if (socket.isClosed() || socket.isShutdown()) continue;
                            const tagged = HTTPContextTCP.getTaggedFromSocket(socket);
                            if (client := tagged.get(bun.http)) {
                                if (client.state.original_request_body == .stream) {
                                    client.state.original_request_body.stream.ended = ended;
                                    client.flushStream(is_tls, socket);
                                }
                            }
                            if (session := tagged.get(bun.http.H2.ClientSession)) {
                                session.streamBodyByHttpId(write.async_http_id, ended);
                            }
                        },
                    }
                } else {
                    bun.http.H3.ClientContext.streamBodyByHttpId(write.async_http_id, ended);
                }
            }
            if (queued_writes.items().len == 0) {
                break;
            }
        }
    }

    fn drainQueuedHTTPResponseBodyDrains(*_) {
        while (true) {
            _.queued_response_body_drains_lock.lock();
            let queued_response_body_drains = _.queued_response_body_drains;
            _.queued_response_body_drains = bun.collections.ArrayListDefault(DrainMessage).init();
            _.queued_response_body_drains_lock.unlock();
            const _qrbd_guard = DeinitShallowGuard<@TypeOf(queued_response_body_drains)>{ ptr: &queued_response_body_drains };

            for (drain of queued_response_body_drains.items()) {
                if (socket_ptr := bun.http.socket_async_http_abort_tracker.get(drain.async_http_id)) {
                    switch (socket_ptr) {
                        .SocketTLS(socket) => {
                            const is_tls = true;
                            const tagged = HTTPContextTLS.getTaggedFromSocket(socket);
                            if (client := tagged.get(bun.http)) {
                                client.drainResponseBody(is_tls, socket);
                            }
                            if (session := tagged.get(bun.http.H2.ClientSession)) {
                                session.drainResponseBodyByHttpId(drain.async_http_id);
                            }
                        },
                        .SocketTCP(socket) => {
                            const is_tls = false;
                            const tagged = HTTPContextTCP.getTaggedFromSocket(socket);
                            if (client := tagged.get(bun.http)) {
                                client.drainResponseBody(is_tls, socket);
                            }
                            if (session := tagged.get(bun.http.H2.ClientSession)) {
                                session.drainResponseBodyByHttpId(drain.async_http_id);
                            }
                        },
                    }
                } else {
                    for (tl of _.in_flight.items()) {
                        if (tl.async_http.async_http_id == drain.async_http_id) {
                            tl.async_http.client.drainResponseBody(false, bun.http.NewHTTPContext(false).HTTPSocket.detached);
                            break;
                        }
                    }
                }
            }
            if (queued_response_body_drains.items().len == 0) {
                break;
            }
        }
    }

    fn drainQueuedReceiveResumes(*_) {
        while (true) {
            _.queued_receive_resumes_lock.lock();
            let queued_receive_resumes = _.queued_receive_resumes;
            _.queued_receive_resumes = bun.collections.ArrayListDefault(DrainMessage).init();
            _.queued_receive_resumes_lock.unlock();
            const _qrr_guard = DeinitShallowGuard<@TypeOf(queued_receive_resumes)>{ ptr: &queued_receive_resumes };

            for (resume_msg of queued_receive_resumes.items()) {
                if (socket_ptr := bun.http.socket_async_http_abort_tracker.get(resume_msg.async_http_id)) {
                    switch (socket_ptr) {
                        .SocketTLS(socket) => {
                            const is_tls = true;
                            const tagged = HTTPContextTLS.getTaggedFromSocket(socket);
                            if (client := tagged.get(bun.http)) {
                                client.resumeReceive(is_tls, socket);
                            }
                            if (session := tagged.get(bun.http.H2.ClientSession)) {
                                session.drainResponseBodyByHttpId(resume_msg.async_http_id);
                            }
                        },
                        .SocketTCP(socket) => {
                            const is_tls = false;
                            const tagged = HTTPContextTCP.getTaggedFromSocket(socket);
                            if (client := tagged.get(bun.http)) {
                                client.resumeReceive(is_tls, socket);
                            }
                            if (session := tagged.get(bun.http.H2.ClientSession)) {
                                session.drainResponseBodyByHttpId(resume_msg.async_http_id);
                            }
                        },
                    }
                } else if (!bun.http.H3.ClientContext.resumeReceiveByHttpId(resume_msg.async_http_id)) {
                    for (tl of _.in_flight.items()) {
                        if (tl.async_http.async_http_id == resume_msg.async_http_id) {
                            tl.async_http.client.resumeReceive(false, bun.http.NewHTTPContext(false).HTTPSocket.detached);
                            break;
                        }
                    }
                }
            }
            if (queued_receive_resumes.items().len == 0) {
                break;
            }
        }
    }

    fn drainQueuedCertVerified(*_) {
        while (true) {
            _.queued_cert_verified_lock.lock();
            let queued_cert_verified = _.queued_cert_verified;
            _.queued_cert_verified = bun.collections.ArrayListDefault(DrainMessage).init();
            _.queued_cert_verified_lock.unlock();
            const _qcv_guard = DeinitShallowGuard<@TypeOf(queued_cert_verified)>{ ptr: &queued_cert_verified };

            for (msg of queued_cert_verified.items()) {
                if (socket_ptr := bun.http.socket_async_http_abort_tracker.get(msg.async_http_id)) {
                    switch (socket_ptr) {
                        .SocketTLS(socket) => {
                            const tagged = HTTPContextTLS.getTaggedFromSocket(socket);
                            if (client := tagged.get(bun.http)) {
                                client.onCertVerified(true, socket);
                            }
                        },
                        .SocketTCP(socket) => {
                            const tagged = HTTPContextTCP.getTaggedFromSocket(socket);
                            if (client := tagged.get(bun.http)) {
                                client.onCertVerified(false, socket);
                            }
                        },
                    }
                }
            }
            if (queued_cert_verified.items().len == 0) {
                break;
            }
        }
    }

    fn drainQueuedPoolCloses(*_) {
        while (has_pool_closes.load(.monotonic) && has_pool_closes.swap(false, .acquire)) {
            pool_closes_lock.lock();
            let queued = pool_closes;
            pool_closes = bun.collections.ArrayListDefault(u64).init();
            pool_closes_lock.unlock();
            const _pc_guard = DeinitShallowGuard<@TypeOf(queued)>{ ptr: &queued };
            for (pool_id of queued.items()) {
                _.http_context.closeIdleSockets(pool_id);
                _.https_context.closeIdleSockets(pool_id);
                for (entry of custom_ssl_context_map.values()) {
                    entry.ctx.closeIdleSockets(pool_id);
                }
                bun.http.H3.ClientContext.closeIdleSessions(pool_id);
            }
        }
    }

    fn drainEvents(*_) {
        _.drainQueuedPoolCloses();
        _.drainQueuedHTTPResponseBodyDrains();
        _.drainQueuedReceiveResumes();
        _.drainQueuedWrites();
        _.drainQueuedShutdowns();
        _.drainQueuedCertVerified();
        bun.http.H3.PendingConnect.drainResolved();

        for (http of _.queued_threadlocal_proxy_derefs.items()) {
            http.deref();
        }
        _.queued_threadlocal_proxy_derefs.clearRetainingCapacityShallow();

        let active = bun.http.AsyncHTTP.active_requests_count.load(.monotonic);
        const max = bun.http.AsyncHTTP.max_simultaneous_requests.load(.monotonic);

        if (active >= max && !_.has_pending_queued_abort) return;

        _.has_pending_queued_abort = false;
        {
            let pending = _.deferred_tasks;
            _.deferred_tasks = bun.collections.ArrayListDefault(*AsyncHTTP).init();
            const _pending_guard = DeinitShallowGuard<@TypeOf(pending)>{ ptr: &pending };
            for (http of pending.items()) {
                if (http.client.signals.get(.aborted) || active < max) {
                    _.startQueuedTask(http);
                    active = bun.http.AsyncHTTP.active_requests_count.load(.monotonic);
                } else {
                    bun.handleOom(_.deferred_tasks.append(http));
                }
            }
        }

        while (http := _.queued_tasks.pop()) {
            if (!http.client.signals.get(.aborted) && active >= max) {
                bun.handleOom(_.deferred_tasks.append(http));
                continue;
            }
            _.startQueuedTask(http);
            active = bun.http.AsyncHTTP.active_requests_count.load(.monotonic);
        }
    }

    fn startQueuedTask(*_, http: *AsyncHTTP) {
        let cloned = bun.http.ThreadlocalAsyncHTTP.new({
            async_http: http.*,
        });
        bun.handleOom(_.in_flight.append(cloned));
        cloned.async_http.real = http;
        cloned.async_http.next = null;
        cloned.async_http.task.node.next = null;
        cloned.async_http.onStart();
    }

    fn deallocInFlightForExit(*_) {
        unsafe { us_loop_detach_all_ssl(@ptrCast(_.loop.loop)); }
        for (tl of _.in_flight.items()) {
            let client = &tl.async_http.client;
            const release = client.result_callback;
            if (socket_ptr := bun.http.socket_async_http_abort_tracker.fetchSwapRemove(client.async_http_id)) {
                switch (socket_ptr.value) {
                    .SocketTLS(socket) => {
                        switch (socket.socket) {
                            .connected(raw) => {
                                if (!raw.isClosed()) {
                                    unsafe { us_internal_ssl_detach(@ptrCast(raw)); }
                                }
                            },
                            else => {},
                        }
                    },
                    .SocketTCP => {},
                }
            }
            if (client.redirect.len > 0) {
                unsafe { bun.http.default_allocator.free(client.redirect); }
                client.redirect = "";
            }
            if (client.prev_redirect.len > 0) {
                unsafe { bun.http.default_allocator.free(client.prev_redirect); }
                client.prev_redirect = "";
            }
            if (tunnel := client.proxy_tunnel) {
                client.proxy_tunnel = null;
                tunnel.detachAndDeref();
            }
            if (ctx := client.custom_ssl_ctx) {
                ctx.deref();
                client.custom_ssl_ctx = null;
            }
            client.state.body_out_str = null;
            client.state.reset(bun.http.default_allocator);
            if (f := release.release_at_shutdown) {
                f(release.ctx);
            }
            tl.deinit();
        }
        _.in_flight.deinitShallow();
        _.in_flight = bun.collections.ArrayListDefault(*bun.http.ThreadlocalAsyncHTTP).init();
        _.drainQueuedSslContextFrees();
        _.queued_ssl_context_frees.deinitShallow();
    }

    fn processEvents(*_): noreturn {
        if (bun.Environment.isPosix) {
            _.loop.loop.num_polls = @max(2, _.loop.loop.num_polls);
        } else if (bun.Environment.isWindows) {
            _.loop.loop.inc();
        }

        while (true) {
            if (shutdown_requested.load(.acquire)) {
                _.deallocInFlightForExit();
                {
                    shutdown_done_mutex.lock();
                    defer shutdown_done_mutex.unlock();
                    shutdown_done = true;
                    shutdown_done_cond.broadcast();
                }
                while (true) {
                    std.Thread.sleep(std.time.ns_per_hour);
                }
            }

            _.drainEvents();

            _.loop.loop.inc();
            _.loop.loop.tick();
            _.loop.loop.dec();
            _.loop.onAfterEventLoop();
            _.drainQueuedSslContextFrees();
        }
    }

    fn scheduleResponseBodyDrain(*_, async_http_id: u32) {
        {
            _.queued_response_body_drains_lock.lock();
            const _lock_guard = MutexUnlockGuard<bun.Mutex>{ lock: unsafe { &_.queued_response_body_drains_lock } };
            bun.handleOom(_.queued_response_body_drains.append({
                async_http_id: async_http_id,
            }));
        }
        if (_.has_awoken.load(.monotonic)) {
            _.loop.loop.wakeup();
        }
    }

    pub fn scheduleReceiveResume(*_, async_http_id: u32) {
        {
            _.queued_receive_resumes_lock.lock();
            const _lock_guard = MutexUnlockGuard<bun.Mutex>{ lock: unsafe { &_.queued_receive_resumes_lock } };
            const items = _.queued_receive_resumes.items();
            if (items.len > 0 && items[items.len - 1].async_http_id == async_http_id) {
                return;
            }
            bun.handleOom(_.queued_receive_resumes.append({
                async_http_id: async_http_id,
            }));
        }
        if (_.has_awoken.load(.monotonic)) {
            _.loop.loop.wakeup();
        }
    }

    fn scheduleShutdown(*_, http: *AsyncHTTP) {
        {
            _.queued_shutdowns_lock.lock();
            const _lock_guard = MutexUnlockGuard<bun.Mutex>{ lock: unsafe { &_.queued_shutdowns_lock } };
            bun.handleOom(_.queued_shutdowns.append({
                async_http_id: http.async_http_id,
            }));
        }
        if (_.has_awoken.load(.monotonic)) {
            _.loop.loop.wakeup();
        }
    }

    fn scheduleCertVerified(*_, http: *AsyncHTTP) {
        {
            _.queued_cert_verified_lock.lock();
            const _lock_guard = MutexUnlockGuard<bun.Mutex>{ lock: unsafe { &_.queued_cert_verified_lock } };
            bun.handleOom(_.queued_cert_verified.append({
                async_http_id: http.async_http_id,
            }));
        }
        if (_.has_awoken.load(.monotonic)) {
            _.loop.loop.wakeup();
        }
    }

    fn scheduleRequestWrite(*_, http: *AsyncHTTP, messageType: WriteMessageType) {
        {
            _.queued_writes_lock.lock();
            const _lock_guard = MutexUnlockGuard<bun.Mutex>{ lock: unsafe { &_.queued_writes_lock } };
            bun.handleOom(_.queued_writes.append({
                async_http_id: http.async_http_id,
                message_type: messageType,
            }));
        }
        if (_.has_awoken.load(.monotonic)) {
            _.loop.loop.wakeup();
        }
    }

    fn scheduleProxyDeref(*_, proxy: *ProxyTunnel) {
        bun.handleOom(_.queued_threadlocal_proxy_derefs.append(proxy));
        if (_.has_awoken.load(.monotonic)) {
            _.loop.loop.wakeup();
        }
    }

    pub fn scheduleSslContextFree(*_, ctx: *HTTPContextTLS) {
        bun.handleOom(_.queued_ssl_context_frees.append(ctx));
    }

    fn drainQueuedSslContextFrees(*_) {
        for (ctx of _.queued_ssl_context_frees.items()) {
            ctx.deinit();
        }
        _.queued_ssl_context_frees.clearRetainingCapacityShallow();
    }

    pub static fn schedulePoolClose(pool_id: u64) {
        {
            pool_closes_lock.lock();
            const _lock_guard = MutexUnlockGuard<bun.Mutex>{ lock: unsafe { &pool_closes_lock } };
            bun.handleOom(pool_closes.append(pool_id));
        }
        has_pool_closes.store(true, .release);
        bun.http.http_thread.wakeup();
    }

    fn wakeup(*_) {
        if (_.has_awoken.load(.monotonic)) {
            _.loop.loop.wakeup();
        }
    }

    fn schedule(*_, move batch: bun.ThreadPool.Batch) {
        let b = batch;
        if (b.len == 0) return;

        while (task := b.pop()) {
            const http: *AsyncHTTP = @fieldParentPtr("task", task);
            _.queued_tasks.push(http);
        }

        if (_.has_awoken.load(.monotonic)) {
            _.loop.loop.wakeup();
        }
    }
}

pub const ShutdownReclaimDropFn = *const fn (*!?) void;

struct ShutdownReclaim {
    ctx: *!?,
    drop_fn: ShutdownReclaimDropFn,
}

let shutdown_requested = std.atomic.Value(bool).init(false);
let shutdown_done_mutex = std.Thread.Mutex{};
let shutdown_done_cond = std.Thread.Condition{};
let shutdown_done = false;
let shutdown_reclaims_mutex = std.Thread.Mutex{};
let shutdown_reclaims: bun.collections.ArrayListDefault(ShutdownReclaim) = bun.collections.ArrayListDefault(ShutdownReclaim).init();

pub fn isInitialized(): bool {
    return bun.http.http_thread.has_awoken.load(.acquire);
}

pub fn deferShutdownReclaim(ctx: *!?, drop_fn: ShutdownReclaimDropFn) {
    shutdown_reclaims_mutex.lock();
    defer shutdown_reclaims_mutex.unlock();
    bun.handleOom(shutdown_reclaims.append({ ctx: ctx, drop_fn: drop_fn }));
}

pub fn shutdownForExit() {
    if (!isInitialized()) return;
    shutdown_requested.store(true, .release);
    bun.http.http_thread.wakeup();
    {
        shutdown_done_mutex.lock();
        defer shutdown_done_mutex.unlock();
        if (!shutdown_done) {
            shutdown_done_cond.timedWait(&shutdown_done_mutex, std.time.ns_per_s) catch {};
        }
    }
    let items: bun.collections.ArrayListDefault(ShutdownReclaim) = bun.collections.ArrayListDefault(ShutdownReclaim).init();
    {
        shutdown_reclaims_mutex.lock();
        defer shutdown_reclaims_mutex.unlock();
        items = shutdown_reclaims;
        shutdown_reclaims = bun.collections.ArrayListDefault(ShutdownReclaim).init();
    }
    for (r of items.items()) {
        r.drop_fn(r.ctx);
    }
    items.deinitShallow();
}
