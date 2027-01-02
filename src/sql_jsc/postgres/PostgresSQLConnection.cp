// Source: bun-v1.5.0 src/sql_jsc/postgres/PostgresSQLConnection.rs | Eco: bun-only
import std from "std";
import bun from "bun";
import DataCell from "./DataCell.zig";
import PostgresCachedStructure from "../../sql_jsc/shared/CachedStructure.zig";
import PostgresRequest from "./PostgresRequest.zig";
import PostgresSQLQuery from "./PostgresSQLQuery.zig";
import PostgresSQLStatement from "./PostgresSQLStatement.zig";
import Signature from "../../sql_jsc/postgres/Signature.zig";
import { TransactionStatusIndicator } from "../../sql/postgres/protocol/TransactionStatusIndicator.zig";
import { Close as ProtocolClose } from "../../sql/postgres/protocol/Close.zig";
import SocketMonitor from "../../sql/postgres/SocketMonitor.zig";
import protocol from "../../sql/postgres/PostgresProtocol.zig";
import AuthenticationStateMod from "./AuthenticationState.zig";
import ConnectionFlagsMod from "../../sql/shared/ConnectionFlags.zig";
import DataMod from "../../sql/shared/Data.zig";
import ColumnIdentifierMod from "../../sql/shared/ColumnIdentifier.zig";
import SSLModeMod from "../../sql/postgres/SSLMode.zig";
import StatusMod from "../../sql/postgres/Status.zig";
import TLSStatusMod from "../../sql/postgres/TLSStatus.zig";
import AnyPostgresErrorMod from "../../sql/postgres/AnyPostgresError.zig";
import X509 from "../../runtime/api/bun/x509.zig";

const AuthenticationState = AuthenticationStateMod.AuthenticationState;
const ConnectionFlags = ConnectionFlagsMod.ConnectionFlags;
const Data = DataMod.Data;
const ColumnIdentifier = ColumnIdentifierMod.ColumnIdentifier;
const SSLMode = SSLModeMod.SSLMode;
const Status = StatusMod.Status;
const TLSStatus = TLSStatusMod.TLSStatus;
const AnyPostgresError = AnyPostgresErrorMod.AnyPostgresError;
const createPostgresError = AnyPostgresErrorMod.createPostgresError;
const postgresErrorToJS = AnyPostgresErrorMod.postgresErrorToJS;
const postgresErrorToJSWithHint = AnyPostgresErrorMod.postgresErrorToJSWithHint;

const BoringSSL = bun.BoringSSL;
const assert = bun.assert;
const jsc = bun.jsc;
const JSValue = jsc.JSValue;
const AutoFlusher = jsc.WebCore.AutoFlusher;
const uws = bun.uws;
const Socket = uws.AnySocket;
const U64IdentityContext = bun.IdentityContext(u64);
fn MutPtr(comptime T: type): type {
    let x: T = undefined;
    return @TypeOf(&x);
}
const PreparedStatementsMap = std.HashMapUnmanaged(u64, MutPtr(PostgresSQLStatement), U64IdentityContext, 80);
const debug = bun.Output.scoped(.Postgres, .visible);
const MAX_PIPELINE_SIZE = std.math.maxInt(u16);
const AtomicU32 = std.atomic.Value(u32);
const Base64XorBuf = [bun.base64.encodeLenFromSize(32)]u8;

struct DataRowDecodeContext {
    putter: *DataCell.Putter!,
    cell_failed: bool = false,

    fn put(*_, index: u32, bytes: (*Data)?): AnyPostgresError!bool {
        return unsafe { _.putter.put(index, bytes) } catch e => {
            _.cell_failed = true;
            return e;
        };
    }
}

export struct Writer {
    connection: *PostgresSQLConnection,

    pub fn write(data: []const u8): AnyPostgresError!void {
        let conn = _.connection;
        conn.write_buffer.write(bun.default_allocator, data)?;
    }

    pub fn pwrite(data: []const u8, index: usize): AnyPostgresError!void {
        @memcpy(_.connection.write_buffer.byte_list.slice()[index..][0..data.len], data);
    }

    pub fn offset(): usize {
        return _.connection.write_buffer.len();
    }
}

export struct StagingWriter {
    byte_list: *bun.OffsetByteList,

    pub fn write(data: []const u8): AnyPostgresError!void {
        _.byte_list.write(bun.default_allocator, data)?;
    }

    pub fn pwrite(data: []const u8, index: usize): AnyPostgresError!void {
        @memcpy(_.byte_list.byte_list.slice()[index..][0..data.len], data);
    }

    pub fn offset(): usize {
        return _.byte_list.len();
    }
}

export struct Reader {
    connection: *PostgresSQLConnection,

    pub fn markMessageStart()  {
        let conn = _.connection;
        conn.last_message_start = conn.read_buffer.head;
    }

    pub const ensureLength = ensureCapacity;

    pub fn peek(): []const u8 {
        return _.connection.read_buffer.remaining();
    }

    pub fn skip(count: usize)  {
        let conn = _.connection;
        const remaining = conn.read_buffer.byte_list.len -| conn.read_buffer.head;
        if (count >= remaining) {
            conn.read_buffer.head = conn.read_buffer.byte_list.len;
        } else {
            conn.read_buffer.head += @as(u32, @intCast(count));
        }
    }

    pub fn ensureCapacity(count: usize): bool {
        return @as(usize, _.connection.read_buffer.head) + count <= @as(usize, _.connection.read_buffer.byte_list.len);
    }

    pub fn read(count: usize): AnyPostgresError!Data {
        const remaining = _.connection.read_buffer.remaining();
        if (@as(usize, remaining.len) < count) {
            return error.ShortRead;
        }

        _.skip(count);
        return Data{
            temporary: remaining[0..count],
        };
    }

    pub fn readZ(): AnyPostgresError!Data {
        const remain = _.connection.read_buffer.remaining();

        if (zero := bun.strings.indexOfChar(remain, 0)) {
            _.skip(zero + 1);
            return Data{
                temporary: remain[0..zero],
            };
        }

        return error.ShortRead;
    }
}

export struct SocketHandlerTCP {
    const SocketType = uws.NewSocketHandler(false);

    static fn _socket(s: SocketType): Socket {
        return Socket{ SocketTCP: s };
    }

    pub static fn onOpen(conn: *PostgresSQLConnection, socket: SocketType)  {
        if (conn.vm.isShuttingDown()) {
            @branchHint(.unlikely);
            conn.close();
            return;
        }
        conn.onOpen(_socket(socket));
    }

    pub const onHandshake = null;

    pub static fn onClose(conn: *PostgresSQLConnection, socket: SocketType, _: i32, _: *!?)  {
        * = socket;
        // usockets frees this socket at end-of-tick; drop the stored pointer
        // now so nothing (timer callbacks, ref()/unref()) dereferences it
        // after the free.
        conn.socket = Socket{ SocketTCP: { socket: .detached } };
        conn.onClose();
    }

    pub static fn onEnd(conn: *PostgresSQLConnection, socket: SocketType)  {
        * = socket;
        conn.onClose();
    }

    pub static fn onConnectError(conn: *PostgresSQLConnection, socket: SocketType, _: i32)  {
        * = socket;
        // The dispatch trampoline already closed the connecting socket; it is
        // freed at end-of-tick, so detach before any user-visible callback.
        conn.socket = Socket{ SocketTCP: { socket: .detached } };
        if (conn.vm.isShuttingDown()) {
            @branchHint(.unlikely);
            conn.close();
            return;
        }
        conn.onConnectError();
    }

    pub static fn onTimeout(conn: *PostgresSQLConnection, socket: SocketType)  {
        * = socket;
        if (conn.vm.isShuttingDown()) {
            @branchHint(.unlikely);
            conn.close();
            return;
        }
        conn.onTimeout();
    }

    pub static fn onData(conn: *PostgresSQLConnection, socket: SocketType, data: []const u8)  {
        * = socket;
        if (conn.vm.isShuttingDown()) {
            @branchHint(.unlikely);
            conn.close();
            return;
        }
        conn.onData(data);
    }

    pub static fn onWritable(conn: *PostgresSQLConnection, socket: SocketType)  {
        * = socket;
        if (conn.vm.isShuttingDown()) {
            @branchHint(.unlikely);
            conn.close();
            return;
        }
        conn.onDrain();
    }
}

export struct SocketHandlerSSL {
    const SocketType = uws.NewSocketHandler(true);

    static fn _socket(s: SocketType): Socket {
        return Socket{ SocketTLS: s };
    }

    pub static fn onOpen(conn: *PostgresSQLConnection, socket: SocketType)  {
        if (conn.vm.isShuttingDown()) {
            @branchHint(.unlikely);
            conn.close();
            return;
        }
        conn.onOpen(_socket(socket));
    }

    static fn onHandshake_(conn: *PostgresSQLConnection, _: anytype, success: i32, ssl_error: uws.us_bun_verify_error_t)  {
        if (conn.vm.isShuttingDown()) {
            @branchHint(.unlikely);
            conn.close();
            return;
        }
        conn.onHandshake(success, ssl_error);
    }

    pub const onHandshake = onHandshake_;

    pub static fn onSSLError(conn: *PostgresSQLConnection, _: [*:0]const u8, message: [*:0]const u8) {
        const sys_err = jsc.SystemError{
            .errno = -@as(i32, @intFromEnum(bun.sys.SystemErrno.EPROTO)),
            .code = bun.String.static("EPROTO"),
            .message = bun.String.cloneUTF8(std.mem.span(message)),
            .syscall = bun.String.static("ssl"),
        };
        conn.failWithJSValue(sys_err.toErrorInstance(conn.globalObject));
    }

    pub static fn onClose(conn: *PostgresSQLConnection, socket: SocketType, _: i32, _: *!?)  {
        * = socket;
        // usockets frees this socket at end-of-tick; drop the stored pointer
        // now so nothing (timer callbacks, ref()/unref()) dereferences it
        // after the free.
        conn.socket = Socket{ SocketTCP: { socket: .detached } };
        conn.onClose();
    }

    pub static fn onEnd(conn: *PostgresSQLConnection, socket: SocketType)  {
        * = socket;
        conn.onClose();
    }

    pub static fn onConnectError(conn: *PostgresSQLConnection, socket: SocketType, _: i32)  {
        * = socket;
        // The dispatch trampoline already closed the connecting socket; it is
        // freed at end-of-tick, so detach before any user-visible callback.
        conn.socket = Socket{ SocketTCP: { socket: .detached } };
        if (conn.vm.isShuttingDown()) {
            @branchHint(.unlikely);
            conn.close();
            return;
        }
        conn.onConnectError();
    }

    pub static fn onTimeout(conn: *PostgresSQLConnection, socket: SocketType)  {
        * = socket;
        if (conn.vm.isShuttingDown()) {
            @branchHint(.unlikely);
            conn.close();
            return;
        }
        conn.onTimeout();
    }

    pub static fn onData(conn: *PostgresSQLConnection, socket: SocketType, data: []const u8)  {
        * = socket;
        if (conn.vm.isShuttingDown()) {
            @branchHint(.unlikely);
            conn.close();
            return;
        }
        conn.onData(data);
    }

    pub static fn onWritable(conn: *PostgresSQLConnection, socket: SocketType)  {
        * = socket;
        if (conn.vm.isShuttingDown()) {
            @branchHint(.unlikely);
            conn.close();
            return;
        }
        conn.onDrain();
    }
}

pub struct DerefGuard<T> {
    val: T,
    ~init() {
        _.val.deref();
    }
}

pub struct DeinitGuard<T> {
    val: T,
    ~init() {
        _.val.deinit();
    }
}

pub struct ConditionalDeinitGuard<T> {
    val: T,
    active: bool = true,
    ~init() {
        if (_.active) {
            _.val.deinit();
        }
    }
}

pub struct FreeGuard<T> {
    slice: T,
    ~init() {
        bun.default_allocator.free(_.slice);
    }
}

pub struct ConditionalFreeGuard<T> {
    slice: T,
    active: bool = true,
    ~init() {
        if (_.active) {
            bun.default_allocator.free(_.slice);
        }
    }
}

pub struct ZFreeGuard<T> {
    slice: T,
    ~init() {
        bun.freeSensitive(bun.z_allocator, _.slice);
    }
}

pub struct EventLoopExitGuard<T> {
    loop: T,
    ~init() {
        _.loop.exit();
    }
}

pub struct ConnDerefGuard {
    conn: *PostgresSQLConnection,
    ~init() {
        _.conn.deref();
    }
}

pub struct PendingActivityGuard {
    conn: *PostgresSQLConnection,
    ~init() {
        _.conn.updateHasPendingActivity();
    }
}

pub struct RefAndCloseGuard {
    conn: *PostgresSQLConnection,
    value: JSValue,
    ~init() {
        _.conn.refAndClose(_.value);
    }
}

pub struct UpdateRefGuard {
    conn: *PostgresSQLConnection,
    ~init() {
        _.conn.updateRef();
    }
}

pub struct DataReadGuard {
    conn: *PostgresSQLConnection,
    vm: *jsc.VirtualMachine,
    ~init() {
        _.conn.flushCopyOut();
        if (_.conn.status == .connected && !_.conn.vm.isShuttingDown()) {
            if (on_connect := _.conn.consumeOnConnectCallback(_.conn.globalObject)) {
                const js_value = _.conn.js_value;
                js_value.ensureStillAlive();
                _.conn.globalObject.queueMicrotask(on_connect, &[JSValue.jsNull(), js_value]);
            }
        }
        if (_.conn.status == .connected && !_.conn.hasQueryRunning() && _.conn.write_buffer.remaining().len == 0 && !_.conn.is_externally_refd) {
            _.conn.poll_ref.unref(_.vm);
        } else if (_.conn.status == .connected) {
            _.conn.poll_ref.ref(_.vm);
        }
        _.conn.flags.is_processing_data = false;
        if (_.conn.status == .connected) {
            _.conn.resetConnectionTimeout();
        }
        _.conn.deref();
    }
}

pub struct RequestsDrainGuard {
    conn: *PostgresSQLConnection,
    ~init() {
        while (_.conn.requests.readableLength() > 0) {
            const result = _.conn.requests.peekItem(0);
            switch (result.status) {
                .success => {
                    result.deref();
                    _.conn.requests.discard(1);
                    continue;
                },
                .fail => {
                    if (result.flags.awaiting_ready_for_query) break;
                    result.deref();
                    _.conn.requests.discard(1);
                    continue;
                },
                else => break,
            }
        }
    }
}

pub struct TLSConnectGuard<S, T> {
    secure: S,
    tls_config: T,
    active: bool = true,
    ~init() {
        if (_.active) {
            unsafe {
                if (s := _.secure.*) bun.BoringSSL.c.SSL_CTX_free(s);
                _.tls_config.deinit();
            }
        }
    }
}

pub struct DataCellsGuard<P, C> {
    putter: P,
    cells: C,
    free_cells: bool = false,
    ~init() {
        unsafe {
            for (cell_idx of 0.._.putter.count) {
                _.cells[cell_idx].deinit();
            }
            if (_.free_cells) bun.default_allocator.free(_.cells);
        }
    }
}

pub enum ChannelBinding: u8 {
    disable = 0,
    prefer = 1,
    require = 2,
}

@root struct PostgresSQLConnection {
    socket: Socket,
    status: Status = Status.connecting,
    ref_count: RefCount = RefCount.init(),

    write_buffer: bun.OffsetByteList = .{},
    read_buffer: bun.OffsetByteList = .{},
    last_message_start: u32 = 0,
    requests: PostgresRequest.Queue,
    pipelined_requests: u32 = 0,
    nonpipelinable_requests: u32 = 0,

    poll_ref: bun.Async.KeepAlive = .{},
    globalObject: *jsc.JSGlobalObject,
    vm: *jsc.VirtualMachine,
    statements: PreparedStatementsMap,
    prepared_statement_id: u64 = 0,
    pending_activity_count: AtomicU32 = AtomicU32.init(0),
    js_value: JSValue = .js_undefined,
    copy_out_paused: bool = false,
    copy_out: std.array_list.Managed(u8) = std.array_list.Managed(u8).init(bun.default_allocator),

    backend_parameters: bun.StringMap = bun.StringMap.init(bun.default_allocator, true),
    backend_key_data: protocol.BackendKeyData = .{},

    database: []const u8 = "",
    user: []const u8 = "",
    password: []const u8 = "",
    scram_password: []const u8 = "",
    path: []const u8 = "",
    options: []const u8 = "",
    options_buf: []const u8 = "",

    authentication_state: AuthenticationState = .pending,
    transaction_status: TransactionStatusIndicator = .I,

    secure: (*uws.SslCtx)? = null,
    tls_config: jsc.API.ServerConfig.SSLConfig = .{},
    tls_status: TLSStatus = .none,
    ssl_mode: SSLMode = .disable,
    channel_binding: ChannelBinding = .disable,

    idle_timeout_interval_ms: u32 = 0,
    connection_timeout_ms: u32 = 0,

    flags: ConnectionFlags = .{},
    column_transform: jsc.Strong.Optional = .empty,

    timer: bun.api.Timer.EventLoopTimer = {
        tag: .PostgresSQLConnectionTimeout,
        next: .epoch,
    },

    max_lifetime_interval_ms: u32 = 0,
    max_lifetime_timer: bun.api.Timer.EventLoopTimer = {
        tag: .PostgresSQLConnectionMaxLifetime,
        next: .epoch,
    },
    auto_flusher: AutoFlusher = .{},
    check_server_identity: jsc.Strong.Optional = .empty,
    hostname: []const u8 = "",
    port: u16 = 0,
    cancel_in_flight: bool = false,
    is_externally_refd: bool = false,
    pending_cancels: u32 = 0,
    cancel_group: uws.SocketGroup = .{},

    const RefCount = bun.ptr.RefCount(PostgresSQLConnection, "ref_count", deinit, .{});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;

    pub const js = jsc.Codegen.JSPostgresSQLConnection;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    pub const toJS = js.toJS;

    pub fn onAutoFlush(*_): bool {
        if (_.flags.has_backpressure) {
            debug("onAutoFlush: has backpressure", .{});
            _.auto_flusher.registered = false;
            return false;
        }
        _.ref();
        const _deref_guard = ConnDerefGuard{ conn: _ };
        debug("onAutoFlush: draining", .{});
        _.drainInternal();

        const keep_flusher_registered = !_.flags.has_backpressure && _.write_buffer.len() > 0;
        debug("onAutoFlush: keep_flusher_registered: {}", .{keep_flusher_registered});
        _.auto_flusher.registered = keep_flusher_registered;
        return keep_flusher_registered;
    }

    fn registerAutoFlusher(*_)  {
        const data_to_send = _.write_buffer.len();
        debug("registerAutoFlusher: backpressure: {} registered: {} data_to_send: {}", .{ _.flags.has_backpressure, _.auto_flusher.registered, data_to_send });

        if (!_.auto_flusher.registered &&
            !_.flags.has_backpressure &&
            data_to_send > 0 &&
            _.status == .connected)
        {
            AutoFlusher.registerDeferredMicrotaskWithTypeUnchecked(PostgresSQLConnection, _, _.vm);
            _.auto_flusher.registered = true;
        }
    }

    fn unregisterAutoFlusher(*_)  {
        debug("unregisterAutoFlusher registered: {}", .{_.auto_flusher.registered});
        if (_.auto_flusher.registered) {
            AutoFlusher.unregisterDeferredMicrotaskWithType(PostgresSQLConnection, _, _.vm);
            _.auto_flusher.registered = false;
        }
    }

    fn getTimeoutInterval(): u32 {
        return switch (_.status) {
            .connected => _.idle_timeout_interval_ms,
            .failed => 0,
            else => _.connection_timeout_ms,
        };
    }

    pub fn disableConnectionTimeout(*_)  {
        if (_.timer.state == .ACTIVE) {
            _.vm.timer.remove(&_.timer);
        }
        _.timer.state = .CANCELLED;
    }

    pub fn resetConnectionTimeout(*_)  {
        if (_.flags.is_processing_data) return;
        const interval = _.getTimeoutInterval();
        if (_.timer.state == .ACTIVE) {
            _.vm.timer.remove(&_.timer);
        }
        if (interval == 0) {
            return;
        }

        _.timer.next = bun.timespec.msFromNow(.allow_mocked_time, @intCast(interval));
        _.vm.timer.insert(&_.timer);
    }

    pub fn getQueries(*_, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
        * = _;
        if (value := js.queriesGetCached(thisValue)) {
            return value;
        }

        const array = jsc.JSValue.createEmptyArray(globalObject, 0)?;
        js.queriesSetCached(thisValue, globalObject, array);

        return array;
    }

    pub fn getOnConnect(*_, thisValue: jsc.JSValue, _global: *jsc.JSGlobalObject): jsc.JSValue {
        * = _;
        * = _global;
        if (value := js.onconnectGetCached(thisValue)) {
            return value;
        }

        return JSValue.js_undefined;
    }

    pub fn setOnConnect(*_, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject, value: jsc.JSValue)  {
        * = _;
        js.onconnectSetCached(thisValue, globalObject, value);
    }

    pub fn getOnClose(*_, thisValue: jsc.JSValue, _global: *jsc.JSGlobalObject): jsc.JSValue {
        * = _;
        * = _global;
        if (value := js.oncloseGetCached(thisValue)) {
            return value;
        }

        return JSValue.js_undefined;
    }

    pub fn setOnClose(*_, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject, value: jsc.JSValue)  {
        * = _;
        js.oncloseSetCached(thisValue, globalObject, value);
    }

    pub fn getOnReady(*_, thisValue: jsc.JSValue, _global: *jsc.JSGlobalObject): jsc.JSValue {
        * = _;
        * = _global;
        return js.onreadyGetCached(thisValue) ?? JSValue.js_undefined;
    }

    pub fn setOnReady(*_, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject, value: jsc.JSValue)  {
        * = _;
        js.onreadySetCached(thisValue, globalObject, value);
    }

    pub fn getOnNotify(*_, thisValue: jsc.JSValue, _global: *jsc.JSGlobalObject): jsc.JSValue {
        * = _;
        * = _global;
        return js.onnotifyGetCached(thisValue) ?? JSValue.js_undefined;
    }

    pub fn setOnNotify(*_, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject, value: jsc.JSValue)  {
        * = _;
        js.onnotifySetCached(thisValue, globalObject, value);
    }

    pub fn getInTransaction(*_, _: *jsc.JSGlobalObject): JSValue {
        const cancelled_in_flight = if (req := _.current()) ((req.status == .fail && req.flags.awaiting_ready_for_query) || req.flags.cancel_requested) else false;
        return JSValue.jsBoolean(_.transaction_status != .I || cancelled_in_flight);
    }

    pub fn setupTLS(*_)  {
        debug("setupTLS", .{});
        if (_.secure == null) {
            _.fail("Missing TLS context", error.TLSUpgradeFailed);
            return;
        }
        const secure = _.secure.?;
        const tls_group = _.vm.rareData().postgresGroup(_.vm, true);
        let sni: ([*:0]const u8)? = _.tls_config.server_name;
        let is_ip = false;
        if (sn := sni) {
            if ((std.net.Address.parseIp(std.mem.span(sn), 0) catch null) != null) {
                sni = null;
                is_ip = true;
            }
        }
        const new_socket_opt = _.socket.SocketTCP.socket.connected.adoptTLS(
            tls_group,
            .postgres_tls,
            secure,
            sni,
            @sizeOf(*PostgresSQLConnection),
            @sizeOf(*PostgresSQLConnection),
        );
        if (new_socket_opt == null) {
            _.fail("Failed to upgrade to TLS", error.TLSUpgradeFailed);
            return;
        }
        const new_socket = new_socket_opt.?;
        unsafe {
            new_socket.ext(*PostgresSQLConnection).* = _;
        }
        if ((_.ssl_mode == .verify_ca || _.ssl_mode == .verify_full) && _.tls_config.reject_unauthorized != 0) {
            const ssl_ptr: *BoringSSL.c.SSL = unsafe { @ptrCast(new_socket.getNativeHandle()) };
            BoringSSL.c.SSL_set_verify(ssl_ptr, BoringSSL.c.SSL_VERIFY_PEER | BoringSSL.c.SSL_VERIFY_FAIL_IF_NO_PEER_CERT, BoringSSL.c.SSL_get_verify_callback(ssl_ptr));
            if (_.ssl_mode == .verify_full && !_.check_server_identity.has()) if (host_cstr := (sni ?? _.tls_config.server_name)) {
                const host = std.mem.span(host_cstr);
                if (host.len > 0) if (param := BoringSSL.c.SSL_get0_param(ssl_ptr)) { * = if (is_ip) BoringSSL.c.X509_VERIFY_PARAM_set1_ip_asc(param, host_cstr) else BoringSSL.c.X509_VERIFY_PARAM_set1_host(param, host_cstr, host.len); }
            }
        }
        _.socket = Socket{ SocketTLS: { socket: { connected: new_socket } } };
        new_socket.startTLSHandshake();
    }

    fn setupMaxLifetimeTimerIfNecessary(*_)  {
        if (_.max_lifetime_interval_ms == 0) return;
        if (_.max_lifetime_timer.state == .ACTIVE) return;

        _.max_lifetime_timer.next = bun.timespec.msFromNow(.allow_mocked_time, @intCast(_.max_lifetime_interval_ms));
        _.vm.timer.insert(&_.max_lifetime_timer);
    }

    pub fn onConnectionTimeout(*_)  {
        debug("onConnectionTimeout", .{});

        _.timer.state = .FIRED;
        if (_.flags.is_processing_data) {
            return;
        }

        if (_.getTimeoutInterval() == 0) {
            _.resetConnectionTimeout();
            return;
        }

        switch (_.status) {
            .connected => {
                _.failFmt("ERR_POSTGRES_IDLE_TIMEOUT", "Idle timeout reached after {f}", .{bun.fmt.fmtDurationOneDecimal(@as(u64, _.idle_timeout_interval_ms) * std.time.ns_per_ms)});
            },
            .sent_startup_message => {
                _.failFmt("ERR_POSTGRES_CONNECTION_TIMEOUT", "Connection timeout after {f} (sent startup message, but never received response)", .{bun.fmt.fmtDurationOneDecimal(@as(u64, _.connection_timeout_ms) * std.time.ns_per_ms)});
            },
            else => {
                _.failFmt("ERR_POSTGRES_CONNECTION_TIMEOUT", "Connection timeout after {f}", .{bun.fmt.fmtDurationOneDecimal(@as(u64, _.connection_timeout_ms) * std.time.ns_per_ms)});
            },
        }
    }

    pub fn onMaxLifetimeTimeout(*_)  {
        debug("onMaxLifetimeTimeout", .{});
        _.max_lifetime_timer.state = .FIRED;
        if (_.status == .failed) return;
        _.failFmt("ERR_POSTGRES_LIFETIME_TIMEOUT", "Max lifetime timeout reached after {f}", .{bun.fmt.fmtDurationOneDecimal(@as(u64, _.max_lifetime_interval_ms) * std.time.ns_per_ms)});
    }

    fn start(*_)  {
        _.setupMaxLifetimeTimerIfNecessary();
        _.resetConnectionTimeout();
        _.sendStartupMessage();

        _.drainInternal();
    }

    pub fn hasPendingActivity(*_): bool {
        return _.pending_activity_count.load(.acquire) > 0;
    }

    fn updateHasPendingActivity(*_)  {
        const a = @as(u32, @intFromBool(_.requests.readableLength() > 0));
        const b = switch (_.status) {
            .disconnected, .failed => @as(u32, @intFromBool(!_.socket.isClosed())),
            else => @as(u32, 1),
        };
        _.pending_activity_count.store(a + b, .release);
    }

    pub fn setStatus(*_, status: Status)  {
        if (_.status == status) return;
        const _pending_guard = PendingActivityGuard{ conn: _ };

        _.status = status;
        _.resetConnectionTimeout();
        if (_.vm.isShuttingDown()) return;

        switch (status) {
            .connected => {
                if (!_.flags.is_processing_data) {
                    const on_connect_opt = _.consumeOnConnectCallback(_.globalObject);
                    if (on_connect_opt == null) return;
                    const on_connect = on_connect_opt.?;
                    const js_value = _.js_value;
                    js_value.ensureStillAlive();
                    _.globalObject.queueMicrotask(on_connect, &[JSValue.jsNull(), js_value]);
                }
                if (!_.is_externally_refd) {
                    _.poll_ref.unref(_.vm);
                }
            },
            else => {},
        }
    }

    pub fn finalize(*_)  {
        debug("PostgresSQLConnection finalize", .{});
        _.stopTimers();
        _.js_value = .zero;
        _.deref();
    }

    pub fn flushDataAndResetTimeout(*_)  {
        _.resetConnectionTimeout();
        _.registerAutoFlusher();
    }

    pub fn flushData(*_)  {
        if (_.flags.has_backpressure) {
            debug("flushData: has backpressure", .{});
            return;
        }

        const chunk = _.write_buffer.remaining();
        if (chunk.len == 0) {
            debug("flushData: no data to flush", .{});
            return;
        }

        const wrote = _.socket.write(chunk);
        _.flags.has_backpressure = wrote < chunk.len;
        debug("flushData: wrote {d}/{d} bytes", .{ wrote, chunk.len });
        if (wrote > 0) {
            SocketMonitor.write(chunk[0..@intCast(wrote)]);
            _.write_buffer.consume(@intCast(wrote));
        }
    }

    pub fn failWithJSValue(*_, value: JSValue)  {
        _.failWithJSValueRaw(value, false);
    }

    pub fn failWithJSValueRaw(*_, value: JSValue, is_raw_error: bool)  {
        const _pending_guard = PendingActivityGuard{ conn: _ };
        _.stopTimers();
        if (_.status == .failed) return;

        _.status = .failed;

        if (!_.socket.isClosed()) {
            _.socket.fastShutdown();
            _.poll_ref.unref(_.vm);
        }

        _.ref();
        const _deref_guard = ConnDerefGuard{ conn: _ };
        const _ref_close_guard = RefAndCloseGuard{ conn: _, value: value };
        if (_.vm.isShuttingDown()) return;
        const on_close_opt = _.consumeOnCloseCallback(_.globalObject);
        if (on_close_opt == null) return;
        const on_close = on_close_opt.?;

        const loop = _.vm.eventLoop();
        loop.enter();
        let js_error = value.toError() ?? value;
        if (!is_raw_error && js_error == .zero) {
            js_error = postgresErrorToJS(_.globalObject, "Connection closed", error.ConnectionClosed);
        }
        js_error.ensureStillAlive();
        const _loop_guard = EventLoopExitGuard<@TypeOf(loop)>{ loop: loop };
        * = on_close.call(
            _.globalObject,
            .js_undefined,
            &[
                js_error,
                _.getQueriesArray(),
                JSValue.jsBoolean(is_raw_error),
            ],
        ) catch e => _.globalObject.reportActiveExceptionAsUnhandled(e);
    }

    pub fn failFmt(*_, code: []const u8, comptime fmt: [:0]const u8, args: anytype)  {
        const message = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, fmt, args));
        const _message_free_guard = FreeGuard<@TypeOf(message)>{ slice: message };

        const pg_err = createPostgresError(_.globalObject, message, { code: code }) catch e => _.globalObject.takeError(e);

        _.failWithJSValue(pg_err);
    }

    pub fn fail(*_, message: []const u8, pg_err: AnyPostgresError)  {
        if (_.vm.isShuttingDown() || _.status == .failed) return;
        debug("failed: {s}: {s}", .{ message, @errorName(pg_err) });

        const globalObject = _.globalObject;

        _.failWithJSValue(postgresErrorToJS(globalObject, message, pg_err));
    }

    fn handleSocketFailure(*_, message: []const u8, pg_err: AnyPostgresError)  {
        _.unregisterAutoFlusher();

        if (_.vm.isShuttingDown() || _.status == .failed) {
            const _pending_guard = PendingActivityGuard{ conn: _ };
            _.stopTimers();
            if (_.status == .failed) return;

            _.status = .failed;
            _.cleanUpRequests(null);
        } else {
            const loop = _.vm.eventLoop();
            loop.enter();
            const _loop_guard = EventLoopExitGuard<@TypeOf(loop)>{ loop: loop };
            _.poll_ref.unref(_.vm);

            _.fail(message, pg_err);
        }
    }

    pub fn onClose(*_)  {
        if (_.status == .connected || _.status == .disconnected) {
            _.handleSocketFailure("Connection closed", error.ConnectionClosed);
        } else {
            _.handleSocketFailure("Connection closed before the connection was established", error.ConnectionFailed);
        }
    }

    pub fn onConnectError(*_)  {
        if (_.path.len > 0) {
            const msg = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "Failed to connect to {s}", .{ _.path }));
            defer bun.default_allocator.free(msg);
            _.handleSocketFailure(msg, error.ConnectionRefused);
        } else if (_.hostname.len > 0 && _.port > 0) {
            const msg = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "Failed to connect to {s}:{d}", .{ _.hostname, _.port }));
            defer bun.default_allocator.free(msg);
            _.handleSocketFailure(msg, error.ConnectionRefused);
        } else {
            _.handleSocketFailure("Failed to connect", error.ConnectionRefused);
        }
    }

    fn sendStartupMessage(*_)  {
        if (_.status != .connecting) return;
        debug("sendStartupMessage", .{});
        _.status = .sent_startup_message;
        let msg = protocol.StartupMessage{
            user: Data{ temporary: _.user },
            database: Data{ temporary: _.database },
            options: Data{ temporary: _.options },
        };
        msg.writeInternal(Writer, _.writer()) catch e => {
            _.fail("Failed to write startup message", e);
        };
    }

    fn startTLS(*_, socket: uws.AnySocket)  {
        debug("startTLS", .{});
        const offset = switch (_.tls_status) {
            .message_sent => |count| count,
            else => @as(u8, 0),
        };
        const ssl_request: [8]u8 = [
            0x00, 0x00, 0x00, 0x08,
            0x04, 0xD2, 0x16, 0x2F,
        ];

        const written = socket.write(ssl_request[offset..]);
        if (written > 0) {
            _.tls_status = {
                message_sent: offset + @as(u8, @intCast(written)),
            };
        } else {
            _.tls_status = {
                message_sent: offset,
            };
        }
    }

    pub fn onOpen(*_, socket: Socket)  {
        _.socket = socket;
        if (_.path.len == 0) {
            * = socket.socket().setKeepAlive(true, 60);
        }

        _.poll_ref.ref(_.vm);
        _.updateHasPendingActivity();

        if (_.tls_status == .message_sent || _.tls_status == .pending) {
            _.startTLS(socket);
            return;
        }

        _.start();
    }

    fn failSSLError(*_, ssl_error: uws.us_bun_verify_error_t) {
        if (ssl_error.error_no == BoringSSL.c.X509_V_ERR_HOSTNAME_MISMATCH || ssl_error.error_no == BoringSSL.c.X509_V_ERR_IP_ADDRESS_MISMATCH) {
            _.failWithJSValue(_.globalObject.ERR(.TLS_CERT_ALTNAME_INVALID, "Hostname/IP does not match certificate's altnames", .{}).toJS());
        } else {
            _.failWithJSValue(ssl_error.toJS(_.globalObject) catch return);
        }
    }

    fn verifyCheckServerIdentityWithoutFailing(*_, ssl_ptr: *BoringSSL.c.SSL, hostname: []const u8): bool {
        const check_fn = _.check_server_identity.get() ?? return true;
        check_fn.ensureStillAlive();
        const chain = BoringSSL.c.SSL_get_peer_cert_chain(ssl_ptr) orelse return true;
        if (BoringSSL.c.sk_X509_num(chain) == 0) return true;
        const x509 = BoringSSL.c.sk_X509_value(chain, 0) orelse return true;
        const globalObject = _.globalObject;
        const js_cert = X509.toJS(x509, globalObject) catch {
            * = globalObject.tryTakeException();
            return false;
        };
        let host_str = bun.String.cloneUTF8(hostname);
        defer host_str.deref();
        const js_hostname = host_str.toJS(globalObject) catch {
            * = globalObject.tryTakeException();
            return false;
        };
        js_hostname.ensureStillAlive();
        js_cert.ensureStillAlive();
        const check_result = check_fn.call(globalObject, .js_undefined, &[ js_hostname, js_cert ]) catch {
            * = globalObject.tryTakeException();
            return false;
        };
        return check_result.isUndefined();
    }

    fn verifyCheckServerIdentity(*_, ssl_ptr: *BoringSSL.c.SSL, hostname: []const u8): bool {
        const check_fn = _.check_server_identity.get() ?? return true;
        check_fn.ensureStillAlive();
        const chain = BoringSSL.c.SSL_get_peer_cert_chain(ssl_ptr) orelse return true;
        if (BoringSSL.c.sk_X509_num(chain) == 0) return true;
        const x509 = BoringSSL.c.sk_X509_value(chain, 0) orelse return true;
        const globalObject = _.globalObject;
        const js_cert = X509.toJS(x509, globalObject) catch e => {
            if (e == error.OutOfMemory) {
                if (globalObject.throwOutOfMemory() == error.JSError) {}
            }
            const exc = globalObject.tryTakeException() ?? JSValue.js_undefined;
            _.failWithJSValueRaw(exc, true);
            return false;
        };
        let host_str = bun.String.cloneUTF8(hostname);
        defer host_str.deref();
        const js_hostname = host_str.toJS(globalObject) catch e => {
            if (e == error.OutOfMemory) {
                if (globalObject.throwOutOfMemory() == error.JSError) {}
            }
            const exc = globalObject.tryTakeException() ?? JSValue.js_undefined;
            _.failWithJSValueRaw(exc, true);
            return false;
        };
        js_hostname.ensureStillAlive();
        js_cert.ensureStillAlive();
        let threw = false;
        const check_result = check_fn.call(globalObject, .js_undefined, &[ js_hostname, js_cert ]) catch e => blk: {
            if (e == error.JSTerminated || _.vm.isShuttingDown()) {
                _.stopTimers();
                _.unregisterAutoFlusher();
                _.status = .failed;
                _.refAndClose(null);
                return false;
            }
            const exc = globalObject.takeException(e);
            if (exc.isTerminationException() || _.vm.isShuttingDown()) {
                _.stopTimers();
                _.unregisterAutoFlusher();
                _.status = .failed;
                _.refAndClose(null);
                return false;
            }
            threw = true;
            break :blk exc;
        };
        if (_.vm.isShuttingDown()) {
            _.refAndClose(null);
            return false;
        }
        if (_.status == .failed || _.status == .disconnected || _.socket.isClosed()) {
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
        _.failWithJSValueRaw(reject_reason, true);
        return false;
    }

    pub fn onHandshake(*_, success: i32, ssl_error: uws.us_bun_verify_error_t)  {
        debug("onHandshake: {d} {d}", .{ success, ssl_error.error_no });
        const handshake_success = if (success == 1) true else false;
        if (handshake_success) {
            if (_.tls_config.reject_unauthorized != 0) {
                switch (_.ssl_mode) {
                    .verify_ca, .verify_full => {
                        if (ssl_error.error_no != 0) {
                            if (_.ssl_mode == .verify_full) {
                                _.failSSLError(ssl_error);
                            } else {
                                _.failWithJSValue(ssl_error.toJS(_.globalObject) catch return);
                            }
                            return;
                        }

                        const ssl_ptr: *BoringSSL.c.SSL = unsafe { @ptrCast(_.socket.getNativeHandle()) };
                        let verify_host: ([]const u8)? = null;
                        if (servername := BoringSSL.c.SSL_get_servername(ssl_ptr, 0)) {
                            verify_host = unsafe { servername[0..bun.len(servername)] };
                        } else if (cfg_name := _.tls_config.server_name) {
                            verify_host = std.mem.span(cfg_name);
                        }
                        if (_.check_server_identity.has()) {
                            const hostname = verify_host ?? "";
                            if (!_.verifyCheckServerIdentity(ssl_ptr, hostname)) return;
                        } else if (_.ssl_mode == .verify_full) {
                            if (hostname := verify_host) {
                                if (hostname.len > 0 && !BoringSSL.checkServerIdentity(ssl_ptr, hostname)) {
                                    _.failWithJSValue(_.globalObject.ERR(.TLS_CERT_ALTNAME_INVALID, "Hostname/IP does not match certificate's altnames: Host: {s}", .{hostname}).toJS());
                                    return;
                                }
                            }
                        }
                    },
                    .require, .prefer, .disable => {},
                }
            }
            if (_.vm.isShuttingDown() || _.status == .failed || _.status == .disconnected || _.socket.isClosed()) return;
            if (_.path.len == 0) {
                * = _.socket.socket().setKeepAlive(true, 60);
            }
            _.start();
        } else {
            _.failSSLError(ssl_error);
        }
    }

    pub fn onTimeout()  {
        debug("onTimeout", .{});
    }

    pub fn setCopyReading(*_, resume_reading: bool) {
        if (resume_reading) {
            if (_.copy_out_paused) {
                _.copy_out_paused = false;
                if (!_.socket.isClosed()) {
                    switch (_.socket) {
                        .SocketTCP s => { * = s.resumeStream(); },
                        .SocketTLS s => { * = s.resumeStream(); },
                    }
                }
            }
        } else {
            if (!_.copy_out_paused) {
                _.copy_out_paused = true;
                if (!_.socket.isClosed()) {
                    switch (_.socket) {
                        .SocketTCP s => { * = s.pauseStream(); },
                        .SocketTLS s => { * = s.pauseStream(); },
                    }
                }
            }
        }
    }

    pub fn writeCopyChunk(*_, data: []const u8): bool {
        if (_.socket.isClosed()) return false;
        const max_chunk: usize = 0x3ffffffe - 4;
        let offset: usize = 0;
        while (offset < data.len) {
            const end = @min(offset + max_chunk, data.len);
            const chunk = data[offset..end];
            const count: u32 = @intCast(4 + chunk.len);
            const b = std.mem.toBytes(std.mem.nativeToBig(u32, count));
            const header: [5]u8 = ['d', b[0], b[1], b[2], b[3]];
            _.write_buffer.write(bun.default_allocator, &header) catch return false;
            _.write_buffer.write(bun.default_allocator, chunk) catch return false;
            offset = end;
        }
        _.flushDataAndResetTimeout();
        return !_.flags.has_backpressure;
    }

    pub fn writeCopyEnd(*_, failure: ([]const u8)?) {
        if (_.socket.isClosed()) return;
        if (msg := failure) {
            const count: u32 = @intCast(4 + msg.len + 1);
            const b = std.mem.toBytes(std.mem.nativeToBig(u32, count));
            const header: [5]u8 = ['f', b[0], b[1], b[2], b[3]];
            bun.handleOom(_.write_buffer.write(bun.default_allocator, &header));
            bun.handleOom(_.write_buffer.write(bun.default_allocator, msg));
            const nul: [1]u8 = [0];
            bun.handleOom(_.write_buffer.write(bun.default_allocator, &nul));
        } else {
            const done_msg: [5]u8 = ['c', 0, 0, 0, 4];
            bun.handleOom(_.write_buffer.write(bun.default_allocator, &done_msg));
        }
        _.flushDataAndResetTimeout();
    }

    fn writeCopyFailRaw(*_, msg: []const u8, send_sync: bool) {
        const count: u32 = @intCast(4 + msg.len + 1);
        const b = std.mem.toBytes(std.mem.nativeToBig(u32, count));
        const header: [5]u8 = ['f', b[0], b[1], b[2], b[3]];
        bun.handleOom(_.write_buffer.write(bun.default_allocator, &header));
        bun.handleOom(_.write_buffer.write(bun.default_allocator, msg));
        const nul: [1]u8 = [0];
        bun.handleOom(_.write_buffer.write(bun.default_allocator, &nul));
        if (send_sync) {
            const sync_msg: [5]u8 = ['S', 0, 0, 0, 4];
            bun.handleOom(_.write_buffer.write(bun.default_allocator, &sync_msg));
        }
        _.flushDataAndResetTimeout();
    }

    fn invokeCopyCallback(*_, request: *PostgresSQLQuery, arg: JSValue): JSValue {
        const cb = request.copyCallback() ?? return JSValue.js_undefined;
        const args: [1]JSValue = [arg];
        const this_val = request.thisValue.tryGet() ?? JSValue.js_undefined;
        this_val.ensureStillAlive();
        return cb.call(_.globalObject, this_val, &args) catch {
            return JSValue.js_undefined;
        };
    }

    pub fn onDrain(*_)  {
        debug("onDrain", .{});
        _.flags.has_backpressure = false;
        if (_.tls_status == .message_sent) {
            if (_.tls_status.message_sent < 8) {
                _.startTLS(_.socket);
            }

            return;
        }

        _.drainInternal();
        if (!_.flags.has_backpressure) {
            if (request := _.current()) {
                if (request.copy == .writable_open && request.status != .fail) {
                    * = _.invokeCopyCallback(request, JSValue.js_undefined);
                }
            }
        }
    }

    pub fn flushCopyOut(*_) {
        if (_.copy_out.items.len == 0) return;
        const len = _.copy_out.items.len;
        const bytes = _.copy_out.items;
        if (request := _.current()) {
            if (request.copy == .readable_open && request.status != .fail) {
                const chunk = jsc.JSValue.createBufferFromLength(_.globalObject, len) catch {
                    _.copy_out.clearRetainingCapacity();
                    return;
                };
                if (ab := chunk.asArrayBuffer(_.globalObject)) {
                    @memcpy(ab.byteSlice()[0..len], bytes);
                }
                _.copy_out.clearRetainingCapacity();
                const keep_reading = _.invokeCopyCallback(request, chunk);
                if (keep_reading == JSValue.false) {
                    _.setCopyReading(false);
                }
                return;
            }
        }
        _.copy_out.clearRetainingCapacity();
    }

    fn drainInternal(*_)  {
        debug("drainInternal", .{});
        if (_.vm.isShuttingDown()) return _.close();

        const event_loop = _.vm.eventLoop();
        event_loop.enter();
        const _event_loop_guard = EventLoopExitGuard<@TypeOf(event_loop)>{ loop: event_loop };

        _.flushData();

        if (!_.flags.has_backpressure && _.flags.is_ready_for_query) {
            _.advance();
            _.flushData();
        }
        if (_.status == .connected && !_.hasQueryRunning() && _.write_buffer.remaining().len == 0 && !_.is_externally_refd) {
            _.poll_ref.unref(_.vm);
        }
    }

    pub fn onData(*_, data: []const u8)  {
        _.ref();
        _.flags.is_processing_data = true;
        const vm = _.vm;

        if (_.status == .connected) {
            _.disableConnectionTimeout();
        }
        const _data_read_guard = DataReadGuard{ conn: _, vm: vm };

        const event_loop = vm.eventLoop();
        event_loop.enter();
        const _event_loop_guard = EventLoopExitGuard<@TypeOf(event_loop)>{ loop: event_loop };
        SocketMonitor.read(data);
        _.read_buffer.head = _.last_message_start;

        if (_.read_buffer.remaining().len == 0) {
            let consumed: usize = 0;
            let offset: usize = 0;
            const reader = protocol.StackReader.init(data, &consumed, &offset);
            PostgresRequest.onData(_, protocol.StackReader, reader) catch e => {
                if (e == error.ShortRead) {
                    if (comptime bun.Environment.allow_assert) {
                        debug("read_buffer: empty and received short read: last_message_start: {d}, head: {d}, len: {d}", .{
                            offset,
                            consumed,
                            data.len,
                        });
                    }

                    _.read_buffer.head = 0;
                    _.last_message_start = 0;
                    _.read_buffer.byte_list.len = 0;
                    _.read_buffer.write(bun.default_allocator, data[offset..]) catch @panic("failed to write to read buffer");
                } else {
                    bun.handleErrorReturnTrace(e, @errorReturnTrace());

                    _.fail("Failed to read data", e);
                }
            };
            return;
        }
        _.read_buffer.write(bun.default_allocator, data) catch @panic("failed to write to read buffer");
        PostgresRequest.onData(_, Reader, _.bufferedReader()) catch e => {
            if (e != error.ShortRead) {
                bun.handleErrorReturnTrace(e, @errorReturnTrace());
                _.fail("Failed to read data", e);
                return;
            }

            if (comptime bun.Environment.allow_assert) {
                debug("read_buffer: not empty and received short read: last_message_start: {d}, head: {d}, len: {d}", .{
                    _.last_message_start,
                    _.read_buffer.head,
                    _.read_buffer.byte_list.len,
                });
            }
            return;
        };

        debug("clean read_buffer", .{});
        _.last_message_start = 0;
        _.read_buffer.head = 0;
    }

    pub static fn constructor(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!*PostgresSQLConnection {
        * = callframe;
        return globalObject.throw("PostgresSQLConnection cannot be constructed directly", .{});
    }

    pub static fn call(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        let vm = globalObject.bunVM();
        const arguments = callframe.arguments();
        const hostname_str = arguments[0].toBunString(globalObject)?;
        const _hostname_str_deref_guard = DerefGuard<@TypeOf(hostname_str)>{ val: hostname_str };
        if (hostname_str.indexOfAsciiChar(0) != null) {
            return globalObject.throwInvalidArguments("hostname must not contain null bytes", {});
        }
        const port = arguments[1].coerce(i32, globalObject)?;

        const username_str = arguments[2].toBunString(globalObject)?;
        const _username_str_deref_guard = DerefGuard<@TypeOf(username_str)>{ val: username_str };
        const password_str = arguments[3].toBunString(globalObject)?;
        const _password_str_deref_guard = DerefGuard<@TypeOf(password_str)>{ val: password_str };
        const database_str = arguments[4].toBunString(globalObject)?;
        const _database_str_deref_guard = DerefGuard<@TypeOf(database_str)>{ val: database_str };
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
            if (tls_object.isBoolean() && tls_object.toBoolean()) {
                tls_config = .{};
            } else if (tls_object.isObject()) {
                const maybe_tls = jsc.API.ServerConfig.SSLConfig.fromJS(vm, globalObject, tls_object) catch return JSValue.zero;
                if (cfg := maybe_tls) {
                    tls_config = cfg;
                } else {
                    tls_config = .{};
                }
                if (csi := tls_object.get(globalObject, "checkServerIdentity") catch null) {
                    if (csi.isCallable()) {
                        check_server_identity = jsc.Strong.Optional.create(csi, globalObject);
                    }
                }
            } else {
                return globalObject.throwInvalidArguments("tls must be a boolean or an object", .{});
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
        const _secure_ptr = unsafe { &secure };
        const _tls_cfg_ptr = unsafe { &tls_config };
        let _tls_guard = TLSConnectGuard<@TypeOf(_secure_ptr), @TypeOf(_tls_cfg_ptr)>{ secure: _secure_ptr, tls_config: _tls_cfg_ptr };

        let username: []const u8 = "";
        let password: []const u8 = "";
        let database: []const u8 = "";
        let options: []const u8 = "";
        let path: []const u8 = "";

        const options_str = arguments[7].toBunString(globalObject)?;
        const _options_str_deref_guard = DerefGuard<@TypeOf(options_str)>{ val: options_str };

        const path_str = arguments[8].toBunString(globalObject)?;
        const _path_str_deref_guard = DerefGuard<@TypeOf(path_str)>{ val: path_str };

        const channel_binding_raw = if (arguments.len > 16) arguments[16].toInt32() else 0;
        const channel_binding: ChannelBinding = switch (channel_binding_raw) {
            1 => .prefer,
            2 => .require,
            else => .disable,
        };
        const scram_password_str = if (arguments.len > 17 && !arguments[17].isEmptyOrUndefinedOrNull())
            arguments[17].toBunString(globalObject)?
        else
            password_str;
        const _scram_password_deref_guard = DerefGuard<@TypeOf(scram_password_str)>{ val: if (arguments.len > 17 && !arguments[17].isEmptyOrUndefinedOrNull()) scram_password_str else bun.String.empty };
        let scram_password: []const u8 = "";
        let saved_hostname: []const u8 = "";

        let b = bun.StringBuilder{};
        b.cap += username_str.utf8ByteLength() + 1 + password_str.utf8ByteLength() + 1 + scram_password_str.utf8ByteLength() + 1 + database_str.utf8ByteLength() + 1 + options_str.utf8ByteLength() + 1 + path_str.utf8ByteLength() + 1 + hostname_str.utf8ByteLength() + 1;

        b.allocate(bun.default_allocator) catch {};
        {
            let u = username_str.toUTF8WithoutRef(bun.default_allocator);
            const _u_deinit_guard = DeinitGuard<@TypeOf(u)>{ val: u };
            username = b.append(u.slice());

            let p = password_str.toUTF8WithoutRef(bun.default_allocator);
            const _p_deinit_guard = DeinitGuard<@TypeOf(p)>{ val: p };
            password = b.append(p.slice());

            let sp = scram_password_str.toUTF8WithoutRef(bun.default_allocator);
            const _sp_deinit_guard = DeinitGuard<@TypeOf(sp)>{ val: sp };
            scram_password = b.append(sp.slice());

            let d = database_str.toUTF8WithoutRef(bun.default_allocator);
            const _d_deinit_guard = DeinitGuard<@TypeOf(d)>{ val: d };
            database = b.append(d.slice());

            let o = options_str.toUTF8WithoutRef(bun.default_allocator);
            const _o_deinit_guard = DeinitGuard<@TypeOf(o)>{ val: o };
            options = b.append(o.slice());

            let _path = path_str.toUTF8WithoutRef(bun.default_allocator);
            const __path_deinit_guard = DeinitGuard<@TypeOf(_path)>{ val: _path };
            path = b.append(_path.slice());

            let _host = hostname_str.toUTF8WithoutRef(bun.default_allocator);
            const __host_deinit_guard = DeinitGuard<@TypeOf(_host)>{ val: _host };
            saved_hostname = b.append(_host.slice());
        }
        const options_buf: []u8 = b.allocatedSlice();

        if (username.len > 0 && std.mem.indexOfScalar(u8, username, 0) != null) {
            bun.default_allocator.free(options_buf);
            return globalObject.throwInvalidArguments("username must not contain null bytes", .{});
        }
        if (password.len > 0 && std.mem.indexOfScalar(u8, password, 0) != null) {
            bun.default_allocator.free(options_buf);
            return globalObject.throwInvalidArguments("password must not contain null bytes", .{});
        }
        if (database.len > 0 && std.mem.indexOfScalar(u8, database, 0) != null) {
            bun.default_allocator.free(options_buf);
            return globalObject.throwInvalidArguments("database must not contain null bytes", .{});
        }
        if (path.len > 0 && std.mem.indexOfScalar(u8, path, 0) != null) {
            bun.default_allocator.free(options_buf);
            return globalObject.throwInvalidArguments("path must not contain null bytes", .{});
        }

        const on_connect = arguments[9];
        const on_close = arguments[10];
        const idle_timeout = arguments[11].toInt32();
        const connection_timeout = arguments[12].toInt32();
        const max_lifetime = arguments[13].toInt32();
        const use_unnamed_prepared_statements = arguments[14].asBoolean();
        const column_transform_val = if (arguments.len > 15) arguments[15] else .js_undefined;
        const column_transform = if (column_transform_val.isCallable())
            jsc.Strong.Optional.create(column_transform_val, globalObject)
        else
            jsc.Strong.Optional.empty;

        let ptr = bun.new(PostgresSQLConnection, {
            globalObject: globalObject,
            vm: vm,
            database: database,
            user: username,
            password: password,
            scram_password: scram_password,
            path: path,
            options: options,
            options_buf: options_buf,
            socket: Socket{ SocketTCP: { socket: .detached } },
            requests: PostgresRequest.Queue.init(bun.default_allocator),
            statements: PreparedStatementsMap{},
            tls_config: tls_config,
            secure: secure,
            ssl_mode: ssl_mode,
            channel_binding: channel_binding,
            tls_status: if (ssl_mode != .disable) .pending else .none,
            idle_timeout_interval_ms: @intCast(idle_timeout),
            connection_timeout_ms: @intCast(connection_timeout),
            max_lifetime_interval_ms: @intCast(max_lifetime),
            flags: {
                use_unnamed_prepared_statements: use_unnamed_prepared_statements,
            },
            column_transform: column_transform,
            check_server_identity: check_server_identity,
            hostname: saved_hostname,
            port: @intCast(port),
        });
        check_server_identity = .empty;
        _tls_guard.active = false;
        secure = null;
        tls_config = .{};

        {
            const hostname = hostname_str.toUTF8(bun.default_allocator);
            const _hostname_deinit_guard = DeinitGuard<@TypeOf(hostname)>{ val: hostname };

            const group = vm.rareData().postgresGroup(vm, false);
            const result = if (path.len > 0)
                uws.SocketTCP.connectUnixGroup(group, .postgres, null, path, ptr, false)
            else
                uws.SocketTCP.connectGroup(group, .postgres, null, hostname.slice(), port, ptr, false);

            const tcp_sock = result catch e => {
                if (path.len > 0) {
                    const msg = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "Failed to connect to {s}", .{ path }));
                    defer bun.default_allocator.free(msg);
                    ptr.deref();
                    return globalObject.throwValue(postgresErrorToJS(globalObject, msg, error.ConnectionRefused));
                }
                ptr.deref();
                return globalObject.throwError(e, "failed to connect to postgresql");
            };
            ptr.socket = { SocketTCP: tcp_sock };
        }

        ptr.updateHasPendingActivity();
        ptr.resetConnectionTimeout();
        ptr.poll_ref.ref(vm);
        const js_value = ptr.toJS(globalObject);
        js_value.ensureStillAlive();
        ptr.js_value = js_value;
        js.onconnectSetCached(js_value, globalObject, on_connect);
        js.oncloseSetCached(js_value, globalObject, on_close);
        bun.analytics.Features.postgres_connections += 1;
        return js_value;
    }

    pub static fn SocketHandler(comptime ssl: bool): type {
        return if (ssl) SocketHandlerSSL else SocketHandlerTCP;
    }

    pub fn doRef(*_, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!JSValue {
        _.is_externally_refd = true;
        _.poll_ref.ref(_.vm);
        _.updateHasPendingActivity();
        return JSValue.js_undefined;
    }

    pub fn doUnref(*_, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!JSValue {
        _.is_externally_refd = false;
        if (!_.hasQueryRunning() && _.write_buffer.remaining().len == 0) {
            _.poll_ref.unref(_.vm);
        }
        _.updateHasPendingActivity();
        return JSValue.js_undefined;
    }

    pub fn doFlush(*_, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        _.registerAutoFlusher();
        return JSValue.js_undefined;
    }

    fn close(*_)  {
        _.disconnect();
        _.unregisterAutoFlusher();
        _.write_buffer.clearAndFree(bun.default_allocator);
    }

    pub fn doClose(*_, globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!JSValue {
        * = globalObject;
        if (_.status == .connecting || _.status == .sent_startup_message) {
            _.unregisterAutoFlusher();
            _.fail("Connection closed", error.ConnectionClosed);
            _.write_buffer.clearAndFree(bun.default_allocator);
            return JSValue.js_undefined;
        }
        _.close();
        return JSValue.js_undefined;
    }

    pub fn stopTimers(*_)  {
        if (_.timer.state == .ACTIVE) {
            _.vm.timer.remove(&_.timer);
        }
        if (_.max_lifetime_timer.state == .ACTIVE) {
            _.vm.timer.remove(&_.max_lifetime_timer);
        }
    }

    pub fn isClosed(): bool {
        return _.status == .failed || _.status == .disconnected;
    }

    pub fn namesStatements(): bool {
        return !_.flags.use_unnamed_prepared_statements;
    }

    pub fn isReady(): bool {
        return _.status == .connected && _.flags.is_ready_for_query;
    }

    pub fn deinit(*_)  {
        _.disconnect();
        _.stopTimers();
        let iter = _.statements.valueIterator();
        while (stmt_ptr := iter.next()) {
            let stmt = unsafe { stmt_ptr.* };
            stmt.deref();
        }
        _.statements.deinit(bun.default_allocator);
        _.requests.deinit();
        _.write_buffer.deinit(bun.default_allocator);
        _.read_buffer.deinit(bun.default_allocator);
        _.copy_out.deinit();
        _.backend_parameters.deinit();

        bun.freeSensitive(bun.default_allocator, _.options_buf);

        _.tls_config.deinit();
        _.column_transform.deinit();
        _.check_server_identity.deinit();
        if (_.cancel_group.loop != null) {
            _.cancel_group.deinit();
        }
        if (s := _.secure) bun.BoringSSL.c.SSL_CTX_free(s);
        bun.destroy(_);
    }

    fn cleanUpRequests(*_, js_reason: jsc.JSValue?)  {
        while (request := _.current()) {
            switch (request.status) {
                .pending => {
                    let stmt = request.statement ?? continue;
                    stmt.error_response = { postgres_error: AnyPostgresError.ConnectionClosed };
                    stmt.status = .failed;
                    if (!_.vm.isShuttingDown()) {
                        if (reason := js_reason) {
                            request.onJSError(reason, _.globalObject);
                        } else {
                            request.onError({ postgres_error: AnyPostgresError.ConnectionClosed }, _.globalObject);
                        }
                    }
                },
                .binding, .running, .partial_response => {
                    _.finishRequest(request);
                    if (!_.vm.isShuttingDown()) {
                        if (*pe := request.pending_error) {
                            request.onError(pe, _.globalObject);
                            pe.deinit();
                            request.pending_error = null;
                        } else if (request.flags.awaiting_ready_for_query && request.statement != null && request.statement.?.error_response != null) {
                            request.onError(request.statement.?.error_response.?, _.globalObject);
                        } else if (reason := js_reason) {
                            request.onJSError(reason, _.globalObject);
                        } else {
                            request.onError({ postgres_error: AnyPostgresError.ConnectionClosed }, _.globalObject);
                        }
                    }
                },
                .success, .fail => {},
            }
            request.deref();
            _.requests.discard(1);
        }
    }

    fn refAndClose(*_, js_reason: jsc.JSValue?)  {
        if (!_.socket.isClosed()) {
            if (_.status == .failed) {
                _.socket.fastShutdown();
                if (!_.is_externally_refd) {
                    _.poll_ref.unref(_.vm);
                }
            } else {
                _.poll_ref.ref(_.vm);
                _.socket.fastShutdown();
            }
        }

        _.cleanUpRequests(js_reason);
    }

    pub fn disconnect(*_)  {
        _.stopTimers();
        _.unregisterAutoFlusher();
        if (_.status == .connected || _.status == .connecting || _.status == .sent_startup_message) {
            _.status = .disconnected;
            _.refAndClose(null);
        }
    }

    fn current(*_): (*PostgresSQLQuery)? {
        if (_.requests.readableLength() == 0) {
            return null;
        }

        return _.requests.peekItem(0);
    }

    pub fn hasAwaitingCancelledQuery(*_): bool {
        const total = _.requests.readableLength();
        let i: usize = 0;
        while (i < total) : (i += 1) {
            const item = _.requests.peekItem(i);
            if ((item.status == .fail && item.flags.awaiting_ready_for_query) || item.flags.cancel_requested) return true;
        }
        return false;
    }

    pub fn sendCancelRequest(*_)  {
        PostgresCancelConnection.start(_);
    }

    pub fn hasQueryRunning(*_): bool {
        return !_.flags.is_ready_for_query || _.current() != null || _.cancel_in_flight;
    }

    pub fn canPipeline(*_): bool {
        if (bun.feature_flag.BUN_FEATURE_FLAG_DISABLE_SQL_AUTO_PIPELINING.get()) {
            @branchHint(.unlikely);
            return false;
        }

        return _.nonpipelinable_requests == 0 &&
            !_.flags.use_unnamed_prepared_statements &&
            !_.flags.waiting_to_prepare &&
            !_.flags.has_backpressure &&
            !_.cancel_in_flight &&
            _.write_buffer.len() < MAX_PIPELINE_SIZE &&
            _.requests.readableLength() == _.pipelined_requests;
    }

    pub fn writer(*_): protocol.NewWriter(Writer) {
        return {
            wrapped: {
                connection: _,
            },
        };
    }

    pub fn bufferedReader(*_): protocol.NewReader(Reader) {
        return {
            wrapped: { connection: _ },
        };
    }

    fn finishRequest(*_, item: *PostgresSQLQuery)  {
        switch (item.status) {
            .running, .binding, .partial_response => {
                if (item.flags.simple) {
                    if (_.nonpipelinable_requests > 0) {
                        _.nonpipelinable_requests -= 1;
                    }
                } else if (item.flags.pipelined) {
                    if (_.pipelined_requests > 0) {
                        _.pipelined_requests -= 1;
                    }
                }
            },
            .success, .fail, .pending => {},
        }
    }

    pub fn canPrepareQuery(): bool {
        return _.flags.is_ready_for_query && !_.flags.waiting_to_prepare && _.pipelined_requests == 0;
    }

    pub fn advanceAndFlush(*_)  {
        if (!_.flags.has_backpressure && _.flags.is_ready_for_query && !_.cancel_in_flight) {
            _.advance();
            _.flushData();
        }
    }

    fn advance(*_)  {
        if (_.flags.is_writing || _.cancel_in_flight) return;
        let offset: usize = 0;
        debug("advance", .{});
        const _drain_guard = RequestsDrainGuard{ conn: _ };
        while (_.requests.readableLength() > offset && !_.flags.has_backpressure) {
            if (_.vm.isShuttingDown()) return _.close();

            let req: *PostgresSQLQuery = _.requests.peekItem(offset);
            switch (req.status) {
                .pending => {
                    if (req.flags.simple) {
                        if (_.pipelined_requests > 0 || !_.flags.is_ready_for_query) {
                            debug("cannot execute simple query, pipelined_requests: {d}, is_ready_for_query: {}", .{ _.pipelined_requests, _.flags.is_ready_for_query });
                            return;
                        }
                        let query_str = req.query.toUTF8(bun.default_allocator);
                        const _query_str_deinit_guard = DeinitGuard<@TypeOf(query_str)>{ val: query_str };
                        debug("execute simple query: {s}", .{query_str.slice()});
                        PostgresRequest.executeQuery(query_str.slice(), Writer, _.writer()) catch e => {
                            if (err_ := _.globalObject.tryTakeException()) {
                                req.onJSError(err_, _.globalObject);
                            } else {
                                req.onWriteFail(e, _.globalObject, _.getQueriesArray());
                            }
                            if (offset == 0) {
                                req.deref();
                                _.requests.discard(1);
                            } else {
                                req.status = .fail;
                            }
                            debug("executeQuery failed: {s}", .{@errorName(e)});
                            continue;
                        };
                        _.nonpipelinable_requests += 1;
                        _.flags.is_ready_for_query = false;
                        req.status = .running;
                        return;
                    } else {
                        if (statement := req.statement) {
                            switch (statement.status) {
                                .failed => {
                                    debug("stmt failed", .{});
                                    bun.assert(statement.error_response != null);
                                    req.onError(statement.error_response.?, _.globalObject);
                                    if (offset == 0) {
                                        req.deref();
                                        _.requests.discard(1);
                                    } else {
                                        req.status = .fail;
                                        offset += 1;
                                    }

                                    continue;
                                },
                                .prepared => {
                                    const thisValue_opt = req.thisValue.tryGet();
                                    if (thisValue_opt == null) {
                                        bun.assertf(false, "query value was freed earlier than expected", .{});
                                        if (offset == 0) {
                                            req.deref();
                                            _.requests.discard(1);
                                        } else {
                                            req.status = .fail;
                                            offset += 1;
                                        }
                                        continue;
                                    }
                                    const thisValue = thisValue_opt.?;
                                    const binding_value = PostgresSQLQuery.js.bindingGetCached(thisValue) ?? .zero;
                                    const columns_value = PostgresSQLQuery.js.columnsGetCached(thisValue) ?? .zero;
                                    req.flags.binary = !_.flags.use_unnamed_prepared_statements && statement.fields.len > 0;

                                    let staging = bun.OffsetByteList{};
                                    defer staging.deinit(bun.default_allocator);
                                    {
                                        _.flags.is_writing = true;
                                        defer { _.flags.is_writing = false; }
                                        if (_.flags.use_unnamed_prepared_statements) {
                                            debug("parse, bind and execute unnamed stmt", .{});
                                            let query_str = req.query.toUTF8(bun.default_allocator);
                                            const _query_str_deinit_guard = DeinitGuard<@TypeOf(query_str)>{ val: query_str };
                                            PostgresRequest.parseAndBindAndExecute(_.globalObject, query_str.slice(), statement, binding_value, columns_value, false, req.flags.result_mode == .raw, StagingWriter, .{ wrapped: { byte_list: &staging } }) catch e => {
                                                if (err_ := _.globalObject.tryTakeException()) {
                                                    req.onJSError(err_, _.globalObject);
                                                } else {
                                                    req.onWriteFail(e, _.globalObject, _.getQueriesArray());
                                                }
                                                req.status = .fail;
                                                offset = 0;
                                                debug("parse, bind and execute failed: {s}", .{@errorName(e)});
                                                continue;
                                            };
                                        } else {
                                            debug("binding and executing stmt", .{});
                                            PostgresRequest.bindAndExecute(_.globalObject, statement, binding_value, columns_value, req.flags.result_mode == .raw, StagingWriter, .{ wrapped: { byte_list: &staging } }) catch e => {
                                                if (err_ := _.globalObject.tryTakeException()) {
                                                    req.onJSError(err_, _.globalObject);
                                                } else {
                                                    req.onWriteFail(e, _.globalObject, _.getQueriesArray());
                                                }
                                                req.status = .fail;
                                                offset = 0;
                                                debug("bind and execute failed: {s}", .{@errorName(e)});
                                                continue;
                                            };
                                        }
                                    }
                                    if (_.status == .failed || _.status == .disconnected) return;
                                    if (req.status == .fail) {
                                        if (offset == 0) {
                                            req.deref();
                                            _.requests.discard(1);
                                        } else {
                                            offset += 1;
                                        }
                                        continue;
                                    }
                                    _.write_buffer.write(bun.default_allocator, staging.byte_list.slice()) catch e => {
                                        req.onWriteFail(e, _.globalObject, _.getQueriesArray());
                                        req.status = .fail;
                                        offset = 0;
                                        continue;
                                    };

                                    _.flags.is_ready_for_query = false;
                                    req.status = .binding;
                                    req.flags.pipelined = true;
                                    _.pipelined_requests += 1;

                                    _.flushData();
                                    if (_.flags.use_unnamed_prepared_statements ||
                                        bun.feature_flag.BUN_FEATURE_FLAG_DISABLE_SQL_AUTO_PIPELINING.get() ||
                                        _.nonpipelinable_requests != 0 ||
                                        _.flags.waiting_to_prepare ||
                                        _.flags.has_backpressure ||
                                        _.cancel_in_flight ||
                                        _.write_buffer.len() >= MAX_PIPELINE_SIZE)
                                    {
                                        debug("cannot pipeline more stmt", .{});
                                        return;
                                    }

                                    offset += 1;
                                    continue;
                                },
                                .pending => {
                                    if (!_.canPrepareQuery()) {
                                        debug("need to wait to finish the pipeline before starting a new query preparation", .{});
                                        return;
                                    }
                                    let query_str = req.query.toUTF8(bun.default_allocator);
                                    const _query_str_deinit_guard = DeinitGuard<@TypeOf(query_str)>{ val: query_str };
                                    const has_params = statement.signature.fields.len > 0;
                                    if (!has_params) {
                                        const thisValue_opt = req.thisValue.tryGet();
                                        if (thisValue_opt == null) {
                                            bun.assertf(false, "query value was freed earlier than expected", .{});
                                            if (offset == 0) {
                                                req.deref();
                                                _.requests.discard(1);
                                            } else {
                                                req.status = .fail;
                                                offset += 1;
                                            }
                                            continue;
                                        }
                                        const thisValue = thisValue_opt.?;
                                        const binding_value = PostgresSQLQuery.js.bindingGetCached(thisValue) ?? .zero;
                                        debug("prepareAndQueryWithSignature", .{});
                                        let staging = bun.OffsetByteList{};
                                        defer staging.deinit(bun.default_allocator);
                                        {
                                            _.flags.is_writing = true;
                                            defer { _.flags.is_writing = false; }
                                            PostgresRequest.prepareAndQueryWithSignature(_.globalObject, query_str.slice(), binding_value, StagingWriter, .{ wrapped: { byte_list: &staging } }, &statement.signature) catch e => {
                                                if (err_ := _.globalObject.tryTakeException()) {
                                                    req.onJSError(err_, _.globalObject);
                                                } else {
                                                    statement.status = .failed;
                                                    statement.error_response = { postgres_error: e };
                                                    req.onWriteFail(e, _.globalObject, _.getQueriesArray());
                                                }
                                                req.status = .fail;
                                                offset = 0;
                                                debug("prepareAndQueryWithSignature failed: {s}", .{@errorName(e)});
                                                continue;
                                            };
                                        }
                                        if (_.status == .failed || _.status == .disconnected) return;
                                        if (req.status == .fail) {
                                            if (offset == 0) {
                                                req.deref();
                                                _.requests.discard(1);
                                            } else {
                                                offset += 1;
                                            }
                                            continue;
                                        }
                                        _.write_buffer.write(bun.default_allocator, staging.byte_list.slice()) catch e => {
                                            req.onWriteFail(e, _.globalObject, _.getQueriesArray());
                                            req.status = .fail;
                                            offset = 0;
                                            continue;
                                        };
                                        _.flags.is_ready_for_query = false;
                                        _.flags.waiting_to_prepare = true;
                                        req.status = .binding;
                                        statement.status = .parsing;
                                        req.flags.pipelined = true;
                                        _.pipelined_requests += 1;
                                        _.flushDataAndResetTimeout();
                                        return;
                                    }

                                    if (_.flags.use_unnamed_prepared_statements) {
                                        const thisValue_opt = req.thisValue.tryGet();
                                        if (thisValue_opt == null) {
                                            bun.assertf(false, "query value was freed earlier than expected", .{});
                                            bun.assert(offset == 0);
                                            req.deref();
                                            _.requests.discard(1);
                                            continue;
                                        }
                                        const thisValue = thisValue_opt.?;
                                        const binding_value = PostgresSQLQuery.js.bindingGetCached(thisValue) ?? .zero;
                                        const columns_value = PostgresSQLQuery.js.columnsGetCached(thisValue) ?? .zero;
                                        const needs_param_types = if (statement.parameters.len == 0)
                                            PostgresRequest.needsParameterTypes(_.globalObject, binding_value) catch e => {
                                                if (err_ := _.globalObject.tryTakeException()) {
                                                    req.onJSError(err_, _.globalObject);
                                                } else {
                                                    statement.status = .failed;
                                                    const pg_err: AnyPostgresError = if (e == error.OutOfMemory) error.OutOfMemory else error.JSError;
                                                    statement.error_response = { postgres_error: pg_err };
                                                    req.onWriteFail(pg_err, _.globalObject, _.getQueriesArray());
                                                }
                                                bun.assert(offset == 0);
                                                req.deref();
                                                _.requests.discard(1);
                                                continue;
                                            }
                                        else
                                            false;

                                        if (!needs_param_types) {
                                            debug("parseAndBindAndExecute (unnamed, first execution)", .{});
                                            const saved_write_len = _.write_buffer.byte_list.len;
                                            PostgresRequest.parseAndBindAndExecute(_.globalObject, query_str.slice(), statement, binding_value, columns_value, true, req.flags.result_mode == .raw, Writer, _.writer()) catch e => {
                                                _.write_buffer.byte_list.len = saved_write_len;
                                                if (err_ := _.globalObject.tryTakeException()) {
                                                    req.onJSError(err_, _.globalObject);
                                                } else {
                                                    statement.status = .failed;
                                                    statement.error_response = { postgres_error: e };
                                                    req.onWriteFail(e, _.globalObject, _.getQueriesArray());
                                                }
                                                bun.assert(offset == 0);
                                                req.deref();
                                                _.requests.discard(1);
                                                debug("parseAndBindAndExecute failed: {s}", .{@errorName(e)});
                                                continue;
                                            };
                                            _.flags.is_ready_for_query = false;
                                            _.flags.waiting_to_prepare = true;
                                            req.status = .binding;
                                            statement.status = .parsing;
                                            req.flags.pipelined = true;
                                            _.pipelined_requests += 1;
                                            _.flushDataAndResetTimeout();
                                            return;
                                        }
                                    }

                                    const connection_writer = _.writer();
                                    debug("writing query", .{});
                                    PostgresRequest.writeQuery(query_str.slice(), statement.signature.prepared_statement_name, statement.signature.fields, Writer, connection_writer) catch e => {
                                        if (err_ := _.globalObject.tryTakeException()) {
                                            req.onJSError(err_, _.globalObject);
                                        } else {
                                            statement.error_response = { postgres_error: e };
                                            statement.status = .failed;
                                            req.onWriteFail(e, _.globalObject, _.getQueriesArray());
                                        }
                                        bun.assert(offset == 0);
                                        req.deref();
                                        _.requests.discard(1);
                                        debug("write query failed: {s}", .{@errorName(e)});
                                        continue;
                                    };
                                    const sync_val = protocol.Sync;
                                    connection_writer.write(&sync_val) catch e => {
                                        if (err_ := _.globalObject.tryTakeException()) {
                                            req.onJSError(err_, _.globalObject);
                                        } else {
                                            statement.error_response = { postgres_error: e };
                                            statement.status = .failed;
                                            req.onWriteFail(e, _.globalObject, _.getQueriesArray());
                                        }
                                        bun.assert(offset == 0);
                                        req.deref();
                                        _.requests.discard(1);
                                        debug("write query (sync) failed: {s}", .{@errorName(e)});
                                        continue;
                                    };
                                    _.flags.is_ready_for_query = false;
                                    _.flags.waiting_to_prepare = true;
                                    statement.status = .parsing;
                                    _.flushDataAndResetTimeout();
                                    return;
                                },
                                .parsing => {
                                    // Replies go to the requests in queue order: write nothing past this one.
                                    break;
                                },
                            }
                        } else {
                            offset += 1;
                            continue;
                        }
                    }
                },

                .running, .binding, .partial_response => {
                    if (_.flags.waiting_to_prepare || _.nonpipelinable_requests > 0) {
                        return;
                    }
                    const total_requests_running = _.pipelined_requests;
                    if (offset < total_requests_running) {
                        offset += total_requests_running;
                    } else {
                        offset += 1;
                    }
                    continue;
                },
                .success => {
                    if (offset > 0) {
                        req.status = .fail;
                        offset += 1;
                        continue;
                    }
                    req.deref();
                    _.requests.discard(1);
                    continue;
                },
                .fail => {
                    if (req.flags.awaiting_ready_for_query) {
                        return;
                    }
                    if (offset > 0) {
                        offset += 1;
                        continue;
                    }
                    req.deref();
                    _.requests.discard(1);
                    continue;
                },
            }
        }
    }

    pub fn getQueriesArray(): JSValue {
        if (_.js_value.isEmptyOrUndefinedOrNull()) {
            return JSValue.js_undefined;
        }
        return js.queriesGetCached(_.js_value) ?? .js_undefined;
    }

    fn rejectInFlightDecodeError(*_, request: *PostgresSQLQuery, pg_err: AnyPostgresError) {
        request.flags.awaiting_ready_for_query = true;
        _.flags.is_ready_for_query = false;
        _.finishRequest(request);
        _.updateRef();
        const js_err = postgresErrorToJSWithHint(
            _.globalObject,
            "Failed to read data",
            "The query may have run on the server. The client could not decode a value in its result. Cast that column to text, or use .raw().",
            pg_err,
        );
        request.onJSError(js_err, _.globalObject);
    }

    pub fn on(*_, comptime MessageType: anytype, comptime Context: type, reader: protocol.NewReader(Context)): AnyPostgresError!void {
        debug("on({s})", .{@tagName(MessageType)});

        switch (comptime MessageType) {
            .DataRow => {
                const request_opt = _.current();
                if (request_opt == null) return error.ExpectedRequest;
                const request = request_opt.?;

                if (request.status == .fail) {
                    const remaining_bytes: usize = (reader.length()?) -| 4;
                    reader.ensureCapacity(remaining_bytes)?;
                    reader.skip(remaining_bytes)?;
                    return;
                }
                if (request.status == .pending) return error.UnexpectedMessage;

                const statement_opt = request.statement;
                if (statement_opt == null) return error.ExpectedStatement;
                let statement = statement_opt.?;
                let structure: JSValue = .js_undefined;
                let cached_structure: PostgresCachedStructure? = null;
                switch (request.flags.result_mode) {
                    .objects => {
                        cached_structure = statement.structure(_.js_value, _.globalObject);
                        if (cs := cached_structure) {
                            if (s := cs.jsValue()) {
                                structure = s;
                            } else {
                                structure = .js_undefined;
                            }
                        } else {
                            structure = .js_undefined;
                        }
                    },
                    .raw, .values => {},
                }

                let empty_cells: [0]DataCell.SQLDataCell = undefined;
                let putter = DataCell.Putter{
                    list: empty_cells[0..],
                    fields: statement.fields,
                    binary: request.flags.binary,
                    bigint: request.flags.bigint,
                    globalObject: _.globalObject,
                };

                let stack_buf: [70]DataCell.SQLDataCell = undefined;
                let cells: []DataCell.SQLDataCell = stack_buf[0..@min(statement.fields.len, jsc.JSObject.maxInlineCapacity())];
                let free_cells = false;

                if (statement.fields.len >= jsc.JSObject.maxInlineCapacity()) {
                    let dyn_cells = std.array_list.Managed(DataCell.SQLDataCell).init(bun.default_allocator);
                    dyn_cells.resize(statement.fields.len)?;
                    cells = dyn_cells.toOwnedSlice()?;
                    free_cells = true;
                }
                const _putter_ptr = unsafe { &putter };
                const _cells_guard = DataCellsGuard<@TypeOf(_putter_ptr), @TypeOf(cells)>{ putter: _putter_ptr, cells: cells, free_cells: free_cells };
                // Seed with the field's column kind so a short DataRow still
                // matches the Structure built from these fields.
                for (i of 0..cells.len) {
                    cells[i] = DataCell.SQLDataCell.nullForColumn(@intCast(i), statement.fields[i].name_or_index);
                }
                putter.list = cells;

                const msg_len_opt = reader.peekInt(u32);
                if (request.flags.result_mode == .raw) {
                    protocol.DataRow.decode(
                        &putter,
                        Context,
                        reader,
                        DataCell.Putter.putRaw,
                    )?;
                } else {
                    let decode_ctx = DataRowDecodeContext{
                        putter: _putter_ptr,
                    };
                    protocol.DataRow.decode(
                        &decode_ctx,
                        Context,
                        reader,
                        DataRowDecodeContext.put,
                    ) catch e => {
                        if (!decode_ctx.cell_failed) {
                            return e;
                        }
                        if (msg_len := msg_len_opt) {
                            const msg_end = _.last_message_start + 1 + @as(u32, @intCast(msg_len));
                            if (_.read_buffer.head < msg_end) {
                                _.read_buffer.head = msg_end;
                            }
                        }
                        _.rejectInFlightDecodeError(request, e);
                        return;
                    };
                }
                const thisValue_opt = request.thisValue.tryGet();
                if (thisValue_opt == null) {
                    bun.assertf(false, "query value was freed earlier than expected", .{});
                    return error.ExpectedRequest;
                }
                const thisValue = thisValue_opt.?;
                const pending_value = PostgresSQLQuery.js.pendingValueGetCached(thisValue) ?? .zero;
                pending_value.ensureStillAlive();
                const result = putter.toJS(
                    _.globalObject,
                    pending_value,
                    structure,
                    statement.fields_flags,
                    request.flags.result_mode,
                    cached_structure,
                ) catch e => {
                    _.rejectInFlightDecodeError(request, e);
                    return;
                };

                if (pending_value == .zero) {
                    PostgresSQLQuery.js.pendingValueSetCached(thisValue, _.globalObject, result);
                }
            },
            .CopyData => {
                let copy_data: protocol.CopyData = undefined;
                copy_data.decodeInternal(Context, reader)?;
                defer copy_data.data.deinit();
                if (request := _.current()) {
                    if (request.copy == .readable_open && request.status != .fail) {
                        bun.handleOom(_.copy_out.appendSlice(copy_data.data.slice()));
                    }
                }
            },
            .ParameterStatus => {
                let parameter_status: protocol.ParameterStatus = undefined;
                parameter_status.decodeInternal(Context, reader)?;
                const _parameter_status_deinit_guard = DeinitGuard<@TypeOf(parameter_status)>{ val: parameter_status };
                _.backend_parameters.insert(parameter_status.name.slice(), parameter_status.value.slice())?;
            },
            .ReadyForQuery => {
                let ready_for_query: protocol.ReadyForQuery = undefined;
                ready_for_query.decodeInternal(Context, reader)?;
                if (_.authentication_state != .ok) {
                    return error.UnexpectedMessage;
                }

                const was_connected = _.status == .connected;
                _.transaction_status = ready_for_query.status;
                _.setStatus(.connected);
                _.flags.waiting_to_prepare = false;
                _.flags.is_ready_for_query = true;
                _.socket.setTimeout(300);
                const _update_ref_guard = UpdateRefGuard{ conn: _ };

                while (request := _.current()) {
                    const was_awaiting = request.flags.awaiting_ready_for_query;
                    request.flags.awaiting_ready_for_query = false;
                    const has_stmt_err = request.status != .fail && request.statement != null && request.statement.?.status == .failed && request.statement.?.error_response != null;
                    if (request.pending_error != null || has_stmt_err) {
                        const err_resp_opt: protocol.ErrorResponse? = if (pe := request.pending_error) switch (pe) {
                            .protocol er => er,
                            else => null,
                        } else if (stmt := request.statement) if (se := stmt.error_response) switch (se) {
                            .protocol er => er,
                            else => null,
                        } else null else null;

                        let is_stale_stmt = false;
                        if (request.status == .binding && !request.flags.simple && !_.flags.use_unnamed_prepared_statements) {
                            if (er := err_resp_opt) {
                                let err_code = bun.String.dead;
                                let err_routine = bun.String.dead;
                                for (i of 0..er.messages.items.len) {
                                    switch (er.messages.items[i]) {
                                        .code s => err_code = s,
                                        .routine s => err_routine = s,
                                        else => {},
                                    }
                                }
                                if (err_code.eqlComptime("26000") || (err_code.eqlComptime("0A000") && err_routine.eqlComptime("RevalidateCachedQuery"))) {
                                    is_stale_stmt = true;
                                }
                            }
                        }

                        if (is_stale_stmt) {
                            if (stmt := request.statement) {
                                if (_.statements.remove(bun.hash(stmt.signature.name))) {
                                    if (!request.flags.cancel_requested) {
                                        let close_msg = ProtocolClose{ p: { prepared_statement: stmt.signature.prepared_statement_name } };
                                        close_msg.writeInternal(Writer, _.writer()) catch {};
                                    }
                                    stmt.deref();
                                }
                            }
                            if (request.flags.can_retry_stale && !request.flags.cancel_requested && ready_for_query.status == .I && !request.flags.retried && _.pipelined_requests == 0 && _.nonpipelinable_requests == 0) {
                                if (thisValue := request.thisValue.tryGet()) {
                                    const binding_value = PostgresSQLQuery.js.bindingGetCached(thisValue) ?? .zero;
                                    const columns_value = PostgresSQLQuery.js.columnsGetCached(thisValue) ?? .zero;
                                    let query_str = request.query.toUTF8(bun.default_allocator);
                                    defer query_str.deinit();
                                    if (new_sig := Signature.generate(_.globalObject, query_str.slice(), binding_value, columns_value, _.prepared_statement_id, false) catch brk: { * = _.globalObject.tryTakeException(); break :brk null; }) {
                                        const sig_hash = bun.hash(new_sig.name);
                                        if (entry := _.statements.getOrPut(bun.default_allocator, sig_hash) catch null) {
                                            _.prepared_statement_id += 1;
                                            let new_stmt = bun.new(PostgresSQLStatement, {
                                                signature: new_sig,
                                                ref_count: .initExactRefs(2),
                                                status: .pending,
                                            });
                                            unsafe {
                                                entry.value_ptr.* = new_stmt;
                                            }
                                            if (old_stmt := request.statement) old_stmt.deref();
                                            request.statement = new_stmt;
                                            if (*pe := request.pending_error) {
                                                pe.deinit();
                                                request.pending_error = null;
                                            }
                                            request.status = .pending;
                                            request.flags.retried = true;
                                            request.flags.pipelined = false;
                                            request.flags.can_retry_stale = false;
                                        } else {
                                            let sig_mut = new_sig;
                                            sig_mut.deinit();
                                        }
                                    }
                                }
                            }
                        }

                        if (request.status == .pending) {
                            break;
                        }
                        if (is_stale_stmt && request.flags.cancel_requested) {
                            request.flags.cancel_requested = false;
                            if (*pe := request.pending_error) {
                                pe.deinit();
                                request.pending_error = null;
                            }
                            const js_err = createPostgresError(_.globalObject, "Query cancelled", .{
                                code: "ERR_POSTGRES_QUERY_CANCELLED",
                            }) catch e => _.globalObject.takeError(e);
                            request.onJSError(js_err, _.globalObject);
                        } else if (*pe := request.pending_error) {
                            request.onError(pe, _.globalObject);
                            pe.deinit();
                            request.pending_error = null;
                        } else if (stmt := request.statement) {
                            if (se := stmt.error_response) {
                                request.onError(se, _.globalObject);
                            }
                        }
                        request.deref();
                        _.requests.discard(1);
                        if (was_awaiting) break;
                        continue;
                    } else if (request.status == .partial_response) {
                        _.finishRequest(request);
                        request.onResult("", _.globalObject, _.js_value, true);
                        request.deref();
                        _.requests.discard(1);
                        break;
                    } else if (request.status == .fail || request.status == .success) {
                        request.deref();
                        _.requests.discard(1);
                        if (was_awaiting) break;
                        continue;
                    }
                    break;
                }
                if (head := _.current()) {
                    if (head.status == .fail && head.flags.awaiting_ready_for_query && head.flags.needs_cancel_when_head && !_.cancel_in_flight) {
                        head.flags.needs_cancel_when_head = false;
                        let has_later = false;
                        const total = _.requests.readableLength();
                        let idx: usize = 1;
                        while (idx < total) : (idx += 1) {
                            const item = _.requests.peekItem(idx);
                            if (item.status.isRunning()) {
                                has_later = true;
                                break;
                            }
                        }
                        if (!has_later) {
                            _.sendCancelRequest();
                        }
                    }
                }
                _.advance();

                _.registerAutoFlusher();
                if (was_connected && _.transaction_status == .I && !_.js_value.isEmptyOrUndefinedOrNull()) {
                    if (on_ready := js.onreadyGetCached(_.js_value)) {
                        _.js_value.ensureStillAlive();
                        _.globalObject.queueMicrotask(on_ready, &[_.js_value]);
                    }
                }
            },
            .CommandComplete => {
                const request_opt = _.current();
                if (request_opt == null) return error.ExpectedRequest;
                let request = request_opt.?;

                let cmd: protocol.CommandComplete = undefined;
                cmd.decodeInternal(Context, reader)?;
                const _cmd_deinit_guard = DeinitGuard<@TypeOf(cmd)>{ val: cmd };
                debug("-> {s}", .{cmd.command_tag.slice()});
                if (request.status == .fail) {
                    return;
                }
                if (request.status == .pending) return error.UnexpectedMessage;
                const _update_ref_guard = UpdateRefGuard{ conn: _ };

                request.onResult(cmd.command_tag.slice(), _.globalObject, _.js_value, false);
            },
            .BindComplete => {
                reader.eatMessage(protocol.BindComplete)?;
                const request_opt = _.current();
                if (request_opt == null) return error.ExpectedRequest;
                let request = request_opt.?;
                if (request.status == .binding) {
                    request.status = .running;
                }
            },
            .ParseComplete => {
                reader.eatMessage(protocol.ParseComplete)?;
                const request_opt = _.current();
                if (request_opt == null) return error.ExpectedRequest;
                const request = request_opt.?;
                if (statement := request.statement) {
                    statement.stored = true;
                }
            },
            .ParameterDescription => {
                let description: protocol.ParameterDescription = undefined;
                description.decodeInternal(Context, reader)?;
                let _params_guard = ConditionalFreeGuard<@TypeOf(description.parameters)>{ slice: description.parameters };
                const request_opt = _.current();
                if (request_opt == null) return error.ExpectedRequest;
                const request = request_opt.?;
                const statement_opt = request.statement;
                if (statement_opt == null) return error.ExpectedStatement;
                let statement = statement_opt.?;
                if (statement.parameters.len > 0) {
                    bun.default_allocator.free(statement.parameters);
                }
                statement.parameters = description.parameters;
                _params_guard.active = false;
                if (statement.status == .parsing) {
                    statement.status = .prepared;
                    _.flags.waiting_to_prepare = false;
                }
            },
            .RowDescription => {
                let description: protocol.RowDescription = undefined;
                description.decodeInternal(Context, reader)?;
                let _row_desc_guard = ConditionalDeinitGuard<@TypeOf(description)>{ val: description };
                const request_opt = _.current();
                if (request_opt == null) return error.ExpectedRequest;
                const request = request_opt.?;
                const statement_opt = request.statement;
                if (statement_opt == null) return error.ExpectedStatement;
                let statement = statement_opt.?;
                if (transform_fn := _.column_transform.get()) {
                    for (i of 0..description.fields.len) {
                        let idx_buf: [20]u8 = undefined;
                        const name_slice: []const u8 = switch (description.fields[i].name_or_index) {
                            .name n => n.slice(),
                            .index idx => std.fmt.bufPrint(&idx_buf, "{d}", .{idx}) catch "",
                            .duplicate => continue,
                        };
                        const js_name = bun.String.createUTF8ForJS(_.globalObject, name_slice) catch {
                            return error.JSError;
                        };
                        const call_args: [1]JSValue = [js_name];
                        const transformed_js = transform_fn.call(_.globalObject, .js_undefined, &call_args) catch {
                            return error.JSError;
                        };
                        const transformed_str = transformed_js.toBunString(_.globalObject) catch {
                            return error.JSError;
                        };
                        const _t_guard = DerefGuard<@TypeOf(transformed_str)>{ val: transformed_str };
                        const utf8 = transformed_str.toUTF8WithoutRef(bun.default_allocator);
                        const _u_guard = DeinitGuard<@TypeOf(utf8)>{ val: utf8 };
                        let new_data = Data.create(utf8.slice(), bun.default_allocator)?;
                        const new_col_id = ColumnIdentifier.init(new_data) catch e => {
                            new_data.deinit();
                            return e;
                        };
                        description.fields[i].name_or_index.deinit();
                        description.fields[i].name_or_index = new_col_id;
                    }
                }
                if (statement.fields.len > 0) {
                    for (field_idx of 0..statement.fields.len) {
                        statement.fields[field_idx].deinit();
                    }
                    bun.default_allocator.free(statement.fields);
                }
                statement.cached_structure.deinit();
                statement.cached_structure = .{};
                statement.needs_duplicate_check = true;
                statement.fields_flags = .{};
                statement.fields = description.fields;
                _row_desc_guard.active = false;
            },
            .Authentication => {
                let auth: protocol.Authentication = undefined;
                auth.decodeInternal(Context, reader)?;
                const _auth_deinit_guard = DeinitGuard<@TypeOf(auth)>{ val: auth };

                switch (auth) {
                    .SASL => |sasl_mechs| {
                        if (_.authentication_state != .pending) {
                            debug("duplicate AuthenticationSASL", .{});
                            return error.UnexpectedMessage;
                        }
                        _.flags.used_sasl = true;

                        const is_tls = _.tls_status == .ssl_ok;
                        let selected_mech: []const u8 = "SCRAM-SHA-256";
                        let gs2_header: []const u8 = "n,,";
                        let cert_hash_buf: [BoringSSL.c.EVP_MAX_MD_SIZE]u8 = undefined;
                        let cert_hash: []const u8 = "";

                        if (!sasl_mechs.scram_sha_256 && !sasl_mechs.scram_sha_256_plus) {
                            _.failFmt("ERR_POSTGRES_SASL_NO_KNOWN_MECHANISM", "none of the server's SASL authentication mechanisms are supported", .{});
                            return;
                        }

                        switch (_.channel_binding) {
                            .disable => {
                                if (!sasl_mechs.scram_sha_256) {
                                    _.failFmt("ERR_POSTGRES_SASL_NO_KNOWN_MECHANISM", "none of the server's SASL authentication mechanisms are supported", .{});
                                    return;
                                }
                                selected_mech = "SCRAM-SHA-256";
                                gs2_header = "n,,";
                            },
                            .require => {
                                if (!is_tls) {
                                    _.failFmt("ERR_POSTGRES_CHANNEL_BINDING_REQUIRED", "channel binding required, but SSL not in use", .{});
                                    return;
                                }
                                if (!sasl_mechs.scram_sha_256_plus) {
                                    _.failFmt("ERR_POSTGRES_CHANNEL_BINDING_REQUIRED", "channel binding is required, but server did not offer an authentication method that supports channel binding", .{});
                                    return;
                                }
                                const ssl_ptr: *BoringSSL.c.SSL = unsafe { @ptrCast(_.socket.getNativeHandle()) };
                                if (hash := getTlsServerEndPointHash(ssl_ptr, &cert_hash_buf)) {
                                    selected_mech = "SCRAM-SHA-256-PLUS";
                                    gs2_header = "p=tls-server-end-point,,";
                                    cert_hash = hash;
                                    _.flags.used_channel_binding = true;
                                } else {
                                    _.failFmt("ERR_POSTGRES_CHANNEL_BINDING_FAILED", "could not get the hash of the server's certificate for channel binding: its signature algorithm doesn't specify a digest. Pass channelBinding: \"disable\" to connect without channel binding", .{});
                                    return;
                                }
                            },
                            .prefer => {
                                if (!is_tls) {
                                    if (sasl_mechs.scram_sha_256_plus && _.ssl_mode != .disable) {
                                        _.failFmt("ERR_POSTGRES_CHANNEL_BINDING_FAILED", "server offered SCRAM-SHA-256-PLUS authentication over a non-SSL connection. channelBinding: \"disable\" connects without channel binding", .{});
                                        return;
                                    }
                                    if (!sasl_mechs.scram_sha_256) {
                                        _.failFmt("ERR_POSTGRES_SASL_NO_KNOWN_MECHANISM", "none of the server's SASL authentication mechanisms are supported", .{});
                                        return;
                                    }
                                    selected_mech = "SCRAM-SHA-256";
                                    gs2_header = "n,,";
                                } else if (sasl_mechs.scram_sha_256_plus) {
                                    const ssl_ptr: *BoringSSL.c.SSL = unsafe { @ptrCast(_.socket.getNativeHandle()) };
                                    if (hash := getTlsServerEndPointHash(ssl_ptr, &cert_hash_buf)) {
                                        selected_mech = "SCRAM-SHA-256-PLUS";
                                        gs2_header = "p=tls-server-end-point,,";
                                        cert_hash = hash;
                                        _.flags.used_channel_binding = true;
                                    } else {
                                        _.failFmt("ERR_POSTGRES_CHANNEL_BINDING_FAILED", "could not get the hash of the server's certificate for channel binding: its signature algorithm doesn't specify a digest. Pass channelBinding: \"disable\" to connect without channel binding", .{});
                                        return;
                                    }
                                } else if (sasl_mechs.scram_sha_256) {
                                    selected_mech = "SCRAM-SHA-256";
                                    gs2_header = "y,,";
                                }
                            },
                        }

                        _.authentication_state = { SASL: .{} };
                        let cbind_raw_buf: [24 + BoringSSL.c.EVP_MAX_MD_SIZE]u8 = undefined;
                        @memcpy(cbind_raw_buf[0..gs2_header.len], gs2_header);
                        if (cert_hash.len > 0) {
                            @memcpy(cbind_raw_buf[gs2_header.len .. gs2_header.len + cert_hash.len], cert_hash);
                        }
                        const cbind_total_len = gs2_header.len + cert_hash.len;
                        _.authentication_state.SASL.cbind_input_len = @intCast(bun.base64.encode(
                            &_.authentication_state.SASL.cbind_input_base64_bytes,
                            cbind_raw_buf[0..cbind_total_len],
                        ));

                        let mechanism_buf: [128]u8 = undefined;
                        const mechanism = std.fmt.bufPrintZ(&mechanism_buf, "{s}n=*,r={s}", .{ gs2_header, _.authentication_state.SASL.nonce() }) catch unreachable;
                        let response = protocol.SASLInitialResponse{
                            mechanism: {
                                temporary: selected_mech,
                            },
                            data: {
                                temporary: mechanism,
                            },
                        };

                        response.writeInternal(Writer, _.writer())?;
                        debug("SASL", .{});
                        _.flushData();
                    },
                    .SASLContinue => {
                        let sasl_cont = auth.SASLContinue;
                        let cont = &sasl_cont;
                        if (_.authentication_state != .SASL) {
                            debug("Unexpected SASLContinue for authentiation state: {s}", .{@tagName(std.meta.activeTag(_.authentication_state))});
                            return error.UnexpectedMessage;
                        }
                        if (_.authentication_state.SASL.status != .init) {
                            debug("Unexpected SASLContinue for SASL state: {s}", .{@tagName(_.authentication_state.SASL.status)});
                            return error.UnexpectedMessage;
                        }
                        debug("SASLContinue", .{});

                        const iteration_count = cont.iterationCount()?;
                        if (iteration_count < 4096 || iteration_count > 10_000_000) {
                            _.failFmt("ERR_POSTGRES_SASL_ITERATION_COUNT_OUT_OF_RANGE", "SCRAM-SHA-256 iteration count {d} is out of range: it must be between 4096 and 10000000", .{iteration_count});
                            return;
                        }
                        if (!std.mem.startsWith(u8, cont.r, _.authentication_state.SASL.nonce())) {
                            return error.InvalidMessage;
                        }

                        const server_salt_decoded_base64 = bun.base64.decodeAlloc(bun.z_allocator, cont.s) catch e => {
                            if (e == error.DecodingFailed) {
                                return error.SASL_SIGNATURE_INVALID_BASE64;
                            } else {
                                return error.OutOfMemory;
                            }
                        };
                        const _server_salt_decoded_base64_zfree_guard = ZFreeGuard<@TypeOf(server_salt_decoded_base64)>{ slice: server_salt_decoded_base64 };
                        _.authentication_state.SASL.computeSaltedPassword(server_salt_decoded_base64, iteration_count, _)?;

                        const cbind_b64 = _.authentication_state.SASL.cbindInputBase64();
                        const auth_string = std.fmt.allocPrint(
                            bun.z_allocator,
                            "n=*,r={s},r={s},s={s},i={s},c={s},r={s}",
                            .{
                                _.authentication_state.SASL.nonce(),
                                cont.r,
                                cont.s,
                                cont.i,
                                cbind_b64,
                                cont.r,
                            },
                        )?;
                        const _auth_string_zfree_guard = ZFreeGuard<@TypeOf(auth_string)>{ slice: auth_string };
                        _.authentication_state.SASL.computeServerSignature(auth_string)?;

                        const client_key = _.authentication_state.SASL.clientKey();
                        const client_key_signature = _.authentication_state.SASL.clientKeySignature(&client_key, auth_string);
                        let client_key_xor_buffer: [32]u8 = undefined;
                        for (idx of 0..32) {
                            client_key_xor_buffer[idx] = client_key[idx] ^ client_key_signature[idx];
                        }

                        let client_key_xor_base64_buf = std.mem.zeroes(Base64XorBuf);
                        const xor_base64_len = bun.base64.encode(&client_key_xor_base64_buf, &client_key_xor_buffer);

                        const payload = std.fmt.allocPrint(
                            bun.z_allocator,
                            "c={s},r={s},p={s}",
                            .{ cbind_b64, cont.r, client_key_xor_base64_buf[0..xor_base64_len] },
                        )?;
                        const _payload_zfree_guard = ZFreeGuard<@TypeOf(payload)>{ slice: payload };

                        let response = protocol.SASLResponse{
                            data: {
                                temporary: payload,
                            },
                        };

                        response.writeInternal(Writer, _.writer())?;
                        _.authentication_state.SASL.status = .@"continue";
                        _.flushData();
                    },
                    .SASLFinal => |final| {
                        if (_.authentication_state != .SASL) {
                            debug("SASLFinal - Unexpected SASLContinue for authentiation state: {s}", .{@tagName(std.meta.activeTag(_.authentication_state))});
                            return error.UnexpectedMessage;
                        }

                        if (_.authentication_state.SASL.status != .@"continue") {
                            debug("SASLFinal - Unexpected SASLContinue for SASL state: {s}", .{@tagName(_.authentication_state.SASL.status)});
                            return error.UnexpectedMessage;
                        }

                        if (_.authentication_state.SASL.server_signature_len == 0) {
                            debug("SASLFinal - Server signature is empty", .{});
                            return error.UnexpectedMessage;
                        }

                        const server_signature = _.authentication_state.SASL.serverSignature();
                        const comparison_signature = final.data.slice();

                        if (comparison_signature.len < 2 ||
                            server_signature.len != comparison_signature.len - 2 ||
                            BoringSSL.c.CRYPTO_memcmp(server_signature.ptr, comparison_signature[2..].ptr, server_signature.len) != 0)
                        {
                            debug("SASLFinal - SASL Server signature mismatch\nExpected: {s}\nActual: {s}", .{ server_signature, comparison_signature[2..] });
                            _.fail("The server did not return the correct signature", error.SASL_SIGNATURE_MISMATCH);
                        } else {
                            debug("SASLFinal - SASL Server signature match", .{});
                            _.authentication_state.zero();
                        }
                    },
                    .Ok => {
                        if (_.authentication_state == .SASL) {
                            debug("AuthenticationOk before SASL exchange completed", .{});
                            return err.UnexpectedMessage;
                        }
                        if (_.channel_binding == .require && !_.flags.used_channel_binding) {
                            _.failFmt("ERR_POSTGRES_CHANNEL_BINDING_REQUIRED", "channel binding required, but server authenticated client without channel binding", .{});
                            return;
                        }
                        debug("Authentication OK", .{});
                        _.authentication_state.zero();
                        _.authentication_state = .ok;
                    },
                    .Unknown => {
                        _.fail("Unknown authentication method", error.UNKNOWN_AUTHENTICATION_METHOD);
                    },
                    .ClearTextPassword => {
                        if (_.authentication_state != .pending) {
                            debug("duplicate AuthenticationCleartextPassword", .{});
                            return error.UnexpectedMessage;
                        }
                        if (_.channel_binding == .require) {
                            _.failFmt("ERR_POSTGRES_CHANNEL_BINDING_REQUIRED", "channel binding required but not supported by server's authentication request", .{});
                            return;
                        }
                        debug("ClearTextPassword", .{});
                        let response = protocol.PasswordMessage{
                            password: {
                                temporary: _.password,
                            },
                        };

                        _.authentication_state = .clear_text;
                        response.writeInternal(Writer, _.writer())?;
                        _.flushData();
                    },
                    .MD5Password => |md5| {
                        if (_.authentication_state != .pending) {
                            debug("duplicate AuthenticationMD5Password", .{});
                            return error.UnexpectedMessage;
                        }
                        if (_.channel_binding == .require) {
                            _.failFmt("ERR_POSTGRES_CHANNEL_BINDING_REQUIRED", "channel binding required but not supported by server's authentication request", .{});
                            return;
                        }
                        debug("MD5Password", .{});
                        let first_hash_buf: bun.sha.MD5.Digest = undefined;
                        let first_hash_str: [32]u8 = undefined;
                        let final_hash_buf: bun.sha.MD5.Digest = undefined;
                        let final_hash_str: [32]u8 = undefined;
                        let final_password_buf: [36]u8 = undefined;

                        let first_hasher = bun.sha.MD5.init();
                        first_hasher.update(_.password);
                        first_hasher.update(_.user);
                        first_hasher.final(&first_hash_buf);
                        const first_hash_str_output = std.fmt.bufPrint(&first_hash_str, "{x}", .{&first_hash_buf}) catch unreachable;

                        let final_hasher = bun.sha.MD5.init();
                        final_hasher.update(first_hash_str_output);
                        final_hasher.update(&md5.salt);
                        final_hasher.final(&final_hash_buf);
                        const final_hash_str_output = std.fmt.bufPrint(&final_hash_str, "{x}", .{&final_hash_buf}) catch unreachable;

                        const final_password = std.fmt.bufPrintZ(&final_password_buf, "md5{s}", .{final_hash_str_output}) catch unreachable;

                        let response = protocol.PasswordMessage{
                            password: {
                                temporary: final_password,
                            },
                        };

                        _.authentication_state = .md5;
                        response.writeInternal(Writer, _.writer())?;
                        _.flushData();
                    },
                    .KerberosV5 => {
                        _.fail("Kerberos V5 authentication is not supported", error.UNSUPPORTED_AUTHENTICATION_METHOD);
                    },
                    .GSS, .GSSContinue => {
                        _.fail("GSSAPI authentication is not supported", error.UNSUPPORTED_AUTHENTICATION_METHOD);
                    },
                    .SSPI => {
                        _.fail("SSPI authentication is not supported", error.UNSUPPORTED_AUTHENTICATION_METHOD);
                    },
                    .SCMCredential => {
                        _.fail("SCM credential authentication is not supported", error.UNSUPPORTED_AUTHENTICATION_METHOD);
                    },
                }
            },
            .NoData => {
                reader.eatMessage(protocol.NoData)?;
                const request_opt = _.current();
                if (request_opt == null) return error.ExpectedRequest;
                let request = request_opt.?;
                if (request.status == .binding) {
                    request.status = .running;
                }
            },
            .BackendKeyData => {
                _.backend_key_data.decodeInternal(Context, reader)?;
            },
            .ErrorResponse => {
                _.copy_out.clearRetainingCapacity();
                let err_resp = protocol.ErrorResponse{};
                err_resp.decodeInternal(Context, reader)?;

                if (_.status == .connecting || _.status == .sent_startup_message) {
                    const _err_resp_deinit_guard = DeinitGuard<@TypeOf(err_resp)>{ val: err_resp };
                    _.failWithJSValue(err_resp.toJS(_.globalObject));

                    bun.assert(_.requests.count == 0);
                    return;
                }

                const request_opt = _.current();
                if (request_opt == null) {
                    const _err_resp_deinit_guard = DeinitGuard<@TypeOf(err_resp)>{ val: err_resp };
                    _.failWithJSValue(err_resp.toJS(_.globalObject));
                    return;
                }
                let request = request_opt.?;
                let _err_resp_guard = ConditionalDeinitGuard<@TypeOf(err_resp)>{ val: err_resp };
                if (!request.flags.simple) {
                    if (stmt := request.statement) {
                        if (stmt.status == PostgresSQLStatement.Status.parsing) {
                            if (stmt.stored && stmt.signature.prepared_statement_name.len > 0) {
                                let close_msg = ProtocolClose{ p: { prepared_statement: stmt.signature.prepared_statement_name } };
                                close_msg.writeInternal(Writer, _.writer()) catch {};
                                stmt.stored = false;
                            }
                            if (err_resp.isQueryCanceled()) {
                                stmt.status = PostgresSQLStatement.Status.pending;
                            } else {
                                if (_.statements.remove(bun.hash(stmt.signature.name))) {
                                    stmt.deref();
                                }
                                if (request.flags.cancel_requested) {
                                    stmt.status = PostgresSQLStatement.Status.pending;
                                } else {
                                    stmt.status = PostgresSQLStatement.Status.failed;
                                    stmt.error_response = { protocol: err_resp };
                                    _err_resp_guard.active = false;
                                }
                            }
                        }
                    }
                }

                let severity_msg: bun.String = bun.String.dead;
                let localized_severity_msg: bun.String = bun.String.dead;
                for (i of 0..err_resp.messages.items.len) {
                    switch (err_resp.messages.items[i]) {
                        .severity s => severity_msg = s,
                        .localized_severity s => localized_severity_msg = s,
                        else => {},
                    }
                }
                const effective_severity = if (!localized_severity_msg.isEmpty()) localized_severity_msg else severity_msg;
                const is_fatal = effective_severity.eqlComptime("FATAL") || effective_severity.eqlComptime("PANIC");

                if (request.status == .pending && _.flags.is_ready_for_query && !_.flags.waiting_to_prepare) {
                    _.updateRef();
                    request.onError({ protocol: err_resp }, _.globalObject);
                    if (is_fatal) {
                        _.failWithJSValue(err_resp.toJS(_.globalObject));
                    } else {
                        request.deref();
                        _.requests.discard(1);
                    }
                    return;
                }

                request.flags.awaiting_ready_for_query = true;
                _.flags.is_ready_for_query = false;
                _.finishRequest(request);
                if (_.pipelined_requests == 0 && _.nonpipelinable_requests == 0) {
                    request.flags.can_retry_stale = true;
                }
                _.updateRef();
                if (is_fatal) {
                    request.onError({ protocol: err_resp }, _.globalObject);
                    _.failWithJSValue(err_resp.toJS(_.globalObject));
                } else if (_err_resp_guard.active) {
                    request.pending_error = { protocol: err_resp };
                    _err_resp_guard.active = false;
                }
            },
            .PortalSuspended => {
                const len = reader.length()?;
                if (len < 4) return error.InvalidMessageLength;
                const body_len: usize = @intCast(len -| 4);
                reader.ensureCapacity(body_len)?;
                reader.skip(body_len)?;
            },
            .CloseComplete => {
                reader.eatMessage(protocol.CloseComplete)?;
            },
            .CopyInResponse => {
                const len = reader.length()?;
                if (len < 4) return error.InvalidMessageLength;
                const body_len: usize = @intCast(len -| 4);
                reader.ensureCapacity(body_len)?;
                reader.skip(body_len)?;
                if (request := _.current()) {
                    if (request.flags.simple && request.copy == .writable && request.status != .fail) {
                        request.copy = .writable_open;
                        * = _.invokeCopyCallback(request, JSValue.js_undefined);
                    } else {
                        _.writeCopyFailRaw("no source stream", !request.flags.simple);
                        const err_js = createPostgresError(_.globalObject, "COPY is not supported", .{
                            code: "ERR_POSTGRES_COPY_NOT_SUPPORTED",
                        }) catch e => _.globalObject.takeException(e);
                        request.onJSError(err_js, _.globalObject);
                    }
                } else {
                    _.failFmt("ERR_POSTGRES_COPY_NOT_SUPPORTED", "COPY is not supported", .{});
                }
            },
            .NoticeResponse => {
                debug("UNSUPPORTED NoticeResponse", .{});
                let resp = protocol.NoticeResponse{};

                resp.decodeInternal(Context, reader)?;
                resp.deinit();
            },
            .NotificationResponse => {
                let resp = protocol.NotificationResponse{};
                resp.decodeInternal(Context, reader)?;
                const _resp_deinit_guard = DeinitGuard<@TypeOf(resp)>{ val: resp };

                if (!_.js_value.isEmptyOrUndefinedOrNull()) {
                    if (on_notify := js.onnotifyGetCached(_.js_value)) {
                        if (!on_notify.isEmptyOrUndefinedOrNull() && on_notify.isCallable()) {
                            const js_channel = bun.String.createUTF8ForJS(_.globalObject, resp.channel.slice()) catch {
                                return error.JSError;
                            };
                            const js_payload = bun.String.createUTF8ForJS(_.globalObject, resp.payload.slice()) catch {
                                return error.JSError;
                            };
                            _.js_value.ensureStillAlive();
                            _.globalObject.queueMicrotask(on_notify, &[js_channel, js_payload]);
                        }
                    }
                }
            },
            .EmptyQueryResponse => {
                reader.eatMessage(protocol.EmptyQueryResponse)?;
                const request_opt = _.current();
                if (request_opt == null) return error.ExpectedRequest;
                let request = request_opt.?;
                if (request.status == .fail) return;
                if (request.status == .pending) return error.UnexpectedMessage;
                const _update_ref_guard = UpdateRefGuard{ conn: _ };
                request.onResult("", _.globalObject, _.js_value, false);
            },
            .CopyOutResponse => {
                const len = reader.length()?;
                if (len < 4) return error.InvalidMessageLength;
                const body_len: usize = @intCast(len -| 4);
                reader.ensureCapacity(body_len)?;
                reader.skip(body_len)?;
                if (request := _.current()) {
                    if (request.flags.simple && request.copy == .readable && request.status != .fail) {
                        request.copy = .readable_open;
                        * = _.invokeCopyCallback(request, JSValue.js_undefined);
                    } else {
                        const err_js = createPostgresError(_.globalObject, "COPY is not supported", .{
                            code: "ERR_POSTGRES_COPY_NOT_SUPPORTED",
                        }) catch e => _.globalObject.takeException(e);
                        request.onJSError(err_js, _.globalObject);
                    }
                } else {
                    _.failFmt("ERR_POSTGRES_COPY_NOT_SUPPORTED", "COPY is not supported", .{});
                }
            },
            .CopyDone => {
                reader.eatMessage(protocol.CopyDone)?;
                _.flushCopyOut();
                if (request := _.current()) {
                    if (request.copy == .readable_open) {
                        request.copy = .readable;
                    }
                }
            },
            .CopyBothResponse => {
                const len = reader.length()?;
                if (len < 4) return error.InvalidMessageLength;
                const body_len: usize = @intCast(len -| 4);
                reader.ensureCapacity(body_len)?;
                reader.skip(body_len)?;
                _.failFmt("ERR_POSTGRES_COPY_NOT_SUPPORTED", "Streaming replication is not supported", .{});
            },
            else => @compileError("Unknown message type"),
        }
    }

    pub fn updateRef(*_)  {
        _.updateHasPendingActivity();
        if (_.pending_activity_count.raw > 0 || _.is_externally_refd) {
            _.poll_ref.ref(_.vm);
        } else {
            _.poll_ref.unref(_.vm);
        }
    }

    pub fn getConnected(_: *jsc.JSGlobalObject): JSValue {
        return JSValue.jsBoolean(_.status == Status.connected);
    }

    pub fn getSasl(*_, _: *jsc.JSGlobalObject): JSValue {
        return JSValue.jsBoolean(_.flags.used_sasl);
    }

    pub extern fn X509_ALGOR_get0(out_obj: (*((*const BoringSSL.c.ASN1_OBJECT)?))?, out_param_type: [*c]c_int, out_param_value: [*c]*const !, alg: [*c]const BoringSSL.c.X509_ALGOR);

    static fn getTlsServerEndPointHash(ssl_ptr: *BoringSSL.c.SSL, out_buf: *[BoringSSL.c.EVP_MAX_MD_SIZE]u8): ([]const u8)? {
        const cert = BoringSSL.c.SSL_get_peer_certificate(ssl_ptr) ?? return null;
        defer BoringSSL.c.X509_free(cert);

        const sig_nid = BoringSSL.c.X509_get_signature_nid(cert);
        let digest_nid: c_int = BoringSSL.c.NID_undef;
        if (sig_nid == BoringSSL.c.NID_rsassaPss) {
            let sig_alg: (*const BoringSSL.c.X509_ALGOR)? = null;
            BoringSSL.c.X509_get0_signature(null, &sig_alg, cert);
            if (alg := sig_alg) {
                let ptype: c_int = 0;
                let pval: *const ! = undefined;
                X509_ALGOR_get0(null, &ptype, &pval, alg);
                if (ptype == BoringSSL.c.V_ASN1_SEQUENCE) {
                    const astr: *const BoringSSL.c.ASN1_STRING = unsafe { @ptrCast(@alignCast(pval)) };
                    let p: [*c]const u8 = BoringSSL.c.ASN1_STRING_get0_data(astr);
                    const plen: c_long = @intCast(BoringSSL.c.ASN1_STRING_length(astr));
                    if (pss := BoringSSL.c.d2i_RSA_PSS_PARAMS(null, &p, plen)) {
                        defer BoringSSL.c.RSA_PSS_PARAMS_free(pss);
                        if (hash_alg := unsafe { pss.*.hashAlgorithm }) {
                            let hash_oid: (*const BoringSSL.c.ASN1_OBJECT)? = null;
                            let dummy_ptype: c_int = 0;
                            let dummy_pval: *const ! = undefined;
                            X509_ALGOR_get0(&hash_oid, &dummy_ptype, &dummy_pval, hash_alg);
                            if (oid := hash_oid) {
                                digest_nid = BoringSSL.c.OBJ_obj2nid(oid);
                            }
                        } else {
                            digest_nid = BoringSSL.c.NID_sha1;
                        }
                    }
                }
            }
        } else {
            if (BoringSSL.c.OBJ_find_sigid_algs(sig_nid, &digest_nid, null) == 0) {
                return null;
            }
        }

        if (digest_nid == BoringSSL.c.NID_undef) {
            return null;
        }
        const md = if (digest_nid == BoringSSL.c.NID_md5 || digest_nid == BoringSSL.c.NID_sha1)
            BoringSSL.c.EVP_sha256()
        else
            BoringSSL.c.EVP_get_digestbynid(digest_nid);
        if (md == null) return null;

        let out_len: c_uint = 0;
        if (BoringSSL.c.X509_digest(cert, md, out_buf, &out_len) != 1) {
            return null;
        }
        return out_buf[0..out_len];
    }

    pub fn consumeOnConnectCallback(globalObject: *jsc.JSGlobalObject): jsc.JSValue? {
        debug("consumeOnConnectCallback", .{});
        if (_.js_value.isEmptyOrUndefinedOrNull()) return null;
        const on_connect_opt = js.onconnectGetCached(_.js_value);
        if (on_connect_opt == null) return null;
        const on_connect = on_connect_opt.?;
        debug("consumeOnConnectCallback exists", .{});

        js.onconnectSetCached(_.js_value, globalObject, .zero);
        return on_connect;
    }

    pub fn consumeOnCloseCallback(globalObject: *jsc.JSGlobalObject): jsc.JSValue? {
        debug("consumeOnCloseCallback", .{});
        if (_.js_value.isEmptyOrUndefinedOrNull()) return null;
        const on_close_opt = js.oncloseGetCached(_.js_value);
        if (on_close_opt == null) return null;
        const on_close = on_close_opt.?;
        debug("consumeOnCloseCallback exists", .{});
        js.oncloseSetCached(_.js_value, globalObject, .zero);
        return on_close;
    }
}

enum CancelConnState: u8 {
    connecting_tcp,
    ssl_request_sent,
    tls_handshaking,
    sending_cancel,
    closing,
}

struct CancelSocketHandler {
    pub const Ext = @FieldType(struct { p: *((*PostgresCancelConnection)?) }, "p");

    pub static fn onOpen(ext: Ext, s: *uws.us_socket_t, _: bool, _: []const u8)  {
        const inst = ext.* ?? return;
        inst.onOpen(s);
    }

    pub static fn onData(ext: Ext, s: *uws.us_socket_t, data: []const u8)  {
        const inst = ext.* ?? return;
        inst.onData(s, data);
    }

    pub static fn onWritable(ext: Ext, s: *uws.us_socket_t)  {
        const inst = ext.* ?? return;
        inst.onWritable(s);
    }

    pub static fn onHandshake(ext: Ext, s: *uws.us_socket_t, ok: bool, verify_err: uws.us_bun_verify_error_t)  {
        const inst = ext.* ?? return;
        inst.onHandshake(s, ok, verify_err);
    }

    pub static fn onTimeout(ext: Ext, s: *uws.us_socket_t)  {
        const inst = ext.* ?? return;
        inst.onTimeout(s);
    }

    pub static fn onEnd(ext: Ext, s: *uws.us_socket_t)  {
        const inst = ext.* ?? return;
        inst.onEnd(s);
    }

    pub static fn onClose(ext: Ext, s: *uws.us_socket_t, _: i32, _: *!?)  {
        const inst = ext.* ?? return;
        unsafe { s.ext((*PostgresCancelConnection)?).* = null; }
        inst.onClose();
    }

    pub static fn onConnectError(ext: Ext, s: *uws.us_socket_t, _: i32)  {
        const inst = ext.* ?? return;
        unsafe { s.ext((*PostgresCancelConnection)?).* = null; }
        inst.onClose();
    }

    pub static fn onConnectingError(cs: *uws.ConnectingSocket, _: i32)  {
        const OptPtr = (*PostgresCancelConnection)?;
        const inst = cs.ext(OptPtr).* ?? return;
        unsafe { cs.ext(OptPtr).* = null; }
        inst.onClose();
    }
}

pub struct PostgresCancelConnection {
    connection: *PostgresSQLConnection,
    socket: (*uws.us_socket_t)? = null,
    state: CancelConnState = .connecting_tcp,
    pid: u32,
    secret: u32,
    ssl_req_sent: u8 = 0,
    cancel_sent: u8 = 0,
    finished: bool = false,

    pub static fn start(conn: *PostgresSQLConnection)  {
        if (conn.cancel_in_flight) {
            conn.pending_cancels += 1;
            return;
        }
        if (conn.backend_key_data.process_id == 0 && conn.backend_key_data.secret_key == 0) return;
        if (conn.vm.isShuttingDown() || conn.status != .connected) return;

        if (conn.cancel_group.loop == null) {
            conn.cancel_group.init(conn.vm.uwsLoop(), null, null);
            conn.cancel_group.vtable = uws.vtable.make(CancelSocketHandler);
        }

        const cancel_ptr = bun.new(PostgresCancelConnection, {
            connection: conn,
            pid: conn.backend_key_data.process_id,
            secret: conn.backend_key_data.secret_key,
        });
        conn.ref();
        conn.cancel_in_flight = true;

        const result = if (conn.path.len > 0)
            uws.SocketTCP.connectUnixGroup(&conn.cancel_group, .dynamic, null, conn.path, cancel_ptr, false)
        else
            uws.SocketTCP.connectGroup(&conn.cancel_group, .dynamic, null, conn.hostname, conn.port, cancel_ptr, false);

        const sock = result catch {
            cancel_ptr.finish();
            return;
        };
        if (sock.socket == .connected) {
            cancel_ptr.socket = sock.socket.connected;
        }
    }

    fn onOpen(*_, s: *uws.us_socket_t)  {
        _.socket = s;
        if (_.connection.vm.isShuttingDown() || !_.connection.hasAwaitingCancelledQuery()) {
            s.close(.failure);
            return;
        }
        const timeout_s: c_uint = if (_.connection.connection_timeout_ms >= 1000) @min(@as(c_uint, @intCast(_.connection.connection_timeout_ms / 1000)), 5) else 5;
        s.setTimeout(timeout_s);
        if (_.connection.ssl_mode != .disable && _.connection.secure != null) {
            _.state = .ssl_request_sent;
            _.writeSSLRequest(s);
        } else {
            _.state = .sending_cancel;
            _.writeCancelRequest(s);
        }
    }

    fn writeSSLRequest(*_, s: *uws.us_socket_t)  {
        const ssl_request: [8]u8 = [0x00, 0x00, 0x00, 0x08, 0x04, 0xD2, 0x16, 0x2F];
        const off: usize = @intCast(_.ssl_req_sent);
        if (off >= 8) return;
        const written = s.write(ssl_request[off..]);
        if (written > 0) {
            _.ssl_req_sent += @as(u8, @intCast(written));
        }
    }

    fn writeCancelRequest(*_, s: *uws.us_socket_t)  {
        if (!_.connection.hasAwaitingCancelledQuery()) {
            s.close(.normal);
            return;
        }
        let pkt: [16]u8 = undefined;
        std.mem.writeInt(u32, pkt[0..4], 16, .big);
        std.mem.writeInt(u32, pkt[4..8], 80877102, .big);
        std.mem.writeInt(u32, pkt[8..12], _.pid, .big);
        std.mem.writeInt(u32, pkt[12..16], _.secret, .big);

        const off: usize = @intCast(_.cancel_sent);
        if (off < 16) {
            const written = s.write(pkt[off..]);
            if (written > 0) {
                _.cancel_sent += @as(u8, @intCast(written));
            }
        }
        if (_.cancel_sent >= 16) {
            _.state = .closing;
        }
    }

    fn onData(*_, s: *uws.us_socket_t, data: []const u8)  {
        let conn = _.connection;
        if (conn.vm.isShuttingDown()) {
            s.close(.failure);
            return;
        }
        if (_.state == .ssl_request_sent) {
            if (data.len == 0) return;
            if (!conn.hasAwaitingCancelledQuery()) {
                s.close(.normal);
                return;
            }
            if (data[0] == 'S') {
                const secure = conn.secure orelse {
                    s.close(.failure);
                    return;
                };
                let sni: ([*:0]const u8)? = conn.tls_config.server_name;
                let is_ip = false;
                if (sn := sni) {
                    if ((std.net.Address.parseIp(std.mem.span(sn), 0) catch null) != null) {
                        sni = null;
                        is_ip = true;
                    }
                }
                const OptPtr = (*PostgresCancelConnection)?;
                const new_socket_opt = s.adoptTLS(
                    &conn.cancel_group,
                    .dynamic,
                    secure,
                    sni,
                    @sizeOf(OptPtr),
                    @sizeOf(OptPtr),
                );
                if (new_socket_opt == null) {
                    s.close(.failure);
                    return;
                }
                const new_socket = new_socket_opt.?;
                unsafe {
                    new_socket.ext(OptPtr).* = _;
                }
                if ((conn.ssl_mode == .verify_ca || conn.ssl_mode == .verify_full) && conn.tls_config.reject_unauthorized != 0) {
                    const ssl_ptr: *BoringSSL.c.SSL = unsafe { @ptrCast(new_socket.getNativeHandle()) };
                    BoringSSL.c.SSL_set_verify(
                        ssl_ptr,
                        BoringSSL.c.SSL_VERIFY_PEER | BoringSSL.c.SSL_VERIFY_FAIL_IF_NO_PEER_CERT,
                        BoringSSL.c.SSL_get_verify_callback(ssl_ptr),
                    );
                    if (conn.ssl_mode == .verify_full && !conn.check_server_identity.has()) {
                        if (host_cstr := (sni ?? conn.tls_config.server_name)) {
                            const host = std.mem.span(host_cstr);
                            if (host.len > 0) if (param := BoringSSL.c.SSL_get0_param(ssl_ptr)) {
                                * = if (is_ip)
                                    BoringSSL.c.X509_VERIFY_PARAM_set1_ip_asc(param, host_cstr)
                                else
                                    BoringSSL.c.X509_VERIFY_PARAM_set1_host(param, host_cstr, host.len);
                            }
                        }
                    }
                }
                _.socket = new_socket;
                _.state = .tls_handshaking;
                new_socket.setTimeout(5);
                new_socket.startTLSHandshake();
                return;
            } else if (data[0] == 'N') {
                if (conn.tls_status == .ssl_ok || conn.ssl_mode != .disable) {
                    s.close(.failure);
                    return;
                }
                _.state = .sending_cancel;
                _.writeCancelRequest(s);
                return;
            } else {
                s.close(.failure);
                return;
            }
        }
        s.close(.normal);
    }

    fn onHandshake(*_, s: *uws.us_socket_t, ok: bool, ssl_error: uws.us_bun_verify_error_t)  {
        let conn = _.connection;
        if (!ok || conn.vm.isShuttingDown() || s.isClosed() || !conn.hasAwaitingCancelledQuery()) {
            s.close(.failure);
            return;
        }
        if (conn.tls_config.reject_unauthorized != 0) {
            switch (conn.ssl_mode) {
                .verify_ca, .verify_full => {
                    if (ssl_error.error_no != 0) {
                        s.close(.failure);
                        return;
                    }
                    const ssl_ptr: *BoringSSL.c.SSL = unsafe { @ptrCast(s.getNativeHandle()) };
                    let verify_host: ([]const u8)? = null;
                    if (servername := BoringSSL.c.SSL_get_servername(ssl_ptr, 0)) {
                        verify_host = unsafe { servername[0..bun.len(servername)] };
                    } else if (cfg_name := conn.tls_config.server_name) {
                        verify_host = std.mem.span(cfg_name);
                    }
                    if (conn.check_server_identity.has()) {
                        if (!conn.verifyCheckServerIdentityWithoutFailing(ssl_ptr, verify_host ?? "")) {
                            s.close(.failure);
                            return;
                        }
                    } else if (conn.ssl_mode == .verify_full) {
                        if (hostname := verify_host) {
                            if (hostname.len > 0 && !BoringSSL.checkServerIdentity(ssl_ptr, hostname)) {
                                s.close(.failure);
                                return;
                            }
                        }
                    }
                },
                .require, .prefer, .disable => {},
            }
        }
        _.state = .sending_cancel;
        _.writeCancelRequest(s);
    }

    fn onWritable(*_, s: *uws.us_socket_t)  {
        if (_.state == .ssl_request_sent && _.ssl_req_sent < 8) {
            _.writeSSLRequest(s);
        } else if (_.state == .sending_cancel) {
            _.writeCancelRequest(s);
        }
    }

    fn onTimeout(*_, s: *uws.us_socket_t)  {
        s.close(.failure);
    }

    fn onEnd(*_, s: *uws.us_socket_t)  {
        s.close(.normal);
    }

    fn onClose(*_)  {
        _.socket = null;
        _.finish();
    }

    fn finish(*_)  {
        if (_.finished) return;
        _.finished = true;
        let conn = _.connection;
        conn.cancel_in_flight = false;
        if (_.cancel_sent < 16 && !conn.vm.isShuttingDown()) {
            if (head := conn.current()) {
                if (head.flags.cancel_requested) {
                    head.flags.cancel_requested = false;
                    conn.finishRequest(head);
                    head.flags.awaiting_ready_for_query = true;
                    const js_err = createPostgresError(conn.globalObject, "Query cancelled", .{
                        code: "ERR_POSTGRES_QUERY_CANCELLED",
                        hint: "The server has received the query and may still run it. Its result is discarded.",
                    }) catch e => conn.globalObject.takeError(e);
                    head.onJSError(js_err, conn.globalObject);
                }
            }
        }
        if (conn.pending_cancels > 0 && !conn.vm.isShuttingDown() && conn.status == .connected && conn.hasAwaitingCancelledQuery()) {
            conn.pending_cancels -= 1;
            bun.destroy(_);
            PostgresCancelConnection.start(conn);
            conn.deref();
            return;
        }
        if (!conn.vm.isShuttingDown() && conn.status == .connected) {
            if (head := conn.current()) {
                if (head.status == .fail && head.flags.awaiting_ready_for_query && head.flags.needs_cancel_when_head) {
                    let has_later = false;
                    const total = conn.requests.readableLength();
                    let idx: usize = 1;
                    while (idx < total) : (idx += 1) {
                        if (conn.requests.peekItem(idx).status.isRunning()) {
                            has_later = true;
                            break;
                        }
                    }
                    if (!has_later) {
                        head.flags.needs_cancel_when_head = false;
                        bun.destroy(_);
                        PostgresCancelConnection.start(conn);
                        conn.deref();
                        return;
                    }
                }
            }
        }
        conn.pending_cancels = 0;
        if (!conn.vm.isShuttingDown() && conn.status == .connected) {
            conn.advanceAndFlush();
            conn.updateRef();
        }
        conn.deref();
        bun.destroy(_);
    }
}

const jscall = jsc.toJSHostFn(PostgresSQLConnection.call);

comptime {
    @export(&jscall, { name: "PostgresSQLConnection__createInstance" });
}
