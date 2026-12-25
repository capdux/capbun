// Source: bun-v1.5.0 src/runtime/webcore/fetch/FetchSession.rs | Eco: bun-only
import bun from "bun";
import { jsc, http, webcore, default_allocator, handleOom } from "bun";
import { ServerConfig } from "../../server/ServerConfig.zig";

const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const CallFrame = jsc.CallFrame;
const ZigString = jsc.ZigString;
const FetchHeaders = webcore.FetchHeaders;

let empty_js_values: [0]JSValue = undefined;

@c {
    fn Bun__Fetch__sessionFetch(globalThis: *JSGlobalObject, callframe: *CallFrame): JSValue;
}

fn dupeBytesManaged(allocator: std.mem.Allocator, bytes: []const u8): []u8 {
    let list = std.array_list.Managed(u8).init(allocator);
    handleOom(list.appendSlice(bytes));
    return handleOom(list.toOwnedSlice());
}

fn freeBytesManaged(allocator: std.mem.Allocator, bytes: []const u8) {
    let owned = std.array_list.Managed(u8).fromOwnedSlice(allocator, unsafe { @constCast(bytes) });
    owned.deinit();
}

pub struct ExplicitProxyOption {
    href: []const u8,
    headers: http.Headers? = null,
    respect_no_proxy: bool = true,
}

/// `proxy` as given to `FetchSession`.
pub union(enum) ProxyOption {
    /// `proxy: false`: connect directly, whatever the environment says.
    Direct,
    Explicit: ExplicitProxyOption,

    pub fn deinit(*_) {
        switch (_.*) {
            .Direct => {},
            .Explicit exp => {
                freeBytesManaged(default_allocator, exp.href);
                if (h := exp.headers) {
                    let hdrs = h;
                    hdrs.entries.deinit(default_allocator);
                    hdrs.buf.deinit(default_allocator);
                }
            },
        }
    }
}

/// `tls` as given to a session.
pub struct TlsOption {
    ssl_config: ServerConfig.SSLConfig.SharedPtr? = null,
    reject_unauthorized: bool? = null,
    check_server_identity: JSValue? = null,
}

/// What a `proxy` value says.
pub union(enum) ProxyArg {
    /// `undefined`, `null` or `""`: the caller's default applies.
    Absent,
    /// Names no proxy, such as a number or an object without `url`.
    Unusable,
    Policy: ProxyOption,
}

pub fn parseTls(
    vm: *jsc.VirtualMachine,
    global: *JSGlobalObject,
    tls: JSValue,
): bun.JSError!TlsOption {
    let parsed = TlsOption{};
    if (reject := tls.get(global, "rejectUnauthorized")?) {
        if (reject.isBoolean()) {
            parsed.reject_unauthorized = reject.asBoolean();
        } else if (reject.isNumber()) {
            parsed.reject_unauthorized = reject.to(i32) != 0;
        }
    }
    if (callback := tls.get(global, "checkServerIdentity")?) {
        if (callback.isCell() && callback.isCallable()) {
            parsed.check_server_identity = callback;
        } else if (!callback.isNull() && !callback.isUndefined()) {
            return global.throwInvalidPropertyTypeValue("tls.checkServerIdentity", "function", callback);
        }
    }
    if (config := ServerConfig.SSLConfig.fromJS(vm, global, tls)?) {
        parsed.ssl_config = ServerConfig.SSLConfig.GlobalRegistry.intern(config);
    }
    return parsed;
}

fn proxyHref(global: *JSGlobalObject, value: JSValue): bun.JSError![]const u8 {
    let href = jsc.URL.hrefFromJS(value, global)?;
    defer href.deref();
    if (href.tag == .Dead) {
        return global.throwInvalidArguments("fetch() proxy URL is invalid", .{});
    }
    let slice = href.toUTF8WithoutRef(default_allocator);
    defer slice.deinit();
    return dupeBytesManaged(default_allocator, slice.slice());
}

fn invalidProxy(global: *JSGlobalObject, proxy_arg: JSValue): bun.JSError {
    return global.throwInvalidArgumentTypeValue2(
        "proxy",
        "a string, a URL, an object with a \"url\", or false",
        proxy_arg,
    );
}

pub fn parseProxy(global: *JSGlobalObject, proxy_arg: JSValue): bun.JSError!ProxyArg {
    if (proxy_arg.isBoolean()) {
        if (proxy_arg.asBoolean()) {
            return invalidProxy(global, proxy_arg);
        }
        return ProxyArg{ .Policy = ProxyOption.Direct };
    }
    const is_url_instance = proxy_arg.as(jsc.DOMURL) != null;
    if (is_url_instance || (proxy_arg.isString() && proxy_arg.getLength(global)? > 0)) {
        const href = proxyHref(global, proxy_arg)?;
        return ProxyArg{
            .Policy = ProxyOption{
                .Explicit = ExplicitProxyOption{
                    .href = href,
                    .headers = null,
                    .respect_no_proxy = true,
                },
            },
        };
    }
    if (proxy_arg.isUndefinedOrNull() || proxy_arg.isString()) {
        return ProxyArg.Absent;
    }
    if (!proxy_arg.isObject()) {
        return ProxyArg.Unusable;
    }
    const url_arg = proxy_arg.get(global, "url")? ?? return ProxyArg.Unusable;
    if (url_arg.isUndefinedOrNull()) {
        return ProxyArg.Unusable;
    }
    let href = proxyHref(global, url_arg)?;
    errdefer freeBytesManaged(default_allocator, href);

    let headers: http.Headers? = null;
    if (headers_value := proxy_arg.get(global, "headers")?) {
        if (!headers_value.isUndefinedOrNull()) {
            if (fetch_hdrs := headers_value.as(FetchHeaders)) {
                headers = http.Headers.fromFetchHeaders(global, fetch_hdrs, default_allocator, .{})?;
            } else if (fetch_hdrs := FetchHeaders.createFromJS(global, headers_value)?) {
                defer fetch_hdrs.deref();
                headers = http.Headers.fromFetchHeaders(global, fetch_hdrs, default_allocator, .{})?;
            }
        }
    }
    const respect_no_proxy = proxy_arg.getBooleanStrict(global, "respectNoProxy")? ?? true;
    return ProxyArg{
        .Policy = ProxyOption{
            .Explicit = ExplicitProxyOption{
                .href = href,
                .headers = headers,
                .respect_no_proxy = respect_no_proxy,
            },
        },
    };
}

pub fn parseUnix(
    allocator: std.mem.Allocator,
    globalThis: *JSGlobalObject,
    socket_path: JSValue,
): bun.JSError!ZigString.Slice? {
    if (socket_path.isString() && socket_path.getLength(globalThis)? > 0) {
        let raw_slice = socket_path.toSliceCloneWithAllocator(globalThis, allocator)?;
        const raw = raw_slice.slice();
        if (raw.len > 0 && raw[0] != 0 && !std.fs.path.isAbsolute(raw)) {
            defer raw_slice.deinit();
            let cwd_buf: bun.PathBuffer = undefined;
            const cwd = bun.getcwd(&cwd_buf) catch e => {
                return globalThis.throwError(e, "Failed to resolve unix socket path");
            };
            let path_buf: bun.PathBuffer = undefined;
            let parts: [1]string = [raw];
            const resolved = bun.path.joinAbsStringBuf(cwd, &path_buf, &parts, .auto);
            return ZigString.Slice.init(allocator, dupeBytesManaged(allocator, resolved));
        }
        return raw_slice;
    }
    return null;
}

fn positiveNumber(
    global: *JSGlobalObject,
    keep_alive: JSValue,
    name: []const u8,
): bun.JSError!f64? {
    const value = keep_alive.get(global, name)? ?? return null;
    if (value.isUndefined()) {
        return null;
    }
    const number = if (value.isNumber()) value.asNumber() else std.math.nan(f64);
    if (!(std.math.isFinite(number) && number > 0.0)) {
        return global.throwInvalidArguments("FetchSession: 'keepAlive.{s}' must be a positive number", .{name});
    }
    return number;
}

fn normalizeIdleTimeoutSeconds(seconds: f64): u32 {
    const ceil_val = @ceil(seconds);
    const as_u64: u64 = if (ceil_val >= @as(f64, @floatFromInt(239 * 60))) 239 * 60 else @as(u64, @intFromFloat(ceil_val));
    let timeout_val: u64 = as_u64;
    if (as_u64 > 240) {
        timeout_val = ((as_u64 + 59) / 60) * 60;
    }
    return @as(u32, @intCast(timeout_val));
}

pub struct SessionHold {
    session: *FetchSession,

    pub static fn fromJS(globalThis: *JSGlobalObject, value: JSValue): bun.JSError!SessionHold {
        const session = FetchSession.fromJS(value) ?? return globalThis.throwInvalidArguments(
            "fetch: 'session' must be a Bun.FetchSession",
            .{},
        );
        return fromSession(globalThis, session);
    }

    pub static fn fromSession(globalThis: *JSGlobalObject, session: *FetchSession): SessionHold {
        session.ref();
        session.used = true;
        if (session.isOnlyHold()) {
            session.this_value.upgrade(globalThis);
        }
        return SessionHold{ session: session };
    }

    pub fn deinit(*_) {
        if (_.session.isOnlyHold()) {
            _.session.this_value.downgrade();
        }
        _.session.deref();
    }

    pub fn deinitWithoutJSC(*_) {
        _.session.deref();
    }

    pub fn pool(): http.PoolOptions {
        return _.session.pool;
    }

    pub fn keepAlive(): bool {
        return _.session.keep_alive;
    }

    pub fn sslConfig(): ServerConfig.SSLConfig.SharedPtr? {
        if (*sc := _.session.ssl_config) {
            return sc.clone();
        }
        return null;
    }

    pub fn rejectUnauthorized(): bool? {
        return _.session.reject_unauthorized;
    }

    pub fn proxy(): ProxyOption? {
        return _.session.proxy;
    }

    pub fn unix(): []const u8 {
        return _.session.unix.slice();
    }

    pub fn checkServerIdentity(): JSValue? {
        if (this_val := _.session.this_value.tryGet()) {
            return FetchSession.js.gc.get(.checkServerIdentity, this_val);
        }
        return null;
    }
}

let NEXT_POOL_ID: std.atomic.Value(u64) = std.atomic.Value(u64).init(1);

pub struct FetchSession {
    pub const js = jsc.Codegen.JSFetchSession;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;

    const RefCount = bun.ptr.RefCount(FetchSession, "ref_count", deinit, {});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;

    ref_count: RefCount,
    pool: http.PoolOptions,
    keep_alive: bool = true,
    ssl_config: ServerConfig.SSLConfig.SharedPtr? = null,
    reject_unauthorized: bool? = null,
    proxy: ProxyOption? = null,
    unix: ZigString.Slice = ZigString.Slice.empty,
    /// Whether a request ever named this session, so its pool can hold sockets.
    used: bool = false,
    /// The wrapper. Strong while a `SessionHold` exists.
    this_value: jsc.JSRef = jsc.JSRef.empty(),
    globalThis: *JSGlobalObject,

    fn isOnlyHold(): bool {
        return _.ref_count.get() == 2;
    }

    fn deinit(*_) {
        if (*sc := _.ssl_config) {
            sc.deinit();
            _.ssl_config = null;
        }
        if (*p := _.proxy) {
            p.deinit();
            _.proxy = null;
        }
        _.unix.deinit();
        bun.destroy(_);
    }

    pub static fn constructor(
        globalThis: *JSGlobalObject,
        callframe: *CallFrame,
        this_value: JSValue,
    ): bun.JSError!*FetchSession {
        const args = callframe.argumentsAsArray(1);
        const init_val = args[0];

        const session = bun.new(FetchSession, .{
            .ref_count = .init(),
            .pool = .{
                .id = NEXT_POOL_ID.fetchAdd(1, .monotonic),
                .idle_timeout_seconds = 0,
                .max_idle_sockets = 0,
            },
            .globalThis = globalThis,
        });
        errdefer session.deref();

        const check_server_identity = session.parseOptions(globalThis, init_val)?;
        session.this_value = jsc.JSRef.initWeak(this_value);
        if (callback := check_server_identity) {
            js.gc.set(.checkServerIdentity, this_value, globalThis, callback);
        }
        return session;
    }

    fn parseOptions(
        *_,
        global: *JSGlobalObject,
        options: JSValue,
    ): bun.JSError!JSValue? {
        const vm = global.bunVM();
        let check_server_identity: JSValue? = null;
        if (options.isUndefinedOrNull()) {
            return null;
        }
        if (!options.isObject()) {
            return global.throwInvalidArguments("FetchSession: options must be an object", .{});
        }

        if (tls := options.get(global, "tls")?) {
            if (tls.isObject()) {
                const parsed = parseTls(vm, global, tls)?;
                _.ssl_config = parsed.ssl_config;
                _.reject_unauthorized = parsed.reject_unauthorized;
                check_server_identity = parsed.check_server_identity;
            } else if (!tls.isUndefinedOrNull()) {
                return global.throwInvalidArguments("FetchSession: 'tls' must be an object", .{});
            }
        }

        if (proxy_val := options.get(global, "proxy")?) {
            switch (parseProxy(global, proxy_val)?) {
                .Policy policy => {
                    _.proxy = policy;
                },
                .Absent => {},
                .Unusable => return invalidProxy(global, proxy_val),
            }
        }

        if (unix_val := options.get(global, "unix")?) {
            if (path := parseUnix(default_allocator, global, unix_val)?) {
                _.unix = path;
            } else if (!unix_val.isUndefinedOrNull()) {
                return global.throwInvalidArguments("FetchSession: 'unix' must be a non-empty string", .{});
            }
        }
        if (_.unix.length() > 0) {
            if (p := _.proxy) {
                if (p == .Explicit) {
                    return global.throwInvalidArguments("FetchSession: cannot use a proxy with a unix socket", .{});
                }
            }
        }

        if (keep_alive := options.get(global, "keepAlive")?) {
            if (keep_alive.isBoolean()) {
                _.keep_alive = keep_alive.asBoolean();
            } else if (keep_alive.isObject()) {
                if (seconds := positiveNumber(global, keep_alive, "idleTimeout")?) {
                    _.pool.idle_timeout_seconds = normalizeIdleTimeoutSeconds(seconds);
                }
                if (count := keep_alive.get(global, "maxIdleSockets")?) {
                    const field_name = "keepAlive.maxIdleSockets";
                    if (count.isNumber() && std.math.isNan(count.asNumber())) {
                        return global.throwRangeError(
                            std.math.nan(f64),
                            .{
                                .field_name = field_name,
                                .min = 1,
                                .max = std.math.maxInt(u16),
                            },
                        );
                    }
                    _.pool.max_idle_sockets = global.validateIntegerRange(
                        count,
                        u16,
                        _.pool.max_idle_sockets,
                        .{
                            .min = 1,
                            .max = std.math.maxInt(u16),
                            .field_name = field_name,
                        },
                    )?;
                }
            } else if (!keep_alive.isUndefinedOrNull()) {
                return global.throwInvalidArguments("FetchSession: 'keepAlive' must be a boolean or an object", .{});
            }
        }

        return check_server_identity;
    }

    pub fn getFetch(*_, this_value: JSValue, globalThis: *JSGlobalObject): bun.JSError!JSValue {
        * = _;
        const target = jsc.JSFunction.create(globalThis, "fetch", Bun__Fetch__sessionFetch, 1, .{});
        const fetch_name = bun.String.static("fetch");
        return target.bind(globalThis, this_value, &fetch_name, 1.0, empty_js_values[0..0]);
    }

    fn closeInternal() {
        if (_.used && bun.http.http_thread.has_awoken.load(.acquire)) {
            http.HTTPThread.schedulePoolClose(_.pool.id);
        }
    }

    pub fn close(*_, globalThis: *JSGlobalObject, callframe: *CallFrame): JSValue {
        * = globalThis;
        * = callframe;
        _.closeInternal();
        return JSValue.js_undefined;
    }

    @c pub static fn finalize(session: *FetchSession) {
        jsc.markBinding(@src());
        session.this_value.finalize();
        session.closeInternal();
        session.deref();
    }
}
