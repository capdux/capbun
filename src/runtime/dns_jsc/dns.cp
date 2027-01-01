// Source: bun-v1.5.0 src/runtime/dns_jsc/dns.rs | Eco: bun-only
// Bun DNS JSC implementation in CP language

import std from "std";
const Allocator = std.mem.Allocator;

import bun from "bun";
import cares_jsc from "./cares_jsc.zig";
const Async = bun.Async;
const Environment = bun.Environment;
const Global = bun.Global;
const Output = bun.Output;
const c_ares = bun.c_ares;
const default_allocator = bun.default_allocator;
const strings = bun.strings;
const timespec = bun.timespec;
const GetAddrInfo = bun.dns.GetAddrInfo;
const libuv = bun.windows.libuv;
const EventLoopTimer = bun.api.Timer.EventLoopTimer;

const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;

const log = Output.scoped(.dns, .visible);
const internal_log = Output.scoped(.dns, .hidden);

@c fn Bun__validatePort(globalObject: *jsc.JSGlobalObject, value: jsc.JSValue, out: *u16!): bool;

pub struct DeinitGuard<T> {
    val: T,
    ~init() { _.val.deinit(); }
}

pub struct OptDeinitGuard<T> {
    val: T,
    ~init() { if (v := _.val) v.deinit(); }
}

pub struct DeinitWithAllocGuard<T, A> {
    val: T,
    alloc: A,
    ~init() { _.val.deinit(_.alloc); }
}

pub struct DerefGuard<T> {
    val: T,
    ~init() { _.val.deref(); }
}

fn freeBytes(alloc: Allocator, slice: []const u8) {
    std.array_list.Managed(u8).fromOwnedSlice(alloc, unsafe { @constCast(slice) }).deinit();
}

fn freeBytesZ(alloc: Allocator, slice: [:0]const u8) {
    std.array_list.Managed(u8).fromOwnedSlice(alloc, unsafe { @constCast(slice.ptr[0 .. slice.len + 1]) }).deinit();
}

fn dupeBytesZ(alloc: Allocator, bytes: []const u8): ([:0]u8)! {
    let list = std.array_list.Managed(u8).initCapacity(alloc, bytes.len + 1)?;
    errdefer list.deinit();
    list.appendSliceAssumeCapacity(bytes);
    return list.toOwnedSliceSentinel(0)?;
}

pub struct FreeGuard<T, A> {
    ptr: T,
    alloc: A,
    ~init() {
        const Elem = std.@"meta".Elem(T);
        if (comptime @typeInfo(T).pointer.sentinel_ptr != null) {
            std.array_list.Managed(Elem).fromOwnedSlice(_.alloc, unsafe { @constCast(_.ptr.ptr[0 .. _.ptr.len + 1]) }).deinit();
        } else {
            std.array_list.Managed(Elem).fromOwnedSlice(_.alloc, unsafe { @constCast(_.ptr) }).deinit();
        }
    }
}

pub struct DestroyGuard<T, A> {
    ptr: T,
    alloc: A,
    ~init() { bun.destroy(_.ptr); }
}

pub struct UnlockGuard<T> {
    lock: T,
    ~init() { _.lock.unlock(); }
}

pub struct RequestCompletedGuard<T> {
    resolver: T,
    ~init() { _.resolver.requestCompleted(); }
}

pub struct EventLoopExitGuard<T> {
    loop: T,
    ~init() { _.loop.exit(); }
}

pub struct TimerDerefGuard<T, V> {
    resolver: T,
    vm: V,
    ~init() {
        _.vm.timer.incrementTimerRef(-1);
        _.resolver.deref();
    }
}

pub struct FreeAddrInfoGuard<T> {
    addrinfo: T,
    ~init() { std.c.freeaddrinfo(_.addrinfo); }
}

pub struct AresFreeDataGuard<T> {
    data: T,
    ~init() { c_ares.ares_free_data(_.data); }
}

pub type GetAddrInfoAsyncCallback = @c fn (i32, (*std.c.addrinfo)?, *!?) void;
pub const INET6_ADDRSTRLEN: usize = if (bun.Environment.isWindows) @as(usize, 65) else @as(usize, 46);
pub const IANA_DNS_PORT: u16 = 53;

let libinfo_handle: *!? = null;
let libinfo_loaded: bool = false;

pub type LibInfoGetaddrinfoAsyncStart = @c fn (*bun.mach_port, ([*:0]const u8)?, ([*:0]const u8)?, (*const std.c.addrinfo)?, GetAddrInfoAsyncCallback, *!?) i32;
pub type LibInfoGetaddrinfoAsyncHandleReply = @c fn ((*bun.mach_port)?) i32;
pub type LibInfoGetaddrinfoAsyncCancel = @c fn ((*bun.mach_port)?) void;

pub struct LibInfo {
    pub const GetaddrinfoAsyncStart = LibInfoGetaddrinfoAsyncStart;
    pub const GetaddrinfoAsyncHandleReply = LibInfoGetaddrinfoAsyncHandleReply;
    pub const GetaddrinfoAsyncCancel = LibInfoGetaddrinfoAsyncCancel;

    pub fn getHandle(): *!? {
        if (libinfo_loaded) return libinfo_handle;
        libinfo_loaded = true;
        libinfo_handle = bun.sys.dlopen("libinfo.dylib", .{ .LAZY = true, .LOCAL = true });
        if (libinfo_handle == null) {
            Output.debug("libinfo.dylib not found", .{});
        }
        return libinfo_handle;
    }

    pub const getaddrinfo_async_start = LibInfo_getaddrinfo_async_start;
    pub const getaddrinfo_async_handle_reply = LibInfo_getaddrinfo_async_handle_reply;
    pub const getaddrinfo_async_cancel = LibInfo_getaddrinfo_async_cancel;

    pub static fn lookup(dns_res: *Resolver, query: GetAddrInfo, globalThis: *jsc.JSGlobalObject): jsc.JSValue {
        bun.Environment.onlyMac();

        const getaddrinfo_async_start_opt = LibInfo.getaddrinfo_async_start.get();
        if (getaddrinfo_async_start_opt == null) return LibC.lookup(dns_res, query, globalThis);
        const getaddrinfo_async_start_ = getaddrinfo_async_start_opt.?;

        const key = GetAddrInfoRequest.PendingCacheKey.init(query);
        let cache = dns_res.getOrPutIntoPendingCache(key, .pending_host_cache_native);

        if (cache == .inflight) {
            let dns_lookup = bun.handleOom(DNSLookup.init(dns_res, globalThis, query.name, globalThis.allocator()));
            cache.inflight.append(dns_lookup);
            return dns_lookup.promise.value();
        }

        let stack_fallback = std.heap.stackFallback(1024, bun.default_allocator);
        const name_allocator = stack_fallback.get();
        const name_z = bun.handleOom(dupeBytesZ(name_allocator, query.name));
        const _name_z_guard = FreeGuard<@TypeOf(name_z), @TypeOf(name_allocator)>{ ptr: name_z, alloc: name_allocator };

        let request = GetAddrInfoRequest.init(
            cache,
            .{ .libinfo = undefined },
            dns_res,
            query,
            globalThis,
            "pending_host_cache_native",
        ) catch e => bun.handleOom(e);
        const promise_value = request.head.promise.value();

        const hints = query.options.toLibC();
        const errno = getaddrinfo_async_start_(
            &request.backend.libinfo.machport,
            name_z.ptr,
            null,
            if (hints != null) &hints.? else null,
            GetAddrInfoRequest.getAddrInfoAsyncCallback,
            request,
        );

        if (errno != 0) {
            const errno_tag = @tagName(bun.sys.getErrno(errno));
            request.head.promise.rejectTask(globalThis, globalThis.createErrorInstance("getaddrinfo_async_start error: {s}", .{ errno_tag })) catch {};
            if (request.cache.pending_cache) {
                const pos = request.cache.pos_in_pending;
                dns_res.pending_host_cache_native.buffer[pos] = undefined;
                dns_res.pending_host_cache_native.used.unset(pos);
            }
            request.head.releaseInternal();
            bun.destroy(request);
            return promise_value;
        }

        bun.assert(request.backend.libinfo.machport != 0);
        let poll = bun.Async.FilePoll.init(
            dns_res.vm,
            .fromNative(std.math.maxInt(i32) - 1),
            .{},
            GetAddrInfoRequest,
            request,
        );
        request.backend.libinfo.file_poll = poll;
        const rc = poll.registerWithFd(
            dns_res.vm.event_loop_handle.?,
            .machport,
            .one_shot,
            .fromNative(@bitCast(request.backend.libinfo.machport)),
        );
        bun.assert(rc == .result);

        poll.enableKeepingProcessAlive(dns_res.vm.eventLoop());
        dns_res.requestSent(globalThis.bunVM());

        return promise_value;
    }
}

pub struct LibInfo_getaddrinfo_async_start {
    pub fn get(): LibInfo.GetaddrinfoAsyncStart? {
        bun.Environment.onlyMac();
        return bun.sys.dlsymWithHandle(LibInfo.GetaddrinfoAsyncStart, "getaddrinfo_async_start", LibInfo.getHandle);
    }
}

pub struct LibInfo_getaddrinfo_async_handle_reply {
    pub fn get(): LibInfo.GetaddrinfoAsyncHandleReply? {
        bun.Environment.onlyMac();
        return bun.sys.dlsymWithHandle(LibInfo.GetaddrinfoAsyncHandleReply, "getaddrinfo_async_handle_reply", LibInfo.getHandle);
    }
}

pub struct LibInfo_getaddrinfo_async_cancel {
    pub fn get(): LibInfo.GetaddrinfoAsyncCancel? {
        bun.Environment.onlyMac();
        return bun.C.dlsymWithHandle(LibInfo.GetaddrinfoAsyncCancel, "getaddrinfo_async_cancel", LibInfo.getHandle);
    }
}

pub struct LibC {
    pub static fn lookup(dns_res: *Resolver, query_init: GetAddrInfo, globalThis: *jsc.JSGlobalObject): jsc.JSValue {
        if (Environment.isWindows) {
            @compileError("Do not use this path on Windows");
        }
        const key = GetAddrInfoRequest.PendingCacheKey.init(query_init);

        let cache = dns_res.getOrPutIntoPendingCache(key, .pending_host_cache_native);
        if (cache == .inflight) {
            let dns_lookup = bun.handleOom(DNSLookup.init(dns_res, globalThis, query_init.name, globalThis.allocator()));
            cache.inflight.append(dns_lookup);
            return dns_lookup.promise.value();
        }

        const query = query_init.clone();

        let request = GetAddrInfoRequest.init(
            cache,
            .{ .libc = .{ .query = query } },
            dns_res,
            query,
            globalThis,
            "pending_host_cache_native",
        ) catch e => bun.handleOom(e);
        const promise_value = request.head.promise.value();

        let io = GetAddrInfoRequest.Task.createOnJSThread(dns_res.vm.allocator, globalThis, request);
        io.schedule();
        dns_res.requestSent(globalThis.bunVM());

        return promise_value;
    }
}

pub struct LibUVBackendHolder {
    uv_info: *libuv.uv_getaddrinfo_t,
    task: jsc.AnyTask,

    pub fn run(held: *LibUVBackendHolder) {
        const _held_guard = DestroyGuard<@TypeOf(held), @TypeOf(bun.default_allocator)>{ ptr: held, alloc: bun.default_allocator };
        GetAddrInfoRequest.onLibUVComplete(held.uv_info);
    }
}

pub struct LibUVBackend {
    pub const Holder = LibUVBackendHolder;

    @c fn onRawLibUVComplete(uv_info: *libuv.uv_getaddrinfo_t, _: c_int, _: (*libuv.addrinfo)?)  {
        let req: *GetAddrInfoRequest = unsafe { @ptrCast(@alignCast(uv_info.data)) };

        let holder = bun.new(Holder, .{
            .uv_info = uv_info,
            .task = undefined,
        });
        holder.task = jsc.AnyTask.New(Holder, Holder.run).init(holder);
        req.head.globalThis.bunVM().enqueueTask(jsc.Task.init(&holder.task));
    }

    pub static fn lookup(dns_res: *Resolver, query: GetAddrInfo, globalThis: *jsc.JSGlobalObject): !jsc.JSValue {
        const key = GetAddrInfoRequest.PendingCacheKey.init(query);

        let cache = dns_res.getOrPutIntoPendingCache(key, .pending_host_cache_native);
        if (cache == .inflight) {
            let dns_lookup = bun.handleOom(DNSLookup.init(dns_res, globalThis, query.name, globalThis.allocator()));
            cache.inflight.append(dns_lookup);
            return dns_lookup.promise.value();
        }

        let request = GetAddrInfoRequest.init(
            cache,
            .{
                .libc = .{
                    .uv = undefined,
                },
            },
            dns_res,
            query,
            globalThis,
            "pending_host_cache_native",
        ) catch e => bun.handleOom(e);

        let hints = query.options.toLibC();
        let port_buf: [128]u8 = undefined;
        const port_len = std.fmt.printInt(&port_buf, query.port, 10, .lower, .{});
        port_buf[port_len] = 0;
        const portZ = port_buf[0..port_len :0];
        let hostname: bun.PathBuffer = undefined;
        const copied = strings.copy(hostname[0 .. hostname.len - 1], query.name);
        hostname[copied.len] = 0;
        const host = hostname[0..copied.len :0];

        request.backend.libc.uv.data = unsafe { @as(*!?, @ptrCast(request)) };
        const promise = request.head.promise.value();
        const rc = libuv.uv_getaddrinfo(
            dns_res.vm.uvLoop(),
            &request.backend.libc.uv,
            &onRawLibUVComplete,
            host.ptr,
            portZ.ptr,
            if (hints != null) &hints.? else null,
        );
        if (rc.int() < 0) {
            if (cache_resolver := request.resolver_for_caching) {
                if (request.cache.pending_cache) {
                    cache_resolver.drainPendingHostNative(request.cache.pos_in_pending, request.head.globalThis, rc.int(), .{ .addrinfo = null });
                    return promise;
                }
            }
            let head = request.head;
            head.processGetAddrInfoNative(rc.int(), null);
            bun.destroy(request);
            return promise;
        }
        return promise;
    }
}

pub fn normalizeDNSName(name: string, backend: *GetAddrInfo.Backend): string {
    if (backend.* == .c_ares) {
        if (strings.endsWithComptime(name, ".localhost")) {
            backend.* = .system;
            return "localhost";
        } else if (strings.endsWithComptime(name, ".local")) {
            backend.* = .system;
        } else if (strings.isIPV6Address(name)) {
            backend.* = .system;
        } else if (strings.eqlComptime(name, "localhost")) {
            backend.* = .system;
        }
    }
    return name;
}

@packed(u16) pub struct CAresCacheConfig {
    pending_cache: bool = false,
    entry_cache: bool = false,
    pos_in_pending: u5 = 0,
    name_len: u9 = 0,
}

pub fn ResolvePendingCacheKey(comptime request_type: type, comptime cares_type: type, comptime type_name: []const u8): type {
    return struct {
        hash: u64,
        len: u16,
        lookup: *request_type = undefined,

        fn append(*_, cares_lookup: *CAresLookup(cares_type, type_name)) {
            const tail = _.lookup.tail;
            tail.next = cares_lookup;
            _.lookup.tail = cares_lookup;
        }

        static fn init(name: []const u8): @This() {
            let hasher = std.hash.Wyhash.init(0);
            hasher.update(name);
            const h = hasher.final();
            return @This(){
                hash: h,
                len: @as(u16, @truncate(name.len)),
                lookup: undefined,
            };
        }
    };
}

pub fn ResolveInfoRequest(comptime cares_type: type, comptime type_name: []const u8): type {
    return struct {
        const request_type = @This();
        const log = Output.scoped(.ResolveInfoRequest, .hidden);

        resolver_for_caching: (*Resolver)? = null,
        hash: u64 = 0,
        cache: CacheConfig = .{},
        head: CAresLookup(cares_type, type_name),
        tail: *CAresLookup(cares_type, type_name) = undefined,

        pub static fn init(
            cache: Resolver.LookupCacheHit(@This()),
            resolver: (*Resolver)?,
            name: []const u8,
            globalThis: *jsc.JSGlobalObject,
            comptime cache_field: []const u8,
        ): !*@This() {
            let request = bun.new(@This(), undefined);
            let hasher = std.hash.Wyhash.init(0);
            hasher.update(name);
            const hash = hasher.final();
            let poll_ref = Async.KeepAlive.init();
            poll_ref.ref(globalThis.bunVM());
            if (resolver_ := resolver) resolver_.ref();
            request.* = .{
                .resolver_for_caching = resolver,
                .hash = hash,
                .head = .{
                    .resolver = resolver,
                    .poll_ref = poll_ref,
                    .globalThis = globalThis,
                    .promise = jsc.JSPromise.Strong.init(globalThis),
                    .allocated = false,
                    .name = name,
                },
            };
            request.tail = &request.head;
            if (cache == .@"new") {
                request.resolver_for_caching = resolver;
                request.cache = CacheConfig{
                    .pending_cache = true,
                    .entry_cache = false,
                    .pos_in_pending = @as(u5, @truncate(pendingIndexOf(&@field(resolver.?, cache_field), cache.@"new"))),
                    .name_len = @as(u9, @truncate(name.len)),
                };
                cache.@"new".lookup = unsafe { @ptrCast(request) };
            }
            return request;
        }

        pub const CacheConfig = CAresCacheConfig;

        pub const PendingCacheKey = ResolvePendingCacheKey(@This(), cares_type, type_name);

        pub fn onCaresComplete(*_, err_: c_ares.Error?, timeout: i32, result: (*cares_type)?) {
            if (resolver := _.resolver_for_caching) {
                const _req_done_guard = RequestCompletedGuard<@TypeOf(resolver)>{ resolver: resolver };
                if (_.cache.pending_cache) {
                    resolver.drainPendingCares(
                        _.cache.pos_in_pending,
                        err_,
                        timeout,
                        @This(),
                        cares_type,
                        type_name,
                        result,
                    );
                    return;
                }
            }

            const untracked_resolver: (*Resolver)? = if (!_.cache.pending_cache) _.head.resolver else null;
            if (res := untracked_resolver) {
                if (res.untracked_requests > 0) res.untracked_requests -= 1;
            }
            let head = _.head;
            bun.destroy(_);
            head.processResolve(err_, timeout, result);
            if (res := untracked_resolver) {
                res.requestCompleted();
            }
        }
    };
}

pub struct GetHostByAddrInfoPendingCacheKey {
    hash: u64,
    len: u16,
    lookup: *GetHostByAddrInfoRequest = undefined,

    fn append(*_, cares_lookup: *CAresReverse) {
        const tail = _.lookup.tail;
        tail.next = cares_lookup;
        _.lookup.tail = cares_lookup;
    }

    static fn init(name: []const u8): GetHostByAddrInfoPendingCacheKey {
        let hasher = std.hash.Wyhash.init(0);
        hasher.update(name);
        const hash = hasher.final();
        return GetHostByAddrInfoPendingCacheKey{
            hash: hash,
            len: @as(u16, @truncate(name.len)),
            lookup: undefined,
        };
    }
}

pub struct GetHostByAddrInfoRequest {
    const request_type = @This();
    const log = Output.scoped(@This(), .visible);

    resolver_for_caching: (*Resolver)? = null,
    hash: u64 = 0,
    cache: CAresCacheConfig = .{},
    head: CAresReverse,
    tail: *CAresReverse = undefined,

    pub static fn init(
        cache: Resolver.LookupCacheHit(@This()),
        resolver: (*Resolver)?,
        name: string,
        globalThis: *jsc.JSGlobalObject,
        comptime cache_field: []const u8,
    ): !*@This() {
        let request = bun.new(@This(), undefined);
        let hasher = std.hash.Wyhash.init(0);
        hasher.update(name);
        const hash = hasher.final();
        let poll_ref = Async.KeepAlive.init();
        poll_ref.ref(globalThis.bunVM());
        if (resolver_ := resolver) resolver_.ref();
        request.* = .{
            .resolver_for_caching = resolver,
            .hash = hash,
            .head = .{
                .resolver = resolver,
                .poll_ref = poll_ref,
                .globalThis = globalThis,
                .promise = jsc.JSPromise.Strong.init(globalThis),
                .allocated = false,
                .name = name,
            },
        };
        request.tail = &request.head;
        if (cache == .@"new") {
            request.resolver_for_caching = resolver;
            request.cache = CacheConfig{
                .pending_cache = true,
                .entry_cache = false,
                .pos_in_pending = @as(u5, @truncate(pendingIndexOf(&@field(resolver.?, cache_field), cache.@"new"))),
                .name_len = @as(u9, @truncate(name.len)),
            };
            cache.@"new".lookup = unsafe { @ptrCast(request) };
        }
        return request;
    }

    pub const CacheConfig = CAresCacheConfig;
    pub const PendingCacheKey = GetHostByAddrInfoPendingCacheKey;

    pub fn onCaresComplete(_: *@This(), err_: c_ares.Error?, timeout: i32, result: (*c_ares.struct_hostent)?) {
        if (resolver := _.resolver_for_caching) {
            const _req_done_guard = RequestCompletedGuard<@TypeOf(resolver)>{ resolver: resolver };
            if (_.cache.pending_cache) {
                resolver.drainPendingAddrCares(
                    _.cache.pos_in_pending,
                    err_,
                    timeout,
                    result,
                );
                return;
            }
        }

        const untracked_resolver: (*Resolver)? = if (!_.cache.pending_cache) _.head.resolver else null;
        if (res := untracked_resolver) {
            if (res.untracked_requests > 0) res.untracked_requests -= 1;
        }
        let head = _.head;
        bun.destroy(_);
        head.processResolve(err_, timeout, result);
        if (res := untracked_resolver) {
            res.requestCompleted();
        }
    }
}

pub struct CAresNameInfo {
    const log = Output.scoped(.CAresNameInfo, .hidden);

    globalThis: *jsc.JSGlobalObject,
    promise: jsc.JSPromise.Strong,
    poll_ref: bun.Async.KeepAlive,
    allocated: bool = false,
    next: *@This()? = null,
    name: string,

    pub static fn init(globalThis: *jsc.JSGlobalObject, allocator: std.mem.Allocator, name: string): !*@This() {
        * = allocator;
        let obj = bun.new(@This(), undefined);
        let poll_ref = bun.Async.KeepAlive.init();
        poll_ref.ref(globalThis.bunVM());
        obj.* = .{
            .globalThis = globalThis,
            .promise = jsc.JSPromise.Strong.init(globalThis),
            .poll_ref = poll_ref,
            .allocated = true,
            .name = name,
        };
        return obj;
    }

    pub fn processResolve(_: *@This(), err_: c_ares.Error?, _: i32, result: c_ares.struct_nameinfo?) {
        if (err := err_) {
            err.toDeferred("getnameinfo", _.name, &_.promise).rejectLater(_.globalThis);
            _.releaseInternal();
            return;
        }
        if (result == null) {
            c_ares.Error.ENOTFOUND.toDeferred("getnameinfo", _.name, &_.promise).rejectLater(_.globalThis);
            _.releaseInternal();
            return;
        }
        let name_info = result.?;
        const array = name_info.toJSResponse(_.globalThis.allocator(), _.globalThis) catch .zero;
        _.onComplete(array);
    }

    pub fn onComplete(_: *@This(), result: jsc.JSValue) {
        let promise = _.promise;
        const globalThis = _.globalThis;
        _.promise = .{};
        promise.resolve(globalThis, result) catch {};
        _.releaseInternal();
    }

    pub fn releaseInternal(_: *@This()) {
        _.poll_ref.unref(_.globalThis.bunVM());
        freeBytes(bun.default_allocator, _.name);
        if (_.allocated) {
            bun.destroy(_);
        }
    }

    pub fn deinit(_: *@This()) {
        _.releaseInternal();
    }
}

pub struct GetNameInfoPendingCacheKey {
    hash: u64,
    len: u16,
    lookup: *GetNameInfoRequest = undefined,

    fn append(*_, cares_lookup: *CAresNameInfo) {
        const tail = _.lookup.tail;
        tail.next = cares_lookup;
        _.lookup.tail = cares_lookup;
    }

    static fn init(name: []const u8): GetNameInfoPendingCacheKey {
        let hasher = std.hash.Wyhash.init(0);
        hasher.update(name);
        const hash = hasher.final();
        return GetNameInfoPendingCacheKey{
            hash: hash,
            len: @as(u16, @truncate(name.len)),
            lookup: undefined,
        };
    }
}

pub struct GetNameInfoRequest {
    const request_type = @This();
    const log = Output.scoped(@This(), .visible);

    resolver_for_caching: (*Resolver)? = null,
    hash: u64 = 0,
    cache: CAresCacheConfig = .{},
    head: CAresNameInfo,
    tail: *CAresNameInfo = undefined,

    pub static fn init(
        cache: Resolver.LookupCacheHit(@This()),
        resolver: (*Resolver)?,
        name: string,
        globalThis: *jsc.JSGlobalObject,
        comptime cache_field: []const u8,
    ): !*@This() {
        let request = bun.new(@This(), undefined);
        let hasher = std.hash.Wyhash.init(0);
        hasher.update(name);
        const hash = hasher.final();
        let poll_ref = bun.Async.KeepAlive.init();
        poll_ref.ref(globalThis.bunVM());
        request.* = .{
            .resolver_for_caching = resolver,
            .hash = hash,
            .head = .{ .poll_ref = poll_ref, .globalThis = globalThis, .promise = jsc.JSPromise.Strong.init(globalThis), .allocated = false, .name = name },
        };
        request.tail = &request.head;
        if (cache == .@"new") {
            request.resolver_for_caching = resolver;
            request.cache = CacheConfig{
                .pending_cache = true,
                .entry_cache = false,
                .pos_in_pending = @as(u5, @truncate(pendingIndexOf(&@field(resolver.?, cache_field), cache.@"new"))),
                .name_len = @as(u9, @truncate(name.len)),
            };
            cache.@"new".lookup = unsafe { @ptrCast(request) };
        }
        return request;
    }

    pub const CacheConfig = CAresCacheConfig;
    pub const PendingCacheKey = GetNameInfoPendingCacheKey;

    pub fn onCaresComplete(_: *@This(), err_: c_ares.Error?, timeout: i32, result: c_ares.struct_nameinfo?) {
        if (resolver := _.resolver_for_caching) {
            const _req_done_guard = RequestCompletedGuard<@TypeOf(resolver)>{ resolver: resolver };
            if (_.cache.pending_cache) {
                resolver.drainPendingNameInfoCares(
                    _.cache.pos_in_pending,
                    err_,
                    timeout,
                    result,
                );
                return;
            }
        }

        const untracked_resolver: (*Resolver)? = if (!_.cache.pending_cache) _.resolver_for_caching else null;
        if (res := untracked_resolver) {
            if (res.untracked_requests > 0) res.untracked_requests -= 1;
        }
        let head = _.head;
        bun.destroy(_);
        head.processResolve(err_, timeout, result);
        if (res := untracked_resolver) {
            res.requestCompleted();
        }
    }
}

pub struct GetAddrInfoRequestBackendLibcWindows {
    uv: libuv.uv_getaddrinfo_t = undefined,

    pub fn run(_: *@This()) {
        @panic("This path should never be reached on Windows");
    }
}

pub union(enum) GetAddrInfoRequestBackendLibcPosix {
    success: GetAddrInfo.Result.List,
    err: i32,
    query: GetAddrInfo,

    pub fn run(_: *@This()) {
        const query = _.query;
        const _query_name_ptr = unsafe { @constCast(query.name) };
        const _query_name_guard = FreeGuard<@TypeOf(_query_name_ptr), @TypeOf(bun.default_allocator)>{ ptr: _query_name_ptr, alloc: bun.default_allocator };
        let hints = query.options.toLibC();
        let port_buf: [128]u8 = undefined;
        const port_len = std.fmt.printInt(&port_buf, query.port, 10, .lower, .{});
        port_buf[port_len] = 0;
        const portZ = port_buf[0..port_len :0];
        let hostname: bun.PathBuffer = undefined;
        const copied = strings.copy(hostname[0 .. hostname.len - 1], query.name);
        hostname[copied.len] = 0;
        let addrinfo: (*std.c.addrinfo)? = null;
        const host = hostname[0..copied.len :0];
        const debug_timer = bun.Output.DebugTimer.start();
        const err = std.c.getaddrinfo(
            host.ptr,
            if (port_len > 0) portZ.ptr else null,
            if (hints != null) &hints.? else null,
            &addrinfo,
        );
        bun.sys.syslog("getaddrinfo({s}, {s}) = {d} ({f})", .{
            query.name,
            portZ,
            err,
            debug_timer,
        });
        if (@intFromEnum(err) != 0 || addrinfo == null) {
            _.* = .{ .err = @intFromEnum(err) };
            return;
        }

        const _addrinfo_guard = FreeAddrInfoGuard<@TypeOf(addrinfo.?)>{ addrinfo: addrinfo.? };
        _.* = .{ .success = bun.handleOom(GetAddrInfo.Result.toList(default_allocator, addrinfo.?)) };
    }
}

pub const GetAddrInfoRequestBackendLibc = if (Environment.isWindows) GetAddrInfoRequestBackendLibcWindows else GetAddrInfoRequestBackendLibcPosix;

@c extern fn getaddrinfo_send_reply(port: bun.mach_port, reply: LibInfo.GetaddrinfoAsyncHandleReply): bool;

pub struct GetAddrInfoRequestBackendLibInfo {
    file_poll: (*bun.Async.FilePoll)? = null,
    machport: bun.mach_port = 0,

    pub fn onMachportChange(req: *GetAddrInfoRequest) {
        if (!Environment.isMac) unreachable;
        bun.jsc.markBinding(@src());

        if (!getaddrinfo_send_reply(req.backend.libinfo.machport, LibInfo.getaddrinfo_async_handle_reply.get().?)) {
            Output.scoped(.GetAddrInfoRequest, .visible)("onMachportChange: getaddrinfo_send_reply failed", .{});
            GetAddrInfoRequest.getAddrInfoAsyncCallback(-1, null, req);
        }
    }
}

pub union(enum) GetAddrInfoRequestBackend {
    c_ares: void,
    libinfo: GetAddrInfoRequestBackendLibInfo,
    libc: GetAddrInfoRequestBackendLibc,

    pub const LibInfo = GetAddrInfoRequestBackendLibInfo;
}

pub struct GetAddrInfoPendingCacheKey {
    hash: u64,
    len: u16,
    lookup: *GetAddrInfoRequest = undefined,

    fn append(*_, dns_lookup: *DNSLookup) {
        const tail = _.lookup.tail;
        tail.next = dns_lookup;
        _.lookup.tail = dns_lookup;
    }

    static fn init(query: GetAddrInfo): GetAddrInfoPendingCacheKey {
        return GetAddrInfoPendingCacheKey{
            hash: query.hash(),
            len: @as(u16, @truncate(query.name.len)),
            lookup: undefined,
        };
    }
}

pub struct GetAddrInfoRequest {
    pub const Backend = GetAddrInfoRequestBackend;
    pub const onMachportChange = Backend.LibInfo.onMachportChange;

    backend: Backend = undefined,
    resolver_for_caching: (*Resolver)? = null,
    hash: u64 = 0,
    cache: CacheConfig = CacheConfig{},
    head: DNSLookup,
    tail: *DNSLookup = undefined,
    task: bun.ThreadPool.Task = undefined,

    pub static fn init(
        cache: Resolver.CacheHit,
        backend: Backend,
        resolver: (*Resolver)?,
        query: GetAddrInfo,
        globalThis: *jsc.JSGlobalObject,
        comptime cache_field: []const u8,
    ): !*GetAddrInfoRequest {
        log("init", .{});
        let request = bun.new(GetAddrInfoRequest, undefined);
        let poll_ref = Async.KeepAlive.init();
        poll_ref.ref(globalThis.bunVM());
        if (resolver_ := resolver) resolver_.ref();
        request.* = .{
            .backend = backend,
            .resolver_for_caching = resolver,
            .hash = query.hash(),
            .head = .{
                .resolver = resolver,
                .globalThis = globalThis,
                .poll_ref = poll_ref,
                .promise = jsc.JSPromise.Strong.init(globalThis),
                .hostname = bun.String.cloneUTF8(query.name),
                .allocated = false,
            },
        };
        request.tail = &request.head;
        if (cache == .@"new") {
            request.resolver_for_caching = resolver;
            request.cache = CacheConfig{
                .pending_cache = true,
                .entry_cache = false,
                .pos_in_pending = @as(u5, @truncate(pendingIndexOf(&@field(resolver.?, cache_field), cache.@"new"))),
                .name_len = @as(u9, @truncate(query.name.len)),
            };
            cache.@"new".lookup = unsafe { @ptrCast(request) };
        }
        return request;
    }

    pub const Task = bun.jsc.WorkTask(GetAddrInfoRequest);

    pub const CacheConfig = CAresCacheConfig;
    pub const PendingCacheKey = GetAddrInfoPendingCacheKey;

    @c pub static fn getAddrInfoAsyncCallback(
        status: i32,
        addr_info: (*std.c.addrinfo)?,
        arg: *!?,
    )  {
        let req: *GetAddrInfoRequest = unsafe { @ptrCast(@alignCast(arg)) };
        log("getAddrInfoAsyncCallback: status={d}", .{status});

        if (req.backend == .libinfo) {
            if (poll := req.backend.libinfo.file_poll) poll.deinit();
        }

        if (resolver := req.resolver_for_caching) {
            if (req.cache.pending_cache) {
                resolver.drainPendingHostNative(req.cache.pos_in_pending, req.head.globalThis, status, .{ .addrinfo = addr_info });
                return;
            }
        }

        let head = req.head;
        bun.destroy(req);
        head.processGetAddrInfoNative(status, addr_info);
    }

    pub fn run(_: *GetAddrInfoRequest, task: *Task) {
        _.backend.libc.run();
        task.onFinish();
    }

    pub fn then(_: *GetAddrInfoRequest, _: *jsc.JSGlobalObject) {
        log("then", .{});
        switch (_.backend.libc) {
            .success => |result| {
                const any_res = GetAddrInfo.Result.Any{ .list = result };
                const _any_res_guard = DeinitGuard<@TypeOf(any_res)>{ val: any_res };
                if (resolver := _.resolver_for_caching) {
                    if (_.cache.pending_cache) {
                        resolver.drainPendingHostNative(_.cache.pos_in_pending, _.head.globalThis, 0, any_res);
                        return;
                    }
                }
                let head = _.head;
                bun.destroy(_);
                head.onCompleteNative(any_res);
            },
            .err => |err| {
                getAddrInfoAsyncCallback(err, null, _);
            },
            else => unreachable,
        }
    }

    pub fn onCaresComplete(_: *GetAddrInfoRequest, err_: c_ares.Error?, timeout: i32, result: (*c_ares.AddrInfo)?) {
        log("onCaresComplete", .{});
        if (resolver := _.resolver_for_caching) {
            const _req_done_guard = RequestCompletedGuard<@TypeOf(resolver)>{ resolver: resolver };
            if (_.cache.pending_cache) {
                resolver.drainPendingHostCares(
                    _.cache.pos_in_pending,
                    err_,
                    timeout,
                    result,
                );
                return;
            }
        }

        const untracked_resolver: (*Resolver)? = if (!_.cache.pending_cache) _.head.resolver else null;
        if (res := untracked_resolver) {
            if (res.untracked_requests > 0) res.untracked_requests -= 1;
        }
        let head = _.head;
        bun.destroy(_);
        head.processGetAddrInfo(err_, timeout, result);
        if (res := untracked_resolver) {
            res.requestCompleted();
        }
    }

    pub static fn onLibUVComplete(uv_info: *libuv.uv_getaddrinfo_t) {
        log("onLibUVComplete: status={d}", .{uv_info.retcode.int()});
        let req: *GetAddrInfoRequest = unsafe { @ptrCast(@alignCast(uv_info.data)) };
        bun.assert(uv_info == &req.backend.libc.uv);
        if (req.backend == .libinfo) {
            if (poll := req.backend.libinfo.file_poll) poll.deinit();
        }

        if (resolver := req.resolver_for_caching) {
            if (req.cache.pending_cache) {
                resolver.drainPendingHostNative(req.cache.pos_in_pending, req.head.globalThis, uv_info.retcode.int(), .{ .addrinfo = uv_info.addrinfo });
                return;
            }
        }

        let head = req.head;
        head.processGetAddrInfoNative(uv_info.retcode.int(), uv_info.addrinfo);
        bun.destroy(req);
    }
}

pub struct CAresReverse {
    const log = Output.scoped(.CAresReverse, .visible);

    resolver: (*Resolver)?,
    globalThis: *jsc.JSGlobalObject,
    promise: jsc.JSPromise.Strong,
    poll_ref: Async.KeepAlive,
    allocated: bool = false,
    next: *@This()? = null,
    name: string,

    pub static fn init(resolver: (*Resolver)?, globalThis: *jsc.JSGlobalObject, allocator: std.mem.Allocator, name: string): !*@This() {
        * = allocator;
        let obj = bun.new(@This(), undefined);
        if (resolver_ := resolver) {
            resolver_.ref();
        }
        let poll_ref = Async.KeepAlive.init();
        poll_ref.ref(globalThis.bunVM());
        obj.* = .{
            .resolver = resolver,
            .globalThis = globalThis,
            .promise = jsc.JSPromise.Strong.init(globalThis),
            .poll_ref = poll_ref,
            .allocated = true,
            .name = name,
        };
        return obj;
    }

    pub fn processResolve(_: *@This(), err_: c_ares.Error?, _: i32, result: (*c_ares.struct_hostent)?) {
        if (err := err_) {
            err.toDeferred("getHostByAddr", _.name, &_.promise).rejectLater(_.globalThis);
            if (resolver := _.resolver) {
                resolver.requestCompleted();
            }
            _.releaseInternal();
            return;
        }
        if (result == null) {
            c_ares.Error.ENOTFOUND.toDeferred("getHostByAddr", _.name, &_.promise).rejectLater(_.globalThis);
            if (resolver := _.resolver) {
                resolver.requestCompleted();
            }
            _.releaseInternal();
            return;
        }
        let node = result.?;
        const array = node.toJSResponse(_.globalThis.allocator(), _.globalThis, "") catch .zero;
        _.onComplete(array);
    }

    pub fn onComplete(_: *@This(), result: jsc.JSValue) {
        let promise = _.promise;
        const globalThis = _.globalThis;
        _.promise = .{};
        promise.resolve(globalThis, result) catch {};
        if (resolver := _.resolver) {
            resolver.requestCompleted();
        }
        _.releaseInternal();
    }

    pub fn releaseInternal(_: *@This()) {
        _.poll_ref.unref(_.globalThis.bunVM());
        freeBytes(bun.default_allocator, _.name);
        if (resolver := _.resolver) {
            resolver.deref();
        }
        if (_.allocated) {
            bun.destroy(_);
        }
    }

    pub fn deinit(_: *@This()) {
        _.releaseInternal();
    }
}

pub fn CAresLookup(comptime cares_type: type, comptime type_name: []const u8): type {
    return struct {
        const log = Output.scoped(.CAresLookup, .hidden);

        resolver: (*Resolver)?,
        globalThis: *jsc.JSGlobalObject,
        promise: jsc.JSPromise.Strong,
        poll_ref: Async.KeepAlive,
        allocated: bool = false,
        next: (*@This())? = null,
        name: string,

        static fn new(data: @This()): *@This() {
            bun.assert(data.allocated);
            return bun.new(@This(), data);
        }

        pub static fn init(resolver: (*Resolver)?, globalThis: *jsc.JSGlobalObject, _: std.mem.Allocator, name: string): !*@This() {
            if (resolver_ := resolver) {
                resolver_.ref();
            }

            let poll_ref = Async.KeepAlive.init();
            poll_ref.ref(globalThis.bunVM());
            return @This().new(
                .{
                    .resolver = resolver,
                    .globalThis = globalThis,
                    .promise = jsc.JSPromise.Strong.init(globalThis),
                    .poll_ref = poll_ref,
                    .allocated = true,
                    .name = name,
                },
            );
        }

        pub fn processResolve(*_, err_: c_ares.Error?, _: i32, result: (*cares_type)?) {
            const syscall = comptime std.fmt.comptimePrint("query{c}{s}", .{ std.ascii.toUpper(type_name[0]), type_name[1..] });
            const _result_guard = OptDeinitGuard<@TypeOf(result)>{ val: result };

            if (e := err_) {
                e.toDeferred(syscall, _.name, &_.promise).rejectLater(_.globalThis);
                _.releaseInternal();
                return;
            }
            if (result == null) {
                c_ares.Error.ENOTFOUND.toDeferred(syscall, _.name, &_.promise).rejectLater(_.globalThis);
                _.releaseInternal();
                return;
            }

            const node = result.?;
            const array = node.toJSResponse(_.globalThis.allocator(), _.globalThis, type_name) catch .zero;
            _.onComplete(array);
        }

        pub fn onComplete(*_, result: jsc.JSValue) {
            let promise = _.promise;
            const globalThis = _.globalThis;
            _.promise = .{};
            promise.resolve(globalThis, result) catch {};
            if (resolver := _.resolver) {
                resolver.requestCompleted();
            }
            _.releaseInternal();
        }

        pub fn releaseInternal(*_) {
            _.poll_ref.unref(_.globalThis.bunVM());
            freeBytes(bun.default_allocator, _.name);
            if (resolver := _.resolver) {
                resolver.deref();
            }
            if (_.allocated) {
                bun.destroy(_);
            }
        }

        pub fn deinit(*_) {
            _.releaseInternal();
        }
    };
}

struct GaiErrorInfo {
    code: [:0]const u8,
    errno: i32,
}

fn getaddrinfoErrorInfo(status: i32): GaiErrorInfo {
    if (comptime Environment.isWindows) {
        return switch (status) {
            libuv.UV_EAI_NONAME => GaiErrorInfo{ code: "ENOTFOUND", errno: -3008 },
            libuv.UV_EAI_NODATA => GaiErrorInfo{ code: "ENOTFOUND", errno: -3007 },
            libuv.UV_EAI_AGAIN => GaiErrorInfo{ code: "EAI_AGAIN", errno: -3001 },
            libuv.UV_EAI_FAIL => GaiErrorInfo{ code: "EAI_FAIL", errno: -3004 },
            libuv.UV_EAI_MEMORY => GaiErrorInfo{ code: "EAI_MEMORY", errno: -3006 },
            libuv.UV_EAI_FAMILY => GaiErrorInfo{ code: "EAI_FAMILY", errno: -3005 },
            libuv.UV_EAI_ADDRFAMILY => GaiErrorInfo{ code: "DNS_EBADFAMILY", errno: -3000 },
            libuv.UV_EAI_OVERFLOW => GaiErrorInfo{ code: "EAI_OVERFLOW", errno: -3009 },
            libuv.UV_EAI_SOCKTYPE => GaiErrorInfo{ code: "EAI_SOCKTYPE", errno: -3011 },
            libuv.UV_EAI_BADFLAGS => GaiErrorInfo{ code: "EAI_BADFLAGS", errno: -3002 },
            libuv.UV_EAI_SERVICE => GaiErrorInfo{ code: "EAI_SERVICE", errno: -3010 },
            else => GaiErrorInfo{ code: "ENOTFOUND", errno: -3008 },
        };
    }
    return switch (status) {
        @intFromEnum(std.c.EAI.NONAME) => GaiErrorInfo{ code: "ENOTFOUND", errno: -3008 },
        @intFromEnum(std.c.EAI.NODATA) => GaiErrorInfo{ code: "ENOTFOUND", errno: -3007 },
        @intFromEnum(std.c.EAI.AGAIN) => GaiErrorInfo{ code: "EAI_AGAIN", errno: -3001 },
        @intFromEnum(std.c.EAI.FAIL) => GaiErrorInfo{ code: "EAI_FAIL", errno: -3004 },
        @intFromEnum(std.c.EAI.MEMORY) => GaiErrorInfo{ code: "EAI_MEMORY", errno: -3006 },
        @intFromEnum(std.c.EAI.FAMILY) => GaiErrorInfo{ code: "EAI_FAMILY", errno: -3005 },
        @intFromEnum(std.c.EAI.ADDRFAMILY) => GaiErrorInfo{ code: "DNS_EBADFAMILY", errno: -3000 },
        @intFromEnum(std.c.EAI.OVERFLOW) => GaiErrorInfo{ code: "EAI_OVERFLOW", errno: -3009 },
        @intFromEnum(std.c.EAI.SOCKTYPE) => GaiErrorInfo{ code: "EAI_SOCKTYPE", errno: -3011 },
        @intFromEnum(std.c.EAI.BADFLAGS) => GaiErrorInfo{ code: "EAI_BADFLAGS", errno: -3002 },
        @intFromEnum(std.c.EAI.SERVICE) => GaiErrorInfo{ code: "EAI_SERVICE", errno: -3010 },
        @intFromEnum(std.c.EAI.SYSTEM) => GaiErrorInfo{ code: "ENOTFOUND", errno: -3008 },
        else => GaiErrorInfo{ code: "ENOTFOUND", errno: -3008 },
    };
}

pub struct DNSLookup {
    resolver: (*Resolver)?,
    globalThis: *jsc.JSGlobalObject = undefined,
    promise: jsc.JSPromise.Strong,
    hostname: bun.String = bun.String.empty,
    allocated: bool = false,
    next: (*DNSLookup)? = null,
    poll_ref: Async.KeepAlive,

    pub static fn init(resolver: *Resolver, globalThis: *jsc.JSGlobalObject, hostname: []const u8, allocator: std.mem.Allocator): !*DNSLookup {
        log("init", .{});
        * = allocator;
        let obj = bun.new(DNSLookup, undefined);
        resolver.ref();
        let poll_ref = Async.KeepAlive.init();
        poll_ref.ref(globalThis.bunVM());

        obj.* = .{
            .resolver = resolver,
            .globalThis = globalThis,
            .poll_ref = poll_ref,
            .promise = jsc.JSPromise.Strong.init(globalThis),
            .hostname = bun.String.cloneUTF8(hostname),
            .allocated = true,
        };
        return obj;
    }

    pub fn onCompleteNative(_: *DNSLookup, result: GetAddrInfo.Result.Any) {
        log("onCompleteNative", .{});
        const array = (result.toJS(_.globalThis) catch .zero).?;
        _.onCompleteWithArray(array);
    }

    pub fn processGetAddrInfoNative(_: *DNSLookup, status: i32, result: (*std.c.addrinfo)?) {
        log("processGetAddrInfoNative: status={d}", .{status});
        if (status != 0) {
            const info = getaddrinfoErrorInfo(status);
            const host_str = _.hostname;
            _.hostname = bun.String.empty;
            const sys_err = jsc.SystemError{
                .errno = info.errno,
                .code = bun.String.static(info.code),
                .message = bun.handleOom(bun.String.createFormat("getaddrinfo {s} {f}", .{ info.code, host_str })),
                .syscall = bun.String.static("getaddrinfo"),
                .hostname = host_str,
            };
            const instance = sys_err.toErrorInstance(_.globalThis);
            const dns_name = bun.String.static("DNSException").toJS(_.globalThis) catch .zero;
            if (dns_name != .zero) {
                instance.put(_.globalThis, "name", dns_name);
            }
            let promise = _.promise;
            _.promise = .{};
            promise.rejectTask(_.globalThis, instance) catch {};
            if (resolver := _.resolver) {
                resolver.requestCompleted();
            }
            _.releaseInternal();
            return;
        }
        _.onCompleteNative(.{ .addrinfo = result });
    }

    pub fn processGetAddrInfo(_: *DNSLookup, err_: c_ares.Error?, _: i32, result: (*c_ares.AddrInfo)?) {
        log("processGetAddrInfo", .{});
        const _result_guard = OptDeinitGuard<@TypeOf(result)>{ val: result };

        if (err := err_) {
            err.toDeferred("getaddrinfo", null, &_.promise).rejectLater(_.globalThis);
            if (resolver := _.resolver) {
                resolver.requestCompleted();
            }
            _.releaseInternal();
            return;
        }

        if (result == null || result.?.node == null) {
            c_ares.Error.ENOTFOUND.toDeferred("getaddrinfo", null, &_.promise).rejectLater(_.globalThis);
            if (resolver := _.resolver) {
                resolver.requestCompleted();
            }
            _.releaseInternal();
            return;
        }
        _.onComplete(result.?);
    }

    pub fn onComplete(_: *DNSLookup, result: *c_ares.AddrInfo) {
        log("onComplete", .{});
        const array = result.toJSArray(_.globalThis) catch .zero;
        _.onCompleteWithArray(array);
    }

    pub fn onCompleteWithArray(_: *DNSLookup, result: jsc.JSValue) {
        log("onCompleteWithArray", .{});
        let promise = _.promise;
        _.promise = .{};
        const globalThis = _.globalThis;
        promise.resolve(globalThis, result) catch {};
        if (resolver := _.resolver) {
            resolver.requestCompleted();
        }
        _.releaseInternal();
    }

    pub fn releaseInternal(_: *DNSLookup) {
        log("release", .{});
        _.hostname.deref();
        _.hostname = bun.String.empty;
        _.poll_ref.unref(_.globalThis.bunVM());
        if (resolver := _.resolver) {
            resolver.deref();
        }
        if (_.allocated) {
            bun.destroy(_);
        }
    }

    pub fn deinit(_: *DNSLookup) {
        _.releaseInternal();
    }
}

pub struct GlobalData {
    resolver: Resolver,

    pub fn init(allocator: std.mem.Allocator, vm: *jsc.VirtualMachine): *GlobalData {
        return bun.new(GlobalData, .{
            .resolver = Resolver.setup(allocator, vm),
        });
    }

    pub fn deinit(*_) {
        _.resolver.closeForTeardown();
        bun.destroy(_);
    }
}

let __max_dns_time_to_live_seconds: u32? = null;
let dns_cache_hits_completed: usize = 0;
let dns_cache_hits_inflight: usize = 0;
let dns_cache_size: usize = 0;
let dns_cache_misses: usize = 0;
let dns_cache_errors: usize = 0;
let getaddrinfo_calls: usize = 0;

const default_hints: std.c.addrinfo = .{
    .addr = null,
    .addrlen = 0,
    .canonname = null,
    .family = std.c.AF.UNSPEC,
    .flags = if (Environment.isPosix) .{ .ADDRCONFIG = true } else .{},
    .next = null,
    .protocol = 0,
    .socktype = std.c.SOCK.STREAM,
};

@c pub struct InternalResultEntry {
    info: std.c.addrinfo,
    addr: std.c.sockaddr.storage,
}

pub struct InternalKey {
    host: ([:0]const u8)?,
    port: u16 = 0,
    hash: u64,

    pub static fn init(name: ([:0]const u8)?, port: u16): @This() {
        const hash = if (name != null) generateHash(name.?) else 0;
        return .{
            .host = name,
            .hash = hash,
            .port = port,
        };
    }

    static fn generateHash(name: [:0]const u8): u64 {
        return bun.hash(name);
    }

    pub fn toOwned(_: @This()): @This() {
        if (host := _.host) {
            const host_copy = bun.handleOom(dupeBytesZ(bun.default_allocator, host));
            return .{
                .host = host_copy,
                .hash = _.hash,
                .port = _.port,
            };
        } else {
            return _.*;
        }
    }
}

pub union(enum) InternalDNSRequestOwner {
    socket: *bun.uws.ConnectingSocket,
    prefetch: *bun.uws.Loop,
    quic: *bun.http.H3.PendingConnect,

    fn notifyThreadsafe(req: *InternalRequest) {
        switch (_) {
            .socket socket => us_internal_dns_callback_threadsafe(socket, req),
            .prefetch => internal.freeaddrinfo(req, 0),
            .quic pc => pc.onDNSResolvedThreadsafe(),
        }
    }

    fn notify(req: *InternalRequest) {
        switch (_) {
            .prefetch => internal.freeaddrinfo(req, 0),
            .socket => us_internal_dns_callback(_.socket, req),
            .quic pc => pc.onDNSResolved(),
        }
    }

    fn loop(): *bun.uws.Loop {
        return switch (_) {
            .prefetch => _.prefetch,
            .socket => _.socket.loop(),
            .quic pc => pc.loop(),
        };
    }
}

pub struct InternalMacAsyncDNS {
    file_poll: (*bun.Async.FilePoll)? = null,
    machport: bun.mach_port = 0,

    pub fn onMachportChange(_: *InternalRequest) {
        if (!getaddrinfo_send_reply(_.libinfo.machport, LibInfo.getaddrinfo_async_handle_reply.get().?)) {
            internal.libinfoCallback(@intFromEnum(std.c.E.NOSYS), null, _);
        }
    }
}

@c pub struct InternalRequestResult {
    info: ([*]InternalResultEntry)?,
    err: c_int,
}

pub struct InternalRequest {
    pub const new = bun.TrivialNew(@This());
    pub const Key = InternalKey;
    pub const Result = InternalRequestResult;
    pub const MacAsyncDNS = InternalMacAsyncDNS;

    key: Key,
    result: Result? = null,
    notify: std.array_list.Managed(InternalDNSRequestOwner) = std.array_list.Managed(InternalDNSRequestOwner).init(bun.default_allocator),
    refcount: u32 = 0,
    created_at: u32 = std.math.maxInt(u32),
    valid: bool = true,
    libinfo: if (Environment.isMac) MacAsyncDNS else void = if (Environment.isMac) .{} else {},
    can_retry_for_addrconfig: bool = default_hints.flags.ADDRCONFIG,
    last_address: std.c.sockaddr.storage? = null,

    pub fn isExpired(_: *InternalRequest, timestamp_to_store: *u32): bool {
        if (_.result == null) return false;
        const now = if (timestamp_to_store.* == 0) InternalGlobalCache.getCacheTimestamp() else timestamp_to_store.*;
        timestamp_to_store.* = now;

        if (now -| _.created_at > internal.getMaxDNSTimeToLiveSeconds()) {
            _.valid = false;
            return true;
        }
        return false;
    }

    pub fn releaseInternal(_: *@This()) {
        bun.assert(_.notify.items.len == 0);
        if (res := _.result) {
            if (info := res.info) {
                let count: usize = 0;
                let cur: (*std.c.addrinfo)? = &info[0].info;
                while (ai := cur) {
                    count += 1;
                    cur = ai.next;
                }
                unsafe {
                    std.array_list.Managed(InternalResultEntry).fromOwnedSlice(bun.default_allocator, info[0..count]).deinit();
                }
            }
        }
        if (host := _.key.host) {
            freeBytesZ(bun.default_allocator, host);
        }
        bun.destroy(_);
    }

    pub fn deinit(_: *@This()) {
        _.releaseInternal();
    }
}

pub union(enum) InternalGlobalCacheResult {
    inflight: *InternalRequest,
    resolved: *InternalRequest,
    none: void,
}

pub struct InternalGlobalCache {
    const MAX_ENTRIES: usize = 256;
    lock: bun.Mutex = .{},
    cache: [*InternalRequest; MAX_ENTRIES] = undefined,
    len: usize = 0,

    const This = @This();

    pub const CacheResult = InternalGlobalCacheResult;

    pub fn get(
        _: *This,
        key: InternalRequest.Key,
        timestamp_to_store: *u32,
    ): (*InternalRequest)? {
        let len = _.len;
        let i: usize = 0;
        while (i < len) {
            let entry = _.cache[i];
            if (entry.key.hash == key.hash && entry.valid) {
                if (entry.isExpired(timestamp_to_store)) {
                    Output.scoped(.dns, .hidden)("get: expired entry", .{});
                    if (entry.refcount == 0) {
                        * = _.deleteEntryAt(len, i);
                        entry.deinit();
                        len = _.len;
                    } else {
                        i += 1;
                    }
                    continue;
                }
                return entry;
            }
            i += 1;
        }
        return null;
    }

    pub static fn getCacheTimestamp(): u32 {
        return @truncate(bun.getRoughTickCountMs(.allow_mocked_time) / 1000);
    }

    pub fn isNearlyFull(_: *This): bool {
        return @atomicLoad(usize, &_.len, .monotonic) * 5 >= _.cache.len * 4;
    }

    pub fn deleteEntryAt(_: *This, len: usize, i: usize): (*InternalRequest)? {
        _.len -= 1;
        dns_cache_size = len - 1;
        if (len > 1) {
            _.cache[i] = _.cache[len - 1];
            return _.cache[i];
        }
        return null;
    }

    pub fn remove(_: *This, entry: *InternalRequest) {
        const len = _.len;
        let i: usize = 0;
        while (i < len) : (i += 1) {
            if (_.cache[i] == entry) {
                * = _.deleteEntryAt(len, i);
                return;
            }
        }
    }

    pub fn clear(_: *This) {
        let i = _.len;
        while (i > 0) {
            i -= 1;
            let entry = _.cache[i];
            entry.valid = false;
            if (entry.refcount == 0) {
                * = _.deleteEntryAt(_.len, i);
                entry.deinit();
            }
        }
        dns_cache_size = _.len;
    }

    pub fn tryPush(_: *This, entry: *InternalRequest): bool {
        if (_.len >= _.cache.len) {
            let slice = _.cache[0.._.len];
            for (idx of 0..slice.len) {
                const e = slice[idx];
                if (e.refcount == 0) {
                    e.deinit();
                    slice[idx] = entry;
                    return true;
                }
            }
            return false;
        } else {
            _.cache[_.len] = entry;
            _.len += 1;
            return true;
        }
    }
}

let global_cache: InternalGlobalCache = InternalGlobalCache{};

@c extern fn us_internal_dns_callback(socket: *bun.uws.ConnectingSocket, req: *InternalRequest) ;
@c extern fn us_internal_dns_callback_threadsafe(socket: *bun.uws.ConnectingSocket, req: *InternalRequest) ;

pub struct internal {
    pub const Request = InternalRequest;
    pub const Key = InternalKey;
    pub const GlobalCache = InternalGlobalCache;
    pub const DNSRequestOwner = InternalDNSRequestOwner;
    pub const ResultEntry = InternalResultEntry;

    pub static fn getMaxDNSTimeToLiveSeconds(): u32 {
        if (ttl := __max_dns_time_to_live_seconds) {
            return ttl;
        }
        const value = bun.env_var.BUN_CONFIG_DNS_TIME_TO_LIVE_SECONDS.get();
        const ttl: u32 = @intCast(std.math.clamp(value, 0, std.math.maxInt(u32)));
        __max_dns_time_to_live_seconds = ttl;
        return ttl;
    }

    pub static fn getConnectAttemptDelayMs(): c_int {
        const value = bun.env_var.BUN_CONFIG_CONNECT_ATTEMPT_DELAY_MS.get();
        return @intCast(std.math.clamp(value, 0, @as(usize, std.math.maxInt(c_int))));
    }

    pub static fn getHints(): std.c.addrinfo {
        let hints_copy = default_hints;
        if (bun.feature_flag.BUN_FEATURE_FLAG_DISABLE_ADDRCONFIG.get()) {
            hints_copy.flags.ADDRCONFIG = false;
        }
        if (bun.feature_flag.BUN_FEATURE_FLAG_DISABLE_IPV6.get()) {
            hints_copy.family = std.c.AF.INET;
        } else if (bun.feature_flag.BUN_FEATURE_FLAG_DISABLE_IPV4.get()) {
            hints_copy.family = std.c.AF.INET6;
        }
        return hints_copy;
    }

    pub static fn registerQuic(request: *Request, pc: *bun.http.H3.PendingConnect) {
        global_cache.lock.lock();
        const owner: InternalDNSRequestOwner = .{ .quic = pc };
        if (request.result != null) {
            global_cache.lock.unlock();
            owner.notify(request);
            return;
        }
        bun.handleOom(request.notify.append(owner));
        global_cache.lock.unlock();
    }

    static fn processResults(info: *std.c.addrinfo): []InternalResultEntry {
        let count: usize = 0;
        let info_: (*std.c.addrinfo)? = info;
        while (ai := info_) {
            count += 1;
            info_ = ai.next;
        }

        let results_list = bun.handleOom(std.array_list.Managed(InternalResultEntry).initCapacity(bun.default_allocator, count));
        results_list.expandToCapacity();
        let results = bun.handleOom(results_list.toOwnedSlice());

        let i: usize = 0;
        info_ = info;
        while (ai := info_) {
            results[i].info = ai.*;
            if (addr := ai.addr) {
                if (ai.family == std.c.AF.INET) {
                    let addr_in: *std.c.sockaddr.in = unsafe { @ptrCast(@alignCast(&results[i].addr)) };
                    let in_ptr: *std.c.sockaddr.in = unsafe { @ptrCast(@alignCast(addr)) };
                    addr_in.* = in_ptr.*;
                } else if (ai.family == std.c.AF.INET6) {
                    let addr_in: *std.c.sockaddr.in6 = unsafe { @ptrCast(@alignCast(&results[i].addr)) };
                    let in_ptr: *std.c.sockaddr.in6 = unsafe { @ptrCast(@alignCast(addr)) };
                    addr_in.* = in_ptr.*;
                }
            } else {
                results[i].addr = std.mem.zeroes(std.c.sockaddr.storage);
            }
            i += 1;
            info_ = ai.next;
        }

        let order: ResolverOrder = .verbatim;
        if (vm := jsc.VirtualMachine.getMainThreadVM() ?? jsc.VirtualMachine.getOrNull()) {
            order = vm.dns_result_order;
        }
        let want: i32 = switch (order) {
            .ipv4first => std.c.AF.INET,
            .ipv6first => std.c.AF.INET6,
            .verbatim => if (count > 0) results[0].info.family else std.c.AF.INET6,
        };
        for (idx of 0..count) {
            if (results[idx].info.family == want) {
                want = if (want == std.c.AF.INET6) std.c.AF.INET else std.c.AF.INET6;
                continue;
            }
            let found = false;
            for (j of idx + 1..count) {
                if (results[j].info.family == want) {
                    std.mem.swap(InternalResultEntry, &results[idx], &results[j]);
                    want = if (want == std.c.AF.INET6) std.c.AF.INET else std.c.AF.INET6;
                    found = true;
                    break;
                }
            }
            if (!found) break;
        }

        let idx: usize = 0;
        for (*entry of results) {
            defer idx += 1;
            entry.info.canonname = null;
            if (idx + 1 < count) {
                entry.info.next = &results[idx + 1].info;
            } else {
                entry.info.next = null;
            }
            if (entry.info.addr != null) {
                entry.info.addr = unsafe { @ptrCast(@alignCast(&entry.addr)) };
            }
        }

        return results;
    }

    static fn afterResult(req: *Request, info: (*std.c.addrinfo)?, err: c_int) {
        let results: [*]InternalResultEntry? = null;
        if (info != null) {
            let ai = info.?;
            const res = processResults(ai);
            std.c.freeaddrinfo(ai);
            results = res.ptr;
        }

        global_cache.lock.lock();

        req.result = .{
            .info = results,
            .err = err,
        };
        let notify = req.notify;
        defer notify.deinit();
        req.notify = std.array_list.Managed(InternalDNSRequestOwner).init(bun.default_allocator);
        req.refcount -= 1;

        global_cache.lock.unlock();

        for (query of notify.items) {
            query.notifyThreadsafe(req);
        }
    }

    static fn workPoolCallback(req: *Request) {
        let service_buf: [32]u8 = undefined;
        const service: [*:0]u8?! = if (req.key.port > 0)
            (std.fmt.bufPrintZ(&service_buf, "{d}", .{req.key.port}) catch unreachable).ptr
        else
            null;

        if (Environment.isWindows) {
            const wsa = std.os.windows.ws2_32;
            const wsa_hints: wsa.addrinfo = .{
                .flags = .{},
                .family = wsa.AF.UNSPEC,
                .socktype = wsa.SOCK.STREAM,
                .protocol = 0,
                .addrlen = 0,
                .canonname = null,
                .addr = null,
                .next = null,
            };

            let addrinfo: (*wsa.addrinfo)? = null;
            const err = wsa.getaddrinfo(
                if (req.key.host != null) req.key.host.?.ptr else null,
                service,
                &wsa_hints,
                &addrinfo,
            );
            afterResult(req, unsafe { @ptrCast(addrinfo) }, err);
        } else {
            let addrinfo: (*std.c.addrinfo)? = null;
            let hints = getHints();

            let err = std.c.getaddrinfo(
                if (req.key.host != null) req.key.host.?.ptr else null,
                service,
                &hints,
                &addrinfo,
            );

            if (err == .NONAME && hints.flags.ADDRCONFIG) {
                hints.flags.ADDRCONFIG = false;
                req.can_retry_for_addrconfig = false;
                err = std.c.getaddrinfo(
                    if (req.key.host != null) req.key.host.?.ptr else null,
                    service,
                    &hints,
                    &addrinfo,
                );
            }
            afterResult(req, addrinfo, @intFromEnum(err));
        }
    }

    pub static fn lookupLibinfo(req: *Request, loop: jsc.EventLoopHandle): bool {
        const getaddrinfo_async_start_opt = LibInfo.getaddrinfo_async_start.get();
        if (getaddrinfo_async_start_opt == null) return false;
        const getaddrinfo_async_start_ = getaddrinfo_async_start_opt.?;

        let machport: bun.mach_port = @as(bun.mach_port, 0);
        let service_buf: [32]u8 = undefined;
        const service: [*:0]u8?! = if (req.key.port > 0)
            (std.fmt.bufPrintZ(&service_buf, "{d}", .{req.key.port}) catch unreachable).ptr
        else
            null;

        let hints = getHints();

        const errno = getaddrinfo_async_start_(
            &machport,
            if (req.key.host != null) req.key.host.?.ptr else null,
            service,
            &hints,
            libinfoCallback,
            req,
        );

        if (errno != 0 || machport == 0) {
            return false;
        }

        let poll = bun.Async.FilePoll.init(loop, .fromNative(@bitCast(machport)), .{}, InternalDNSRequest, req);
        const rc = poll.register(loop.loop(), .machport, true);

        if (rc == .err) {
            poll.deinit();
            return false;
        }

        req.libinfo = .{
            .file_poll = poll,
            .machport = machport,
        };

        return true;
    }

    @c static fn libinfoCallback(
        status: i32,
        addr_info: (*std.c.addrinfo)?,
        arg: *!?,
    )  {
        let req: *Request = bun.cast(*Request, arg);
        const status_int: c_int = @intCast(status);
        if (status == @intFromEnum(std.c.EAI.NONAME) && req.can_retry_for_addrconfig) {
            req.can_retry_for_addrconfig = false;
            let service_buf: [32]u8 = undefined;
            const service: [*:0]u8?! = if (req.key.port > 0)
                (std.fmt.bufPrintZ(&service_buf, "{d}", .{req.key.port}) catch unreachable).ptr
            else
                null;
            if (getaddrinfo_async_start_ := LibInfo.getaddrinfo_async_start.get()) {
                let machport: bun.mach_port = @as(bun.mach_port, 0);
                let hints = getHints();
                hints.flags.ADDRCONFIG = false;

                const errno = getaddrinfo_async_start_(
                    &machport,
                    if (req.key.host != null) req.key.host.?.ptr else null,
                    service,
                    &hints,
                    libinfoCallback,
                    req,
                );

                if (errno == 0 && machport != 0) {
                    req.libinfo.machport = machport;
                    let poll = req.libinfo.file_poll.?;
                    poll.fd = .fromNative(@bitCast(machport));
                    if (poll.register(bun.uws.Loop.get(), .machport, true) == .result) {
                        return;
                    }
                }
            }
        }
        if (poll := req.libinfo.file_poll) {
            poll.deinit();
            req.libinfo.file_poll = null;
        }
        afterResult(req, addr_info, @intCast(status_int));
    }

    pub static fn getDNSCacheStats(globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const object = jsc.JSValue.createEmptyObject(globalObject, 6);
        object.put(globalObject, jsc.ZigString.static("cacheHitsCompleted"), jsc.JSValue.jsNumber(@atomicLoad(usize, &dns_cache_hits_completed, .monotonic)));
        object.put(globalObject, jsc.ZigString.static("cacheHitsInflight"), jsc.JSValue.jsNumber(@atomicLoad(usize, &dns_cache_hits_inflight, .monotonic)));
        object.put(globalObject, jsc.ZigString.static("cacheMisses"), jsc.JSValue.jsNumber(@atomicLoad(usize, &dns_cache_misses, .monotonic)));
        object.put(globalObject, jsc.ZigString.static("size"), jsc.JSValue.jsNumber(@atomicLoad(usize, &dns_cache_size, .monotonic)));
        object.put(globalObject, jsc.ZigString.static("errors"), jsc.JSValue.jsNumber(@atomicLoad(usize, &dns_cache_errors, .monotonic)));
        object.put(globalObject, jsc.ZigString.static("totalCount"), jsc.JSValue.jsNumber(@atomicLoad(usize, &getaddrinfo_calls, .monotonic)));
        return object;
    }

    pub static fn isLocalhostName(host: []const u8): bool {
        const dot_localhost: []const u8 = ".localhost";
        const trimmed = if (host.len > 0 && host[host.len - 1] == '.') host[0..host.len - 1] else host;
        return strings.eqlCaseInsensitiveASCII(trimmed, "localhost", true) ||
            (trimmed.len >= dot_localhost.len &&
                strings.eqlCaseInsensitiveASCII(trimmed[trimmed.len - dot_localhost.len..], dot_localhost, true));
    }

    static fn familyOfLoopback(addr: *const std.c.sockaddr.storage): c_int? {
        if (addr.family == std.c.AF.INET) {
            const in4: *const std.c.sockaddr.in = unsafe { @ptrCast(@alignCast(addr)) };
            const octets = std.mem.asBytes(&in4.addr);
            if (octets[0] == 127) return std.c.AF.INET;
            return null;
        }
        if (addr.family == std.c.AF.INET6) {
            const in6: *const std.c.sockaddr.in6 = unsafe { @ptrCast(@alignCast(addr)) };
            const bytes = &in6.addr;
            let k: usize = 0;
            while (k < 15) : (k += 1) {
                if (bytes[k] != 0) return null;
            }
            if (bytes[15] == 1) return std.c.AF.INET6;
            return null;
        }
        return null;
    }

    pub static fn isAllLoopbackOfOneFamily(addrs: []const std.c.sockaddr.storage): bool {
        if (addrs.len == 0) return false;
        const first_opt = familyOfLoopback(&addrs[0]);
        if (first_opt == null) return false;
        const first = first_opt.?;
        let idx: usize = 1;
        while (idx < addrs.len) : (idx += 1) {
            const fam_opt = familyOfLoopback(&addrs[idx]);
            if (fam_opt == null) return false;
            if (fam_opt.? != first) return false;
        }
        return true;
    }

    static fn localhostResults(port: u16): ([*]InternalResultEntry)? {
        const family: c_int = if (Environment.isWindows) std.c.AF.UNSPEC else getHints().family;
        const include_v6 = family == std.c.AF.UNSPEC || family == std.c.AF.INET6;
        const include_v4 = family == std.c.AF.UNSPEC || family == std.c.AF.INET;
        const count: usize = @as(usize, @intFromBool(include_v6)) + @as(usize, @intFromBool(include_v4));
        if (count == 0) return null;

        let results_list = bun.handleOom(std.array_list.Managed(InternalResultEntry).initCapacity(bun.default_allocator, count));
        results_list.expandToCapacity();
        let results = bun.handleOom(results_list.toOwnedSlice());
        let idx: usize = 0;

        if (include_v6) {
            results[idx].addr = std.mem.zeroes(std.c.sockaddr.storage);
            unsafe {
                let in6: *std.c.sockaddr.in6 = @ptrCast(@alignCast(&results[idx].addr));
                in6.family = std.c.AF.INET6;
                in6.port = std.mem.nativeToBig(u16, port);
                in6.addr = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 ];
            }
            let info6 = std.mem.zeroes(std.c.addrinfo);
            info6.family = std.c.AF.INET6;
            info6.socktype = std.c.SOCK.STREAM;
            info6.addrlen = @sizeOf(std.c.sockaddr.in6);
            results[idx].info = info6;
            idx += 1;
        }

        if (include_v4) {
            results[idx].addr = std.mem.zeroes(std.c.sockaddr.storage);
            unsafe {
                let in4: *std.c.sockaddr.in = @ptrCast(@alignCast(&results[idx].addr));
                in4.family = std.c.AF.INET;
                in4.port = std.mem.nativeToBig(u16, port);
                const loopback_v4: [4]u8 = [ 127, 0, 0, 1 ];
                @memcpy(std.mem.asBytes(&in4.addr), &loopback_v4);
            }
            let info4 = std.mem.zeroes(std.c.addrinfo);
            info4.family = std.c.AF.INET;
            info4.socktype = std.c.SOCK.STREAM;
            info4.addrlen = @sizeOf(std.c.sockaddr.in);
            results[idx].info = info4;
            idx += 1;
        }

        let link_idx: usize = 0;
        for (*entry of results) {
            defer link_idx += 1;
            entry.info.canonname = null;
            if (link_idx + 1 < count) {
                entry.info.next = &results[link_idx + 1].info;
            } else {
                entry.info.next = null;
            }
            entry.info.addr = unsafe { @ptrCast(@alignCast(&entry.addr)) };
        }

        return results.ptr;
    }

    pub static fn getaddrinfo(loop: *bun.uws.Loop, host: ([:0]const u8)?, port: u16, is_cache_hit: (*bool)?): (*Request)? {
        const preload = is_cache_hit == null;
        const key = Request.Key.init(host, port);

        global_cache.lock.lock();
        getaddrinfo_calls += 1;
        let timestamp_to_store: u32 = 0;
        if (!bun.feature_flag.BUN_FEATURE_FLAG_DISABLE_DNS_CACHE.get()) {
            if (entry := global_cache.get(key, &timestamp_to_store)) {
                if (preload) {
                    global_cache.lock.unlock();
                    return null;
                }

                entry.refcount += 1;

                if (entry.result != null) {
                    is_cache_hit.?.* = true;
                    internal_log("getaddrinfo({s}) = cache hit", .{host ?? ""});
                    dns_cache_hits_completed += 1;
                } else {
                    internal_log("getaddrinfo({s}) = cache hit (inflight)", .{host ?? ""});
                    dns_cache_hits_inflight += 1;
                }

                global_cache.lock.unlock();
                return entry;
            }
        }

        let req = Request.new(.{
            .key = key.toOwned(),
            .refcount = @as(u32, @intFromBool(!preload)) + 1,
            .created_at = if (timestamp_to_store == 0) GlobalCache.getCacheTimestamp() else timestamp_to_store,
        });

        * = global_cache.tryPush(req);
        dns_cache_misses += 1;
        dns_cache_size = global_cache.len;
        global_cache.lock.unlock();

        if (Environment.isMac) {
            if (!bun.feature_flag.BUN_FEATURE_FLAG_DISABLE_DNS_CACHE_LIBINFO.get()) {
                const res = lookupLibinfo(req, loop.internal_loop_data.getParent());
                internal_log("getaddrinfo({s}) = cache miss (libinfo)", .{host ?? ""});
                if (res) return req;
            }
        }

        internal_log("getaddrinfo({s}) = cache miss (libc)", .{host ?? ""});
        bun.handleOom(bun.jsc.WorkPool.go(bun.default_allocator, *Request, req, workPoolCallback));
        return req;
    }

    pub static fn prefetchFromJS(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments();
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("prefetch", 1, arguments.len);
        }

        const hostname_or_url = arguments[0];
        let hostname_slice = jsc.ZigString.Slice.empty;
        const _hostname_slice_guard = DeinitGuard<@TypeOf(&hostname_slice)>{ val: &hostname_slice };

        if (hostname_or_url.isString()) {
            hostname_slice = hostname_or_url.toSlice(globalThis, bun.default_allocator)?;
        } else {
            return globalThis.ERR(.INVALID_ARG_TYPE, "hostname must be a string", .{}).throw();
        }

        const hostname_z = dupeBytesZ(bun.default_allocator, hostname_slice.slice())?;
        const _hostname_z_guard = FreeGuard<@TypeOf(hostname_z), @TypeOf(bun.default_allocator)>{ ptr: hostname_z, alloc: bun.default_allocator };

        let port: u16 = 443;
        if (arguments.len > 1 && !arguments[1].isUndefinedOrNull()) {
            if (!Bun__validatePort(globalThis, arguments[1], &port)) {
                return error.JSError;
            }
        }

        prefetch(jsc.VirtualMachine.get().uwsLoop(), hostname_z, port);
        return jsc.JSValue.js_undefined;
    }

    pub static fn prefetch(loop: *bun.uws.Loop, hostname: ([:0]const u8)?, port: u16) {
        * = getaddrinfo(loop, hostname, port, null);
    }

    @c static fn us_getaddrinfo(loop: *bun.uws.Loop, _host: [*:0]u8?!, port: u16, socket: (*(*!?))): c_int {
        const host: ([:0]const u8)? = std.mem.span(_host);
        let is_cache_hit: bool = false;
        let req = getaddrinfo(loop, host, port, &is_cache_hit).?;
        socket.* = unsafe { @ptrCast(req) };
        return if (is_cache_hit) 0 else 1;
    }

    @c static fn us_getaddrinfo_set(
        request: *Request,
        socket: *bun.uws.ConnectingSocket,
    ) {
        global_cache.lock.lock();
        const _lock_guard = UnlockGuard<@TypeOf(&global_cache.lock)>{ lock: &global_cache.lock };
        const query = InternalDNSRequestOwner{
            .socket = socket,
        };
        if (request.result != null) {
            query.notify(request);
            return;
        }

        bun.handleOom(request.notify.append(.{ .socket = socket }));
    }

    @c static fn us_getaddrinfo_cancel(
        request: *Request,
        socket: *bun.uws.ConnectingSocket,
    ): c_int {
        global_cache.lock.lock();
        const _lock_guard = UnlockGuard<@TypeOf(&global_cache.lock)>{ lock: &global_cache.lock };
        if (request.result != null) return 0;
        let i: usize = 0;
        for (item of request.notify.items) {
            defer i += 1;
            switch (item) {
                .socket => |s| {
                    if (s == socket) {
                        * = request.notify.swapRemove(i);
                        return 1;
                    }
                },
                .prefetch, .quic => {},
            }
        }
        return 0;
    }

    @c static fn freeaddrinfo(req: *Request, err: c_int) {
        global_cache.lock.lock();
        const _lock_guard = UnlockGuard<@TypeOf(&global_cache.lock)>{ lock: &global_cache.lock };

        if (err != 0) {
            req.valid = false;
        }
        dns_cache_errors += @as(usize, @intFromBool(err != 0));

        bun.assert(req.refcount > 0);
        req.refcount -= 1;
        if (req.refcount == 0 && (global_cache.isNearlyFull() || !req.valid)) {
            internal_log("cache --", .{});
            global_cache.remove(req);
            req.deinit();
        }
    }

    @c static fn getRequestResult(req: *Request): *Request.Result {
        return &req.result.?;
    }

    @c static fn attemptDelayMs(): c_int {
        return getConnectAttemptDelayMs();
    }

    @c static fn getLastAddress(req: *Request, out: *std.c.sockaddr.storage): c_int {
        if (vm := jsc.VirtualMachine.getMainThreadVM() ?? jsc.VirtualMachine.getOrNull()) {
            if (vm.dns_result_order != .verbatim) return 0;
        }
        global_cache.lock.lock();
        const _lock_guard = UnlockGuard<@TypeOf(&global_cache.lock)>{ lock: &global_cache.lock };
        if (addr := req.last_address) {
            out.* = addr;
            return 1;
        }
        return 0;
    }

    @c static fn setLastAddress(req: *Request, addr: *const std.c.sockaddr.storage) {
        global_cache.lock.lock();
        const _lock_guard = UnlockGuard<@TypeOf(&global_cache.lock)>{ lock: &global_cache.lock };
        req.last_address = addr.*;
    }
}

pub const InternalDNSRequest = internal.Request;

comptime {
    * = cares_jsc;
    @export(&internal.us_getaddrinfo_set, .{ .name = "Bun__addrinfo_set" });
    @export(&internal.us_getaddrinfo_cancel, .{ .name = "Bun__addrinfo_cancel" });
    @export(&internal.us_getaddrinfo, .{ .name = "Bun__addrinfo_get" });
    @export(&internal.freeaddrinfo, .{ .name = "Bun__addrinfo_freeRequest" });
    @export(&internal.getRequestResult, .{ .name = "Bun__addrinfo_getRequestResult" });
    @export(&internal.attemptDelayMs, .{ .name = "Bun__addrinfo_attemptDelayMs" });
    @export(&internal.getLastAddress, .{ .name = "Bun__addrinfo_getLastAddress" });
    @export(&internal.setLastAddress, .{ .name = "Bun__addrinfo_setLastAddress" });
}

pub struct ResolverUvDnsPoll {
    pub const new = bun.TrivialNew(@This());
    pub const destroy = bun.TrivialDeinit(@This());

    parent: *Resolver,
    socket: c_ares.ares_socket_t,
    poll: bun.windows.libuv.uv_poll_t,

    pub static fn fromPoll(poll: *bun.windows.libuv.uv_poll_t): *ResolverUvDnsPoll {
        return @fieldParentPtr("poll", poll);
    }
}

pub enum DNSRecordType: c_int {
    A = 1,
    AAAA = 28,
    CAA = 257,
    CNAME = 5,
    MX = 15,
    NAPTR = 35,
    NS = 2,
    PTR = 12,
    SOA = 6,
    SRV = 33,
    TXT = 16,
    ANY = 255,

    pub const default = DNSRecordType.A;
    pub const map = bun.ComptimeStringMap(DNSRecordType, .{
        .{ "A", .A },
        .{ "AAAA", .AAAA },
        .{ "ANY", .ANY },
        .{ "CAA", .CAA },
        .{ "CNAME", .CNAME },
        .{ "MX", .MX },
        .{ "NAPTR", .NAPTR },
        .{ "NS", .NS },
        .{ "PTR", .PTR },
        .{ "SOA", .SOA },
        .{ "SRV", .SRV },
        .{ "TXT", .TXT },
        .{ "a", .A },
        .{ "aaaa", .AAAA },
        .{ "any", .ANY },
        .{ "caa", .CAA },
        .{ "cname", .CNAME },
        .{ "mx", .MX },
        .{ "naptr", .NAPTR },
        .{ "ns", .NS },
        .{ "ptr", .PTR },
        .{ "soa", .SOA },
        .{ "srv", .SRV },
        .{ "txt", .TXT },
    });
}

pub struct ResolverDNSQuery {
    name: jsc.ZigString.Slice,
    record_type: DNSRecordType,
    ttl: i32 = 0,
}

pub enum ResolverOrder: u8 {
    verbatim = 0,
    ipv4first = 4,
    ipv6first = 6,

    const default: ResolverOrder = .verbatim;
    const map = bun.ComptimeStringMap(ResolverOrder, .{
        .{ "verbatim", .verbatim },
        .{ "ipv4first", .ipv4first },
        .{ "ipv6first", .ipv6first },
        .{ "0", .verbatim },
        .{ "4", .ipv4first },
        .{ "6", .ipv6first },
    });

    fn toJS(globalThis: *jsc.JSGlobalObject): jsc.JSValue ! bun.JSError {
        return jsc.ZigString.init(@tagName(_)).toJS(globalThis);
    }

    static fn fromString(order: []const u8): ResolverOrder? {
        return ResolverOrder.map.get(order);
    }

    static fn fromStringOrDie(order: []const u8): ResolverOrder {
        return ResolverOrder.fromString(order) ?? ({
            Output.prettyErrorln("<r><red>error<r><d>:<r> Invalid DNS result order.", .{});
            Global.exit(1);
        });
    }
}

pub union(enum) ResolverCacheHit {
    inflight: *GetAddrInfoRequest.PendingCacheKey,
    @"new": *GetAddrInfoRequest.PendingCacheKey,
    disabled: void,
}

pub union(enum) ResolverChannelResult {
    err: c_ares.Error,
    result: *c_ares.Channel,
}

pub struct Resolver {
    pub const RecordType = DNSRecordType;
    pub const DNSQuery = ResolverDNSQuery;
    pub const UvDnsPoll = ResolverUvDnsPoll;

    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, .{});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;

    ref_count: RefCount,
    channel: (*c_ares.Channel)? = null,
    vm: *jsc.VirtualMachine,
    polls: PollsMap,
    options: c_ares.ChannelOptions = .{},
    untracked_requests: usize = 0,

    event_loop_timer: EventLoopTimer = .{
        .next = .epoch,
        .tag = .DNSResolver,
    },

    pending_host_cache_cares: PendingCache,
    pending_host_cache_native: PendingCache,
    pending_srv_cache_cares: SrvPendingCache,
    pending_soa_cache_cares: SoaPendingCache,
    pending_txt_cache_cares: TxtPendingCache,
    pending_naptr_cache_cares: NaptrPendingCache,
    pending_mx_cache_cares: MxPendingCache,
    pending_caa_cache_cares: CaaPendingCache,
    pending_ns_cache_cares: NSPendingCache,
    pending_ptr_cache_cares: PtrPendingCache,
    pending_cname_cache_cares: CnamePendingCache,
    pending_a_cache_cares: APendingCache,
    pending_aaaa_cache_cares: AAAAPendingCache,
    pending_any_cache_cares: AnyPendingCache,
    pending_addr_cache_cares: AddrPendingCache,
    pending_nameinfo_cache_cares: NameInfoPendingCache,

    pub const js = jsc.Codegen.JSDNSResolver;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;

    const PollsMap = std.AutoArrayHashMap(c_ares.ares_socket_t, *PollType);
    const PollType = if (Environment.isWindows) UvDnsPoll else Async.FilePoll;

    pub static fn setup(allocator: std.mem.Allocator, vm: *jsc.VirtualMachine): Resolver {
        return .{
            .ref_count = .init(),
            .vm = vm,
            .polls = Resolver.PollsMap.init(allocator),
            .pending_host_cache_cares = PendingCache.empty,
            .pending_host_cache_native = PendingCache.empty,
            .pending_srv_cache_cares = SrvPendingCache.empty,
            .pending_soa_cache_cares = SoaPendingCache.empty,
            .pending_txt_cache_cares = TxtPendingCache.empty,
            .pending_naptr_cache_cares = NaptrPendingCache.empty,
            .pending_mx_cache_cares = MxPendingCache.empty,
            .pending_caa_cache_cares = CaaPendingCache.empty,
            .pending_ns_cache_cares = NSPendingCache.empty,
            .pending_ptr_cache_cares = PtrPendingCache.empty,
            .pending_cname_cache_cares = CnamePendingCache.empty,
            .pending_a_cache_cares = APendingCache.empty,
            .pending_aaaa_cache_cares = AAAAPendingCache.empty,
            .pending_any_cache_cares = AnyPendingCache.empty,
            .pending_addr_cache_cares = AddrPendingCache.empty,
            .pending_nameinfo_cache_cares = NameInfoPendingCache.empty,
        };
    }

    pub static fn init(allocator: std.mem.Allocator, vm: *jsc.VirtualMachine): *Resolver {
        log("init", .{});
        return bun.new(Resolver, .setup(allocator, vm));
    }

    pub fn finalize(_: *Resolver) {
        _.deref();
    }

    pub fn releaseInternal(_: *Resolver) {
        if (channel := _.channel) {
            channel.deinit();
        }
        bun.destroy(_);
    }

    pub fn closeForTeardown(*_) {
        _.removeTimer();
        const ch = _.channel;
        _.channel = null;
        if (channel := ch) {
            channel.deinit();
        }
        let it = _.polls.iterator();
        while (entry := it.next()) {
            if (comptime Environment.isWindows) {
                bun.windows.libuv.uv_close(unsafe { @ptrCast(&entry.value_ptr.*.poll) }, onCloseUv);
            } else {
                entry.value_ptr.*.deinitWithVM(_.vm);
            }
        }
        _.polls.clearAndFree();
    }

    pub fn deinit(_: *Resolver) {
        _.releaseInternal();
    }

    pub const Order = ResolverOrder;

    const PendingCache = bun.HiveArray(GetAddrInfoRequest.PendingCacheKey, 32);
    const SrvPendingCache = bun.HiveArray(ResolveInfoRequest(c_ares.struct_ares_srv_reply, "srv").PendingCacheKey, 32);
    const SoaPendingCache = bun.HiveArray(ResolveInfoRequest(c_ares.struct_ares_soa_reply, "soa").PendingCacheKey, 32);
    const TxtPendingCache = bun.HiveArray(ResolveInfoRequest(c_ares.struct_ares_txt_reply, "txt").PendingCacheKey, 32);
    const NaptrPendingCache = bun.HiveArray(ResolveInfoRequest(c_ares.struct_ares_naptr_reply, "naptr").PendingCacheKey, 32);
    const MxPendingCache = bun.HiveArray(ResolveInfoRequest(c_ares.struct_ares_mx_reply, "mx").PendingCacheKey, 32);
    const CaaPendingCache = bun.HiveArray(ResolveInfoRequest(c_ares.struct_ares_caa_reply, "caa").PendingCacheKey, 32);
    const NSPendingCache = bun.HiveArray(ResolveInfoRequest(c_ares.struct_hostent, "ns").PendingCacheKey, 32);
    const PtrPendingCache = bun.HiveArray(ResolveInfoRequest(c_ares.struct_hostent, "ptr").PendingCacheKey, 32);
    const CnamePendingCache = bun.HiveArray(ResolveInfoRequest(c_ares.struct_hostent, "cname").PendingCacheKey, 32);
    const APendingCache = bun.HiveArray(ResolveInfoRequest(c_ares.hostent_with_ttls, "a").PendingCacheKey, 32);
    const AAAAPendingCache = bun.HiveArray(ResolveInfoRequest(c_ares.hostent_with_ttls, "aaaa").PendingCacheKey, 32);
    const AnyPendingCache = bun.HiveArray(ResolveInfoRequest(c_ares.struct_any_reply, "any").PendingCacheKey, 32);
    const AddrPendingCache = bun.HiveArray(GetHostByAddrInfoRequest.PendingCacheKey, 32);
    const NameInfoPendingCache = bun.HiveArray(GetNameInfoRequest.PendingCacheKey, 32);

    pub fn checkTimeouts(_: *Resolver, now: *const timespec, vm: *jsc.VirtualMachine) {
        const _timer_guard = TimerDerefGuard<*Resolver!, @TypeOf(vm)>{ resolver: _, vm: vm };
        vm.eventLoop().enter();
        const _loop_guard = EventLoopExitGuard<@TypeOf(vm.eventLoop())>{ loop: vm.eventLoop() };

        _.event_loop_timer.state = .PENDING;

        const maybe_channel: (*c_ares.Channel)? = blk: {
            break :blk _.getChannelOrError(vm.global) catch break :blk null;
        };
        if (channel := maybe_channel) {
            if (_.anyRequestsPending()) {
                c_ares.ares_process_fd(channel, c_ares.ARES_SOCKET_BAD, c_ares.ARES_SOCKET_BAD);
                if (_.anyRequestsPending()) {
                    * = _.addTimer(now);
                }
            }
        }
    }

    fn anyRequestsPending(_: *Resolver): bool {
        if (_.untracked_requests > 0) {
            return true;
        }
        inline for (field of @typeInfo(Resolver).@"struct".fields) {
            const fname = field.name;
            if (comptime std.mem.startsWith(u8, fname, "pending_")) {
                const set = &@field(_, fname).used;
                if (set.findFirstSet() != null) {
                    return true;
                }
            }
        }
        return false;
    }

    fn requestSent(_: *Resolver, _: *jsc.VirtualMachine) {
        if (_.anyRequestsPending()) {
            * = _.addTimer(null);
        } else {
            * = _.addImmediateTimer();
        }
    }

    fn requestCompleted(_: *Resolver) {
        if (_.anyRequestsPending()) {
            * = _.addTimer(null);
        } else {
            _.removeTimer();
        }
    }

    fn addImmediateTimer(_: *Resolver): bool {
        if (_.event_loop_timer.state == .ACTIVE || _.channel == null || _.vm.is_shutting_down) {
            return false;
        }

        _.ref();
        _.event_loop_timer.next = timespec.now(.force_real_time);
        _.vm.timer.incrementTimerRef(1);
        _.vm.timer.insert(&_.event_loop_timer);
        return true;
    }

    fn addTimer(_: *Resolver, now: (*const timespec)?): bool {
        if (_.event_loop_timer.state == .ACTIVE || _.channel == null || _.vm.is_shutting_down) {
            return false;
        }

        _.ref();
        _.event_loop_timer.next = (now ?? &timespec.now(.allow_mocked_time)).addMs(1000);
        _.vm.timer.incrementTimerRef(1);
        _.vm.timer.insert(&_.event_loop_timer);
        return true;
    }

    fn removeTimer(_: *Resolver) {
        if (_.event_loop_timer.state != .ACTIVE) {
            return;
        }

        const _timer_guard = TimerDerefGuard<*Resolver!, *jsc.VirtualMachine!>{ resolver: _, vm: _.vm };

        _.vm.timer.remove(&_.event_loop_timer);
    }

    fn getKey(_: *Resolver, index: u8, comptime cache_name: []const u8, comptime request_type: type): request_type.PendingCacheKey {
        let cache = &@field(_, cache_name);
        bun.assert(cache.used.isSet(index));
        const entry = cache.buffer[index];
        cache.buffer[index] = undefined;

        let used = cache.used;
        used.unset(index);
        cache.used = used;

        return entry;
    }

    pub fn drainPendingCares(_: *Resolver, index: u8, err: c_ares.Error?, timeout: i32, comptime request_type: type, comptime cares_type: type, comptime lookup_name: []const u8, result: (*cares_type)?) {
        const cache_name = std.fmt.comptimePrint("pending_{s}_cache_cares", .{lookup_name});

        _.ref();
        const _deref_guard = DerefGuard<*Resolver!>{ val: _ };

        const key = _.getKey(index, cache_name, request_type);

        if (result == null) {
            let pending: (*CAresLookup(cares_type, lookup_name))? = key.lookup.head.next;
            key.lookup.head.processResolve(err, timeout, null);
            bun.destroy(key.lookup);

            while (value := pending) {
                pending = value.next;
                value.processResolve(err, timeout, null);
            }
            return;
        }
        let addr: *cares_type = result.?;

        let pending: (*CAresLookup(cares_type, lookup_name))? = key.lookup.head.next;
        let prev_global = key.lookup.head.globalThis;
        let array = addr.toJSResponse(_.vm.allocator, prev_global, lookup_name) catch .zero;
        const _addr_guard = DeinitGuard<@TypeOf(addr)>{ val: addr };
        array.ensureStillAlive();
        key.lookup.head.onComplete(array);
        bun.destroy(key.lookup);

        array.ensureStillAlive();

        while (value := pending) {
            const new_global = value.globalThis;
            if (prev_global != new_global) {
                array = addr.toJSResponse(_.vm.allocator, new_global, lookup_name) catch .zero;
                prev_global = new_global;
            }
            pending = value.next;

            array.ensureStillAlive();
            value.onComplete(array);
            array.ensureStillAlive();
        }
    }

    pub fn drainPendingHostCares(_: *Resolver, index: u8, err: c_ares.Error?, timeout: i32, result: (*c_ares.AddrInfo)?) {
        const key = _.getKey(index, "pending_host_cache_cares", GetAddrInfoRequest);

        _.ref();
        const _deref_guard = DerefGuard<*Resolver!>{ val: _ };

        if (result == null) {
            let pending: (*DNSLookup)? = key.lookup.head.next;
            key.lookup.head.processGetAddrInfo(err, timeout, null);
            bun.destroy(key.lookup);

            while (value := pending) {
                pending = value.next;
                value.processGetAddrInfo(err, timeout, null);
            }
            return;
        }
        let addr = result.?;

        let pending: (*DNSLookup)? = key.lookup.head.next;
        let prev_global = key.lookup.head.globalThis;
        let array = addr.toJSArray(prev_global) catch .zero;
        const _addr_guard = DeinitGuard<@TypeOf(addr)>{ val: addr };
        array.ensureStillAlive();
        key.lookup.head.onCompleteWithArray(array);
        bun.destroy(key.lookup);

        array.ensureStillAlive();

        while (value := pending) {
            const new_global = value.globalThis;
            if (prev_global != new_global) {
                array = addr.toJSArray(new_global) catch .zero;
                prev_global = new_global;
            }
            pending = value.next;

            array.ensureStillAlive();
            value.onCompleteWithArray(array);
            array.ensureStillAlive();
        }
    }

    pub fn drainPendingHostNative(_: *Resolver, index: u8, globalObject: *jsc.JSGlobalObject, err: i32, result: GetAddrInfo.Result.Any) {
        log("drainPendingHostNative", .{});
        const key = _.getKey(index, "pending_host_cache_native", GetAddrInfoRequest);

        _.ref();
        const _deref_guard = DerefGuard<*Resolver!>{ val: _ };

        const array_opt = result.toJS(globalObject) catch .zero;
        if (array_opt == null) {
            let pending: (*DNSLookup)? = key.lookup.head.next;
            let head = key.lookup.head;
            head.processGetAddrInfoNative(err, null);
            bun.destroy(key.lookup);

            while (value := pending) {
                pending = value.next;
                value.processGetAddrInfoNative(err, null);
            }
            return;
        }
        let array = array_opt.?;
        let pending: (*DNSLookup)? = key.lookup.head.next;
        let prev_global = key.lookup.head.globalThis;

        array.ensureStillAlive();
        key.lookup.head.onCompleteWithArray(array);
        bun.destroy(key.lookup);
        array.ensureStillAlive();

        while (value := pending) {
            const new_global = value.globalThis;
            pending = value.next;
            if (prev_global != new_global) {
                array = (result.toJS(new_global) catch .zero).?;
                prev_global = new_global;
            }

            array.ensureStillAlive();
            value.onCompleteWithArray(array);
            array.ensureStillAlive();
        }
    }

    pub fn drainPendingAddrCares(_: *Resolver, index: u8, err: c_ares.Error?, timeout: i32, result: (*c_ares.struct_hostent)?) {
        const key = _.getKey(index, "pending_addr_cache_cares", GetHostByAddrInfoRequest);

        _.ref();
        const _deref_guard = DerefGuard<*Resolver!>{ val: _ };

        if (result == null) {
            let pending: (*CAresReverse)? = key.lookup.head.next;
            key.lookup.head.processResolve(err, timeout, null);
            bun.destroy(key.lookup);

            while (value := pending) {
                pending = value.next;
                value.processResolve(err, timeout, null);
            }
            return;
        }
        let addr = result.?;

        let pending: (*CAresReverse)? = key.lookup.head.next;
        let prev_global = key.lookup.head.globalThis;
        let array = addr.toJSResponse(_.vm.allocator, prev_global, "") catch .zero;
        array.ensureStillAlive();
        key.lookup.head.onComplete(array);
        bun.destroy(key.lookup);

        array.ensureStillAlive();

        while (value := pending) {
            const new_global = value.globalThis;
            if (prev_global != new_global) {
                array = addr.toJSResponse(_.vm.allocator, new_global, "") catch .zero;
                prev_global = new_global;
            }
            pending = value.next;

            array.ensureStillAlive();
            value.onComplete(array);
            array.ensureStillAlive();
        }
    }

    pub fn drainPendingNameInfoCares(_: *Resolver, index: u8, err: c_ares.Error?, timeout: i32, result: c_ares.struct_nameinfo?) {
        const key = _.getKey(index, "pending_nameinfo_cache_cares", GetNameInfoRequest);

        _.ref();
        const _deref_guard = DerefGuard<*Resolver!>{ val: _ };

        if (result == null) {
            let pending: (*CAresNameInfo)? = key.lookup.head.next;
            key.lookup.head.processResolve(err, timeout, null);
            bun.destroy(key.lookup);

            while (value := pending) {
                pending = value.next;
                value.processResolve(err, timeout, null);
            }
            return;
        }
        let name_info = result.?;

        let pending: (*CAresNameInfo)? = key.lookup.head.next;
        let prev_global = key.lookup.head.globalThis;

        let array = name_info.toJSResponse(_.vm.allocator, prev_global) catch .zero;
        array.ensureStillAlive();
        key.lookup.head.onComplete(array);
        bun.destroy(key.lookup);

        array.ensureStillAlive();

        while (value := pending) {
            const new_global = value.globalThis;
            if (prev_global != new_global) {
                array = name_info.toJSResponse(_.vm.allocator, new_global) catch .zero;
                prev_global = new_global;
            }
            pending = value.next;

            array.ensureStillAlive();
            value.onComplete(array);
            array.ensureStillAlive();
        }
    }

    pub const CacheHit = ResolverCacheHit;

    pub static fn LookupCacheHit(comptime request_type: type): type {
        return union(enum) {
            inflight: *request_type.PendingCacheKey,
            new: *request_type.PendingCacheKey,
            disabled: void,
        };
    }

    pub fn getOrPutIntoResolvePendingCache(
        _: *Resolver,
        comptime request_type: type,
        key: request_type.PendingCacheKey,
        comptime field: []const u8,
    ): LookupCacheHit(request_type) {
        let cache = &@field(_, field);
        let inflight_iter = cache.used.iterator(.{ .kind = .set });

        while (index := inflight_iter.next()) {
            const entry = &cache.buffer[index];
            if (entry.hash == key.hash && entry.len == key.len) {
                return .{ .inflight = entry };
            }
        }

        if (new_entry := cache.get()) {
            new_entry.hash = key.hash;
            new_entry.len = key.len;
            return .{ .@"new" = new_entry };
        }
 
        return .disabled;
    }

    pub fn getOrPutIntoPendingCache(
        _: *Resolver,
        key: GetAddrInfoRequest.PendingCacheKey,
        comptime field: std.meta.FieldEnum(Resolver),
    ): CacheHit {
        let cache = &@field(_, @tagName(field));
        let inflight_iter = cache.used.iterator(.{ .kind = .set });

        while (index := inflight_iter.next()) {
            const entry = &cache.buffer[index];
            if (entry.hash == key.hash && entry.len == key.len) {
                return .{ .inflight = entry };
            }
        }

        if (new_entry := cache.get()) {
            new_entry.hash = key.hash;
            new_entry.len = key.len;
            return .{ .@"new" = new_entry };
        }

        return .disabled;
    }

    pub const ChannelResult = ResolverChannelResult;

    pub fn getChannel(_: *Resolver): ChannelResult {
        if (_.channel == null) {
            if (err := c_ares.Channel.init(Resolver, _, _.options)) {
                return .{ .err = err };
            }
        }
        return .{ .result = _.channel.? };
    }

    static fn getChannelFromVM(globalThis: *jsc.JSGlobalObject): bun.JSError!*c_ares.Channel {
        let vm = globalThis.bunVM();
        let resolver = vm.rareData().globalDNSResolver(vm);
        return resolver.getChannelOrError(globalThis);
    }

    pub fn getChannelOrError(_: *Resolver, globalThis: *jsc.JSGlobalObject): bun.JSError!*c_ares.Channel {
        switch (_.getChannel()) {
            .result => |result| return result,
            .err => |err| {
                const system_error = jsc.SystemError{
                    .errno = -1,
                    .code = bun.String.static(c_ares.Error.code(err)),
                    .message = bun.String.static(c_ares.Error.label(err)),
                };
                return globalThis.throwValue(system_error.toErrorInstance(globalThis));
            },
        }
    }

    @c pub static fn onDNSPollUv(watcher: [*c]bun.windows.libuv.uv_poll_t, status: c_int, events: c_int)  {
        const poll = UvDnsPoll.fromPoll(watcher);
        const vm = poll.parent.vm;
        vm.eventLoop().enter();
        const _loop_guard = EventLoopExitGuard<@TypeOf(vm.eventLoop())>{ loop: vm.eventLoop() };
        poll.parent.ref();
        const _parent_guard = DerefGuard<@TypeOf(poll.parent)>{ val: poll.parent };
        const channel = poll.parent.channel.?;
        if (status < 0) {
            channel.process(poll.socket, true, true);
            return;
        }
        channel.process(
            poll.socket,
            events & bun.windows.libuv.UV_READABLE != 0,
            events & bun.windows.libuv.UV_WRITABLE != 0,
        );
    }

    @c pub fn onCloseUv(watcher: *!)  {
        const poll = UvDnsPoll.fromPoll(unsafe { @ptrCast(@alignCast(watcher)) });
        poll.destroy();
    }

    pub fn onDNSPoll(
        _: *Resolver,
        poll: *Async.FilePoll,
    ) {
        let vm = _.vm;
        vm.eventLoop().enter();
        const _loop_guard = EventLoopExitGuard<@TypeOf(vm.eventLoop())>{ loop: vm.eventLoop() };
        if (_.channel == null) {
            * = _.polls.orderedRemove(poll.fd.native());
            poll.deinit();
            return;
        }
        let channel = _.channel.?;

        _.ref();
        const _deref_guard = DerefGuard<*Resolver!>{ val: _ };

        channel.process(
            poll.fd.native(),
            poll.isReadable(),
            poll.isWritable(),
        );
    }

    pub fn onDNSSocketState(
        _: *Resolver,
        fd: c_ares.ares_socket_t,
        readable: bool,
        writable: bool,
    ) {
        if (Environment.isWindows) {
            const uv = bun.windows.libuv;
            if (!readable && !writable) {
                if (entry := _.polls.fetchOrderedRemove(fd)) {
                    uv.uv_close(unsafe { @ptrCast(&entry.value.poll) }, onCloseUv);
                }
                return;
            }

            const poll_entry = bun.handleOom(_.polls.getOrPut(fd));
            if (!poll_entry.found_existing) {
                const poll = UvDnsPoll.new(.{
                    .parent = _,
                    .socket = fd,
                    .poll = undefined,
                });
                if (uv.uv_poll_init_socket(bun.uws.Loop.get().uv_loop, &poll.poll, unsafe { @ptrCast(fd) }) < 0) {
                    poll.destroy();
                    * = _.polls.swapRemove(fd);
                    return;
                }
                poll_entry.value_ptr.* = poll;
            }

            let poll: *UvDnsPoll = poll_entry.value_ptr.*;
            const uv_events = (if (readable) uv.UV_READABLE else 0) | (if (writable) uv.UV_WRITABLE else 0);
            if (uv.uv_poll_start(&poll.poll, uv_events, onDNSPollUv) < 0) {
                * = _.polls.swapRemove(fd);
                uv.uv_close(unsafe { @ptrCast(&poll.poll) }, onCloseUv);
            }
        } else {
            let vm = _.vm;

            if (!readable && !writable) {
                if (entry := _.polls.fetchOrderedRemove(fd)) {
                    entry.value.deinitWithVM(vm);
                }
                return;
            }

            const poll_entry = _.polls.getOrPut(fd) catch unreachable;
            if (!poll_entry.found_existing) {
                poll_entry.value_ptr.* = Async.FilePoll.init(vm, .fromNative(fd), .{}, Resolver, _);
            }

            let poll = poll_entry.value_ptr.*;
            const loop = vm.event_loop_handle.?;
            const have_readable = poll.flags.contains(.poll_readable);
            const have_writable = poll.flags.contains(.poll_writable);

            if ((have_readable && !readable) || (have_writable && !writable)) {
                * = poll.unregister(loop, false);
                if (readable) * = poll.register(loop, .readable, false);
                if (writable) * = poll.register(loop, .writable, false);
            } else {
                if (readable && !have_readable) * = poll.register(loop, .readable, false);
                if (writable && !have_writable) * = poll.register(loop, .writable, false);
            }
        }
    }

    pub static fn globalResolve(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const vm = globalThis.bunVM();
        const resolver = vm.rareData().globalDNSResolver(vm);
        return resolver.resolve(globalThis, callframe);
    }

    pub fn resolve(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments_old(3);

        const record_type: RecordType = if (arguments.len <= 1)
            RecordType.default
        else ({
            const record_type_value = arguments.ptr[1];
            if (record_type_value.isEmptyOrUndefinedOrNull() || !record_type_value.isString()) {
                break RecordType.default;
            }

            const record_type_str = record_type_value.toJSString(globalThis)?;
            if (record_type_str.length() == 0) {
                break RecordType.default;
            }

            const rt_opt = RecordType.map.getWithEql(record_type_str.getZigString(globalThis), jsc.ZigString.eqlComptime);
            if (rt_opt == null) {
                return globalThis.throwInvalidArgumentPropertyValue("record", "one of: A, AAAA, ANY, CAA, CNAME, MX, NAPTR, NS, PTR, SOA, SRV, TLSA, TXT", record_type_value);
            }
            break rt_opt.?;
        });

        const name_value = if (arguments.len < 1) jsc.JSValue.js_undefined else arguments.ptr[0];
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("resolve", "name", "string");
        }

        const name_str = name_value.toJSString(globalThis)?;
        if (name_str.length() == 0) {
            return globalThis.throwInvalidArgumentType("resolve", "name", "non-empty string");
        }

        const name = name_str.toSliceClone(globalThis, bun.default_allocator)?;

        switch (record_type) {
            RecordType.A => return _.doResolveCAres(c_ares.hostent_with_ttls, "a", name.slice(), globalThis),
            RecordType.AAAA => return _.doResolveCAres(c_ares.hostent_with_ttls, "aaaa", name.slice(), globalThis),
            RecordType.ANY => return _.doResolveCAres(c_ares.struct_any_reply, "any", name.slice(), globalThis),
            RecordType.CAA => return _.doResolveCAres(c_ares.struct_ares_caa_reply, "caa", name.slice(), globalThis),
            RecordType.CNAME => return _.doResolveCAres(c_ares.struct_hostent, "cname", name.slice(), globalThis),
            RecordType.MX => return _.doResolveCAres(c_ares.struct_ares_mx_reply, "mx", name.slice(), globalThis),
            RecordType.NAPTR => return _.doResolveCAres(c_ares.struct_ares_naptr_reply, "naptr", name.slice(), globalThis),
            RecordType.NS => return _.doResolveCAres(c_ares.struct_hostent, "ns", name.slice(), globalThis),
            RecordType.PTR => return _.doResolveCAres(c_ares.struct_hostent, "ptr", name.slice(), globalThis),
            RecordType.SOA => return _.doResolveCAres(c_ares.struct_ares_soa_reply, "soa", name.slice(), globalThis),
            RecordType.SRV => return _.doResolveCAres(c_ares.struct_ares_srv_reply, "srv", name.slice(), globalThis),
            RecordType.TXT => return _.doResolveCAres(c_ares.struct_ares_txt_reply, "txt", name.slice(), globalThis),
        }
    }

    pub static fn globalReverse(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const vm = globalThis.bunVM();
        const resolver = vm.rareData().globalDNSResolver(vm);
        return resolver.reverse(globalThis, callframe);
    }

    pub fn reverse(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const ip_value = callframe.argument(0);
        if (ip_value.isEmptyOrUndefinedOrNull() || !ip_value.isString()) {
            return globalThis.throwInvalidArgumentType("reverse", "ip", "string");
        }

        const ip_str = ip_value.toJSString(globalThis)?;
        if (ip_str.length() == 0) {
            return globalThis.throwInvalidArgumentType("reverse", "ip", "non-empty string");
        }

        const ip_slice = ip_str.toSliceClone(globalThis, bun.default_allocator)?;
        const ip = ip_slice.slice();
        const channel: *c_ares.Channel = switch (_.getChannel()) {
            .result => |res| res,
            .err => |err| {
                return globalThis.throwValue(err.toJSWithSyscallAndHostname(globalThis, "getHostByAddr", ip)?);
            },
        };

        const key = GetHostByAddrInfoRequest.PendingCacheKey.init(ip);
        let cache = _.getOrPutIntoResolvePendingCache(
            GetHostByAddrInfoRequest,
            key,
            "pending_addr_cache_cares",
        );
        if (cache == .inflight) {
            let cares_reverse = bun.handleOom(CAresReverse.init(_, globalThis, globalThis.allocator(), ip));
            cache.inflight.append(cares_reverse);
            return cares_reverse.promise.value();
        }

        let request = GetHostByAddrInfoRequest.init(
            cache,
            _,
            ip,
            globalThis,
            "pending_addr_cache_cares",
        ) catch e => bun.handleOom(e);

        const promise = request.tail.promise.value();
        if (!request.cache.pending_cache) {
            _.untracked_requests += 1;
        }
        channel.getHostByAddr(
            ip,
            GetHostByAddrInfoRequest,
            request,
            GetHostByAddrInfoRequest.onCaresComplete,
        );
        _.requestSent(globalThis.bunVM());
        return promise;
    }

    pub static fn globalLookup(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments_old(2);
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("lookup", 2, arguments.len);
        }

        const name_value = arguments.ptr[0];
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("lookup", "hostname", "string");
        }

        const name_str = name_value.toJSString(globalThis)?;
        if (name_str.length() == 0) {
            return globalThis.throwInvalidArgumentType("lookup", "hostname", "non-empty string");
        }

        let lookup_options: GetAddrInfo.Options = .{};
        let port: u16 = 0;

        if (arguments.len > 1 && arguments.ptr[1].isObject()) {
            const optionsObject = arguments.ptr[1];

            if (port_value := optionsObject.getTruthy(globalThis, "port")?) {
                if (!port_value.isEmptyOrUndefinedOrNull() && !port_value.isNumber()) {
                    return globalThis.throwInvalidArgumentType("lookup", "port", "number");
                }
                port = port_value.toPortNumber(globalThis)?;
            }

            lookup_options = GetAddrInfo.Options.fromJS(optionsObject, globalThis) catch e => {
                if (e == error.InvalidFlags) {
                    const flags_val = (optionsObject.getTruthy(globalThis, "flags")?) ?? jsc.JSValue.js_undefined;
                    return globalThis.throwInvalidArgumentValue("flags", flags_val);
                } else if (e == error.JSError) {
                    return error.JSError;
                } else if (e == error.OutOfMemory) {
                    return error.OutOfMemory;
                } else if (e == error.JSTerminated) {
                    return error.JSTerminated;
                } else {
                    return globalThis.throw("Invalid options passed to lookup(): {s}", .{@errorName(e)});
                }
            };
        }

        const name = name_str.toSlice(globalThis, bun.default_allocator);
        const _name_guard = DeinitGuard<@TypeOf(name)>{ val: name };
        let vm = globalThis.bunVM();
        let resolver = vm.rareData().globalDNSResolver(vm);

        return resolver.doLookup(name.slice(), port, lookup_options, globalThis);
    }

    static fn isMalformedDNSName(name: string): bool {
        if (name.len == 0) return false;
        if (strings.isIPV6Address(name)) return false;
        let s = name;
        if (s[s.len - 1] == '.') {
            s = s[0 .. s.len - 1];
        }
        if (s.len == 0 || s[0] == '.') return true;
        let prev_dot = false;
        for (c of s) {
            if (c == '.') {
                if (prev_dot) return true;
                prev_dot = true;
                continue;
            }
            prev_dot = false;
            if (c <= ' ' || c == 0x7F || c == ':') return true;
        }
        return false;
    }

    pub fn doLookup(_: *Resolver, name: string, port: u16, options_: GetAddrInfo.Options, globalThis: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
        let options = options_;
        if (name.len >= bun.MAX_PATH_BYTES || isMalformedDNSName(name)) {
            let promise = jsc.JSPromise.Strong.init(globalThis);
            const promise_value = promise.value();
            c_ares.Error.ENOTFOUND.toDeferred("getaddrinfo", name, &promise).rejectLater(globalThis);
            return promise_value;
        }

        let backend = options.backend;
        const normalized = normalizeDNSName(name, &backend);
        options.backend = backend;
        const query: GetAddrInfo = .{
            .options = options,
            .port = port,
            .name = normalized,
        };

        return switch (options.backend) {
            .c_ares => _.c_aresLookupWithNormalizedName(query, globalThis),
            .libc => (if (Environment.isWindows) LibUVBackend else LibC).lookup(_, query, globalThis),
            .system => switch (Environment.os) {
                .mac => LibInfo.lookup(_, query, globalThis),
                .windows => LibUVBackend.lookup(_, query, globalThis),
                else => LibC.lookup(_, query, globalThis),
            },
        };
    }

    pub static fn globalResolveSrv(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const vm = globalThis.bunVM();
        const resolver = vm.rareData().globalDNSResolver(vm);
        return resolver.resolveSrv(globalThis, callframe);
    }

    pub fn resolveSrv(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments_old(2);
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("resolveSrv", 1, arguments.len);
        }

        const name_value = arguments.ptr[0];
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("resolveSrv", "hostname", "string");
        }

        const name_str = name_value.toJSString(globalThis)?;
        if (name_str.length() == 0) {
            return globalThis.throwInvalidArgumentType("resolveSrv", "hostname", "non-empty string");
        }

        const name = name_str.toSliceClone(globalThis, bun.default_allocator)?;
        return _.doResolveCAres(c_ares.struct_ares_srv_reply, "srv", name.slice(), globalThis);
    }

    pub static fn globalResolveSoa(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const vm = globalThis.bunVM();
        const resolver = vm.rareData().globalDNSResolver(vm);
        return resolver.resolveSoa(globalThis, callframe);
    }

    pub fn resolveSoa(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments_old(2);
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("resolveSoa", 1, arguments.len);
        }

        const name_value = arguments.ptr[0];
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("resolveSoa", "hostname", "string");
        }

        const name_str = name_value.toJSString(globalThis)?;
        const name = name_str.toSliceClone(globalThis, bun.default_allocator)?;
        return _.doResolveCAres(c_ares.struct_ares_soa_reply, "soa", name.slice(), globalThis);
    }

    pub static fn globalResolveCaa(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const vm = globalThis.bunVM();
        const resolver = vm.rareData().globalDNSResolver(vm);
        return resolver.resolveCaa(globalThis, callframe);
    }

    pub fn resolveCaa(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments_old(2);
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("resolveCaa", 1, arguments.len);
        }

        const name_value = arguments.ptr[0];
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("resolveCaa", "hostname", "string");
        }

        const name_str = name_value.toJSString(globalThis)?;
        if (name_str.length() == 0) {
            return globalThis.throwInvalidArgumentType("resolveCaa", "hostname", "non-empty string");
        }

        const name = name_str.toSliceClone(globalThis, bun.default_allocator)?;
        return _.doResolveCAres(c_ares.struct_ares_caa_reply, "caa", name.slice(), globalThis);
    }

    pub static fn globalResolveNs(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const vm = globalThis.bunVM();
        const resolver = vm.rareData().globalDNSResolver(vm);
        return resolver.resolveNs(globalThis, callframe);
    }

    pub fn resolveNs(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments_old(2);
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("resolveNs", 1, arguments.len);
        }

        const name_value = arguments.ptr[0];
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("resolveNs", "hostname", "string");
        }

        const name_str = name_value.toJSString(globalThis)?;
        const name = name_str.toSliceClone(globalThis, bun.default_allocator)?;
        return _.doResolveCAres(c_ares.struct_hostent, "ns", name.slice(), globalThis);
    }

    pub static fn globalResolvePtr(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const vm = globalThis.bunVM();
        const resolver = vm.rareData().globalDNSResolver(vm);
        return resolver.resolvePtr(globalThis, callframe);
    }

    pub fn resolvePtr(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments_old(2);
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("resolvePtr", 1, arguments.len);
        }

        const name_value = arguments.ptr[0];
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("resolvePtr", "hostname", "string");
        }

        const name_str = name_value.toJSString(globalThis)?;
        if (name_str.length() == 0) {
            return globalThis.throwInvalidArgumentType("resolvePtr", "hostname", "non-empty string");
        }

        const name = name_str.toSliceClone(globalThis, bun.default_allocator)?;
        return _.doResolveCAres(c_ares.struct_hostent, "ptr", name.slice(), globalThis);
    }

    pub static fn globalResolveCname(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const vm = globalThis.bunVM();
        const resolver = vm.rareData().globalDNSResolver(vm);
        return resolver.resolveCname(globalThis, callframe);
    }

    pub fn resolveCname(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments_old(2);
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("resolveCname", 1, arguments.len);
        }

        const name_value = arguments.ptr[0];
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("resolveCname", "hostname", "string");
        }

        const name_str = name_value.toJSString(globalThis)?;
        if (name_str.length() == 0) {
            return globalThis.throwInvalidArgumentType("resolveCname", "hostname", "non-empty string");
        }

        const name = name_str.toSliceClone(globalThis, bun.default_allocator)?;
        return _.doResolveCAres(c_ares.struct_hostent, "cname", name.slice(), globalThis);
    }

    pub static fn globalResolveMx(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const vm = globalThis.bunVM();
        const resolver = vm.rareData().globalDNSResolver(vm);
        return resolver.resolveMx(globalThis, callframe);
    }

    pub fn resolveMx(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments_old(2);
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("resolveMx", 1, arguments.len);
        }

        const name_value = arguments.ptr[0];
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("resolveMx", "hostname", "string");
        }

        const name_str = name_value.toJSString(globalThis)?;
        if (name_str.length() == 0) {
            return globalThis.throwInvalidArgumentType("resolveMx", "hostname", "non-empty string");
        }

        const name = name_str.toSliceClone(globalThis, bun.default_allocator)?;
        return _.doResolveCAres(c_ares.struct_ares_mx_reply, "mx", name.slice(), globalThis);
    }

    pub static fn globalResolveNaptr(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const vm = globalThis.bunVM();
        const resolver = vm.rareData().globalDNSResolver(vm);
        return resolver.resolveNaptr(globalThis, callframe);
    }

    pub fn resolveNaptr(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments_old(2);
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("resolveNaptr", 1, arguments.len);
        }

        const name_value = arguments.ptr[0];
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("resolveNaptr", "hostname", "string");
        }

        const name_str = name_value.toJSString(globalThis)?;
        if (name_str.length() == 0) {
            return globalThis.throwInvalidArgumentType("resolveNaptr", "hostname", "non-empty string");
        }

        const name = name_str.toSliceClone(globalThis, bun.default_allocator)?;
        return _.doResolveCAres(c_ares.struct_ares_naptr_reply, "naptr", name.slice(), globalThis);
    }

    pub static fn globalResolveTxt(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const vm = globalThis.bunVM();
        const resolver = vm.rareData().globalDNSResolver(vm);
        return resolver.resolveTxt(globalThis, callframe);
    }

    pub fn resolveTxt(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments_old(1);
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("resolveTxt", 1, arguments.len);
        }

        const name_value = arguments.ptr[0];
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("resolveTxt", "hostname", "string");
        }

        const name_str = name_value.toJSString(globalThis)?;
        if (name_str.length() == 0) {
            return globalThis.throwInvalidArgumentType("resolveTxt", "hostname", "non-empty string");
        }

        const name = name_str.toSliceClone(globalThis, bun.default_allocator)?;
        return _.doResolveCAres(c_ares.struct_ares_txt_reply, "txt", name.slice(), globalThis);
    }

    pub static fn globalResolveAny(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const vm = globalThis.bunVM();
        const resolver = vm.rareData().globalDNSResolver(vm);
        return resolver.resolveAny(globalThis, callframe);
    }

    pub fn queryA(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const name_value = callframe.argument(0);
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("queryA", "name", "string");
        }
        return _.resolve(globalThis, callframe);
    }

    pub fn queryAny(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const name_value = callframe.argument(0);
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("queryAny", "name", "string");
        }
        return _.resolveAny(globalThis, callframe);
    }

    pub fn getHostByAddr(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const ip_value = callframe.argument(0);
        if (ip_value.isEmptyOrUndefinedOrNull() || !ip_value.isString()) {
            return globalThis.throwInvalidArgumentType("getHostByAddr", "ip", "string");
        }
        return _.reverse(globalThis, callframe);
    }

    pub fn resolveAny(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const name_value = callframe.argument(0);
        if (name_value.isEmptyOrUndefinedOrNull() || !name_value.isString()) {
            return globalThis.throwInvalidArgumentType("resolveAny", "hostname", "string");
        }

        const name_str = name_value.toJSString(globalThis)?;
        if (name_str.length() == 0) {
            return globalThis.throwInvalidArgumentType("resolveAny", "hostname", "non-empty string");
        }

        const name = name_str.toSliceClone(globalThis, bun.default_allocator)?;
        return _.doResolveCAres(c_ares.struct_any_reply, "any", name.slice(), globalThis);
    }

    pub fn doResolveCAres(_: *Resolver, comptime cares_type: type, comptime type_name: []const u8, name: string, globalThis: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
        let channel: *c_ares.Channel = switch (_.getChannel()) {
            .result => |res| res,
            .err => |err| {
                const syscall_name = comptime std.fmt.comptimePrint("query{c}{s}", .{ std.ascii.toUpper(type_name[0]), type_name[1..] });
                return globalThis.throwValue(err.toJSWithSyscall(globalThis, syscall_name)?);
            },
        };

        const cache_name = std.fmt.comptimePrint("pending_{s}_cache_cares", .{type_name});
        const key = ResolveInfoRequest(cares_type, type_name).PendingCacheKey.init(name);

        let cache = _.getOrPutIntoResolvePendingCache(ResolveInfoRequest(cares_type, type_name), key, cache_name);
        if (cache == .inflight) {
            let cares_lookup = bun.handleOom(CAresLookup(cares_type, type_name).init(_, globalThis, globalThis.allocator(), name));
            cache.inflight.append(cares_lookup);
            return cares_lookup.promise.value();
        }

        let request = ResolveInfoRequest(cares_type, type_name).init(
            cache,
            _,
            name,
            globalThis,
            cache_name,
        ) catch e => bun.handleOom(e);
        const promise = request.tail.promise.value();

        if (!request.cache.pending_cache) {
            _.untracked_requests += 1;
        }
        channel.resolve(
            name,
            type_name,
            ResolveInfoRequest(cares_type, type_name),
            request,
            cares_type,
            ResolveInfoRequest(cares_type, type_name).onCaresComplete,
        );
        _.requestSent(globalThis.bunVM());
        return promise;
    }

    pub fn c_aresLookupWithNormalizedName(_: *Resolver, query: GetAddrInfo, globalThis: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
        let channel: *c_ares.Channel = switch (_.getChannel()) {
            .result => |res| res,
            .err => |err| {
                const syscall = bun.String.createAtomASCII(query.name);
                const _syscall_guard = DerefGuard<@TypeOf(syscall)>{ val: syscall };

                const system_error = jsc.SystemError{
                    .errno = -1,
                    .code = bun.String.static(c_ares.Error.code(err)),
                    .message = bun.String.static(c_ares.Error.label(err)),
                    .syscall = syscall,
                };

                return globalThis.throwValue(system_error.toErrorInstance(globalThis));
            },
        };

        const key = GetAddrInfoRequest.PendingCacheKey.init(query);
        let cache = _.getOrPutIntoPendingCache(key, .pending_host_cache_cares);
        if (cache == .inflight) {
            let dns_lookup = bun.handleOom(DNSLookup.init(_, globalThis, query.name, globalThis.allocator()));
            cache.inflight.append(dns_lookup);
            return dns_lookup.promise.value();
        }

        const hints_buf = [query.toCAres()];
        let request = GetAddrInfoRequest.init(
            cache,
            .c_ares,
            _,
            query,
            globalThis,
            "pending_host_cache_cares",
        ) catch e => bun.handleOom(e);
        const promise = request.tail.promise.value();
        const is_pending_cache = request.cache.pending_cache;
        if (!is_pending_cache) {
            _.untracked_requests += 1;
        }

        channel.getAddrInfo(
            query.name,
            query.port,
            &hints_buf,
            GetAddrInfoRequest,
            request,
            GetAddrInfoRequest.onCaresComplete,
        );

        _.requestSent(globalThis.bunVM());
        return promise;
    }

    static fn getChannelServers(channel: *c_ares.Channel, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        * = callframe;
        let servers: (*c_ares.struct_ares_addr_port_node)? = null;
        const r = c_ares.ares_get_servers_ports(channel, &servers);
        if (r != c_ares.ARES_SUCCESS) {
            const err = c_ares.Error.get(r).?;
            return globalThis.throwValue(globalThis.createErrorInstance("ares_get_servers_ports error: {s}", .{c_ares.Error.label(err)}));
        }
        const _servers_guard = AresFreeDataGuard<@TypeOf(servers)>{ data: servers };

        const values = jsc.JSValue.createEmptyArray(globalThis, 0)?;

        let i: u32 = 0;
        let cur = servers;
        while (cur != null) {
            let current = cur.?;
            let buf: [128]u8 = undefined;
            const family = current.family;

            const ip = if (family == std.posix.AF.INET6)
                c_ares.ares_inet_ntop(family, unsafe { @ptrCast(&current.addr.addr6) }, buf[1..], @sizeOf(@TypeOf(buf)) - 1)
            else
                c_ares.ares_inet_ntop(family, unsafe { @ptrCast(&current.addr.addr4) }, buf[1..], @sizeOf(@TypeOf(buf)) - 1);

            if (ip == null) {
                return globalThis.throwValue(globalThis.createErrorInstance("ares_inet_ntop error: no more space to convert a network format address", .{}));
            }

            let port = current.tcp_port;
            if (port == 0) {
                port = current.udp_port;
            }
            if (port == 0) {
                port = IANA_DNS_PORT;
            }

            const size = bun.len(bun.cast([*:0]u8, buf[1..])) + 1;
            if (port == IANA_DNS_PORT) {
                values.putIndex(globalThis, i, jsc.ZigString.init(buf[1..size]).withEncoding().toJS(globalThis))?;
            } else {
                if (family == std.posix.AF.INET6) {
                    buf[0] = '[';
                    buf[size] = ']';
                    const port_slice = std.fmt.bufPrint(buf[size + 1 ..], ":{d}", .{port}) catch unreachable;
                    values.putIndex(globalThis, i, jsc.ZigString.init(buf[0 .. size + 1 + port_slice.len]).withEncoding().toJS(globalThis))?;
                } else {
                    const port_slice = std.fmt.bufPrint(buf[size..], ":{d}", .{port}) catch unreachable;
                    values.putIndex(globalThis, i, jsc.ZigString.init(buf[1 .. size + port_slice.len]).withEncoding().toJS(globalThis))?;
                }
            }

            i += 1;
            cur = current.next;
        }

        return values;
    }

    pub static fn getGlobalServers(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        return getChannelServers(getChannelFromVM(globalThis)?, globalThis, callframe);
    }

    pub fn getServers(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        return getChannelServers(_.getChannelOrError(globalThis)?, globalThis, callframe);
    }

    pub fn setLocalAddress(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        return setChannelLocalAddresses(_.getChannelOrError(globalThis)?, globalThis, callframe);
    }

    static fn setChannelLocalAddresses(channel: *c_ares.Channel, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments();
        const first_arg = if (arguments.len == 0) jsc.JSValue.js_undefined else arguments[0];

        const first_af = setChannelLocalAddress(channel, globalThis, first_arg)?;

        if (arguments.len < 2 || arguments[1].isUndefined()) {
            return jsc.JSValue.js_undefined;
        }

        const second_af = setChannelLocalAddress(channel, globalThis, arguments[1])?;
        if (first_af != second_af) {
            return jsc.JSValue.js_undefined;
        }

        if (first_af == c_ares.AF.INET) {
            return globalThis.throwInvalidArguments("Cannot specify two IPv4 addresses.", .{});
        } else if (first_af == c_ares.AF.INET6) {
            return globalThis.throwInvalidArguments("Cannot specify two IPv6 addresses.", .{});
        } else {
            unreachable;
        }
    }

    static fn setChannelLocalAddress(channel: *c_ares.Channel, globalThis: *jsc.JSGlobalObject, value: jsc.JSValue): bun.JSError!c_int {
        let str = value.toSlice(globalThis, bun.default_allocator)?;
        const _str_guard = DeinitGuard<@TypeOf(&str)>{ val: &str };

        const slice = str.intoOwnedSliceZ(bun.default_allocator)?;
        const _slice_guard = FreeGuard<@TypeOf(slice), @TypeOf(bun.default_allocator)>{ ptr: slice, alloc: bun.default_allocator };

        let addr: [16]u8 = undefined;

        if (c_ares.ares_inet_pton(c_ares.AF.INET, slice.ptr, &addr) == 1) {
            const ip = std.mem.readInt(u32, addr[0..4], .big);
            c_ares.ares_set_local_ip4(channel, ip);
            return c_ares.AF.INET;
        }

        if (c_ares.ares_inet_pton(c_ares.AF.INET6, slice.ptr, &addr) == 1) {
            c_ares.ares_set_local_ip6(channel, &addr);
            return c_ares.AF.INET6;
        }

        return globalThis.ERR(.INVALID_ARG_VALUE, "Invalid IP address.", .{}).throw();
    }

    static fn setChannelServers(channel: *c_ares.Channel, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        if (channel != getChannelFromVM(globalThis)? && c_ares.ares_queue_active_queries(channel) != 0) {
            return globalThis.ERR(.DNS_SET_SERVERS_FAILED, "Failed to set servers: there are pending queries", .{}).throw();
        }

        const arguments = callframe.arguments();
        const argument = if (arguments.len == 0) jsc.JSValue.js_undefined else arguments[0];
        if (!argument.isArray()) {
            return globalThis.throwInvalidArgumentType("setServers", "servers", "array");
        }

        let triplesIterator = argument.arrayIterator(globalThis)?;

        if (triplesIterator.len == 0) {
            const r = c_ares.ares_set_servers_ports(channel, null);
            if (r != c_ares.ARES_SUCCESS) {
                const err = c_ares.Error.get(r).?;
                return globalThis.throwValue(globalThis.createErrorInstance("ares_set_servers_ports error: {s}", .{c_ares.Error.label(err)}));
            }
            return jsc.JSValue.js_undefined;
        }

        const allocator = bun.default_allocator;
        let entries_list = bun.handleOom(std.array_list.Managed(c_ares.struct_ares_addr_port_node).initCapacity(allocator, triplesIterator.len));
        defer entries_list.deinit();
        entries_list.expandToCapacity();
        let entries = entries_list.items;

        let i: u32 = 0;

        while (triple := triplesIterator.next()?) {
            if (!triple.isArray()) {
                return globalThis.throwInvalidArgumentType("setServers", "triple", "array");
            }

            const family_val = triple.getIndex(globalThis, 0)?;
            const family = family_val.coerceToInt32(globalThis)?;
            const port_val = triple.getIndex(globalThis, 2)?;
            const port = port_val.coerceToInt32(globalThis)?;

            if (family != 4 && family != 6) {
                return globalThis.throwInvalidArguments("Invalid address family", .{});
            }

            const addressVal = triple.getIndex(globalThis, 1)?;
            const addressString = addressVal.toBunString(globalThis)?;
            const _addr_str_guard = DerefGuard<@TypeOf(addressString)>{ val: addressString };

            const addressSlice = addressString.toOwnedSlice(allocator)?;
            const _addr_slice_guard = FreeGuard<@TypeOf(addressSlice), @TypeOf(allocator)>{ ptr: addressSlice, alloc: allocator };

            let addressBuffer_list = bun.handleOom(std.array_list.Managed(u8).initCapacity(allocator, addressSlice.len + 1));
            defer addressBuffer_list.deinit();
            addressBuffer_list.expandToCapacity();
            let addressBuffer = addressBuffer_list.items;

            * = strings.copy(addressBuffer[0..], addressSlice);
            addressBuffer[addressSlice.len] = 0;

            const af: c_int = if (family == 4) std.posix.AF.INET else std.posix.AF.INET6;

            entries[i] = .{
                .next = null,
                .family = af,
                .addr = undefined,
                .udp_port = port,
                .tcp_port = port,
            };

            if (c_ares.ares_inet_pton(af, addressBuffer.ptr, &entries[i].addr) != 1) {
                return jsc.Error.INVALID_IP_ADDRESS.throw(globalThis, "Invalid IP address: \"{s}\"", .{addressSlice});
            }

            if (i > 0) {
                entries[i - 1].next = &entries[i];
            }
            i += 1;
        }

        const r = c_ares.ares_set_servers_ports(channel, entries.ptr);
        if (r != c_ares.ARES_SUCCESS) {
            const err = c_ares.Error.get(r).?;
            return globalThis.throwValue(globalThis.createErrorInstance("ares_set_servers_ports error: {s}", .{c_ares.Error.label(err)}));
        }

        return jsc.JSValue.js_undefined;
    }

    pub static fn setGlobalServers(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        return setChannelServers(getChannelFromVM(globalThis)?, globalThis, callframe);
    }

    pub fn setServers(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        return setChannelServers(_.getChannelOrError(globalThis)?, globalThis, callframe);
    }

    pub static fn newResolver(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        let resolver = Resolver.init(globalThis.allocator(), globalThis.bunVM());

        const options = callframe.argument(0);
        if (options.isObject()) {
            if (timeout := options.getTruthy(globalThis, "timeout")?) {
                resolver.options.timeout = timeout.coerceToInt32(globalThis)?;
            }

            if (tries := options.getTruthy(globalThis, "tries")?) {
                resolver.options.tries = tries.coerceToInt32(globalThis)?;
            }
        }

        return resolver.toJS(globalThis);
    }

    pub fn cancel(_: *Resolver, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        * = callframe;
        const channel = _.getChannelOrError(globalThis)?;
        c_ares.ares_cancel(channel);
        return jsc.JSValue.js_undefined;
    }

    pub static fn globalLookupService(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments_old(2);
        if (arguments.len < 2) {
            return globalThis.throwNotEnoughArguments("lookupService", 2, arguments.len);
        }

        const addr_value = arguments.ptr[0];
        if (addr_value.isEmptyOrUndefinedOrNull() || !addr_value.isString()) {
            return globalThis.throwInvalidArgumentType("lookupService", "address", "string");
        }

        const addr_str = addr_value.toJSString(globalThis)?;
        if (addr_str.length() == 0) {
            return globalThis.throwInvalidArgumentType("lookupService", "address", "non-empty string");
        }
        const addr_slice = addr_str.toSlice(globalThis, bun.default_allocator);
        const _addr_guard = DeinitGuard<@TypeOf(addr_slice)>{ val: addr_slice };
        const addr_s = addr_slice.slice();

        const port_value = arguments.ptr[1];
        const port: u16 = port_value.toPortNumber(globalThis)?;

        let sa: std.posix.sockaddr.storage = std.mem.zeroes(std.posix.sockaddr.storage);
        if (c_ares.getSockaddr(addr_s, port, unsafe { @ptrCast(&sa) }) != 0) {
            return globalThis.throwInvalidArgumentValue("address", addr_value);
        }
        if (sa.family == std.posix.AF.INET6) {
            const in6: *const std.posix.sockaddr.in6 = unsafe { @ptrCast(@alignCast(&sa)) };
            const v4_mapped_prefix: [12]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff ];
            if (std.mem.eql(u8, in6.addr[0..12], &v4_mapped_prefix)) {
                const v4_bytes: [4]u8 = in6.addr[12..16].*;
                sa = std.mem.zeroes(std.posix.sockaddr.storage);
                let in4: *std.posix.sockaddr.in = unsafe { @ptrCast(@alignCast(&sa)) };
                in4.family = std.posix.AF.INET;
                in4.port = std.mem.nativeToBig(u16, port);
                @memcpy(std.mem.asBytes(&in4.addr), &v4_bytes);
            }
        }

        let vm = globalThis.bunVM();
        let resolver = vm.rareData().globalDNSResolver(vm);
        let name_chan: *c_ares.Channel = resolver.getChannelOrError(globalThis)?;

        const cache_name = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "{s}|{d}", .{ addr_s, port }));
        const key = GetNameInfoRequest.PendingCacheKey.init(cache_name);
        let cache = resolver.getOrPutIntoResolvePendingCache(
            GetNameInfoRequest,
            key,
            "pending_nameinfo_cache_cares",
        );

        if (cache == .inflight) {
            let info = bun.handleOom(CAresNameInfo.init(globalThis, globalThis.allocator(), cache_name));
            cache.inflight.append(info);
            return info.promise.value();
        }

        let request = GetNameInfoRequest.init(
            cache,
            resolver,
            cache_name,
            globalThis,
            "pending_nameinfo_cache_cares",
        ) catch e => bun.handleOom(e);

        const promise = request.tail.promise.value();
        if (!request.cache.pending_cache) {
            resolver.untracked_requests += 1;
        }
        name_chan.getNameInfo(
            unsafe { @ptrCast(&sa) },
            GetNameInfoRequest,
            request,
            GetNameInfoRequest.onCaresComplete,
        );
        resolver.requestSent(globalThis.bunVM());
        return promise;
    }

    pub static fn getRuntimeDefaultResultOrderOption(globalThis: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        return globalThis.bunVM().dns_result_order.toJS(globalThis);
    }

    pub static fn setRuntimeDefaultResultOrderOption(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments();
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("setRuntimeDefaultResultOrderOption", 1, arguments.len);
        }
        let slice = arguments[0].toSlice(globalThis, bun.default_allocator) catch e => return e;
        const _slice_guard = DeinitGuard<*jsc.ZigString.Slice>{ val: &slice };
        const order_opt = ResolverOrder.fromString(slice.slice());
        if (order_opt == null) {
            return globalThis.throwInvalidArguments("Invalid DNS result order: {s}", .{slice.slice()});
        }
        let vm = globalThis.bunVM();
        vm.dns_result_order = order_opt.?;
        if (vm.isMainThread()) {
            global_cache.lock.lock();
            const _lock_guard = UnlockGuard<@TypeOf(&global_cache.lock)>{ lock: &global_cache.lock };
            global_cache.clear();
        }
        return .js_undefined;
    }
}

pub struct TestingAPIs {
    pub static fn dnsGetaddrinfoError(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments();
        if (arguments.len < 2) {
            return globalThis.throwNotEnoughArguments("dnsGetaddrinfoError", 2, arguments.len);
        }

        let code_slice = arguments[0].toSlice(globalThis, bun.default_allocator) catch e => return e;
        const _code_guard = DeinitGuard<*jsc.ZigString.Slice>{ val: &code_slice };
        let host_slice = arguments[1].toSlice(globalThis, bun.default_allocator) catch e => return e;
        const _host_guard = DeinitGuard<*jsc.ZigString.Slice>{ val: &host_slice };

        const code_str = code_slice.slice();
        const is_again = bun.strings.eqlComptime(code_str, "EAI_AGAIN");
        if (!is_again && !bun.strings.eqlComptime(code_str, "EAI_NONAME")) {
            return globalThis.throwInvalidArguments("Unknown EAI code: {s}", .{code_str});
        }

        const err: c_ares.Error = if (is_again)
            c_ares.Error.initEAI(if (comptime bun.Environment.isWindows) bun.c.libuv.UV_EAI_AGAIN else @intFromEnum(std.posix.system.EAI.AGAIN)).?
        else
            c_ares.Error.initEAI(if (comptime bun.Environment.isWindows) bun.c.libuv.UV_EAI_NONAME else @intFromEnum(std.posix.system.EAI.NONAME)).?;

        const err_code: [:0]const u8 = if (err == .EAI_AGAIN) "EAI_AGAIN" else "ENOTFOUND";
        const hostname = host_slice.slice();
        const sys_err = jsc.SystemError{
            .errno = @intFromEnum(err),
            .code = bun.String.static(err_code),
            .message = bun.handleOom(bun.String.createFormat("getaddrinfo {s} {s}", .{ err_code, hostname })),
            .syscall = bun.String.static("getaddrinfo"),
            .hostname = bun.String.cloneUTF8(hostname),
        };
        const instance = sys_err.toErrorInstance(globalThis);
        const dns_name = bun.String.static("DNSException").toJS(globalThis) catch e => return e;
        instance.put(globalThis, "name", dns_name);
        return instance;
    }

    const MAX_ADDRESSES_FOR_TESTING: usize = 64;

    static fn addressesForTesting(
        globalThis: *jsc.JSGlobalObject,
        val: jsc.JSValue,
        out: *[MAX_ADDRESSES_FOR_TESTING]std.c.sockaddr.storage,
    ): bun.JSError!usize {
        if (!val.isArray()) {
            return globalThis.throwInvalidArguments("expected addresses: string[]", .{});
        }
        const raw_len = val.getLength(globalThis) catch e => return e;
        if (raw_len > MAX_ADDRESSES_FOR_TESTING) {
            return globalThis.throwInvalidArguments("addresses must have at most 64 entries", .{});
        }
        const count: usize = @intCast(raw_len);
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const elem = val.getIndex(globalThis, @intCast(i)) catch e => return e;
            let elem_slice = elem.toSlice(globalThis, bun.default_allocator) catch e => return e;
            const _elem_guard = DeinitGuard<*jsc.ZigString.Slice>{ val: &elem_slice };
            const parsed = std.net.Address.parseIp(elem_slice.slice(), 0) catch {
                return globalThis.throwInvalidArguments("addresses[{d}] is not an IPv4 or IPv6 literal", .{i});
            };
            out[i] = std.mem.zeroes(std.c.sockaddr.storage);
            if (parsed.any.family == std.posix.AF.INET) {
                unsafe {
                    let dst4: *std.c.sockaddr.in = @ptrCast(@alignCast(&out[i]));
                    dst4.family = std.c.AF.INET;
                    dst4.port = parsed.in.sa.port;
                    dst4.addr = parsed.in.sa.addr;
                }
            } else if (parsed.any.family == std.posix.AF.INET6) {
                unsafe {
                    let dst6: *std.c.sockaddr.in6 = @ptrCast(@alignCast(&out[i]));
                    dst6.family = std.c.AF.INET6;
                    dst6.port = parsed.in6.sa.port;
                    dst6.flowinfo = parsed.in6.sa.flowinfo;
                    dst6.addr = parsed.in6.sa.addr;
                    dst6.scope_id = parsed.in6.sa.scope_id;
                }
            } else {
                return globalThis.throwInvalidArguments("addresses[{d}] is not an IPv4 or IPv6 literal", .{i});
            }
        }
        return count;
    }

    pub static fn dnsIsLocalhostName(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments();
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("dnsIsLocalhostName", 1, arguments.len);
        }
        let host_slice = arguments[0].toSlice(globalThis, bun.default_allocator) catch e => return e;
        const _host_guard = DeinitGuard<*jsc.ZigString.Slice>{ val: &host_slice };
        return jsc.JSValue.jsBoolean(internal.isLocalhostName(host_slice.slice()));
    }

    pub static fn dnsIsAllLoopbackOfOneFamily(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments();
        if (arguments.len < 1) {
            return globalThis.throwNotEnoughArguments("dnsIsAllLoopbackOfOneFamily", 1, arguments.len);
        }
        let addrs: [MAX_ADDRESSES_FOR_TESTING]std.c.sockaddr.storage = undefined;
        const count = addressesForTesting(globalThis, arguments[0], &addrs) catch e => return e;
        return jsc.JSValue.jsBoolean(internal.isAllLoopbackOfOneFamily(addrs[0..count]));
    }

    pub static fn dnsCacheSeed(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments();
        if (arguments.len < 2) {
            return globalThis.throwNotEnoughArguments("dnsCacheSeed", 2, arguments.len);
        }
        let host_slice = arguments[0].toSlice(globalThis, bun.default_allocator) catch e => return e;
        const _host_guard = DeinitGuard<*jsc.ZigString.Slice>{ val: &host_slice };

        let addrs: [MAX_ADDRESSES_FOR_TESTING]std.c.sockaddr.storage = undefined;
        const count = addressesForTesting(globalThis, arguments[1], &addrs) catch e => return e;
        if (count == 0) {
            return globalThis.throwInvalidArguments("addresses must not be empty", .{});
        }

        let infos: [MAX_ADDRESSES_FOR_TESTING]std.c.addrinfo = undefined;
        let idx: usize = 0;
        while (idx < count) : (idx += 1) {
            infos[idx] = std.mem.zeroes(std.c.addrinfo);
            infos[idx].family = addrs[idx].family;
            infos[idx].socktype = std.c.SOCK.STREAM;
            infos[idx].addrlen = if (addrs[idx].family == std.c.AF.INET6)
                @sizeOf(std.c.sockaddr.in6)
            else
                @sizeOf(std.c.sockaddr.in);
            infos[idx].addr = unsafe { @ptrCast(@alignCast(&addrs[idx])) };
            infos[idx].next = if (idx + 1 < count) &infos[idx + 1] else null;
        }

        const results = internal.processResults(&infos[0]);
        const host_z = bun.handleOom(dupeBytesZ(bun.default_allocator, host_slice.slice()));
        let req = InternalRequest.new(.{
            .key = InternalKey.init(host_z, 0),
            .refcount = 0,
            .created_at = InternalGlobalCache.getCacheTimestamp(),
            .valid = true,
            .result = .{
                .info = results.ptr,
                .err = 0,
            },
        });

        global_cache.lock.lock();
        if (!global_cache.tryPush(req)) {
            global_cache.lock.unlock();
            req.deinit();
            return globalThis.throwInvalidArguments("DNS cache is full", .{});
        }
        dns_cache_size = global_cache.len;
        global_cache.lock.unlock();

        const arr = jsc.JSValue.createEmptyArray(globalThis, results.len) catch e => return e;
        let j: usize = 0;
        while (j < results.len) : (j += 1) {
            const fam: i32 = if (results[j].info.family == std.c.AF.INET6) 6 else 4;
            arr.putIndex(globalThis, @intCast(j), jsc.JSValue.jsNumber(fam)) catch e => return e;
        }
        return arr;
    }
}

comptime {
    const js_resolve = jsc.toJSHostFn(Resolver.globalResolve);
    @export(&js_resolve, .{ .name = "Bun__DNS__resolve" });
    const js_lookup = jsc.toJSHostFn(Resolver.globalLookup);
    @export(&js_lookup, .{ .name = "Bun__DNS__lookup" });
    const js_resolveTxt = jsc.toJSHostFn(Resolver.globalResolveTxt);
    @export(&js_resolveTxt, .{ .name = "Bun__DNS__resolveTxt" });
    const js_resolveSoa = jsc.toJSHostFn(Resolver.globalResolveSoa);
    @export(&js_resolveSoa, .{ .name = "Bun__DNS__resolveSoa" });
    const js_resolveMx = jsc.toJSHostFn(Resolver.globalResolveMx);
    @export(&js_resolveMx, .{ .name = "Bun__DNS__resolveMx" });
    const js_resolveNaptr = jsc.toJSHostFn(Resolver.globalResolveNaptr);
    @export(&js_resolveNaptr, .{ .name = "Bun__DNS__resolveNaptr" });
    const js_resolveSrv = jsc.toJSHostFn(Resolver.globalResolveSrv);
    @export(&js_resolveSrv, .{ .name = "Bun__DNS__resolveSrv" });
    const js_resolveCaa = jsc.toJSHostFn(Resolver.globalResolveCaa);
    @export(&js_resolveCaa, .{ .name = "Bun__DNS__resolveCaa" });
    const js_resolveNs = jsc.toJSHostFn(Resolver.globalResolveNs);
    @export(&js_resolveNs, .{ .name = "Bun__DNS__resolveNs" });
    const js_resolvePtr = jsc.toJSHostFn(Resolver.globalResolvePtr);
    @export(&js_resolvePtr, .{ .name = "Bun__DNS__resolvePtr" });
    const js_resolveCname = jsc.toJSHostFn(Resolver.globalResolveCname);
    @export(&js_resolveCname, .{ .name = "Bun__DNS__resolveCname" });
    const js_resolveAny = jsc.toJSHostFn(Resolver.globalResolveAny);
    @export(&js_resolveAny, .{ .name = "Bun__DNS__resolveAny" });
    const js_getGlobalServers = jsc.toJSHostFn(Resolver.getGlobalServers);
    @export(&js_getGlobalServers, .{ .name = "Bun__DNS__getServers" });
    const js_setGlobalServers = jsc.toJSHostFn(Resolver.setGlobalServers);
    @export(&js_setGlobalServers, .{ .name = "Bun__DNS__setServers" });
    const js_reverse = jsc.toJSHostFn(Resolver.globalReverse);
    @export(&js_reverse, .{ .name = "Bun__DNS__reverse" });
    const js_lookupService = jsc.toJSHostFn(Resolver.globalLookupService);
    @export(&js_lookupService, .{ .name = "Bun__DNS__lookupService" });
    const js_prefetchFromJS = jsc.toJSHostFn(internal.prefetchFromJS);
    @export(&js_prefetchFromJS, .{ .name = "Bun__DNS__prefetch" });
    const js_getDNSCacheStats = jsc.toJSHostFn(internal.getDNSCacheStats);
    @export(&js_getDNSCacheStats, .{ .name = "Bun__DNS__getCacheStats" });
}

fn pendingIndexOf(hive: auto, value: auto): u32 {
    const indexOfFn = @TypeOf(hive.*).indexOf;
    return indexOfFn(hive, value).?;
}
