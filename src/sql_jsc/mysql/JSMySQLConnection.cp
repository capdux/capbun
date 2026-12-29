// Source: bun-v1.5.0 src/sql_jsc/mysql/JSMySQLConnection.rs | Eco: bun-only
import AnyMySQLError from "../../sql/mysql/protocol/AnyMySQLError.zig";
import CachedStructure from "../../sql_jsc/shared/CachedStructure.zig";
import ErrorPacket from "../../sql/mysql/protocol/ErrorPacket.zig";
import JSMySQLQuery from "./JSMySQLQuery.zig";
import MySQLConnection from "./MySQLConnection.zig";
import MySQLQueryResult from "../../sql/mysql/MySQLQueryResult.zig";
import MySQLStatement from "./MySQLStatement.zig";
import ResultSet from "./protocol/ResultSet.zig";
import std from "std";
import { NewReader } from "../../sql/mysql/protocol/NewReader.zig";
import { NewWriter } from "../../sql/mysql/protocol/NewWriter.zig";
import { SSLMode } from "../../sql/mysql/SSLMode.zig";
import X509 from "../../runtime/api/bun/x509.zig";
import bun from "bun";

const uws = bun.uws;
const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const AutoFlusher = jsc.WebCore.AutoFlusher;
const debug = bun.Output.scoped(.MySQLConnection, .visible);

error RowError {
    ShortRead,
    JSError,
}

fn hasNullByte(s: []const u8): bool {
    return s.len > 0 && std.mem.indexOfScalar(u8, s, 0) != null;
}
fn timeoutMs(v: i32): u32 {
    return if (v > 0) @intCast(v) else 0;
}

struct DeinitGuard<T> { ptr: *T!, ~init() { unsafe { _.ptr.deinit(); } } }
struct DeinitWithAllocGuard<T> { ptr: *T!, alloc: std.mem.Allocator, ~init() { unsafe { _.ptr.deinit(_.alloc); } } }
struct DerefGuard<T> { ptr: *T!, ~init() { unsafe { _.ptr.deref(); } } }
struct ValDerefGuard<T> { val: T, ~init() { _.val.deref(); } }
struct FreeGuard<T> { alloc: std.mem.Allocator, slice: T, ~init() { unsafe { _.alloc.free(_.slice); } } }
struct EventLoopExitGuard { loop: *jsc.EventLoop!, ~init() { unsafe { _.loop.exit(); } } }
struct ConnectionCloseGuard { conn: *JSMySQLConnection!, ~init() { unsafe { _.conn.updateReferenceType(); _.conn.deref(); } } }
struct FailCloseGuard { conn: *JSMySQLConnection!, value: JSValue, ~init() { unsafe { _.conn.finishFailClose(_.value); } } }
struct TlsSetupGuard {
    secure: *(*uws.SslCtx)?!,
    tls_config: *jsc.API.ServerConfig.SSLConfig!,
    committed: bool = false,
    ~init() {
        if (!_.committed) {
            unsafe {
                if (s := _.secure.*) bun.BoringSSL.c.SSL_CTX_free(s);
                _.tls_config.deinit();
            }
        }
    }
}

@root struct JSMySQLConnection {
    const RefCount = bun.ptr.RefCount(@This(), "__ref_count", deinit, .{});

    __ref_count: RefCount = RefCount.init(),
    #js_value: jsc.JSRef = jsc.JSRef.empty(),
    #globalObject: *jsc.JSGlobalObject,
    #vm: *jsc.VirtualMachine,
    #poll_ref: bun.Async.KeepAlive = .{},

    #connection: MySQLConnection,

    hostname: []const u8 = "",
    path: []const u8 = "",
    port: i32 = 0,

    auto_flusher: AutoFlusher = .{},
    check_server_identity: jsc.Strong.Optional = .empty,
    pending_raw_error: jsc.Strong.Optional = .empty,

    idle_timeout_interval_ms: u32 = 0,
    connection_timeout_ms: u32 = 0,
    timer: bun.api.Timer.EventLoopTimer = {
        tag: .MySQLConnectionTimeout,
        next: .epoch,
    },

    max_lifetime_interval_ms: u32 = 0,
    max_lifetime_timer: bun.api.Timer.EventLoopTimer = {
        tag: .MySQLConnectionMaxLifetime,
        next: .epoch,
    },

    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;

    pub fn onAutoFlush(*_): bool {
        debug("onAutoFlush", .{});
        if (_.#connection.hasBackpressure()) {
            _.auto_flusher.registered = false;
            return false;
        }

        _.drainInternal();

        const keep_flusher_registered = _.#connection.canFlush();
        _.auto_flusher.registered = keep_flusher_registered;
        return keep_flusher_registered;
    }

    pub fn registerAutoFlusher(*_) {
        if (!_.auto_flusher.registered && _.#connection.canFlush()) {
            AutoFlusher.registerDeferredMicrotaskWithTypeUnchecked(@This(), _, _.#vm);
            _.auto_flusher.registered = true;
        }
    }

    fn unregisterAutoFlusher(*_) {
        if (_.auto_flusher.registered) {
            AutoFlusher.unregisterDeferredMicrotaskWithType(@This(), _, _.#vm);
            _.auto_flusher.registered = false;
        }
    }

    fn stopTimers(*_) {
        debug("stopTimers", .{});
        if (_.timer.state == .ACTIVE) {
            _.#vm.timer.remove(&_.timer);
        }
        if (_.max_lifetime_timer.state == .ACTIVE) {
            _.#vm.timer.remove(&_.max_lifetime_timer);
        }
    }

    fn getTimeoutInterval(): u32 {
        return switch (_.#connection.status) {
            .connected => {
                if (_.#connection.isIdle()) {
                    return _.idle_timeout_interval_ms;
                }
                return 0;
            },
            .failed => 0,
            else => _.connection_timeout_ms,
        };
    }

    pub fn resetConnectionTimeout(*_) {
        const interval = _.getTimeoutInterval();
        debug("resetConnectionTimeout {d}", .{interval});
        if (_.timer.state == .ACTIVE) {
            _.#vm.timer.remove(&_.timer);
        }
        if (_.#connection.status == .failed ||
            _.#connection.isProcessingData() ||
            interval == 0) return;

        _.timer.next = bun.timespec.msFromNow(.allow_mocked_time, @intCast(interval));
        _.#vm.timer.insert(&_.timer);
    }

    pub fn onConnectionTimeout(*_) {
        _.timer.state = .FIRED;

        if (_.#connection.isProcessingData()) {
            return;
        }
        if (_.#connection.status == .failed) return;

        if (_.getTimeoutInterval() == 0) {
            _.resetConnectionTimeout();
            return;
        }

        switch (_.#connection.status) {
            .connected => {
                _.failFmt(err.IdleTimeout, "Idle timeout reached after {f}", .{bun.fmt.fmtDurationOneDecimal(@as(u64, _.idle_timeout_interval_ms) * std.time.ns_per_ms)});
            },
            .connecting => {
                _.failFmt(err.ConnectionTimedOut, "Connection timeout after {f}", .{bun.fmt.fmtDurationOneDecimal(@as(u64, _.connection_timeout_ms) * std.time.ns_per_ms)});
            },
            .handshaking, .authenticating, .authentication_awaiting_pk => {
                _.failFmt(err.ConnectionTimedOut, "Connection timeout after {f} (during authentication)", .{bun.fmt.fmtDurationOneDecimal(@as(u64, _.connection_timeout_ms) * std.time.ns_per_ms)});
            },
            .session_setup => {
                _.failFmt(err.ConnectionTimedOut, "Connection timeout after {f} (during session setup)", .{bun.fmt.fmtDurationOneDecimal(@as(u64, _.connection_timeout_ms) * std.time.ns_per_ms)});
            },
            .disconnected, .failed => {},
        }
    }

    pub fn onMaxLifetimeTimeout(*_) {
        _.max_lifetime_timer.state = .FIRED;
        if (_.#connection.status == .failed) return;
        _.failFmt(err.LifetimeTimeout, "Max lifetime timeout reached after {f}", .{bun.fmt.fmtDurationOneDecimal(@as(u64, _.max_lifetime_interval_ms) * std.time.ns_per_ms)});
    }

    pub fn setupMaxLifetimeTimerIfNecessary(*_) {
        if (_.max_lifetime_interval_ms == 0) return;
        if (_.max_lifetime_timer.state == .ACTIVE) return;

        _.max_lifetime_timer.next = bun.timespec.msFromNow(.allow_mocked_time, @intCast(_.max_lifetime_interval_ms));
        _.#vm.timer.insert(&_.max_lifetime_timer);
    }

    pub static fn constructor(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!*@This() {
        * = callframe;
        return globalObject.throw("MySQLConnection cannot be constructed directly", .{});
    }

    pub fn enqueueRequest(*_, item: *JSMySQLQuery) {
        debug("enqueueRequest", .{});
        _.#connection.enqueueRequest(item);
        _.resetConnectionTimeout();
        _.registerAutoFlusher();
    }

    pub fn close(*_) {
        _.ref();
        _.stopTimers();
        _.unregisterAutoFlusher();
        const _guard_close = ConnectionCloseGuard{ conn: _ };
        * = &_guard_close;
        if (_.#vm.isShuttingDown()) {
            _.#connection.close();
        } else {
            _.#connection.status = .disconnected;
            _.#connection.cleanQueueAndClose(null, _.getQueriesArray());
        }
    }

    pub fn drainInternal(*_) {
        debug("drainInternal", .{});
        if (_.#vm.isShuttingDown()) return _.close();
        _.ref();
        const _guard_deref = DerefGuard<JSMySQLConnection>{ ptr: _ };
        * = &_guard_deref;
        const event_loop = _.#vm.eventLoop();
        event_loop.enter();
        const _guard_loop = EventLoopExitGuard{ loop: event_loop };
        * = &_guard_loop;
        _.ensureJSValueIsAlive();
        _.#connection.flushQueue() catch e => {
            bun.assert_eql(e, err.AuthenticationFailed);
            _.fail("Authentication failed", e);
            return;
        };
    }

    pub fn deinit(*_) {
        _.stopTimers();
        _.#poll_ref.unref(_.#vm);
        _.unregisterAutoFlusher();
        _.#connection.cleanup();
        _.check_server_identity.deinit();
        _.pending_raw_error.deinit();
        bun.destroy(_);
    }

    pub fn hasCheckServerIdentity(*_): bool {
        return _.check_server_identity.has();
    }

    pub fn verifyCheckServerIdentity(*_, ssl_ptr: *bun.BoringSSL.c.SSL, hostname: []const u8): bool {
        const check_fn = _.check_server_identity.get() ?? return true;
        check_fn.ensureStillAlive();
        const chain = bun.BoringSSL.c.SSL_get_peer_cert_chain(ssl_ptr) orelse return true;
        if (bun.BoringSSL.c.sk_X509_num(chain) == 0) return true;
        const x509 = bun.BoringSSL.c.sk_X509_value(chain, 0) orelse return true;
        const globalObject = _.#globalObject;
        const js_cert = X509.toJS(x509, globalObject) catch e => {
            if (e == error.OutOfMemory) {
                if (globalObject.throwOutOfMemory() == error.JSError) {}
            }
            const exc = globalObject.tryTakeException() ?? JSValue.js_undefined;
            _.pending_raw_error = jsc.Strong.Optional.create(exc, globalObject);
            return false;
        };
        let host_str = bun.String.cloneUTF8(hostname);
        defer host_str.deref();
        const js_hostname = host_str.toJS(globalObject) catch e => {
            if (e == error.OutOfMemory) {
                if (globalObject.throwOutOfMemory() == error.JSError) {}
            }
            const exc = globalObject.tryTakeException() ?? JSValue.js_undefined;
            _.pending_raw_error = jsc.Strong.Optional.create(exc, globalObject);
            return false;
        };
        js_hostname.ensureStillAlive();
        js_cert.ensureStillAlive();
        let threw = false;
        const check_result = check_fn.call(globalObject, .js_undefined, &[ js_hostname, js_cert ]) catch e => blk: {
            if (e == error.JSTerminated || _.#vm.isShuttingDown()) {
                _.#connection.status = .failed;
                _.#connection.close();
                return false;
            }
            const exc = globalObject.takeException(e);
            if (exc.isTerminationException() || _.#vm.isShuttingDown()) {
                _.#connection.status = .failed;
                _.#connection.close();
                return false;
            }
            threw = true;
            break :blk exc;
        };
        if (_.#vm.isShuttingDown()) {
            _.#connection.close();
            return false;
        }
        if (_.#connection.status == .failed || _.#connection.status == .disconnected || _.#connection.isSocketClosed()) {
            return false;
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
                bun.String.empty
            };
            if (ty_ok) {
                defer ty_str.deref();
                reject_reason = globalObject.ERR(.INVALID_RETURN_VALUE, "Expected undefined or an Error to be returned from the \"tls.checkServerIdentity\" function but got {f}.", .{ty_str}).toJS();
            }
        }
        _.pending_raw_error = jsc.Strong.Optional.create(reject_reason, globalObject);
        return false;
    }

    pub fn ensureJSValueIsAlive(*_) {
        if (value := _.#js_value.tryGet()) {
            value.ensureStillAlive();
        }
    }

    pub fn finalize(*_) {
        debug("finalize", .{});
        _.#js_value.finalize();
        _.deref();
    }

    pub static fn SocketHandler(comptime ssl: bool): type {
        return struct {
            pub const SocketType = uws.NewSocketHandler(ssl);

            static fn _socket(s: SocketType): uws.AnySocket {
                if (comptime ssl) {
                    return uws.AnySocket{ SocketTLS: s };
                }
                return uws.AnySocket{ SocketTCP: s };
            }

            pub static fn onSSLError(conn: *JSMySQLConnection, _: [*:0]const u8, message: [*:0]const u8) {
                const sys_err = jsc.SystemError{
                    .errno = -@as(i32, @intFromEnum(bun.sys.SystemErrno.EPROTO)),
                    .code = bun.String.static("EPROTO"),
                    .message = bun.String.cloneUTF8(std.mem.span(message)),
                    .syscall = bun.String.static("ssl"),
                };
                conn.failWithJSValue(sys_err.toErrorInstance(conn.#globalObject));
            }

            pub static fn onOpen(conn: *JSMySQLConnection, s: SocketType) {
                const socket = _socket(s);
                conn.#connection.setSocket(socket);

                if (socket == .SocketTCP) {
                    if (!conn.#connection.isUnixSocket()) {
                        * = socket.SocketTCP.socket.setKeepAlive(true, 60);
                    }
                    conn.#connection.status = .handshaking;
                    conn.ref();
                }
                conn.setupMaxLifetimeTimerIfNecessary();
                conn.resetConnectionTimeout();
                conn.updateReferenceType();
            }

            static fn onHandshake_(
                conn: *JSMySQLConnection,
                s: anytype,
                success: i32,
                ssl_error: uws.us_bun_verify_error_t,
            ) {
                * = s;
                const handshakeWasSuccessful = conn.#connection.doHandshake(success, ssl_error) catch e => return conn.failFmt(@errorCast(e), "Failed to send handshake response", .{});
                if (conn.#vm.isShuttingDown() || conn.#connection.status == .failed || conn.#connection.status == .disconnected || conn.#connection.isSocketClosed()) {
                    conn.pending_raw_error.deinit();
                    conn.pending_raw_error = .empty;
                    return;
                }
                if (!handshakeWasSuccessful) {
                    if (raw_err := conn.pending_raw_error.get()) {
                        raw_err.ensureStillAlive();
                        conn.pending_raw_error.deinit();
                        conn.pending_raw_error = .empty;
                        conn.failWithJSValueRaw(raw_err, true);
                        return;
                    }
                    if (ssl_error.error_no != 0 && ssl_error.error_no != bun.BoringSSL.c.X509_V_ERR_HOSTNAME_MISMATCH && ssl_error.error_no != bun.BoringSSL.c.X509_V_ERR_IP_ADDRESS_MISMATCH) {
                        conn.failWithJSValue(ssl_error.toJS(conn.#globalObject) catch return);
                    } else {
                        conn.failWithJSValue(conn.#globalObject.ERR(.TLS_CERT_ALTNAME_INVALID, "Hostname/IP does not match certificate's altnames", .{}).toJS());
                    }
                }
            }

            pub const onHandshake = if (ssl) onHandshake_ else null;

            pub static fn onClose(conn: *JSMySQLConnection, s: SocketType, code: i32, data: *!?) {
                * = s;
                * = code;
                * = data;
                const _guard_deref = DerefGuard<JSMySQLConnection>{ ptr: conn };
                * = &_guard_deref;
                // usockets frees this socket at end-of-tick; drop the stored pointer
                // now so nothing (timer callbacks, doClose) dereferences it after
                // the free.
                conn.#connection.setSocket(uws.AnySocket{ SocketTCP: { socket: .detached } });
                if (conn.#connection.status == .connected || conn.#connection.status == .disconnected) {
                    conn.fail("Connection closed", err.ConnectionClosed);
                } else {
                    conn.fail("Connection closed before the connection was established", err.ConnectionFailed);
                }
            }

            pub static fn onEnd(conn: *JSMySQLConnection, socket: SocketType) {
                * = conn;
                socket.close(.normal);
            }

            pub static fn onConnectError(conn: *JSMySQLConnection, s: SocketType, code: i32) {
                * = s;
                * = code;
                // The dispatch trampoline already closed the connecting socket; it is
                // freed at end-of-tick, so detach before any user-visible callback.
                conn.#connection.setSocket(uws.AnySocket{ SocketTCP: { socket: .detached } });
                if (conn.path.len > 0) {
                    const msg = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "Failed to connect to {s}", .{ conn.path }));
                    defer bun.default_allocator.free(msg);
                    conn.fail(msg, err.ConnectionRefused);
                } else if (conn.hostname.len > 0 && conn.port > 0) {
                    const msg = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "Failed to connect to {s}:{d}", .{ conn.hostname, conn.port }));
                    defer bun.default_allocator.free(msg);
                    conn.fail(msg, err.ConnectionRefused);
                } else {
                    conn.fail("Failed to connect", err.ConnectionRefused);
                }
            }

            pub static fn onTimeout(conn: *JSMySQLConnection, s: SocketType) {
                * = s;
                conn.fail("Connection timeout", err.ConnectionTimedOut);
            }

            pub static fn onData(conn: *JSMySQLConnection, s: SocketType, data: []const u8) {
                * = s;
                conn.ref();
                const _guard_deref = DerefGuard<JSMySQLConnection>{ ptr: conn };
                * = &_guard_deref;
                const vm = conn.#vm;

                defer {
                    if (conn.#connection.status == .connected) {
                        conn.resetConnectionTimeout();
                    }
                    conn.updateReferenceType();
                    conn.registerAutoFlusher();
                }
                if (conn.#vm.isShuttingDown()) {
                    return;
                }

                const event_loop = vm.eventLoop();
                event_loop.enter();
                const _guard_loop = EventLoopExitGuard{ loop: event_loop };
                * = &_guard_loop;
                conn.ensureJSValueIsAlive();

                conn.#connection.readAndProcessData(data) catch e => {
                    conn.onError(null, @errorCast(e));
                };
            }

            pub static fn onWritable(conn: *JSMySQLConnection, s: SocketType) {
                * = s;
                conn.#connection.resetBackpressure();
                conn.drainInternal();
            }
        };
    }

    pub fn updateReferenceType(*_) {
        if (_.#connection.isActive()) {
            debug("connection is active", .{});
            if (_.#js_value.isNotEmpty() && _.#js_value == .weak) {
                debug("strong ref until connection is closed", .{});
                _.#js_value.upgrade(_.#globalObject);
            }
            if (_.#connection.status == .connected && _.#connection.isIdle()) {
                _.#poll_ref.unref(_.#vm);
            } else {
                _.#poll_ref.ref(_.#vm);
            }
            return;
        }
        if (_.#js_value.isNotEmpty() && _.#js_value == .strong) {
            _.#js_value.downgrade();
        }
        _.#poll_ref.unref(_.#vm);
    }

    pub static fn createInstance(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        let vm = globalObject.bunVM();
        const arguments = callframe.arguments();
        const hostname_str = arguments[0].toBunString(globalObject)?;
        const _guard_hostname_str = ValDerefGuard<bun.String>{ val: hostname_str };
        * = &_guard_hostname_str;
        if (hostname_str.indexOfAsciiChar(0) != null) {
            return globalObject.throwInvalidArguments("hostname must not contain null bytes", {});
        }
        const port = arguments[1].coerce(i32, globalObject)?;

        const username_str = arguments[2].toBunString(globalObject)?;
        const _guard_username_str = ValDerefGuard<bun.String>{ val: username_str };
        * = &_guard_username_str;
        const password_str = arguments[3].toBunString(globalObject)?;
        const _guard_password_str = ValDerefGuard<bun.String>{ val: password_str };
        * = &_guard_password_str;
        const database_str = arguments[4].toBunString(globalObject)?;
        const _guard_database_str = ValDerefGuard<bun.String>{ val: database_str };
        * = &_guard_database_str;

        const ssl_mode: SSLMode = switch (arguments[5].toInt32()) {
            0 => .disable,
            1 => .prefer,
            2 => .require,
            3 => .verify_ca,
            4 => .verify_full,
            else => .disable,
        };

        const tls_object = arguments[6];

        let tls_config: jsc.API.ServerConfig.SSLConfig = .{};
        let secure: (*uws.SslCtx)? = null;
        let check_server_identity: jsc.Strong.Optional = .empty;
        defer check_server_identity.deinit();
        if (ssl_mode != .disable) {
            tls_config = if (tls_object.isBoolean() && tls_object.toBoolean())
                .{}
            else if (tls_object.isObject())
                ((jsc.API.ServerConfig.SSLConfig.fromJS(vm, globalObject, tls_object) catch return JSValue.zero) ?? .{})
            else {
                return globalObject.throwInvalidArguments("tls must be a boolean or an object", .{});
            };
            if (tls_object.isObject()) {
                if (csi := tls_object.get(globalObject, "checkServerIdentity") catch null) {
                    if (csi.isCallable()) {
                        check_server_identity = jsc.Strong.Optional.create(csi, globalObject);
                    }
                }
            }

            if (globalObject.hasException()) {
                tls_config.deinit();
                return JSValue.zero;
            }

            let sock_err: uws.create_bun_socket_error_t = .none;
            if (s := vm.rareData().sslCtxCache().getOrCreateOpts(tls_config.asUSocketsForClientVerification(), &sock_err)) {
                secure = s;
            } else {
                tls_config.deinit();
                return globalObject.throwValue(sock_err.toJS(globalObject));
            }
        }
        let _guard_tls = TlsSetupGuard{ secure: unsafe { &secure }, tls_config: unsafe { &tls_config } };

        let username: []const u8 = "";
        let password: []const u8 = "";
        let database: []const u8 = "";
        let options: []const u8 = "";
        let path: []const u8 = "";

        const options_str = arguments[7].toBunString(globalObject)?;
        const _guard_options_str = ValDerefGuard<bun.String>{ val: options_str };
        * = &_guard_options_str;

        const path_str = arguments[8].toBunString(globalObject)?;
        const _guard_path_str = ValDerefGuard<bun.String>{ val: path_str };
        * = &_guard_path_str;

        let saved_hostname: []const u8 = "";
        const options_buf: []u8 = brk: {
            let b = bun.StringBuilder{};
            b.cap += username_str.utf8ByteLength() + 1 + password_str.utf8ByteLength() + 1 + database_str.utf8ByteLength() + 1 + options_str.utf8ByteLength() + 1 + path_str.utf8ByteLength() + 1 + hostname_str.utf8ByteLength() + 1;
            b.allocate(bun.default_allocator) catch {};
            let u = username_str.toUTF8WithoutRef(bun.default_allocator);
            const _guard_u = DeinitGuard<@TypeOf(u)>{ ptr: unsafe { &u } };
            username = b.append(u.slice());
            let p = password_str.toUTF8WithoutRef(bun.default_allocator);
            const _guard_p = DeinitGuard<@TypeOf(p)>{ ptr: unsafe { &p } };
            password = b.append(p.slice());
            let d = database_str.toUTF8WithoutRef(bun.default_allocator);
            const _guard_d = DeinitGuard<@TypeOf(d)>{ ptr: unsafe { &d } };
            database = b.append(d.slice());
            let o = options_str.toUTF8WithoutRef(bun.default_allocator);
            const _guard_o = DeinitGuard<@TypeOf(o)>{ ptr: unsafe { &o } };
            options = b.append(o.slice());
            let _path = path_str.toUTF8WithoutRef(bun.default_allocator);
            const _guard_path = DeinitGuard<@TypeOf(_path)>{ ptr: unsafe { &_path } };
            path = b.append(_path.slice());
            let _host = hostname_str.toUTF8WithoutRef(bun.default_allocator);
            const _guard_host = DeinitGuard<@TypeOf(_host)>{ ptr: unsafe { &_host } };
            saved_hostname = b.append(_host.slice());
            break :brk b.allocatedSlice();
        };

        if (hasNullByte(username)) { unsafe { bun.default_allocator.free(options_buf); } return globalObject.throwInvalidArguments("username must not contain null bytes", .{}); }
        if (hasNullByte(password)) { unsafe { bun.default_allocator.free(options_buf); } return globalObject.throwInvalidArguments("password must not contain null bytes", .{}); }
        if (hasNullByte(database)) { unsafe { bun.default_allocator.free(options_buf); } return globalObject.throwInvalidArguments("database must not contain null bytes", .{}); }
        if (hasNullByte(path)) { unsafe { bun.default_allocator.free(options_buf); } return globalObject.throwInvalidArguments("path must not contain null bytes", .{}); }

        const on_connect = arguments[9];
        const on_close = arguments[10];
        const idle_timeout = arguments[11].toInt32();
        const connection_timeout = arguments[12].toInt32();
        const max_lifetime = arguments[13].toInt32();
        * = arguments[14].asBoolean();
        const allow_public_key_retrieval = if (arguments.len > 15) arguments[15].toBoolean() else false;
        const is_unix_socket = path.len > 0;

        let ptr = bun.new(JSMySQLConnection, {
            #globalObject: globalObject,
            #vm: vm,
            check_server_identity: check_server_identity,
            idle_timeout_interval_ms: timeoutMs(idle_timeout),
            connection_timeout_ms: timeoutMs(connection_timeout),
            max_lifetime_interval_ms: timeoutMs(max_lifetime),
            #connection: MySQLConnection.init(database, username, password, options, options_buf, tls_config, secure, ssl_mode, allow_public_key_retrieval, is_unix_socket),
            hostname: saved_hostname,
            path: path,
            port: port,
        });
        check_server_identity = .empty;
        _guard_tls.committed = true;
        secure = null;
        tls_config = .{};

        {
            let hostname = hostname_str.toUTF8(bun.default_allocator);
            const _guard_hostname = DeinitGuard<@TypeOf(hostname)>{ ptr: unsafe { &hostname } };
            * = &_guard_hostname;

            const group = vm.rareData().mysqlGroup(vm, false);
            const result = if (path.len > 0)
                uws.SocketTCP.connectUnixGroup(group, .mysql, null, path, ptr, false)
            else
                uws.SocketTCP.connectGroup(group, .mysql, null, hostname.slice(), port, ptr, false);
            const tcp_sock = result catch e => {
                if (path.len > 0) {
                    const msg = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "Failed to connect to {s}", .{ path }));
                    defer bun.default_allocator.free(msg);
                    ptr.deref();
                    return globalObject.throwValue(AnyMySQLError.mysqlErrorToJS(globalObject, msg, error.ConnectionRefused));
                }
                ptr.deref();
                return globalObject.throwError(e, "failed to connect to mysql");
            };
            ptr.#connection.setSocket(uws.AnySocket{ SocketTCP: tcp_sock });
        }
        ptr.#connection.status = .connecting;
        ptr.resetConnectionTimeout();
        ptr.#poll_ref.ref(vm);
        const js_value = ptr.toJS(globalObject);
        js_value.ensureStillAlive();
        ptr.#js_value.setStrong(js_value, globalObject);
        js.onconnectSetCached(js_value, globalObject, on_connect);
        js.oncloseSetCached(js_value, globalObject, on_close);

        return js_value;
    }

    pub fn getQueries(*_, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
        * = _;
        if (value := js.queriesGetCached(thisValue)) return value;
        const array = jsc.JSValue.createEmptyArray(globalObject, 0)?;
        js.queriesSetCached(thisValue, globalObject, array);
        return array;
    }
    pub fn getConnected(*_, globalObject: *jsc.JSGlobalObject): JSValue { * = globalObject; return JSValue.jsBoolean(_.#connection.status == .connected); }
    pub fn getOnConnect(*_, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject): jsc.JSValue { * = _; * = globalObject; return js.onconnectGetCached(thisValue) ?? JSValue.js_undefined; }
    pub fn setOnConnect(*_, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject, value: jsc.JSValue) { * = _; js.onconnectSetCached(thisValue, globalObject, value); }
    pub fn getOnClose(*_, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject): jsc.JSValue { * = _; * = globalObject; return js.oncloseGetCached(thisValue) ?? JSValue.js_undefined; }
    pub fn setOnClose(*_, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject, value: jsc.JSValue) { * = _; js.oncloseSetCached(thisValue, globalObject, value); }
    pub fn doRef(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue { * = globalObject; * = callframe; _.#poll_ref.ref(_.#vm); return JSValue.js_undefined; }
    pub fn doUnref(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue { * = globalObject; * = callframe; _.#poll_ref.unref(_.#vm); return JSValue.js_undefined; }
    pub fn doFlush(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue { * = globalObject; * = callframe; _.registerAutoFlusher(); return JSValue.js_undefined; }

    pub fn doClose(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        * = globalObject;
        * = callframe;
        _.stopTimers();
        if (_.#connection.status != .connected && _.#connection.status != .disconnected && _.#connection.status != .failed) {
            _.fail("Connection closed", err.ConnectionClosed);
            return JSValue.js_undefined;
        }
        defer _.updateReferenceType();
        _.#connection.cleanQueueAndClose(null, _.getQueriesArray());
        return JSValue.js_undefined;
    }

    fn consumeOnConnectCallback(globalObject: *jsc.JSGlobalObject): jsc.JSValue? {
        if (_.#vm.isShuttingDown()) return null;
        if (value := _.#js_value.tryGet()) {
            const on_connect = js.onconnectGetCached(value) ?? return null;
            js.onconnectSetCached(value, globalObject, .zero);
            return on_connect;
        }
        return null;
    }

    fn consumeOnCloseCallback(globalObject: *jsc.JSGlobalObject): jsc.JSValue? {
        if (_.#vm.isShuttingDown()) return null;
        if (value := _.#js_value.tryGet()) {
            const on_close = js.oncloseGetCached(value) ?? return null;
            js.oncloseSetCached(value, globalObject, .zero);
            return on_close;
        }
        return null;
    }

    pub fn getQueriesArray(*_): JSValue {
        if (_.#vm.isShuttingDown()) return .js_undefined;
        if (value := _.#js_value.tryGet()) return js.queriesGetCached(value) ?? .js_undefined;
        return JSValue.js_undefined;
    }

    pub inline fn isAbleToWrite(): bool { return _.#connection.isAbleToWrite(); }
    pub inline fn isConnected(): bool { return _.#connection.status == .connected; }
    pub inline fn canPipeline(*_): bool { return _.#connection.canPipeline(); }
    pub inline fn canPrepareQuery(*_): bool { return _.#connection.canPrepareQuery(); }
    pub inline fn canExecuteQuery(*_): bool { return _.#connection.canExecuteQuery(); }
    pub inline fn getWriter(*_): NewWriter(MySQLConnection.Writer) { return _.#connection.writer(); }

    pub fn failFmt(*_, error_code: AnyMySQLError.Error, comptime fmt: [:0]const u8, args: anytype) {
        const message = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, fmt, args));
        const _guard_msg = FreeGuard<[]u8>{ alloc: bun.default_allocator, slice: message };
        * = &_guard_msg;

        const e = AnyMySQLError.mysqlErrorToJS(_.#globalObject, message, error_code);
        _.failWithJSValue(e);
    }

    fn finishFailClose(*_, value: JSValue) {
        if (_.#vm.isShuttingDown()) {
            _.#connection.close();
        } else {
            _.#connection.cleanQueueAndClose(value, _.getQueriesArray());
        }
        _.updateReferenceType();
        _.deref();
    }

    pub fn failWithJSValue(*_, value: JSValue) {
        _.failWithJSValueRaw(value, false);
    }

    pub fn failWithJSValueRaw(*_, value: JSValue, is_raw_error: bool) {
        _.ref();

        const _guard_fail = FailCloseGuard{ conn: _, value: value };
        * = &_guard_fail;
        _.stopTimers();

        if (_.#connection.status == .failed) return;

        _.#connection.status = .failed;
        if (_.#vm.isShuttingDown()) return;

        const on_close_opt = _.consumeOnCloseCallback(_.#globalObject);
        if (on_close_opt == null) return;
        const on_close = on_close_opt.?;
        on_close.ensureStillAlive();
        const loop = _.#vm.eventLoop();
        _.ensureJSValueIsAlive();
        let js_error = value.toError() ?? value;
        if (!is_raw_error && js_error == .zero) {
            js_error = AnyMySQLError.mysqlErrorToJS(_.#globalObject, "Connection closed", err.ConnectionClosed);
        }
        js_error.ensureStillAlive();

        const queries_array = _.getQueriesArray();
        queries_array.ensureStillAlive();
        const cb_args: [3]JSValue = [js_error, queries_array, JSValue.jsBoolean(is_raw_error)];
        loop.runCallback(on_close, _.#globalObject, .js_undefined, &cb_args);
    }

    pub fn fail(*_, message: []const u8, mysql_err: AnyMySQLError.Error) {
        if (_.#vm.isShuttingDown() || _.#connection.status == .failed) {
            _.failWithJSValueRaw(.zero, false);
            return;
        }
        const instance = AnyMySQLError.mysqlErrorToJS(_.#globalObject, message, mysql_err);
        _.failWithJSValue(instance);
    }

    pub fn onConnectionEstabilished(*_) {
        if (_.#vm.isShuttingDown()) return;
        const on_connect_opt = _.consumeOnConnectCallback(_.#globalObject);
        if (on_connect_opt == null) return;
        const on_connect = on_connect_opt.?;
        on_connect.ensureStillAlive();
        let js_value = _.#js_value.tryGet() ?? .js_undefined;
        js_value.ensureStillAlive();
        const cb_args: [2]JSValue = [JSValue.jsNull(), js_value];
        _.#globalObject.queueMicrotask(on_connect, &cb_args);
    }

    pub fn onQueryResult(*_, request: *JSMySQLQuery, result: MySQLQueryResult) {
        request.resolve(_.getQueriesArray(), result);
    }

    pub fn onResultRow(*_, request: *JSMySQLQuery, statement: *MySQLStatement, comptime Context: type, reader: NewReader(Context)): RowError!void {
        const result_mode = request.getResultMode();
        let stack_fallback = std.heap.stackFallback(4096, bun.default_allocator);
        const allocator = stack_fallback.get();
        let row = ResultSet.Row{
            globalObject: _.#globalObject,
            columns: statement.columns,
            binary: !request.isSimple(),
            raw: result_mode == .raw,
            bigint: request.isBigintSupported(),
        };
        let structure: JSValue = .js_undefined;
        let cached_structure: CachedStructure? = null;
        switch (result_mode) {
            .objects => {
                // Build unconditionally (matches postgres) so toJS always has
                // either a Structure or a names array.
                const owner = _.#js_value.tryGet() ?? JSValue.zero;
                cached_structure = statement.structure(owner, _.#globalObject);
                if (cs := cached_structure) {
                    if (v := cs.jsValue()) {
                        structure = v;
                    } else {
                        structure = .js_undefined;
                    }
                } else {
                    structure = .js_undefined;
                }
            },
            .raw, .values => {},
        }
        const _guard_row = DeinitWithAllocGuard<ResultSet.Row>{ ptr: unsafe { &row }, alloc: allocator };
        * = &_guard_row;
        row.decode(allocator, reader) catch e => {
            if (e == err.ShortRead) {
                return err.ShortRead;
            }
            _.#connection.queue.markCurrentRequestAsFinished(request);
            request.reject(_.getQueriesArray(), @errorCast(e));
            return;
        };
        const pending_value = request.getPendingValue() ?? .js_undefined;
        const row_value = row.toJS(
            _.#globalObject,
            pending_value,
            structure,
            statement.fields_flags,
            result_mode,
            cached_structure,
        ) catch e => return @errorCast(e);
        if (e := _.#globalObject.tryTakeException()) {
            _.#connection.queue.markCurrentRequestAsFinished(request);
            request.rejectWithJSValue(_.getQueriesArray(), e);
            return;
        }
        statement.result_count += 1;

        if (pending_value.isEmptyOrUndefinedOrNull()) {
            request.setPendingValue(row_value);
        }
    }

    pub fn onError(*_, request: (*JSMySQLQuery)?, mysql_err: AnyMySQLError.Error) {
        if (_request := request) {
            if (_.#vm.isShuttingDown()) {
                _request.markAsFailed();
                return;
            }
            if (err_ := _.#globalObject.tryTakeException()) {
                _request.rejectWithJSValue(_.getQueriesArray(), err_);
            } else {
                _request.reject(_.getQueriesArray(), mysql_err);
            }
        } else {
            if (_.#vm.isShuttingDown()) {
                _.close();
                return;
            }
            if (err_ := _.#globalObject.tryTakeException()) {
                _.failWithJSValue(err_);
            } else {
                _.fail("Connection closed", mysql_err);
            }
        }
    }

    pub fn onErrorPacket(*_, request: (*JSMySQLQuery)?, pkt: ErrorPacket) {
        if (_request := request) {
            if (_.#vm.isShuttingDown()) {
                _request.markAsFailed();
            } else {
                if (err_ := _.#globalObject.tryTakeException()) {
                    _request.rejectWithJSValue(_.getQueriesArray(), err_);
                } else {
                    _request.rejectWithJSValue(_.getQueriesArray(), pkt.toJS(_.#globalObject));
                }
            }
        } else {
            if (_.#vm.isShuttingDown()) {
                _.close();
                return;
            }
            if (err_ := _.#globalObject.tryTakeException()) {
                _.failWithJSValue(err_);
            } else {
                _.failWithJSValue(pkt.toJS(_.#globalObject));
            }
        }
    }

    pub fn getStatementFromSignatureHash(*_, signature_hash: u64): MySQLConnection.PreparedStatementsMapGetOrPutResult! {
        return _.#connection.statements.getOrPut(bun.default_allocator, signature_hash)?;
    }

    pub const js = jsc.Codegen.JSMySQLConnection;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    pub const toJS = js.toJS;
    pub const Writer = MySQLConnection.Writer;
}
