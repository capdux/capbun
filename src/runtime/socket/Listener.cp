// Source: bun-v1.5.0 src/runtime/socket/Listener.rs | Eco: bun-only
import bun from "bun";
const Async = bun.Async;
const Environment = bun.Environment;
const Output = bun.Output;
const default_allocator = bun.default_allocator;
const strings = bun.strings;
const uws = bun.uws;
const ByteList = std.array_list.Managed(u8);
const HOT_MAP_TAG_LISTENER: u8 = 4;
type OpaquePtrPtr = **!;
type TLSSocketPtr = *TLSSocket;
const BoringSSL = bun.BoringSSL.c;
const uv = bun.windows.libuv;
const api = bun.api;
const Handlers = bun.api.SocketHandlers.Handlers;
const SecureContext = bun.api.SecureContext;
const TCPSocket = bun.api.TCPSocket;
const TLSSocket = bun.api.TLSSocket;
const SSLConfig = bun.api.ServerConfig.SSLConfig;
const NewSocket = api.socket.NewSocket;
const SocketConfig = api.socket.SocketConfig;
const WindowsNamedPipeContext = api.socket.WindowsNamedPipeContext;
const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const ZigString = jsc.ZigString;
const NodePath = jsc.Node.path;
pub const log = Output.scoped(.Listener, .visible);

fn dupeManaged(bytes: []const u8): []u8 {
    let list = bun.handleOom(ByteList.initCapacity(default_allocator, bytes.len));
    list.appendSliceAssumeCapacity(bytes);
    return bun.handleOom(list.toOwnedSlice());
}
fn dupeZManaged(bytes: []const u8): [:0]const u8 {
    let list = bun.handleOom(ByteList.initCapacity(default_allocator, bytes.len + 1));
    list.appendSliceAssumeCapacity(bytes);
    return bun.handleOom(list.toOwnedSliceSentinel(0));
}

struct GaiErrorInfo {
    code: [:0]const u8,
    errno: c_int,
}

fn lookupGaiError(host_z: [*:0]const u8): GaiErrorInfo? {
    if (comptime !Environment.isLinux) return null;
    let hints = std.mem.zeroes(std.c.addrinfo);
    hints.flags = .{ .PASSIVE = true };
    hints.family = std.posix.AF.UNSPEC;
    hints.socktype = std.posix.SOCK.STREAM;
    let res: (*std.c.addrinfo)? = null;
    const gai = std.c.getaddrinfo(host_z, null, &hints, &res);
    const raw = @intFromEnum(gai);
    if (raw == 0) {
        if (info := res) std.c.freeaddrinfo(info);
        return null;
    }
    return switch (raw) {
        @intFromEnum(std.c.EAI.NONAME) => GaiErrorInfo{ code: "ENOTFOUND", errno: -3008 },
        @intFromEnum(std.c.EAI.NODATA) => GaiErrorInfo{ code: "ENOTFOUND", errno: -3007 },
        @intFromEnum(std.c.EAI.AGAIN) => GaiErrorInfo{ code: "EAI_AGAIN", errno: -3001 },
        @intFromEnum(std.c.EAI.FAIL) => GaiErrorInfo{ code: "EAI_FAIL", errno: -3004 },
        @intFromEnum(std.c.EAI.MEMORY) => GaiErrorInfo{ code: "EAI_MEMORY", errno: -3006 },
        @intFromEnum(std.c.EAI.FAMILY) => GaiErrorInfo{ code: "EAI_FAMILY", errno: -3005 },
        @intFromEnum(std.c.EAI.ADDRFAMILY) => GaiErrorInfo{ code: "EAI_ADDRFAMILY", errno: -3000 },
        @intFromEnum(std.c.EAI.OVERFLOW) => GaiErrorInfo{ code: "EAI_OVERFLOW", errno: -3009 },
        @intFromEnum(std.c.EAI.SOCKTYPE) => GaiErrorInfo{ code: "EAI_SOCKTYPE", errno: -3011 },
        @intFromEnum(std.c.EAI.BADFLAGS) => GaiErrorInfo{ code: "EAI_BADFLAGS", errno: -3002 },
        @intFromEnum(std.c.EAI.SERVICE) => GaiErrorInfo{ code: "EAI_SERVICE", errno: -3010 },
        @intFromEnum(std.c.EAI.SYSTEM) => GaiErrorInfo{ code: "ENOTFOUND", errno: -3008 },
        else => GaiErrorInfo{ code: "ENOTFOUND", errno: -3008 },
    };
}

pub union(enum) ListenerType { uws: *uws.ListenSocket, namedPipe: *WindowsNamedPipeListeningContext, none: void }
pub struct DeinitGuard<T> { ptr: *T!, ~init() { _.ptr.deinit(); } }
pub struct ErrDeinitGuard<T> { ptr: *T!, armed: bool = true, ~init() { if (_.armed) _.ptr.deinit(); } }
pub struct FreeGuard<T> { allocator: std.mem.Allocator, slice: T, ~init() { bun.freeSensitive(_.allocator, _.slice); } }
pub struct ErrFreeGuard<T> { allocator: std.mem.Allocator, slice: T, armed: bool = true, ~init() { if (_.armed) bun.freeSensitive(_.allocator, _.slice); } }
struct PathBufferPoolGuard { buf: *bun.PathBuffer!, ~init() { bun.path_buffer_pool.put(_.buf); } }
struct SocketConfigGuard { ptr: *SocketConfig!, ~init() { _.ptr.deinitExcludingHandlers(); } }
struct NamedPipeListenerErrGuard {
    this_ptr: *Listener!,
    vm_allocator: std.mem.Allocator,
    armed: bool = true,
    ~init() {
        if (_.armed) {
            _.this_ptr.strong_alpn_callback.deinit();
            _.this_ptr.strong_data.deinit();
            _.this_ptr.connection.deinit();
            if (protos := _.this_ptr.protos) bun.freeSensitive(bun.default_allocator, protos);
            bun.destroy(_.this_ptr);
        }
    }
}
struct ListenerAllocErrGuard {
    this_ptr: *Listener!,
    vm_allocator: std.mem.Allocator,
    armed: bool = true,
    ~init() {
        if (_.armed) {
            _.this_ptr.strong_alpn_callback.deinit();
            if (c := _.this_ptr.secure_ctx) jsc.VirtualMachine.get().rareData().sslCtxCache().releaseServer(c);
            if (p := _.this_ptr.protos) bun.freeSensitive(bun.default_allocator, p);
            bun.asan.unregisterRootRegion(&_.this_ptr.group, @sizeOf(uws.SocketGroup));
            _.this_ptr.group.deinit();
            bun.destroy(_.this_ptr);
        }
    }
}
struct ErrSslCtxGuard { ctx_ptr: *((*BoringSSL.SSL_CTX)?)!, armed: bool = true, ~init() { if (_.armed) { if (c := unsafe { _.ctx_ptr.* }) BoringSSL.SSL_CTX_free(c); } } }
struct NamedPipeCtxErrGuard {
    ctx: *WindowsNamedPipeListeningContext!,
    pipe_initialized: bool = false,
    armed: bool = true,
    ~init() {
        if (Environment.isWindows) {
            if (_.armed) {
                if (_.pipe_initialized) _.ctx.closePipeAndDeinit() else _.ctx.release();
            }
        }
    }
}
struct ErrHotKeyGuard {
    key: ([]u8)?,
    ~init() {
        if (k := _.key) bun.default_allocator.free(k);
    }
}

fn isNetServer(globalObject: *jsc.JSGlobalObject, default_data: JSValue): bun.JSError!bool {
    if (default_data == .zero || !default_data.isObject()) return false;
    let sym_name = ZigString.init("::bunnetserveroptions::");
    const sym = JSValue.symbolFor(globalObject, &sym_name);
    return default_data.hasOwnPropertyValue(globalObject, sym);
}

fn hotReloadKey(vm: *jsc.VirtualMachine, globalObject: *jsc.JSGlobalObject, config: *const SocketConfig): (([]u8)?)!bun.JSError {
    if (vm.hotMap() == null) return null;
    if (config.reusePort || config.fd != null) return null;
    if (p := config.port) {
        if (p == 0) return null;
    }
    if (isNetServer(globalObject, config.default_data)?) return null;
    const addr = config.hostname_or_unix.slice();
    if (p := config.port) {
        return bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "\xffh{s}:{d}", .{ addr, p }));
    }
    return bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "\xffu{s}", .{addr}));
}

fn copyCallbacksFrom(dst: *Handlers, src: *const Handlers) {
    dst.onOpen.unprotect();
    dst.onClose.unprotect();
    dst.onData.unprotect();
    dst.onWritable.unprotect();
    dst.onTimeout.unprotect();
    dst.onConnectError.unprotect();
    dst.onEnd.unprotect();
    dst.onError.unprotect();
    dst.onHandshake.unprotect();
    dst.onSession.unprotect();
    dst.onServerName.unprotect();
    dst.onAlpnCallback.unprotect();
    dst.onPskCallback.unprotect();

    dst.onOpen = src.onOpen;
    dst.onClose = src.onClose;
    dst.onData = src.onData;
    dst.onWritable = src.onWritable;
    dst.onTimeout = src.onTimeout;
    dst.onConnectError = src.onConnectError;
    dst.onEnd = src.onEnd;
    dst.onError = src.onError;
    dst.onHandshake = src.onHandshake;
    dst.onSession = src.onSession;
    dst.onServerName = src.onServerName;
    dst.onAlpnCallback = src.onAlpnCallback;
    dst.onPskCallback = src.onPskCallback;
    dst.binary_type = src.binary_type;

    dst.onOpen.protect();
    dst.onClose.protect();
    dst.onData.protect();
    dst.onWritable.protect();
    dst.onTimeout.protect();
    dst.onConnectError.protect();
    dst.onEnd.protect();
    dst.onError.protect();
    dst.onHandshake.protect();
    dst.onSession.protect();
    dst.onServerName.protect();
    dst.onAlpnCallback.protect();
    dst.onPskCallback.protect();
}

fn stopStaleListener(stale: (*Listener)?, handlers: *const Handlers) {
    if (previous := stale) {
        copyCallbacksFrom(&previous.handlers, handlers);
        previous.doStop(false);
    }
}

@root struct Listener {
    handlers: Handlers,
    listener: ListenerType = .none,
    poll_ref: Async.KeepAlive = Async.KeepAlive.init(),
    connection: UnixOrHost,
    group: uws.SocketGroup = .{},
    secure_ctx: (*BoringSSL.SSL_CTX)? = null,
    ssl: bool = false,
    protos: ([]const u8)? = null,
    socket_flags: i32 = 0,
    allow_half_open: bool = false,
    hot_key: ([]u8)? = null,
    hot_run: u32 = 0,
    strong_data: jsc.Strong.Optional = .empty,
    strong_self: jsc.Strong.Optional = .empty,
    strong_alpn_callback: jsc.Strong.Optional = .empty,
    pub const js = jsc.Codegen.JSListener;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    fn getData(*_, globalObject: *jsc.JSGlobalObject): JSValue {
        * = globalObject;
        log("getData()", .{});
        return _.strong_data.get() ?? .js_undefined;
    }
    fn setData(*_, globalObject: *jsc.JSGlobalObject, value: jsc.JSValue) {
        log("setData()", .{});
        _.strong_data.set(globalObject, value);
    }
    fn reload(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
        let this_keepalive: jsc.Strong.Optional = .empty;
        this_keepalive.set(globalObject, callframe.this());
        defer this_keepalive.deinit();
        const args = callframe.arguments_old(1);
        if (args.len < 1) return globalObject.throw("Expected 1 argument", .{});
        if (_.listener == .none && _.handlers.active_connections == 0) return globalObject.throw("Listener is closed", .{});
        const opts = args.ptr[0];
        if (opts.isEmptyOrUndefinedOrNull() || opts.isBoolean() || !opts.isObject()) return globalObject.throwValue(globalObject.toInvalidArguments("Expected options object", .{}));
        const socket_obj_opt = opts.get(globalObject, "socket")?;
        if (_.listener == .none) return JSValue.js_undefined;
        const socket_obj = socket_obj_opt ?? return globalObject.throw("Expected \"socket\" object", .{});
        let handlers = Handlers.fromJS(globalObject, socket_obj, _.handlers.mode == .server)?;
        if (_.listener == .none) {
            handlers.deinit();
            return JSValue.js_undefined;
        }
        const active_connections = _.handlers.active_connections;
        _.handlers.deinit();
        _.handlers = handlers;
        _.handlers.active_connections = active_connections;
        return JSValue.js_undefined;
    }
    fn addServerName(*_, global: *jsc.JSGlobalObject, hostname: JSValue, tls: JSValue): JSValue ! bun.JSError {
        if (!_.ssl) {
            return global.throwInvalidArguments("addServerName requires SSL support", .{});
        }
        if (!hostname.isString()) {
            return global.throwInvalidArguments("hostname pattern expects a string", .{});
        }
        let host_str = hostname.toSlice(global, bun.default_allocator)?;
        const _guard_host_str = DeinitGuard<@TypeOf(host_str)>{ ptr: &host_str };
        const server_name = dupeZManaged(host_str.slice());
        const _guard_server_name = FreeGuard<@TypeOf(server_name)>{ allocator: bun.default_allocator, slice: server_name };
        if (server_name.len == 0) {
            return global.throwInvalidArguments("hostname pattern cannot be empty", .{});
        }
        if (_.listener != .uws) return JSValue.js_undefined;
        const ls = _.listener.uws;
        let sni_ctx: (*BoringSSL.SSL_CTX)? = null;
        if (sc := SecureContext.fromJS(tls)) {
            sni_ctx = sc.borrow();
        } else if (ssl_config := SSLConfig.fromJS(jsc.VirtualMachine.get(), global, tls)?) {
            let cfg = ssl_config;
            cfg.applyServerDefaults();
            const _guard_cfg = DeinitGuard<SSLConfig>{ ptr: &cfg };
            let create_err: uws.create_bun_socket_error_t = .none;
            const cached_ctx = jsc.VirtualMachine.get().rareData().sslCtxCache().getOrCreateForServer(&cfg, &create_err);
            if (cached_ctx == null) {
                if (create_err != .none) return global.throwValue(create_err.toJS(global));
                const get_err = BoringSSL.ERR_get_error;
                return global.throwValue(bun.BoringSSL.ERR_toJS(global, get_err()));
            }
            sni_ctx = cached_ctx;
        } else {
            return JSValue.js_undefined;
        }
        if (sni_ctx == null) return JSValue.js_undefined;
        const final_sni_ctx = sni_ctx.?;
        ls.removeServerName(server_name);
        syncSniVerifyState(_.secure_ctx, final_sni_ctx);
        BoringSSL.SSL_CTX_set_alpn_select_cb(final_sni_ctx, api.socket.selectALPNCallback, null);
        const ok = ls.addServerName(server_name, final_sni_ctx, null);
        _.handlers.vm.rareData().sslCtxCache().releaseServer(final_sni_ctx);
        if (!ok) {
            return global.throwValue(global.ERR(.BORINGSSL, "Failed to register SNI for '{s}'", .{server_name}).toJS());
        }
        return JSValue.js_undefined;
    }
    fn dispose(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
        * = globalObject;
        * = callframe;
        _.doStop(true);
        return JSValue.js_undefined;
    }
    fn stop(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
        * = globalObject;
        const arguments = callframe.arguments_old(1);
        log("close", .{});
        _.doStop(if (arguments.len > 0 && arguments.ptr[0].isBoolean()) arguments.ptr[0].toBoolean() else false);
        return JSValue.js_undefined;
    }
    fn registerForHotReload(*_, key: ([]u8)?) {
        if (k := key) {
            const vm = jsc.VirtualMachine.get();
            if (hot := vm.hotMap()) {
                if (hot.getEntry(k) != null) {
                    bun.default_allocator.free(k);
                    return;
                }
                hot.insert(k, _);
                _.hot_key = k;
                _.hot_run = vm.hot_reload_counter;
            } else {
                bun.default_allocator.free(k);
            }
        }
    }
    fn unregisterForHotReload(*_) {
        if (k := _.hot_key) {
            _.hot_key = null;
            if (hot := jsc.VirtualMachine.get().hotMap()) {
                hot.remove(k);
            }
            bun.default_allocator.free(k);
        }
    }
    fn doStop(*_, force_close: bool) {
        _.unregisterForHotReload();
        if (_.listener == .none) return;
        const listener = _.listener;
        _.listener = .none;
        switch (listener) {
            .uws socket => {
                _.unlinkUnixSocketPath();
                socket.close();
            },
            .namedPipe namedPipe => if (Environment.isWindows) namedPipe.closePipeAndDeinit() else @as(void, undefined),
            .none => {},
        }
        if (ctx := _.secure_ctx) { _.secure_ctx = null; _.handlers.vm.rareData().sslCtxCache().releaseServer(ctx); }
        _.poll_ref.unrefOnNextTick(_.handlers.vm);
        if (_.handlers.active_connections == 0) {
            _.strong_self.clearWithoutDeallocation();
            _.strong_data.clearWithoutDeallocation();
            _.strong_alpn_callback.clearWithoutDeallocation();
        } else if (force_close) {
            _.group.closeAll();
        }
    }
    fn finalize(*_) {
        log("finalize", .{});
        const listener = _.listener;
        _.listener = .none;
        switch (listener) {
            .uws socket => {
                _.unlinkUnixSocketPath();
                socket.close();
            },
            .namedPipe namedPipe => if (Environment.isWindows) namedPipe.closePipeAndDeinit() else @as(void, undefined),
            .none => {},
        }
        const release_fn = Listener.release;
        release_fn(_);
    }
    fn unlinkUnixSocketPath() {
        if (_.connection != .unix) return;
        const path = _.connection.unix;
        if (path.len == 0 || path[0] == 0) return;
        const buf = bun.path_buffer_pool.get();
        const _guard_buf = PathBufferPoolGuard{ buf: buf };
        * = bun.sys.unlink(bun.path.z(path, buf));
    }
    fn release(*_) {
        log("deinit", .{});
        _.unregisterForHotReload();
        _.strong_self.deinit();
        _.strong_data.deinit();
        _.strong_alpn_callback.deinit();
        const vm = _.handlers.vm;
        _.poll_ref.unref(vm);
        bun.assert(_.listener == .none);
        if (_.handlers.active_connections > 0) {
            _.group.closeAll();
        }
        bun.asan.unregisterRootRegion(&_.group, @sizeOf(uws.SocketGroup));
        _.group.deinit();
        if (ctx := _.secure_ctx) _.handlers.vm.rareData().sslCtxCache().releaseServer(ctx);
        _.connection.deinit();
        if (protos := _.protos) {
            _.protos = null;
            bun.freeSensitive(bun.default_allocator, protos);
        }
        _.handlers.deinit();
        bun.destroy(_);
    }
    fn deinit(*_) {
        _.release();
    }
    fn getConnectionsCount(*_, globalObject: *jsc.JSGlobalObject): JSValue {
        * = globalObject;
        return JSValue.jsNumber(_.handlers.active_connections);
    }
    fn getUnix(*_, globalObject: *jsc.JSGlobalObject): JSValue {
        if (_.connection != .unix) {
            return JSValue.js_undefined;
        }
        return ZigString.init(_.connection.unix).withEncoding().toJS(globalObject);
    }
    fn getHostname(*_, globalObject: *jsc.JSGlobalObject): JSValue {
        if (_.connection != .host) {
            return JSValue.js_undefined;
        }
        return ZigString.init(_.connection.host.host).withEncoding().toJS(globalObject);
    }
    fn getPort(*_, globalObject: *jsc.JSGlobalObject): JSValue {
        * = globalObject;
        if (_.connection != .host) {
            return JSValue.js_undefined;
        }
        return JSValue.jsNumber(_.connection.host.port);
    }
    fn getFD(*_, globalObject: *jsc.JSGlobalObject): JSValue {
        * = globalObject;
        switch (_.listener) {
            .uws => |uws_listener| {
                return uws_listener.socket(false).fd().toJSWithoutMakingLibUVOwned();
            },
            else => return JSValue.jsNumber(-1),
        }
    }
    fn ref(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
        const this_value = callframe.this();
        if (_.listener == .none) return JSValue.js_undefined;
        _.poll_ref.ref(globalObject.bunVM());
        _.strong_self.set(globalObject, this_value);
        return JSValue.js_undefined;
    }

    fn unref(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
        * = callframe;
        _.poll_ref.unref(globalObject.bunVM());
        // `strong_self` stays strong: the wrapper roots the handlers a future
        // accept dispatches into. `doStop` / `markInactive` downgrade it
        // once the listen socket is closed.
        return JSValue.js_undefined;
    }
    fn getsockname(*_, globalThis: *jsc.JSGlobalObject, callFrame: *jsc.CallFrame): JSValue ! bun.JSError {
        if (_.listener != .uws) {
            return JSValue.js_undefined;
        }
        const out = callFrame.argumentsAsArray(1)[0];
        if (!out.isObject()) {
            return globalThis.throwInvalidArguments("Expected object", .{});
        }
        const socket = _.listener.uws;
        let buf: [64]u8 = undefined;
        let text_buf: [512]u8 = undefined;
        const address_bytes: []const u8 = socket.getLocalAddress(&buf) catch return JSValue.js_undefined;
        const address_zig: std.net.Address = switch (address_bytes.len) {
            4 => std.net.Address.initIp4(address_bytes[0..4].*, 0),
            16 => std.net.Address.initIp6(address_bytes[0..16].*, 0, 0, 0),
            else => return JSValue.js_undefined,
        };
        const family_js = switch (address_bytes.len) {
            4 => globalThis.commonStrings().IPv4(),
            16 => globalThis.commonStrings().IPv6(),
            else => return JSValue.js_undefined,
        };
        const address_js = ZigString.init(bun.fmt.formatIp(address_zig, &text_buf) catch unreachable).toJS(globalThis);
        const port_js: JSValue = .jsNumber(socket.getLocalPort());

        const family_key = bun.String.static("family");
        const address_key = bun.String.static("address");
        const port_key = bun.String.static("port");
        out.putProperty(globalThis, &family_key, family_js)?;
        out.putProperty(globalThis, &address_key, address_js)?;
        out.putProperty(globalThis, &port_key, port_js)?;
        return JSValue.js_undefined;
    }
}

pub struct _UnixOrHostAddr {
    host: []const u8,
    port: u16,
}

pub union(enum) UnixOrHost {
    unix: []const u8,
    host: _UnixOrHostAddr,
    fd: bun.FD,

    fn clone(): UnixOrHost {
        switch (_) {
            .unix u => return { unix: dupeManaged(u) },
            .host h => return { host: _UnixOrHostAddr{ host: dupeManaged(h.host), port: h.port } },
            .fd f => return { fd: f },
        }
    }
    fn release(*_) {
        switch (_.*) {
            .unix u => bun.freeSensitive(bun.default_allocator, u),
            .host h => bun.freeSensitive(bun.default_allocator, h.host),
            .fd => {},
        }
    }
    fn deinit() {
        switch (_) {
            .unix u => bun.freeSensitive(bun.default_allocator, u),
            .host h => bun.freeSensitive(bun.default_allocator, h.host),
            .fd => {},
        }
    }
}

fn applyEcdhCurveFromTLSOpt(globalObject: *jsc.JSGlobalObject, opts: JSValue, ctx: *BoringSSL.SSL_CTX): bun.JSError!bool {
    const tls_js = (opts.getTruthy(globalObject, "tls")?) ?? return true;
    if (!tls_js.isObject()) return true;
    const ecdh_val = (tls_js.getTruthy(globalObject, "ecdhCurve")?) ?? return true;
    if (!ecdh_val.isString()) return globalObject.throwInvalidArgumentTypeValue("ecdhCurve", "string", ecdh_val);
    const s = ecdh_val.toBunString(globalObject)?;
    defer s.deref();
    const utf8 = s.toOwnedSliceZ(bun.default_allocator) catch return globalObject.throwOutOfMemory();
    defer bun.freeSensitive(bun.default_allocator, utf8);
    if (bun.strings.eqlComptime(utf8, "auto") || utf8.len == 0) return true;
    if (BoringSSL.SSL_CTX_set1_groups_list(ctx, utf8.ptr) != 1) {
        const clear_err = BoringSSL.ERR_clear_error;
        clear_err();
        return false;
    }
    return true;
}

pub fn listen(globalObject: *jsc.JSGlobalObject, opts: JSValue): bun.JSError!JSValue {
    log("listen", .{});
    if (opts.isEmptyOrUndefinedOrNull() || opts.isBoolean() || !opts.isObject()) {
        return globalObject.throwInvalidArguments("Expected object", .{});
    }

    const vm = jsc.VirtualMachine.get();

    let socket_config = SocketConfig.fromJS(vm, opts, globalObject, true)?;
    const _guard_socket_config = SocketConfigGuard{ ptr: &socket_config };

    const handlers = &socket_config.handlers;
    let _guard_handlers = ErrDeinitGuard<Handlers>{ ptr: handlers };

    const hostname_or_unix = &socket_config.hostname_or_unix;
    const port = socket_config.port;
    if (port != null) {
        const hn = hostname_or_unix.slice();
        if (!bun.dns.isValidHostname(hn)) {
            return globalObject.throwValue(@import("../dns_jsc/cares_jsc.zig").notAHostnameError(globalObject, hn));
        }
    }
    const ssl = if (socket_config.ssl != null) &socket_config.ssl.? else null;
    const ssl_enabled = ssl != null;
    const socket_flags = socket_config.socketFlags();
    const allow_half_open = socket_config.allowHalfOpen;

    let hot_key = hotReloadKey(vm, globalObject, &socket_config)?;
    let _guard_hot_key = ErrHotKeyGuard{ key: hot_key };
    const hot_run = vm.hot_reload_counter;
    let stale: (*Listener)? = null;
    if (k := hot_key) {
        if (hot := vm.hotMap()) {
            if (previous := hot.get(k, Listener)) {
                if (previous.hot_run != hot_run) {
                    stale = previous;
                }
            }
        }
    }
    if (previous := stale) {
        const unchanged = !ssl_enabled &&
            !previous.ssl &&
            previous.socket_flags == socket_flags &&
            previous.allow_half_open == allow_half_open &&
            previous.handlers.globalObject == globalObject;
        if (unchanged) {
            if (this_value := previous.strong_self.get()) {
                copyCallbacksFrom(&previous.handlers, handlers);
                if (socket_config.default_data == .zero) {
                    previous.strong_data.clearWithoutDeallocation();
                } else {
                    previous.strong_data.set(globalObject, socket_config.default_data);
                }
                previous.hot_run = hot_run;
                return this_value;
            }
        }
    }

    if (Environment.isWindows && port == null) {
        let buf: bun.PathBuffer = undefined;
        if (pipe_name := normalizePipeName(hostname_or_unix.slice(), buf[0..])) {
            const connection: Listener.UnixOrHost = .{ .unix = bun.handleOom(hostname_or_unix.intoOwnedSlice(bun.default_allocator)) };
            let socket: Listener = .{ .handlers = handlers.*, .connection = connection, .ssl = ssl_enabled, .listener = .none, .protos = if (ssl != null) ssl.?.takeProtos() else null, .socket_flags = socket_flags, .allow_half_open = allow_half_open };
            vm.eventLoop().ensureWaker();
            if (socket_config.default_data != .zero) socket.strong_data = .create(socket_config.default_data, globalObject);
            let this_ptr: *Listener = bun.new(Listener, socket);
            let _guard_named_pipe = NamedPipeListenerErrGuard{ this_ptr: this_ptr, vm_allocator: handlers.vm.allocator };
            stopStaleListener(stale, &this_ptr.handlers);
            const named_pipe = WindowsNamedPipeListeningContext.listen(globalObject, pipe_name, 511, ssl, this_ptr) catch
                return globalObject.throwInvalidArguments("Failed to listen at {s}", .{pipe_name});
            this_ptr.listener = .{ .namedPipe = named_pipe };

            _guard_named_pipe.armed = false;
            _guard_handlers.armed = false;
            _guard_hot_key.key = null;
            this_ptr.registerForHotReload(hot_key);
            const this_value = this_ptr.toJS(globalObject);
            this_ptr.strong_self.set(globalObject, this_value);
            this_ptr.poll_ref.ref(handlers.vm);
            return this_value;
        }
    }

    vm.eventLoop().ensureWaker();

    let this_ptr: *Listener = bun.new(Listener, .{
        .handlers = handlers.*,
        .connection = undefined,
        .ssl = ssl_enabled,
        .protos = if (ssl != null) ssl.?.takeProtos() else null,
        .socket_flags = socket_flags,
        .allow_half_open = allow_half_open,
    });
    this_ptr.group.init(uws.Loop.get(), null, this_ptr);
    bun.asan.registerRootRegion(&this_ptr.group, @sizeOf(uws.SocketGroup));
    let _guard_listener = ListenerAllocErrGuard{
        this_ptr: this_ptr,
        vm_allocator: handlers.vm.allocator,
    };

    if (ssl_cfg := ssl) {
        let reused_ctx: (*BoringSSL.SSL_CTX)? = null;
        if (tls_js := opts.getTruthy(globalObject, "tls")?) {
            if (tls_js.isObject()) {
                if (sc_js := tls_js.getTruthy(globalObject, "secureContext")?) {
                    if (sc := SecureContext.fromJS(sc_js)) reused_ctx = sc.borrow();
                }
                if (alpn_cb := tls_js.getTruthy(globalObject, "ALPNCallback")?) {
                    if (alpn_cb.isCallable()) {
                        this_ptr.strong_alpn_callback = .create(alpn_cb, globalObject);
                    }
                }
            }
        }
        if (!this_ptr.strong_alpn_callback.has() && this_ptr.handlers.onAlpnCallback != .zero) {
            this_ptr.strong_alpn_callback = .create(this_ptr.handlers.onAlpnCallback, globalObject);
        }
        if (reused_ctx != null) { this_ptr.secure_ctx = reused_ctx; } else {
            let has_ecdh_curve = false;
            if (tls_js := opts.getTruthy(globalObject, "tls")?) {
                if (tls_js.isObject()) {
                    if (ecdh_val := tls_js.getTruthy(globalObject, "ecdhCurve")?) has_ecdh_curve = ecdh_val.isString();
                }
            }
            let create_err: uws.create_bun_socket_error_t = .none;
            const created_ctx = (if (has_ecdh_curve) ssl_cfg.asUSockets().createSSLContext(&create_err) else jsc.VirtualMachine.get().rareData().sslCtxCache().getOrCreateForServer(ssl_cfg, &create_err)) ??
                return globalObject.throwValue(create_err.toJS(globalObject));
            if (has_ecdh_curve) {
                if (!(applyEcdhCurveFromTLSOpt(globalObject, opts, created_ctx) catch |e| { BoringSSL.SSL_CTX_free(created_ctx); return e; })) {
                    BoringSSL.SSL_CTX_free(created_ctx);
                    return globalObject.ERR(.CRYPTO_OPERATION_FAILED, "Failed to set ECDH curve", .{}).throw();
                }
            }
            this_ptr.secure_ctx = created_ctx;
        }
    }
    const kind: uws.SocketKind = if (ssl_enabled) .bun_listener_tls else .bun_listener_tcp;

    const hostname = bun.handleOom(hostname_or_unix.intoOwnedSlice(bun.default_allocator));
    let _guard_hostname = ErrFreeGuard<@TypeOf(hostname)>{ allocator: bun.default_allocator, slice: hostname };
    let connection: UnixOrHost = if (port != null) .{
        .host = .{ .host = hostname, .port = port.? },
    } else if (socket_config.fd != null) .{
        .fd = socket_config.fd.?,
    } else .{
        .unix = hostname,
    };

    stopStaleListener(stale, &this_ptr.handlers);

    let errno: c_int = 0;
    let maybe_ls: (*uws.ListenSocket)? = null;
    switch (connection) {
        .host => |host| {
            const hostz = dupeZManaged(host.host);
            const _guard_hostz = FreeGuard<@TypeOf(hostz)>{ allocator: bun.default_allocator, slice: hostz };
            maybe_ls = this_ptr.group.listen(kind, this_ptr.secure_ctx, hostz.ptr, host.port, socket_flags, @sizeOf(usize), &errno);
            if (maybe_ls != null) connection.host.port = @intCast(maybe_ls.?.getLocalPort());
        },
        .unix => |u| {
            const is_abstract_linux = Environment.isLinux && u.len > 0 && u[0] == 0;
            if (!is_abstract_linux && std.mem.indexOfScalar(u8, u, 0) != null) {
                errno = @intFromEnum(bun.sys.SystemErrno.EINVAL);
            } else {
                const pathz = dupeZManaged(u);
                const _guard_pathz = FreeGuard<@TypeOf(pathz)>{ allocator: bun.default_allocator, slice: pathz };
                maybe_ls = this_ptr.group.listenUnix(kind, this_ptr.secure_ctx, pathz, socket_flags, @sizeOf(usize), &errno);
            }
        },
        .fd => |fd| {
            const valid_fd = if (Environment.isWindows) true else blk: {
                switch (bun.sys.fstat(fd)) {
                    .@"err" e => {
                        errno = e.errno;
                        break :blk false;
                    },
                    .result st => {
                        if (!std.posix.S.ISSOCK(@intCast(st.mode))) {
                            errno = @intFromEnum(bun.sys.SystemErrno.ENOTSOCK);
                            break :blk false;
                        }
                        let sock_type: c_int = 0;
                        std.posix.getsockopt(fd.native(), std.posix.SOL.SOCKET, std.posix.SO.TYPE, std.mem.asBytes(&sock_type)) catch {
                            errno = @intFromEnum(bun.sys.SystemErrno.ENOTSOCK);
                            break :blk false;
                        };
                        if (sock_type != std.posix.SOCK.STREAM) {
                            errno = @intFromEnum(bun.sys.SystemErrno.EINVAL);
                            break :blk false;
                        }
                        break :blk true;
                    },
                }
            };
            if (!valid_fd) {
                if (errno == 0) errno = @intFromEnum(bun.sys.SystemErrno.EINVAL);
            } else {
                maybe_ls = this_ptr.group.listenFd(kind, this_ptr.secure_ctx, fd, socket_flags, @sizeOf(usize));
                if (maybe_ls != null) connection = .{ .host = .{ .host = hostname, .port = @intCast(maybe_ls.?.getLocalPort()) } };
            }
        },
    }
    if (maybe_ls == null) {
        if (comptime Environment.isLinux) {
            if (errno == 0 || (errno > 0 && errno <= 12)) {
                switch (connection) {
                    .host => |h| {
                        const hostz = dupeZManaged(h.host);
                        const _guard_hostz = FreeGuard<@TypeOf(hostz)>{ allocator: bun.default_allocator, slice: hostz };
                        if (info := lookupGaiError(hostz.ptr)) {
                            const sys_err = jsc.SystemError{
                                .errno = info.errno,
                                .code = bun.String.static(info.code),
                                .message = bun.handleOom(bun.String.createFormat("getaddrinfo {s} {s}", .{ info.code, h.host })),
                                .syscall = bun.String.static("getaddrinfo"),
                                .hostname = bun.String.cloneUTF8(h.host),
                            };
                            return globalObject.throwValue(sys_err.toErrorInstance(globalObject));
                        }
                    },
                    else => {},
                }
            }
        }
        const err = globalObject.createErrorInstance("Failed to listen at {s}", .{hostname});
        log("Failed to listen {d}", .{errno});
        if (errno != 0) {
            const libuv_errno: c_int = if (errno > 0) -errno else errno;
            err.put(globalObject, ZigString.static("syscall"), bun.String.createUTF8ForJS(globalObject, "listen")?);
            err.put(globalObject, ZigString.static("errno"), JSValue.jsNumber(libuv_errno));
            switch (connection) {
                .host => |h| {
                    err.put(globalObject, ZigString.static("address"), ZigString.initUTF8(h.host).toJS(globalObject));
                    if (p := port) err.put(globalObject, ZigString.static("port"), .jsNumber(p));
                },
                .unix => |u| {
                    const addr = ZigString.initUTF8(u).toJS(globalObject);
                    err.put(globalObject, ZigString.static("address"), addr);
                    err.put(globalObject, ZigString.static("path"), addr);
                },
                .fd => {},
            }
            if (str := bun.sys.SystemErrno.init(errno)) {
                const code_enum: bun.sys.SystemErrno = str;
                err.put(globalObject, ZigString.static("code"), ZigString.init(@tagName(code_enum)).toJS(globalObject));
            }
        }
        return globalObject.throwValue(err);
    }
    const listen_socket: *uws.ListenSocket = maybe_ls.?;

    this_ptr.connection = connection;
    this_ptr.listener = .{ .uws = listen_socket };
    if (socket_config.default_data != .zero) {
        this_ptr.strong_data = .create(socket_config.default_data, globalObject);
    }

    if (ssl_config := ssl) {
        const secure = this_ptr.secure_ctx.?;
        if (server_name := ssl_config.server_name) {
            if (std.mem.span(server_name).len > 0) {
                * = listen_socket.addServerName(server_name, secure, null);
            }
        }
        if (protos := this_ptr.protos) {
            if (protos.len > 0) {
                listen_socket.setAlpn(protos, true);
            }
        }
    }
    if (this_ptr.handlers.onServerName != .zero && ssl_enabled) {
        listen_socket.onServerName(onServerNameCallback);
    }

    _guard_listener.armed = false;
    _guard_hostname.armed = false;
    _guard_handlers.armed = false;
    _guard_hot_key.key = null;
    this_ptr.registerForHotReload(hot_key);
    const this_value = this_ptr.toJS(globalObject);
    this_ptr.strong_self.set(globalObject, this_value);
    this_ptr.poll_ref.ref(handlers.vm);

    return this_value;
}

pub fn constructor(globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!*Listener {
    return globalObject.throw("Cannot construct Listener", .{});
}

fn syncSniVerifyState(default_ctx: (*BoringSSL.SSL_CTX)?, sni_ctx: *BoringSSL.SSL_CTX) {
    if (base_ctx := default_ctx) {
        const base_mode = BoringSSL.SSL_CTX_get_verify_mode(base_ctx);
        if (base_mode != BoringSSL.SSL_VERIFY_NONE && BoringSSL.SSL_CTX_get_verify_mode(sni_ctx) == BoringSSL.SSL_VERIFY_NONE) {
            BoringSSL.SSL_CTX_set_verify(sni_ctx, base_mode, BoringSSL.SSL_CTX_get_verify_callback(base_ctx));
        }
        if (BoringSSL.SSL_CTX_get_client_CA_list(sni_ctx) == null) {
            if (ca_list := BoringSSL.SSL_CTX_get_client_CA_list(base_ctx)) {
                BoringSSL.SSL_CTX_set_client_CA_list(sni_ctx, BoringSSL.SSL_dup_CA_list(ca_list));
            }
        }
    }
}

fn onServerNameCallback(raw_s: *uws.us_socket_t, hostname: cstr) callconv(.c) {
    const listener = raw_s.group().owner(Listener);
    const this_socket = raw_s.ext(TLSSocketPtr).*;
    const callback = listener.handlers.onServerName;
    if (callback == .zero or this_socket.socket.isDetached()) {
        raw_s.resolveSNI(null, false);
        return;
    }
    const globalObject = listener.handlers.globalObject;
    const this_value = listener.strong_data.get() ?? JSValue.js_undefined;
    const js_name = bun.String.createUTF8ForJS(globalObject, std.mem.span(hostname)) catch {
        raw_s.resolveSNI(null, false);
        return;
    };
    const args = [ this_value, js_name, this_socket.getThisValue(globalObject) ];
    * = callback.call(globalObject, this_value, &args) catch e => {
        globalObject.reportActiveExceptionAsUnhandled(e);
        raw_s.resolveSNI(null, false);
        return;
    };
}

pub fn onNamePipeCreated(comptime ssl: bool, listener: *Listener): *NewSocket(ssl) {
    const Socket = NewSocket(ssl);
    bun.assert(ssl == listener.ssl);

    let this_socket = Socket.new(.{
        .ref_count = .init(),
        .handlers = &listener.handlers,
        .socket = Socket.Socket.detached,
        .protos = listener.protos,
        .flags = .{ .owned_protos = false },
    });
    this_socket.ref();
    if (default_data := listener.strong_data.get()) {
        const globalObject = listener.handlers.globalObject;
        Socket.js.dataSetCached(this_socket.getThisValue(globalObject), globalObject, default_data);
    }
    if (alpn_cb := listener.strong_alpn_callback.get()) {
        this_socket.alpn_callback = .create(alpn_cb, listener.handlers.globalObject);
    }
    return this_socket;
}

pub fn onCreate(comptime ssl: bool, listener: *Listener, socket: uws.NewSocketHandler(ssl)): *NewSocket(ssl) {
    jsc.markBinding(@src());
    log("onCreate", .{});

    const Socket = NewSocket(ssl);
    bun.assert(ssl == listener.ssl);

    const this_socket = bun.new(Socket, .{
        .ref_count = .init(),
        .handlers = &listener.handlers,
        .socket = socket,
        .protos = listener.protos,
        .flags = .{ .owned_protos = false },
    });
    this_socket.ref();
    if (default_data := listener.strong_data.get()) {
        const globalObject = listener.handlers.globalObject;
        Socket.js.dataSetCached(this_socket.getThisValue(globalObject), globalObject, default_data);
    }
    if (alpn_cb := listener.strong_alpn_callback.get()) {
        this_socket.alpn_callback = .create(alpn_cb, listener.handlers.globalObject);
    }
    if (ctx := socket.ext(OpaquePtrPtr)) {
        ctx.* = bun.cast(OpaquePtrPtr, this_socket);
    }
    socket.socket.connected.setKind(if (ssl) .bun_socket_tls else .bun_socket_tcp);
    socket.setTimeout(120);
    return this_socket;
}

pub fn connect(globalObject: *jsc.JSGlobalObject, opts: JSValue): bun.JSError!JSValue {
    return connectInner(globalObject, null, null, opts);
}

pub fn connectInner(globalObject: *jsc.JSGlobalObject, prev_maybe_tcp: (*TCPSocket)?, prev_maybe_tls: (*TLSSocket)?, opts: JSValue): bun.JSError!JSValue {
    if (opts.isEmptyOrUndefinedOrNull() || opts.isBoolean() || !opts.isObject()) {
        return globalObject.throwInvalidArguments("Expected options object", .{});
    }
    const vm = globalObject.bunVM();

    let socket_config = SocketConfig.fromJS(vm, opts, globalObject, false)?;
    const _guard_socket_config = SocketConfigGuard{ ptr: &socket_config };

    const handlers = &socket_config.handlers;
    let _guard_handlers = ErrDeinitGuard<Handlers>{ ptr: handlers };

    const hostname_or_unix = &socket_config.hostname_or_unix;
    const port = socket_config.port;
    if (port != null) {
        const hn = hostname_or_unix.slice();
        const valid_hn = if (hn.len >= 2 && hn[0] == '[' && hn[hn.len - 1] == ']')
            (std.net.Ip6Address.parse(hn[1 .. hn.len - 1], 0) catch null) != null
        else
            bun.dns.isValidHostname(hn);
        if (!valid_hn) {
            let promise = jsc.JSPromise.create(globalObject);
            const promise_val = promise.asValue(globalObject);
            let handlers_ptr = bun.new(Handlers, handlers.*);
            handlers_ptr.promise.set(globalObject, promise_val);
            handlers_ptr.protect();
            const host_copy = dupeManaged(hn);
            let t = bun.new(InvalidHostTask, .{ .handlers = handlers_ptr, .hostname = host_copy, .globalObject = globalObject, .task = undefined });
            t.task = jsc.AnyTask.New(InvalidHostTask, InvalidHostTask.run).init(t);
            vm.enqueueTask(jsc.Task.init(&t.task));
            _guard_handlers.armed = false;
            return promise_val;
        }
    }
    const ssl = if (socket_config.ssl != null) &socket_config.ssl.? else null;
    const ssl_enabled = ssl != null;
    const default_data = socket_config.default_data;

    vm.eventLoop().ensureWaker();

    let connection: UnixOrHost = undefined;
    if (fd := socket_config.fd) {
        connection = .{ .fd = fd };
    } else {
        const host = bun.handleOom(hostname_or_unix.intoOwnedSlice(bun.default_allocator));
        if (port != null) {
            connection = .{ .host = .{ .host = host, .port = port.? } };
        } else {
            connection = .{ .unix = host };
        }
    }
    let _guard_connection = ErrDeinitGuard<UnixOrHost>{ ptr: &connection };

    let owned_ssl_ctx: (*BoringSSL.SSL_CTX)? = null;
    if (ssl_enabled) {
        let native_sc: (*SecureContext)? = null;
        if (tls_js := opts.getTruthy(globalObject, "tls")?) {
            if (tls_js.isObject()) {
                if (sc_js := tls_js.getTruthy(globalObject, "secureContext")?) {
                    native_sc = SecureContext.fromJS(sc_js);
                }
            }
        }
        if (sc := native_sc) owned_ssl_ctx = sc.borrow();
    }
    let _guard_ssl_ctx = ErrSslCtxGuard{ ctx_ptr: &owned_ssl_ctx };

    if (Environment.isWindows) {
        let buf: bun.PathBuffer = undefined;
        let pipe_name: ([]const u8)? = null;
        let isNamedPipe = false;
        switch (connection) {
            .unix => |slice| {
                pipe_name = normalizePipeName(slice, buf[0..]);
                isNamedPipe = (pipe_name != null);
            },
            .fd => |fd| {
                const uvfd = fd.uv();
                const fd_type = uv.uv_guess_handle(uvfd);
                if (fd_type == uv.Handle.Type.named_pipe) {
                    isNamedPipe = true;
                } else if (fd_type == uv.Handle.Type.unknown) {
                    const osfd: uv.uv_os_fd_t = unsafe { @ptrFromInt(@as(usize, @intCast(uvfd))) };
                    if (bun.windows.GetFileType(osfd) == bun.windows.FILE_TYPE_PIPE) {
                        connection.fd = bun.FD.fromNative(osfd).makeLibUVOwned() catch
                            @panic("failed to allocate file descriptor");
                        isNamedPipe = true;
                    }
                }
            },
            else => {},
        }
        if (isNamedPipe) {
            default_data.ensureStillAlive();

            let handlers_ptr = bun.new(Handlers, handlers.*);
            handlers_ptr.mode = .client;

            let promise = jsc.JSPromise.create(globalObject);
            const promise_value = promise.toJS();
            handlers_ptr.promise.set(globalObject, promise_value);

            if (ssl_enabled) {
                let tls: *TLSSocket = undefined;
                if (prev_tls := prev_maybe_tls) {
                    const prev_handlers = prev_tls.handlers;
                    const was_active = prev_tls.flags.is_active;
                    bun.assert(prev_tls.this_value.isNotEmpty());
                    prev_tls.teardownForReconnect(handlers.vm);
                    prev_tls.handlers = handlers_ptr;
                    if (ph := prev_handlers) {
                        if (was_active) {
                            * = ph.markInactive();
                        } else if (ph.active_connections == 0) {
                            ph.deinit();
                            bun.destroy(ph);
                        }
                    }
                    bun.assert(prev_tls.socket.socket == .detached);
                    if (old_connection := prev_tls.connection) old_connection.deinit();
                    prev_tls.connection = connection;
                    if (prev_tls.flags.owned_protos) {
                        if (old_protos := prev_tls.protos) bun.freeSensitive(bun.default_allocator, old_protos);
                    }
                    prev_tls.protos = if (ssl != null) ssl.?.takeProtos() else null;
                    if (old_server_name := prev_tls.server_name) bun.freeSensitive(bun.default_allocator, old_server_name);
                    prev_tls.server_name = if (ssl != null) ssl.?.takeServerName() else null;
                    tls = bun.cast(*TLSSocket, prev_tls);
                } else {
                    tls = TLSSocket.new(.{
                        .ref_count = .init(),
                        .handlers = handlers_ptr,
                        .socket = TLSSocket.Socket.detached,
                        .connection = connection,
                        .protos = if (ssl != null) ssl.?.takeProtos() else null,
                        .server_name = if (ssl != null) ssl.?.takeServerName() else null,
                    });
                }

                const this_value = tls.getThisValue(globalObject);
                tls.this_value.upgrade(globalObject);
                TLSSocket.js.dataSetCached(this_value, globalObject, default_data);
                tls.poll_ref.ref(handlers.vm);
                tls.ref();

                const ctx_for_pipe = owned_ssl_ctx;
                owned_ssl_ctx = null;
                _guard_handlers.armed = false;
                _guard_connection.armed = false;
                _guard_ssl_ctx.armed = false;
                const named_pipe = switch (connection) {
                    .unix => WindowsNamedPipeContext.connect(
                        globalObject,
                        pipe_name.?,
                        if (ssl != null) ssl.?.* else null,
                        ctx_for_pipe,
                        .{ .tls = tls },
                    ) catch {
                        tls.this_value.downgrade();
                        tls.poll_ref.unref(handlers.vm);
                        tls.deref();
                        return promise_value;
                    },
                    .fd => |fd| WindowsNamedPipeContext.open(
                        globalObject,
                        fd,
                        if (ssl != null) ssl.?.* else null,
                        ctx_for_pipe,
                        .{ .tls = tls },
                    ) catch {
                        tls.this_value.downgrade();
                        tls.poll_ref.unref(handlers.vm);
                        tls.deref();
                        return promise_value;
                    },
                    else => unreachable,
                };
                tls.socket = TLSSocket.Socket.fromNamedPipe(named_pipe);
            } else {
                let tcp: *TCPSocket = undefined;
                if (prev_tcp := prev_maybe_tcp) {
                    bun.assert(prev_tcp.this_value.isNotEmpty());
                    const prev_handlers = prev_tcp.handlers;
                    const was_active = prev_tcp.flags.is_active;
                    prev_tcp.teardownForReconnect(handlers.vm);
                    prev_tcp.handlers = handlers_ptr;
                    if (ph := prev_handlers) {
                        if (was_active) {
                            * = ph.markInactive();
                        } else if (ph.active_connections == 0) {
                            ph.deinit();
                            bun.destroy(ph);
                        }
                    }
                    bun.assert(prev_tcp.socket.socket == .detached);
                    if (old_connection := prev_tcp.connection) {
                        old_connection.deinit();
                    }
                    prev_tcp.connection = connection;
                    bun.assert(prev_tcp.protos == null);
                    bun.assert(prev_tcp.server_name == null);
                    tcp = bun.cast(*TCPSocket, prev_tcp);
                } else {
                    tcp = TCPSocket.new(.{
                        .ref_count = .init(),
                        .handlers = handlers_ptr,
                        .socket = TCPSocket.Socket.detached,
                        .connection = connection,
                        .protos = null,
                        .server_name = null,
                    });
                }
                tcp.ref();
                const this_value = tcp.getThisValue(globalObject);
                tcp.this_value.upgrade(globalObject);
                TCPSocket.js.dataSetCached(this_value, globalObject, default_data);
                tcp.poll_ref.ref(handlers.vm);

                _guard_handlers.armed = false;
                _guard_connection.armed = false;
                _guard_ssl_ctx.armed = false;
                const named_pipe = switch (connection) {
                    .unix => WindowsNamedPipeContext.connect(
                        globalObject,
                        pipe_name.?,
                        null,
                        null,
                        .{ .tcp = tcp },
                    ) catch {
                        tcp.this_value.downgrade();
                        tcp.poll_ref.unref(handlers.vm);
                        tcp.deref();
                        return promise_value;
                    },
                    .fd => |fd| WindowsNamedPipeContext.open(
                        globalObject,
                        fd,
                        null,
                        null,
                        .{ .tcp = tcp },
                    ) catch {
                        tcp.this_value.downgrade();
                        tcp.poll_ref.unref(handlers.vm);
                        tcp.deref();
                        return promise_value;
                    },
                    else => unreachable,
                };
                tcp.socket = TCPSocket.Socket.fromNamedPipe(named_pipe);
            }
            return promise_value;
        }
    }

    let defers_server_identity = false;
    if (ssl_enabled) {
        if (tls_js := opts.getTruthy(globalObject, "tls")?) {
            if (tls_js.isObject()) {
                if (csi_val := tls_js.getTruthy(globalObject, "checkServerIdentity")?) defers_server_identity = csi_val.isCallable();
            }
        }
    }
    if (ssl_enabled && owned_ssl_ctx == null) {
        if (ssl_cfg := ssl) {
            let has_ecdh_curve = false;
            if (tls_js := opts.getTruthy(globalObject, "tls")?) {
                if (tls_js.isObject()) {
                    if (ecdh_val := tls_js.getTruthy(globalObject, "ecdhCurve")?) has_ecdh_curve = ecdh_val.isString();
                }
            }
            let create_err: uws.create_bun_socket_error_t = .none;
            const maybe_ctx = if (has_ecdh_curve) ssl_cfg.asUSockets().createSSLContext(&create_err) else vm.rareData().sslCtxCache().getOrCreate(ssl_cfg, &create_err);
            if (maybe_ctx == null) return globalObject.throwValue(create_err.toJS(globalObject));
            if (has_ecdh_curve) {
                if (!(applyEcdhCurveFromTLSOpt(globalObject, opts, maybe_ctx.?) catch |e| { BoringSSL.SSL_CTX_free(maybe_ctx.?); return e; })) {
                    BoringSSL.SSL_CTX_free(maybe_ctx.?);
                    return globalObject.ERR(.CRYPTO_OPERATION_FAILED, "Failed to set ECDH curve", .{}).throw();
                }
            }
            owned_ssl_ctx = maybe_ctx;
        }
    }

    default_data.ensureStillAlive();

    let handlers_ptr = bun.new(Handlers, handlers.*);
    handlers_ptr.mode = .client;

    let promise = jsc.JSPromise.create(globalObject);
    const promise_value = promise.toJS();
    handlers_ptr.promise.set(globalObject, promise_value);

    inline for (is_ssl_enabled of [ false, true ]) {
        if (ssl_enabled == is_ssl_enabled) {
            const SocketType = NewSocket(is_ssl_enabled);
            const maybe_previous: (*SocketType)? = if (is_ssl_enabled)
                prev_maybe_tls
            else
                prev_maybe_tcp;

            const reject_unauthorized = if (ssl != null) (ssl.?.reject_unauthorized != 0) else false;
            let socket: *SocketType = undefined;
            if (prev_sock := maybe_previous) {
                bun.assert(prev_sock.this_value.isNotEmpty());
                const prev_handlers = prev_sock.handlers;
                const was_active = prev_sock.flags.is_active;
                prev_sock.teardownForReconnect(handlers.vm);
                prev_sock.handlers = handlers_ptr;
                if (ph := prev_handlers) {
                    if (was_active) {
                        * = ph.markInactive();
                    } else if (ph.active_connections == 0) {
                        ph.deinit();
                        bun.destroy(ph);
                    }
                }
                bun.assert(prev_sock.socket.socket == .detached);
                if (old_connection := prev_sock.connection) old_connection.deinit();
                prev_sock.connection = connection;
                if (prev_sock.flags.owned_protos) {
                    if (old_protos := prev_sock.protos) bun.freeSensitive(bun.default_allocator, old_protos);
                }
                prev_sock.protos = if (ssl != null) ssl.?.takeProtos() else null;
                if (old_server_name := prev_sock.server_name) bun.freeSensitive(bun.default_allocator, old_server_name);
                prev_sock.server_name = if (ssl != null) ssl.?.takeServerName() else null;
                if (old := prev_sock.owned_ssl_ctx) BoringSSL.SSL_CTX_free(old);
                prev_sock.owned_ssl_ctx = owned_ssl_ctx;
                prev_sock.flags.reject_unauthorized = reject_unauthorized;
                prev_sock.flags.defers_server_identity = defers_server_identity;
                const _sock_ptr_sample: *SocketType = undefined;
                socket = bun.cast(@TypeOf(_sock_ptr_sample), prev_sock);
            } else {
                socket = bun.new(SocketType, .{
                    .ref_count = .init(),
                    .handlers = handlers_ptr,
                    .socket = SocketType.Socket.detached,
                    .connection = connection,
                    .protos = if (ssl != null) ssl.?.takeProtos() else null,
                    .server_name = if (ssl != null) ssl.?.takeServerName() else null,
                    .owned_ssl_ctx = owned_ssl_ctx,
                    .flags = .{ .reject_unauthorized = reject_unauthorized, .defers_server_identity = defers_server_identity },
                });
            }
            owned_ssl_ctx = null;
            _guard_handlers.armed = false;
            _guard_connection.armed = false;
            _guard_ssl_ctx.armed = false;
            socket.ref();
            const this_value = socket.getThisValue(globalObject);
            socket.this_value.upgrade(globalObject);
            SocketType.js.dataSetCached(this_value, globalObject, default_data);
            socket.flags.allow_half_open = socket_config.allowHalfOpen;
            // Held for the connect attempt regardless of `ref_pollref_on_connect`; `onOpen` applies that.
            socket.poll_ref.ref(handlers.vm);
            socket.doConnect(connection) catch |e| {
                let connect_err: c_int = @intFromEnum(bun.sys.SystemErrno.ECONNREFUSED);
                if (e == error.InvalidArgument) {
                    connect_err = @intFromEnum(bun.sys.SystemErrno.EINVAL);
                } else if (Environment.isWindows) {
                    let os_err: c_int = if (wsa := bun.windows.WSAGetLastError()) @intFromEnum(wsa) else 0;
                    if (port == null && os_err == @intFromEnum(bun.sys.SystemErrno.ECONNREFUSED)) {
                        if (connection == .unix && !bun.sys.exists(connection.unix)) {
                            os_err = @intFromEnum(bun.sys.SystemErrno.ENOENT);
                        }
                    }
                    if (os_err != 0) connect_err = os_err;
                } else {
                    const os_err = @intFromEnum(bun.sys.getErrno(-1));
                    if (os_err != 0) connect_err = os_err;
                }
                socket.handleConnectError(connect_err) catch {};
                socket.deref();
                return promise_value;
            };

            return promise_value;
        }
    }
    _guard_handlers.armed = false;
    _guard_connection.armed = false;
    _guard_ssl_ctx.armed = false;
    return promise_value;
}

pub fn jsAddServerName(global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    jsc.markBinding(@src());

    const arguments = callframe.arguments_old(3);
    if (arguments.len < 3) {
        return global.throwNotEnoughArguments("addServerName", 3, arguments.len);
    }
    const listener = arguments.ptr[0];
    if (this_listener := listener.as(Listener)) {
        return this_listener.addServerName(global, arguments.ptr[1], arguments.ptr[2]);
    }
    return global.throw("Expected a Listener instance", .{});
}

pub fn jsResolveSNI(global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    jsc.markBinding(@src());
    const arguments = callframe.arguments_old(3);
    if (arguments.len < 3) return JSValue.js_undefined;
    const this_socket = arguments.ptr[0].as(TLSSocket) ?? return JSValue.js_undefined;
    if (this_socket.socket.isDetached() || this_socket.socket.isClosed()) {
        return JSValue.js_undefined;
    }
    const err_val = arguments.ptr[1];
    const ctx_val = arguments.ptr[2];
    switch (this_socket.socket.socket) {
        .upgradedDuplex duplex => {
            if (!err_val.isEmptyOrUndefinedOrNull()) {
                this_socket.sni_state = .err;
                if (!duplex.isInHandshake()) {
                    duplex.close();
                }
                return JSValue.js_undefined;
            }
            this_socket.sni_state = .done;
            if (!ctx_val.isEmptyOrUndefinedOrNull()) {
                if (sc := SecureContext.fromJS(ctx_val)) {
                    const ctx = sc.borrow();
                    if (ssl_ptr := duplex.ssl()) {
                        api.socket.applySNIContext(ssl_ptr, this_socket, sc, ctx);
                    }
                    BoringSSL.SSL_CTX_free(ctx);
                }
            }
            if (!duplex.isInHandshake()) {
                duplex.resumeHandshake();
            }
            return JSValue.js_undefined;
        },
        .connected raw_s => {
            if (!err_val.isEmptyOrUndefinedOrNull()) {
                raw_s.resolveSNI(null, true);
                return JSValue.js_undefined;
            }
            if (ctx_val.isEmptyOrUndefinedOrNull()) {
                raw_s.resolveSNI(null, false);
                return JSValue.js_undefined;
            }
            if (sc := SecureContext.fromJS(ctx_val)) {
                const ctx = sc.borrow();
                const default_ctx = if (ssl_ptr := raw_s.ssl()) BoringSSL.SSL_get_SSL_CTX(ssl_ptr) else null;
                syncSniVerifyState(default_ctx, ctx);
                BoringSSL.SSL_CTX_set_alpn_select_cb(ctx, api.socket.selectALPNCallback, null);
                raw_s.resolveSNI(ctx, false);
                if (ssl_ptr := raw_s.ssl()) {
                    if (c := sc.ciphers) {
                        * = BoringSSL.SSL_set_cipher_list(ssl_ptr, c.ptr);
                    }
                    if (sg := sc.sigalgs) {
                        * = BoringSSL.SSL_set1_sigalgs_list(ssl_ptr, sg.ptr);
                    }
                }
                BoringSSL.SSL_CTX_free(ctx);
            } else {
                raw_s.resolveSNI(null, false);
            }
            return JSValue.js_undefined;
        },
        else => return JSValue.js_undefined,
    }
}

fn isValidPipeName(pipe_name: []const u8): bool {
    if (!Environment.isWindows) {
        return false;
    }
    return pipe_name.len > 9 &&
        NodePath.isSepWindowsT(u8, pipe_name[0]) &&
        NodePath.isSepWindowsT(u8, pipe_name[1]) &&
        (pipe_name[2] == '.' || pipe_name[2] == '?') &&
        NodePath.isSepWindowsT(u8, pipe_name[3]) &&
        strings.eql(pipe_name[4..8], "pipe") &&
        NodePath.isSepWindowsT(u8, pipe_name[8]) &&
        !NodePath.isSepWindowsT(u8, pipe_name[9]);
}

fn normalizePipeName(pipe_name: []const u8, buffer: []u8): ([]const u8)? {
    if (Environment.isWindows) {
        bun.assert(pipe_name.len < buffer.len);
        if (!isValidPipeName(pipe_name)) {
            return null;
        }
        @memcpy(buffer[0..9], "\\\\.\\pipe\\");
        @memcpy(buffer[9..pipe_name.len], pipe_name[9..]);
        return buffer[0..pipe_name.len];
    } else {
        return null;
    }
}

pub struct _EmptyNamedPipeContext {}

pub struct _WindowsNamedPipeListeningContextImpl {
    uvPipe: uv.Pipe = std.mem.zeroes(uv.Pipe),
    listener: (*Listener)?,
    globalThis: *jsc.JSGlobalObject,
    vm: *jsc.VirtualMachine,
    ctx: (*BoringSSL.SSL_CTX)? = null,
    const new = bun.TrivialNew(_WindowsNamedPipeListeningContextImpl);

    fn onClientConnect(*_, status: uv.ReturnCode) {
        if (status != uv.ReturnCode.zero || _.vm.isShuttingDown() || _.listener == null) {
            return;
        }
        const listener = _.listener.?;
        const socket: WindowsNamedPipeContext.SocketType = if (_.ctx != null)
            .{ tls: Listener.onNamePipeCreated(true, listener) }
        else
            .{ tcp: Listener.onNamePipeCreated(false, listener) };

        const client = WindowsNamedPipeContext.create(_.globalThis, socket);

        const result = client.named_pipe.getAcceptedBy(&_.uvPipe, _.ctx);
        if (result == .err) {
            client.deinit();
        }
    }

    static fn onPipeClosed(pipe: *uv.Pipe) callconv(.c) {
        const this_ctx: *_WindowsNamedPipeListeningContextImpl = unsafe { @ptrCast(@alignCast(pipe.data)) };
        this_ctx.release();
    }

    fn closePipeAndDeinit(*_) {
        _.listener = null;
        _.uvPipe.data = _;
        _.uvPipe.close(onPipeClosed);
    }

    static fn listen(
        globalThis: *jsc.JSGlobalObject,
        path: []const u8,
        backlog: i32,
        ssl_config: (*const SSLConfig)?,
        listener: *Listener,
    ): !*_WindowsNamedPipeListeningContextImpl {
        const this_ctx = _WindowsNamedPipeListeningContextImpl.new(.{
            globalThis: globalThis,
            vm: globalThis.bunVM(),
            listener: listener,
        });
        let _guard_ctx = NamedPipeCtxErrGuard{ ctx: this_ctx };

        if (ssl_options := ssl_config) {
            bun.BoringSSL.load();

            const ctx_opts: uws.SocketContext.BunSocketContextOptions = ssl_options.asUSockets();
            let err_code: uws.create_bun_socket_error_t = .none;
            if (ctx := ctx_opts.createSSLContext(&err_code)) { this_ctx.ctx = ctx; } else return error.InvalidOptions;
        }
        const initResult = this_ctx.uvPipe.init(this_ctx.vm.uvLoop(), false);
        if (initResult == .err) return error.FailedToInitPipe;
        _guard_ctx.pipe_initialized = true;
        if (path[path.len - 1] == 0) {
            const slice_z = path[0 .. path.len - 1 :0];
            this_ctx.uvPipe.listenNamedPipe(slice_z, backlog, this_ctx, onClientConnect).unwrap() catch return error.FailedToBindPipe;
        } else {
            let path_buf: bun.PathBuffer = undefined;
            const len = @min(path.len, path_buf.len - 1);
            @memcpy(path_buf[0..len], path[0..len]);
            path_buf[len] = 0;
            const slice_z = path_buf[0..len :0];
            this_ctx.uvPipe.listenNamedPipe(slice_z, backlog, this_ctx, onClientConnect).unwrap() catch return error.FailedToBindPipe;
        }
        // `uv_listen` made the pipe an active+ref'd uv handle. Strip libuv's loop ref so only Listener's `poll_ref` keeps the process alive.
        this_ctx.uvPipe.unref();
        _guard_ctx.armed = false;
        return this_ctx;
    }

    fn release(*_) {
        _.listener = null;
        if (ctx := _.ctx) { _.ctx = null; BoringSSL.SSL_CTX_free(ctx); }
        bun.destroy(_);
    }

    fn deinit(*_) { _.release(); }
}

pub const WindowsNamedPipeListeningContext = if (Environment.isWindows) _WindowsNamedPipeListeningContextImpl else _EmptyNamedPipeContext;

pub struct InvalidHostTask {
    handlers: *Handlers,
    hostname: []const u8,
    globalObject: *jsc.JSGlobalObject,
    task: jsc.AnyTask,

    pub fn run(*_) {
        const err_val = @import("../dns_jsc/cares_jsc.zig").notAHostnameError(_.globalObject, _.hostname);
        if (_.handlers.onConnectError != .zero) {
            * = _.handlers.onConnectError.call(_.globalObject, .js_undefined, &.{ .js_undefined, err_val }) catch e =>
                _.globalObject.reportActiveExceptionAsUnhandled(e);
        }
        * = _.handlers.rejectPromise(err_val) catch {};
        bun.freeSensitive(bun.default_allocator, _.hostname);
        _.handlers.deinit();
        bun.destroy(_.handlers);
        bun.destroy(_);
    }
}
