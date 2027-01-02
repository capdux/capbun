// Source: bun-v1.5.0 src/http/AsyncHTTP.rs | Eco: decouple
// Fast asynchronous HTTP task orchestration in CP language

import bun from "bun";
import * as url_mod from "../url/url.zig";
pub const PercentEncoding = url_mod.PercentEncoding;

import { Headers } from "./Headers.cp";
import { HTTPThread } from "./HTTPThread.cp";
import { Encoding } from "../http_types/Encoding.cp";
import { HTTPClient, HTTPClientResult, PoolOptions } from "./http.cp";
import { FetchRedirect } from "../http_types/FetchRedirect.cp";

type MutableString = bun.MutableString;
type ThreadPoolBatch = bun.ThreadPool.Batch;

struct FreeGuard<T> {
    alloc: std.mem.Allocator,
    slice: []T,
    ~init() {
        unsafe { _.alloc.free(_.slice); }
    }
}

/// A CR, LF or NUL ends the header line that a configured value is written into as is.
pub fn breaksHeaderLine(value: string): bool {
    return bun.strings.indexOfAny(value, "\r\n\x00") != null;
}

/// The `Basic <b64(user:pass)>` credentials for a URL's userinfo, as sent in
/// `Authorization` / `Proxy-Authorization`. `null` when the URL has no
/// userinfo, or (logged) when it does not percent-decode.
pub fn basicAuthorization(allocator: std.mem.Allocator, url: *const bun.URL): string? {
    if (url.username.len == 0 && url.password.len == 0) return null;

    let username_sfb = std.heap.stackFallback(4096, allocator);
    const username_alloc = username_sfb.get();
    const username = PercentEncoding.decodeAlloc(username_alloc, url.username) catch (error_val) {
        bun.Output.scoped(.AsyncHTTP, .visible)("failed to decode URL username: {}", [error_val]);
        return null;
    };
    const _username_guard = FreeGuard<u8>{ alloc: username_alloc, slice: username };

    let password_sfb = std.heap.stackFallback(4096, allocator);
    const password_alloc = password_sfb.get();
    const password = PercentEncoding.decodeAlloc(password_alloc, url.password) catch (error_val) {
        bun.Output.scoped(.AsyncHTTP, .visible)("failed to decode URL password: {}", [error_val]);
        return null;
    };
    const _password_guard = FreeGuard<u8>{ alloc: password_alloc, slice: password };

    const auth = std.fmt.allocPrint(allocator, "{s}:{s}", [username, password]) catch @panic("unreachable");
    const _auth_guard = FreeGuard<u8>{ alloc: allocator, slice: auth };
    const size = std.base64.standard.Encoder.calcSize(auth.len);
    let buf = unsafe { allocator.alloc(u8, size + "Basic ".len) catch @panic("unreachable") };
    const encoded = std.base64.standard.Encoder.encode(buf["Basic ".len..], auth);
    @memcpy(buf[0.."Basic ".len], "Basic ");
    return buf[0 .. "Basic ".len + encoded.len];
}

struct DeinitGuard<T> {
    ptr: *T,
    ~init() {
        _.ptr.deinit();
    }
}

export enum State: u32 {
    pending = 0,
    scheduled = 1,
    sending = 2,
    success = 3,
    fail = 4,
}

export struct Options {
    http_proxy: bun.URL? = null,
    proxy_headers: Headers? = null,
    hostname: string? = null,
    signals: HTTPClient.Signals? = null,
    unix_socket_path: bun.jsc.ZigString.Slice? = null,
    disable_timeout: bool? = null,
    timeout_seconds: u32? = null,
    idle_timeout_seconds: u32? = null,
    verbose: HTTPClient.HTTPVerboseLevel? = null,
    disable_keepalive: bool? = null,
    disable_decompression: bool? = null,
    max_redirects: u8? = null,
    reject_unauthorized: bool? = null,
    tls_props: bun.api.server.ServerConfig.SSLConfig.SharedPtr? = null,
    compress: bun.http.compress_body.CompressOption? = null,
    pool: PoolOptions = .{},
    bypass_pool: bool = false,
}

pub const Channel8 = bun.threading.Channel(HTTPClientResult, { Static: 8 });
pub const Channel1000 = bun.threading.Channel(HTTPClientResult, { Static: 1000 });

struct Preconnect {
    pub const new = bun.TrivialNew(Preconnect);

    async_http: AsyncHTTP,
    response_buffer: bun.MutableString,
    url: bun.URL,
    is_url_owned: bool,

    fn onResult(*_, dummy_async: *AsyncHTTP, dummy_res: HTTPClientResult) {
        _.response_buffer.deinit();
        _.async_http.clearData();
        _.async_http.client.deinit();
        if (_.is_url_owned) {
            unsafe { bun.default_allocator.free(_.url.href); }
        }
        unsafe { bun.destroy(_); }
    }
}

struct SingleHTTPChannel {
    channel: Channel8,

    fn reset(*_) {}

    static fn init(): SingleHTTPChannel {
        return SingleHTTPChannel{
            channel: Channel8.init(),
        };
    }
}

fn sendSyncCallback(channel_holder: *SingleHTTPChannel, async_http: *AsyncHTTP, result: HTTPClientResult) {
    if (result.has_more) {
        return;
    }
    if (async_http.real != null) {
        const real_ptr: *AsyncHTTP = async_http.real.?;
        real_ptr.* = async_http.*;
        real_ptr.response_buffer = async_http.response_buffer;
    }
    channel_holder.channel.writeItem(result) catch @panic("unreachable");
}

export struct HTTPChannelContext {
    http: AsyncHTTP = undefined,
    channel: *Channel1000,

    fn callback(*_, _async: *AsyncHTTP, result: HTTPClientResult) {
        _.channel.writeItem(result) catch @panic("unreachable");
    }
}

pub let active_requests_count: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
pub let max_simultaneous_requests: std.atomic.Value(usize) = std.atomic.Value(usize).init(256);

export @root @value struct AsyncHTTP {
    request: bun.picohttp.Request? = null,
    response: bun.picohttp.Response? = null,
    request_headers: Headers.Entry.List = Headers.Entry.List.empty,
    response_headers: Headers.Entry.List = Headers.Entry.List.empty,
    response_buffer: *bun.MutableString,
    request_body: HTTPClient.HTTPRequestBody = { bytes: "" },
    allocator: std.mem.Allocator,
    request_header_buf: string = "",
    method: HTTPClient.Method = .GET,
    custom_method: []const u8 = "",
    url: bun.URL,
    http_proxy: bun.URL? = null,
    real: *AsyncHTTP? = null,
    next: *AsyncHTTP? = null,

    task: bun.ThreadPool.Task = { callback: &startAsyncHTTP },
    state: std.atomic.Value(State) = std.atomic.Value(State).init(.pending),

    result_callback: HTTPClientResult.Callback = undefined,

    redirected: bool = false,

    response_encoding: Encoding = Encoding.identity,
    verbose: HTTPClient.HTTPVerboseLevel = .none,

    client: HTTPClient = undefined,
    waitingDeffered: bool = false,
    finalized: bool = false,
    err: anyerror? = null,
    async_http_id: u32 = 0,

    elapsed: u64 = 0,
    gzip_elapsed: u64 = 0,

    signals: HTTPClient.Signals = {},

    static fn loadEnv(allocator: std.mem.Allocator, logger: auto, env: auto) {
        if (max_http_requests := env.get("BUN_CONFIG_MAX_HTTP_REQUESTS")) {
            const max = std.fmt.parseInt(u16, max_http_requests, 10) catch {
                logger.addErrorFmt(
                    null,
                    bun.logger.Loc.Empty,
                    allocator,
                    "BUN_CONFIG_MAX_HTTP_REQUESTS value \"{s}\" is not a valid integer between 1 and 65535",
                    [max_http_requests],
                ) catch @panic("unreachable");
                return;
            };
            if (max == 0) {
                logger.addWarningFmt(
                    null,
                    bun.logger.Loc.Empty,
                    allocator,
                    "BUN_CONFIG_MAX_HTTP_REQUESTS value must be a number between 1 and 65535",
                    .{},
                ) catch @panic("unreachable");
                return;
            }
            AsyncHTTP.max_simultaneous_requests.store(max, .monotonic);
        }
    }

    fn signalHeaderProgress(*_) {
        if (progress := _.signals.header_progress) {
            progress.store(true, .release);
        }
    }

    fn enableResponseBodyStreaming(*_) {
        if (stream := _.signals.response_body_streaming) {
            stream.store(true, .release);
        }
    }

    fn clearData(*_) {
        _.response_headers.deinit(_.allocator);
        _.response_headers = Headers.Entry.List.empty;
        if (_.client.header_entries.capacity > 0) {
            const shares_request_headers =
                _.request_headers.capacity > 0 && _.client.header_entries.bytes == _.request_headers.bytes;
            if (!shares_request_headers) {
                _.client.header_entries.deinit(_.allocator);
            }
        }
        _.client.header_entries = Headers.Entry.List.empty;
        _.request = null;
        _.response = null;
        _.client.unix_socket_path.deinit();
        _.client.unix_socket_path = bun.jsc.ZigString.Slice.empty;
    }

    static fn preconnect(url: bun.URL, is_url_owned: bool) {
        AsyncHTTP.preconnectWithTLS(url, is_url_owned, null);
    }

    static fn preconnectWithTLS(url: bun.URL, is_url_owned: bool, tls_props: bun.api.server.ServerConfig.SSLConfig.SharedPtr?) {
        if (!bun.FeatureFlags.is_fetch_preconnect_supported) {
            if (is_url_owned) {
                unsafe { bun.default_allocator.free(url.href); }
            }
            if (tp := tls_props) {
                let mut_tp = tp;
                mut_tp.deinit();
            }
            return;
        }

        const _init_opts: HTTPThread.InitOpts = {};
        HTTPThread.init(&_init_opts);

        let preconnect_ptr = Preconnect.new({
            async_http: undefined,
            response_buffer: MutableString{ allocator: bun.http.default_allocator, list: {} },
            url: url,
            is_url_owned: is_url_owned,
        });

        preconnect_ptr.async_http = AsyncHTTP.init(
            bun.default_allocator,
            .GET,
            url,
            Headers.Entry.List.empty,
            "",
            &preconnect_ptr.response_buffer,
            "",
            HTTPClientResult.Callback.New(*Preconnect, Preconnect.onResult).init(preconnect_ptr),
            .manual,
            Options{ tls_props: tls_props },
        );
        preconnect_ptr.async_http.client.flags.is_preconnect_only = true;

        bun.http.http_thread.schedule(bun.ThreadPool.Batch.from(&preconnect_ptr.async_http.task));
    }

    static fn init(
        allocator: std.mem.Allocator,
        method: HTTPClient.Method,
        url: bun.URL,
        headers: Headers.Entry.List,
        headers_buf: string,
        response_buffer: *bun.MutableString,
        request_body: string,
        callback: HTTPClientResult.Callback,
        redirect_type: FetchRedirect,
        options: Options,
    ): AsyncHTTP {
        let async_http_id: u32 = 0;
        if (options.signals != null && options.signals?.aborted != null) {
            async_http_id = bun.http.async_http_id_monotonic.fetchAdd(1, .monotonic);
        }

        let async_http = AsyncHTTP{
            allocator: allocator,
            url: url,
            method: method,
            request_headers: headers,
            request_header_buf: headers_buf,
            request_body: { bytes: request_body },
            response_buffer: response_buffer,
            result_callback: callback,
            http_proxy: options.http_proxy,
            signals: options.signals ?? {},
            async_http_id: async_http_id,
        };

        let client_header_entries = Headers.Entry.List.empty;
        if (headers.len > 0) {
            client_header_entries = headers.clone(allocator) catch @panic("unreachable");
        }

        async_http.client = {
            allocator: allocator,
            method: method,
            url: url,
            header_entries: client_header_entries,
            header_buf: headers_buf,
            hostname: options.hostname,
            signals: options.signals ?? async_http.signals,
            async_http_id: async_http.async_http_id,
            http_proxy: async_http.http_proxy,
            proxy_headers: options.proxy_headers,
            redirect_type: redirect_type,
        };
        if (val := options.unix_socket_path) {
            bun.assert(async_http.client.unix_socket_path.length() == 0);
            async_http.client.unix_socket_path = val;
        }
        if (val := options.disable_timeout) {
            async_http.client.flags.disable_timeout = val;
        }
        if (val := options.timeout_seconds) {
            async_http.client.timeout_seconds = val;
        } else if (val := options.idle_timeout_seconds) {
            async_http.client.timeout_seconds = val;
        }
        if (val := options.max_redirects) {
            async_http.client.remaining_redirect_count = @intCast(@min(val, 126) + 1);
        }
        if (val := options.verbose) {
            async_http.client.verbose = val;
        }
        if (val := options.disable_decompression) {
            async_http.client.flags.disable_decompression = val;
        }
        if (val := options.disable_keepalive) {
            async_http.client.flags.disable_keepalive = val;
        }
        if (val := options.reject_unauthorized) {
            async_http.client.flags.reject_unauthorized = val;
        }
        if (val := options.tls_props) {
            async_http.client.tls_props = val;
        }
        async_http.client.compress = options.compress;
        async_http.client.pool = options.pool;
        if (options.bypass_pool) {
            async_http.client.flags.pool_bypass = .not_this_hop;
        }

        if (proxy := options.http_proxy) {
            if (auth := basicAuthorization(async_http.allocator, &proxy)) {
                async_http.client.proxy_authorization = unsafe { @constCast(auth) };
            }
        }
        return async_http;
    }

    /// The URL before redirects.
    fn originalUrl(): bun.URL {
        return _.url;
    }

    fn releaseRequestBody(*_) {
        _.request_body = { bytes: "" };
        _.client.state.request_body = "";
        _.client.state.original_request_body = { bytes: "" };
    }

    static fn initSync(
        allocator: std.mem.Allocator,
        method: HTTPClient.Method,
        url: bun.URL,
        headers: Headers.Entry.List,
        headers_buf: string,
        response_buffer: *bun.MutableString,
        request_body: string,
        http_proxy: bun.URL?,
        hostname: string?,
        redirect_type: FetchRedirect,
    ): AsyncHTTP {
        let opts = Options {};
        opts.http_proxy = http_proxy;
        opts.hostname = hostname;
        return AsyncHTTP.init(
            allocator,
            method,
            url,
            headers,
            headers_buf,
            response_buffer,
            request_body,
            undefined,
            redirect_type,
            opts,
        );
    }

    fn reset(*_): !void {
        const aborted = _.client.aborted;
        let client_header_entries = _.client.header_entries;
        let cloned_header_entries = false;
        if (_.request_headers.len > 0 &&
            (client_header_entries.capacity == 0 || client_header_entries.bytes == _.request_headers.bytes))
        {
            client_header_entries = _.request_headers.clone(_.allocator)?;
            cloned_header_entries = true;
        }
        _.client = HTTPClient.init(_.allocator, _.method, _.client.url, client_header_entries, _.client.header_buf, aborted) catch (e) {
            if (cloned_header_entries) {
                client_header_entries.deinit(_.allocator);
            }
            return e;
        };
        _.client.custom_method = _.custom_method;
        _.client.http_proxy = _.http_proxy;

        if (proxy := _.http_proxy) {
            _.client.flags.disable_keepalive = _.url.isHTTPS();
            if (auth := basicAuthorization(_.allocator, &proxy)) {
                _.client.proxy_authorization = unsafe { @constCast(auth) };
            }
        }
    }

    fn schedule(*_, _allocator: std.mem.Allocator, batch: *bun.ThreadPool.Batch) {
        _allocator;
        _.state.store(.scheduled, .monotonic);
        batch.push(bun.ThreadPool.Batch.from(&_.task));
    }

    fn sendSync(*_): !bun.picohttp.Response {
        if (!_.url.hasHTTPLikeProtocol()) {
            return error.UnsupportedProtocol;
        }
        const _init_opts: HTTPThread.InitOpts = {};
        HTTPThread.init(&_init_opts);

        let ctx = unsafe { bun.default_allocator.create(SingleHTTPChannel)? };
        defer unsafe { bun.default_allocator.destroy(ctx); }
        ctx.* = SingleHTTPChannel.init();
        _.result_callback = HTTPClientResult.Callback.New(
            *SingleHTTPChannel,
            sendSyncCallback,
        ).init(ctx);

        let batch = ThreadPoolBatch{};
        _.schedule(bun.default_allocator, &batch);
        bun.http.http_thread.schedule(batch);

        while (true) {
            const result = ctx.channel.readItem() catch @panic("unreachable");
            if (result.has_more) {
                continue;
            }
            if (err := result.fail) {
                return err;
            }
            bun.assert(result.metadata != null);
            return result.metadata.?.response;
        }
    }

    fn onAsyncHTTPCallback(*_, async_http: *AsyncHTTP, result: HTTPClientResult) {
        bun.assert(_.real != null);

        let callback = _.result_callback;
        let now = bun.http.http_thread.timer.read();
        if (now > _.elapsed) {
            _.elapsed = now - _.elapsed;
        } else {
            _.elapsed = 0;
        }

        _.redirected = _.client.flags.redirected;
        if (result.isSuccess()) {
            _.err = null;
            if (metadata := result.metadata) {
                _.response = metadata.response;
            }
            _.state.store(.success, .monotonic);
        } else {
            _.err = result.fail;
            _.response = null;
            _.state.store(State.fail, .monotonic);
        }

        @if (bun.Environment.enable_logs) {
            if (bun.http.socket_async_http_abort_tracker.count() > 0) {
                bun.Output.scoped(.AsyncHTTP, .visible)("bun.http.socket_async_http_abort_tracker count: {d}", [bun.http.socket_async_http_abort_tracker.count()]);
            }
        }

        if (bun.http.socket_async_http_abort_tracker.capacity() > 10000 && bun.http.socket_async_http_abort_tracker.count() < 100) {
            bun.http.socket_async_http_abort_tracker.shrinkAndFree(bun.http.socket_async_http_abort_tracker.count());
        }

        if (result.has_more) {
            callback.function(callback.ctx, async_http, result);
        } else {
            {
                // Restore pre-redirect state before client.deinit() frees client.redirect:
                // on a retried request, the JS-thread copy must not hold dangling borrows
                // into freed redirect memory or stripped cross-origin auth headers.
                bun.assert(_.client.header_entries.capacity >= _.request_headers.len);
                _.client.header_entries.clearRetainingCapacity();
                _.client.header_entries.appendListAssumeCapacity(_.request_headers);
                _.client.url = _.url;
                _.client.connected_url = .{};
                _.client.method = _.method;
                _.client.custom_method = _.custom_method;
                _.client.deinit();
                const threadlocal_http: *bun.http.ThreadlocalAsyncHTTP = @fieldParentPtr("async_http", async_http);
                if (idx := std.mem.indexOfScalar(*bun.http.ThreadlocalAsyncHTTP, bun.http.http_thread.in_flight.items(), threadlocal_http)) {
                    * = bun.http.http_thread.in_flight.swapRemove(idx);
                }
                const _tl_http_guard = DeinitGuard<bun.http.ThreadlocalAsyncHTTP>{ ptr: threadlocal_http };
                bun.Output.scoped(.AsyncHTTP, .visible)("onAsyncHTTPCallback: {D}", [_.elapsed]);
                callback.function(callback.ctx, async_http, result);
            }

            const active_requests = AsyncHTTP.active_requests_count.fetchSub(1, .monotonic);
            bun.assert(active_requests > 0);
        }

        if (bun.http.http_thread.hasUnstartedTasks() && AsyncHTTP.active_requests_count.load(.monotonic) < AsyncHTTP.max_simultaneous_requests.load(.monotonic)) {
            bun.http.http_thread.loop.loop.wakeup();
        }
    }

    static fn startAsyncHTTP(task: *bun.ThreadPool.Task) {
        const this_ptr: *AsyncHTTP = @fieldParentPtr("task", task);
        this_ptr.onStart();
    }

    fn onStart(*_) {
        AsyncHTTP.active_requests_count.fetchAdd(1, .monotonic);
        _.err = null;
        _.state.store(.sending, .monotonic);
        _.client.result_callback = HTTPClient.HTTPClientResult.Callback.New(*AsyncHTTP, onAsyncHTTPCallback).init(_);
        _.elapsed = bun.http.http_thread.timer.read();
        if (_.response_buffer.list.capacity == 0) {
            _.response_buffer.allocator = bun.http.default_allocator;
        }
        _.client.start(_.request_body, _.response_buffer);
    }
}
