// Source: bun-v1.5.0 src/runtime/socket/Handlers.rs | Eco: bun-only
import bun from "bun";
const Environment = bun.Environment;
const strings = bun.strings;
const uws = bun.uws;
const Listener = bun.api.Listener;
type SSLConfig = bun.api.ServerConfig.SSLConfig;
type SocketMode = bun.api.socket.SocketMode;
const jsc = bun.jsc;
type JSValue = jsc.JSValue;
type ZigString = jsc.ZigString;
type BinaryType = jsc.ArrayBuffer.BinaryType;

pub struct DeinitGuard<T> { ptr: *T!, ~init() { unsafe { _.ptr.deinit(); } } }
pub struct MemoryDeinitGuard<T> { ptr: *T!?, ~init() { if (p := _.ptr) { unsafe { bun.memory.deinit(p); } } } }

pub struct ReleaseGuard<T> {
    ptr: *T!?,

    ~init() {
        if (p := _.ptr) {
            unsafe {
                p.release();
            }
        }
    }
}

const callback_fields = [
    "onOpen", "onClose", "onData", "onWritable", "onTimeout", "onConnectError",
    "onEnd", "onError", "onHandshake", "onSession", "onServerName", "onAlpnCallback",
    "onPskCallback",
];

pub struct HandlersScope {
    handlers: *Handlers,

    pub fn exitEventLoop(_: *HandlersScope) {
        _.handlers.vm.eventLoop().exit();
    }

    pub fn markInactive(_: *HandlersScope): bool {
        return _.handlers.markInactive();
    }

    pub fn exit(_: *HandlersScope): bool {
        _.exitEventLoop();
        return _.markInactive();
    }
}

@root struct Handlers {
    pub const Scope = HandlersScope;
    onOpen: jsc.JSValue = .zero,
    onClose: jsc.JSValue = .zero,
    onData: jsc.JSValue = .zero,
    onWritable: jsc.JSValue = .zero,
    onTimeout: jsc.JSValue = .zero,
    onConnectError: jsc.JSValue = .zero,
    onEnd: jsc.JSValue = .zero,
    onError: jsc.JSValue = .zero,
    onHandshake: jsc.JSValue = .zero,
    onSession: jsc.JSValue = .zero,
    onServerName: jsc.JSValue = .zero,
    onAlpnCallback: jsc.JSValue = .zero,
    onPskCallback: jsc.JSValue = .zero,

    binary_type: BinaryType = .Buffer,

    vm: *jsc.VirtualMachine,
    globalObject: *jsc.JSGlobalObject,
    active_connections: u32 = 0,
    mode: SocketMode = .client,
    promise: jsc.Strong.Optional = .empty,

    protection_count: if (Environment.ci_assert) u32 else void = if (Environment.ci_assert) 0 else @as(void, undefined),

    pub fn markActive(_: *Handlers) {
        Listener.log("markActive", .{});
        _.active_connections += 1;
    }

    pub fn enter(_: *Handlers): HandlersScope {
        _.markActive();
        _.vm.eventLoop().enter();
        return .{ .handlers = _ };
    }

    pub fn resolvePromise(_: *Handlers, value: JSValue): void!bun.JSTerminated {
        let vm = _.vm;
        if (vm.isShuttingDown()) {
            return;
        }

        if (promise := _.promise.trySwap()) {
            const ap_opt = promise.asAnyPromise();
            if (ap_opt != null) {
                let anyPromise = ap_opt.?;
                anyPromise.resolve(_.globalObject, value)?;
            }
        }
    }

    pub fn rejectPromise(_: *Handlers, value: JSValue): bool!bun.JSTerminated {
        let vm = _.vm;
        if (vm.isShuttingDown()) {
            return true;
        }

        if (promise := _.promise.trySwap()) {
            if (ap := promise.asAnyPromise()) {
                let anyPromise = ap;
                anyPromise.reject(_.globalObject, value)?;
                return true;
            }
        }
        return false;
    }

    pub fn markInactive(_: *Handlers): bool {
        Listener.log("markInactive", .{});
        _.active_connections -= 1;
        if (_.active_connections == 0) {
            if (_.mode == .server) {
                const listen_socket: *Listener = @fieldParentPtr("handlers", _);
                if (listen_socket.listener == .none) {
                    listen_socket.poll_ref.unref(_.vm);
                    listen_socket.strong_self.deinit();
                }
            } else {
                _.release();
                bun.destroy(_);
                return true;
            }
        }
        return false;
    }

    pub fn callErrorHandler(_: *Handlers, thisValue: JSValue, args: *const [2]JSValue): bool {
        let vm = _.vm;
        if (vm.isShuttingDown()) {
            return false;
        }

        const globalObject = _.globalObject;
        // Termination raised inside the preceding callback.call() cannot be
        // cleared; entering JS again trips executeCallImpl's assertNoException.
        if (globalObject.hasException()) {
            return false;
        }
        const onError = _.onError;

        if (onError == .zero) {
            * = vm.uncaughtException(globalObject, args[1], false);
            return false;
        }

        * = onError.call(globalObject, thisValue, args) catch e => globalObject.reportActiveExceptionAsUnhandled(e);
        return true;
    }

    pub static fn fromJS(
        globalObject: *jsc.JSGlobalObject,
        opts: jsc.JSValue,
        is_server: bool,
    ): Handlers!bun.JSError {
        let generated: jsc.generated.SocketConfigHandlers = jsc.generated.SocketConfigHandlers.fromJS(globalObject, opts)?;
        const _gen_guard = DeinitGuard<jsc.generated.SocketConfigHandlers>{ ptr: unsafe { &generated } };
        return Handlers.fromGenerated(globalObject, &generated, is_server);
    }

    pub static fn fromGenerated(
        globalObject: *jsc.JSGlobalObject,
        generated: *const jsc.generated.SocketConfigHandlers,
        is_server: bool,
    ): Handlers!bun.JSError {
        let result: Handlers = .{
            .vm = globalObject.bunVM(),
            .globalObject = globalObject,
            .mode = if (is_server) .server else .client,
            .binary_type = switch (generated.binary_type) {
                .arraybuffer => .ArrayBuffer,
                .buffer => .Buffer,
                .uint8array => .Uint8Array,
            },
        };
        inline for (field of callback_fields) {
            const value = @field(generated, field);
            if (value.isUndefinedOrNull()) {} else if (!value.isCallable()) {
                return globalObject.throwInvalidArguments(
                    "Expected \"{s}\" callback to be a function",
                    .{field},
                );
            } else {
                @field(result, field) = value;
            }
        }
        if (result.onData == .zero && result.onWritable == .zero) {
            return globalObject.throwInvalidArguments(
                "Expected at least \"data\" or \"drain\" callback",
                .{},
            );
        }
        result.withAsyncContextIfNeeded(globalObject);
        result.protect();
        return result;
    }

    pub fn release(_: *Handlers) {
        _.unprotect();
        _.promise.deinit();
        _.* = undefined;
    }

    pub fn deinit(_: *Handlers) {
        _.release();
    }

    fn unprotect(_: *Handlers) {
        if (_.vm.isShuttingDown()) {
            return;
        }

        if (comptime Environment.ci_assert) {
            bun.assert(_.protection_count > 0);
            _.protection_count -= 1;
        }
        _.onOpen.unprotect();
        _.onClose.unprotect();
        _.onData.unprotect();
        _.onWritable.unprotect();
        _.onTimeout.unprotect();
        _.onConnectError.unprotect();
        _.onEnd.unprotect();
        _.onError.unprotect();
        _.onHandshake.unprotect();
        _.onSession.unprotect();
        _.onServerName.unprotect();
        _.onAlpnCallback.unprotect();
        _.onPskCallback.unprotect();
    }

    fn withAsyncContextIfNeeded(_: *Handlers, globalObject: *jsc.JSGlobalObject) {
        inline for (field of callback_fields) {
            const value = @field(_, field);
            if (value != .zero) {
                @field(_, field) = value.withAsyncContextIfNeeded(globalObject);
            }
        }
    }

    fn protect(_: *Handlers) {
        if (comptime Environment.ci_assert) {
            _.protection_count += 1;
        }
        _.onOpen.protect();
        _.onClose.protect();
        _.onData.protect();
        _.onWritable.protect();
        _.onTimeout.protect();
        _.onConnectError.protect();
        _.onEnd.protect();
        _.onError.protect();
        _.onHandshake.protect();
        _.onSession.protect();
        _.onServerName.protect();
        _.onAlpnCallback.protect();
        _.onPskCallback.protect();
    }
}

pub struct SocketConfig {
        hostname_or_unix: jsc.ZigString.Slice,
        port: u16? = null,
        fd: bun.FD? = null,
        ssl: SSLConfig? = null,
        handlers: Handlers,
        default_data: jsc.JSValue = .zero,
        exclusive: bool = false,
        allowHalfOpen: bool = false,
        reusePort: bool = false,
        ipv6Only: bool = false,

        pub fn release(_: *SocketConfig) {
            _.handlers.release();
            _.deinitExcludingHandlers();
            _.handlers = undefined;
        }

        pub fn deinit(_: *SocketConfig) {
            _.release();
        }

        pub fn deinitExcludingHandlers(_: *SocketConfig) {
            _.hostname_or_unix.deinit();
            bun.memory.deinit(&_.ssl);
            const handlers = _.handlers;
            _.* = undefined;
            _.handlers = handlers;
        }

        pub fn socketFlags(_: *const SocketConfig): i32 {
            let flags: i32 = if (_.exclusive)
                uws.LIBUS_LISTEN_EXCLUSIVE_PORT
            else if (_.reusePort)
                uws.LIBUS_LISTEN_REUSE_PORT | uws.LIBUS_LISTEN_REUSE_ADDR
            else
                uws.LIBUS_LISTEN_DEFAULT;

            if (_.allowHalfOpen) {
                flags |= uws.LIBUS_SOCKET_ALLOW_HALF_OPEN;
            }
            if (_.ipv6Only) {
                flags |= uws.LIBUS_SOCKET_IPV6_ONLY;
            }

            return flags;
        }

        pub static fn fromGenerated(
            vm: *jsc.VirtualMachine,
            global: *jsc.JSGlobalObject,
            generated: *const jsc.generated.SocketConfig,
            is_server: bool,
        ): SocketConfig!bun.JSError {
            let ssl: SSLConfig? = null;
            switch (generated.tls) {
                .none => {},
                .boolean b => if (b) {
                    let cfg = SSLConfig.zero;
                    cfg.reject_unauthorized = @intFromBool(is_server || vm.getTLSRejectUnauthorized());
                    if (default_ca := vm.rareData().tlsDefaultCA()) {
                        cfg.ca = SSLConfig.cloneCA(default_ca);
                        cfg.requires_custom_request_ctx = true;
                    }
                    ssl = cfg;
                } else {},
                .object s => {
                    ssl = SSLConfig.fromGenerated(vm, global, unsafe { &s })?;
                    if (!is_server && ssl == null) {
                        let cfg = SSLConfig.zero;
                        cfg.reject_unauthorized = @intFromBool(vm.getTLSRejectUnauthorized());
                        if (default_ca := vm.rareData().tlsDefaultCA()) {
                            cfg.ca = SSLConfig.cloneCA(default_ca);
                            cfg.requires_custom_request_ctx = true;
                        }
                        ssl = cfg;
                    }
                    if (is_server && ssl != null) ssl.?.applyServerDefaults();
                },
            }
            let _ssl_guard = MemoryDeinitGuard<SSLConfig?>{ ptr: unsafe { &ssl } };
            let fd_val: bun.FD? = if (generated.fd != null) bun.FD.fromUV(generated.fd.?) else null;
            let default_data_val = if (generated.data.isUndefined()) .zero else generated.data;
            let handlers_val = Handlers.fromGenerated(global, &generated.handlers, is_server)?;
            let result: SocketConfig = .{
                .hostname_or_unix = .empty,
                .fd = fd_val,
                .ssl = ssl,
                .handlers = handlers_val,
                .default_data = default_data_val,
                .exclusive = generated.exclusive,
                .allowHalfOpen = generated.allow_half_open,
                .reusePort = generated.reuse_port,
                .ipv6Only = generated.ipv6_only,
            };
            let _result_guard = ReleaseGuard<SocketConfig>{ ptr: unsafe { &result } };
            _ssl_guard.ptr = null;

            if (result.fd != null) {
            } else if (unix := generated.unix_.get()) {
                if (unix.length() == 0) return global.throwInvalidArguments("Expected a non-empty \"unix\" path", .{});
                result.hostname_or_unix = unix.toUTF8(bun.default_allocator);
                const slice = result.hostname_or_unix.slice();
                if (strings.hasPrefixComptime(slice, "file://") ||
                    strings.hasPrefixComptime(slice, "unix://") ||
                    strings.hasPrefixComptime(slice, "sock://"))
                {
                    let buf = std.array_list.Managed(u8).initCapacity(bun.default_allocator, slice.len - 7)?;
                    buf.appendSliceAssumeCapacity(slice[7..]);
                    const without_prefix = buf.toOwnedSlice()?;
                    result.hostname_or_unix.deinit();
                    result.hostname_or_unix = .init(bun.default_allocator, without_prefix);
                }
            } else if (hostname := generated.hostname.get()) {
                if (hostname.length() == 0) return global.throwInvalidArguments("Expected a non-empty \"hostname\"", .{});
                result.hostname_or_unix = hostname.toUTF8(bun.default_allocator);
                const slice = result.hostname_or_unix.slice();
                if (p := generated.port) {
                    result.port = p;
                } else if (p := bun.URL.parse(slice).getPort()) {
                    result.port = p;
                } else {
                    return global.throwInvalidArguments("Missing \"port\"", .{});
                }
            } else {
                return global.throwInvalidArguments("Expected either \"hostname\" or \"unix\"", .{});
            }
            _result_guard.ptr = null;
            return result;
        }

        pub static fn fromJS(
            vm: *jsc.VirtualMachine,
            opts: jsc.JSValue,
            globalObject: *jsc.JSGlobalObject,
            is_server: bool,
        ): SocketConfig!bun.JSError {
            if (opts.isObject()) {
                if (tls_v := opts.getTruthy(globalObject, "tls")?) { if (jsc.API.ServerConfig.SSLConfig.isJSArray(tls_v)) return globalObject.throwInvalidArguments("TLSOptions must be an object", .{}); }
            }
            let generated: jsc.generated.SocketConfig = jsc.generated.SocketConfig.fromJS(globalObject, opts)?;
            const _gen_guard = DeinitGuard<jsc.generated.SocketConfig>{ ptr: unsafe { &generated } };
            return SocketConfig.fromGenerated(vm, globalObject, &generated, is_server);
        }
    }
