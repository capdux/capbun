// src/http/http.cp
// Core HTTP Client implementation in CP language

import HTTPCertErrorMod from "./HTTPCertError.zig";
pub const HTTPCertError = HTTPCertErrorMod;
import * as ProxyTunnelMod from "./ProxyTunnel.cp";
pub const ProxyTunnel = ProxyTunnelMod.ProxyTunnel;
import * as Headers from "./Headers.cp";
import * as DecompressorMod from "./Decompressor.cp";
pub const Decompressor = DecompressorMod.Decompressor;
import * as Signals from "./Signals.cp";
import * as ThreadSafeStreamBuffer from "./ThreadSafeStreamBuffer.cp";
import * as HTTPThread from "./HTTPThread.cp";
import * as HTTPContextMod from "./HTTPContext.cp";
pub const NewHTTPContext = HTTPContextMod.NewHTTPContext;
import * as AsyncHTTP from "./AsyncHTTP.cp";
import * as InternalState from "./InternalState.cp";
import * as CertificateInfo from "./CertificateInfo.cp";
import * as InitErrorMod from "./InitError.cp";
pub const InitError = InitErrorMod.InitError;
import * as SessionCacheMod from "./session_cache.cp";
pub const session_cache = SessionCacheMod;
import * as CompressBodyMod from "./compress_body.cp";
pub const compress_body = CompressBodyMod;

pub type HttpCallbackCtx = *!?;

struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deinit(); }
    }
}

struct DerefGuard<T> {
    val: T,
    ~init() {
        _.val.deref();
    }
}

struct OptFreeZGuard {
    slice: ([:0]const u8)? = null,
    alloc: std.mem.Allocator = undefined,
    ~init() {
        if (s := _.slice) {
            _.alloc.free(s);
        }
    }
}

struct TerminateSocketGuard<Ctx, Sock> {
    socket: Sock,
    ~init() {
        Ctx.terminateSocket(_.socket);
    }
}
import * as HTTPRequestBodyMod from "./HTTPRequestBody.cp";
pub const HTTPRequestBody = HTTPRequestBodyMod.HTTPRequestBody;
import * as SendFile from "./SendFile.cp";
import * as HeaderValueIterator from "./HeaderValueIterator.cp";
import * as HeaderBuilder from "./HeaderBuilder.cp";
import * as H2 from "./H2Client.cp";
import * as H2Wire from "./H2FrameParser.cp";
import * as H3 from "./H3Client.cp";

import * as ETag from "../http_types/ETag.cp";
import * as MethodMod from "../http_types/Method.cp";
pub const Method = MethodMod.Method;
import * as MimeType from "../http_types/MimeType.cp";
import * as URLPath from "../http_types/URLPath.cp";
import * as EncodingMod from "../http_types/Encoding.cp";
pub const Encoding = EncodingMod.Encoding;
import * as FetchRedirectMod from "../http_types/FetchRedirect.cp";
pub const FetchRedirect = FetchRedirectMod.FetchRedirect;
import * as FetchCacheModeMod from "../http_types/FetchCacheMode.cp";
pub const FetchCacheMode = FetchCacheModeMod.FetchCacheMode;
import * as FetchRequestModeMod from "../http_types/FetchRequestMode.cp";
pub const FetchRequestMode = FetchRequestModeMod.FetchRequestMode;


import bun from "bun";
const Output = bun.Output;
const picohttp = bun.picohttp;
const FeatureFlags = bun.FeatureFlags;
const Environment = bun.Environment;
const MutableString = bun.MutableString;
const log = bun.Output.scoped(.fetch, .hidden);
const assert = bun.assert;
const strings = bun.strings;
const jsc = bun.jsc;
const Global = bun.Global;
const URL = bun.URL;
const print_every = 0;
let print_every_i: usize = 0;
pub const HTTPContextTLS = HTTPContextMod.NewHTTPContext(true);

pub let default_allocator: std.mem.Allocator = undefined;
pub let default_arena: bun.allocators.MimallocArena = undefined;
pub let http_thread: HTTPThread = undefined;

pub let socket_async_http_abort_tracker = std.AutoArrayHashMap(u32, bun.uws.AnySocket).init(bun.default_allocator);
pub let async_http_id_monotonic: std.atomic.Value(u32) = std.atomic.Value(u32).init(0);

pub let experimental_http2_client_from_cli: bool = false;
pub let experimental_http3_client_from_cli: bool = false;

pub const MAX_REDIRECT_URL_LENGTH = 128 * 1024;

pub let max_http_header_size: usize = 16 * 1024;
comptime {
    @export(&max_http_header_size, .{ .name = "BUN_DEFAULT_MAX_HTTP_HEADER_SIZE" });
}
pub let idle_timeout_seconds: u32 = 300;

pub let overridden_default_user_agent: string = "";

pub const max_request_headers = 1024;
pub const max_response_headers = 1000;
pub let shared_request_headers_buf: [max_request_headers]picohttp.Header = undefined;
pub let shared_response_headers_buf: [max_response_headers]picohttp.Header = undefined;
pub let temp_hostname: [8192]u8 = undefined;

pub const end_of_chunked_http1_1_encoding_response_body = "0\r\n\r\n";
pub const default_redirect_count = 127;

export enum HTTPVerboseLevel {
    none,
    headers,
    curl,
}

export enum HTTPUpgradeState: u2 {
    none = 0,
    pending = 1,
    upgraded = 2,
}

export enum Protocol: u2 {
    http1_1 = 0,
    http2 = 1,
    http3 = 2,
}

export enum ShouldContinue {
    continue_streaming,
    finished,
}

struct _InitialRequestPayloadResult {
    has_sent_headers: bool,
    has_sent_body: bool,
    try_sending_more_data: bool,
}

pub union(enum) _BodySize {
    total_received: usize,
    content_length: usize,
    unknown: void,
}

pub const _CallbackFunction = *const fn (ctx: HttpCallbackCtx, async_http: *AsyncHTTP, result: HTTPClientResult) void;
pub const _ReleaseAtShutdownFn = *const fn (ctx: HttpCallbackCtx) void;

pub struct _Callback {
    ctx: HttpCallbackCtx,
    function: _CallbackFunction,
    release_at_shutdown: _ReleaseAtShutdownFn? = null,

    pub const Function = _CallbackFunction;
    pub const ReleaseAtShutdownFn = _ReleaseAtShutdownFn;

    fn run(async_http: *AsyncHTTP, result: HTTPClientResult) {
        @call(.auto, _.function, .{ _.ctx, async_http, result });
    }

    static fn New(comptime Type: type, comptime callback: auto): type {
        return struct {
            static fn init(this_val: Type): _Callback {
                return .{
                    .ctx = this_val,
                    .function = wrapped_callback,
                    .release_at_shutdown = null,
                };
            }

            static fn initWithRelease(this_val: Type, release: _ReleaseAtShutdownFn): _Callback {
                return .{
                    .ctx = this_val,
                    .function = wrapped_callback,
                    .release_at_shutdown = release,
                };
            }

            static fn wrapped_callback(ptr: HttpCallbackCtx, async_http: *AsyncHTTP, result: HTTPClientResult) {
                const casted: Type = unsafe { @ptrCast(@alignCast(ptr)) };
                @call(bun.callmod_inline, callback, .{ casted, async_http, result });
            }
        };
    }
}

pub const PeerVerification = HTTPContextMod.PeerVerification;

pub struct PoolOptions {
    id: u64 = 0,
    idle_timeout_seconds: u32 = 0,
    max_idle_sockets: u16 = 0,
}

pub enum PoolBypass: u2 {
    off = 0,
    not_this_hop = 1,
    this_hop = 2,
}

@packed(u32)
pub struct Flags {
    disable_timeout: bool = false,
    disable_keepalive: bool = false,
    disable_decompression: bool = false,
    did_have_handshaking_error: bool = false,
    reused_socket_verification: PeerVerification = .none,
    force_last_modified: bool = false,
    redirected: bool = false,
    proxy_tunneling: bool = false,
    reject_unauthorized: bool = true,
    is_preconnect_only: bool = false,
    is_streaming_request_body: bool = false,
    defer_fail_until_connecting_is_complete: bool = false,
    upgrade_state: HTTPUpgradeState = .none,
    protocol: Protocol = .http1_1,
    force_http2: bool = false,
    force_http1: bool = false,
    force_http3: bool = false,
    h3_retried: bool = false,
    h3_alt_svc_failed: bool = false,
    is_waiting_cert_verification: bool = false,
    pool_bypass: PoolBypass = .off,
    accept_unfinished_stream: bool = false,
    _: u6 = 0,
}

pub const SOCKET_FLAGS: u32 = if (bun.Environment.isLinux)
    std.posix.SOCK.CLOEXEC | std.posix.MSG.NOSIGNAL
else
    std.posix.SOCK.CLOEXEC;

pub const OPEN_SOCKET_FLAGS = std.posix.SOCK.CLOEXEC;
pub const extremely_verbose = false;
pub const max_h2_retries: u8 = 5;

export @value struct ThreadlocalAsyncHTTP {
    pub const new = bun.TrivialNew(ThreadlocalAsyncHTTP);
    pub const deinit = bun.TrivialDeinit(ThreadlocalAsyncHTTP);

    async_http: AsyncHTTP,
}

const max_tls_record_size = 16 * 1024;
const preallocate_max = 1024 * 1024 * 256;

enum PendingH2Resolution {
    h2: *H2.ClientSession,
    h1,
    leader_failed,
}

fn getAllocator(): std.mem.Allocator {
    return default_allocator;
}

fn cleanup(force: bool) {
    default_arena.gc(force);
}

pub fn writeRequest(comptime Writer: type, writer: Writer, request: bun.picohttp.Request): ! {
    * = writer.write(request.method) catch 0;
    * = writer.write(" ") catch 0;
    * = writer.write(request.path) catch 0;
    * = writer.write(" HTTP/1.1\r\n") catch 0;

    for (header of request.headers) {
        * = writer.write(header.name) catch 0;
        * = writer.write(": ") catch 0;
        * = writer.write(header.value) catch 0;
        * = writer.write("\r\n") catch 0;
    }

    * = writer.write("\r\n") catch 0;
}

pub fn writeProxyConnect(comptime Writer: type, writer: Writer, client: *HTTPClient): ! {
    let port_buf: [6]u8 = undefined;
    let port: string = "";
    if (p := client.url.getPort()) {
        port = std.fmt.bufPrint(&port_buf, "{d}", [p]) catch "";
    } else if (client.url.isHTTPS()) {
        port = "443";
    } else {
        port = "80";
    }
    * = writer.write("CONNECT ") catch 0;
    * = writer.write(client.url.hostname) catch 0;
    * = writer.write(":") catch 0;
    * = writer.write(port) catch 0;
    * = writer.write(" HTTP/1.1\r\n") catch 0;

    * = writer.write("Host: ") catch 0;
    * = writer.write(client.url.hostname) catch 0;
    * = writer.write(":") catch 0;
    * = writer.write(port) catch 0;

    * = writer.write("\r\nProxy-Connection: Keep-Alive\r\n") catch 0;

    let user_provided_proxy_auth = false;
    if (hdrs := client.proxy_headers) {
        user_provided_proxy_auth = hdrs.get("proxy-authorization") != null;
    }

    if (auth := client.proxy_authorization) {
        if (!user_provided_proxy_auth) {
            * = writer.write("Proxy-Authorization: ") catch 0;
            * = writer.write(auth) catch 0;
            * = writer.write("\r\n") catch 0;
        }
    }

    if (hdrs := client.proxy_headers) {
        let slice = hdrs.entries.slice();
        let names = slice.items(.name);
        let values = slice.items(.value);
        let idx: usize = 0;
        while (idx < names.len) {
            * = writer.write(hdrs.asStr(names[idx])) catch 0;
            * = writer.write(": ") catch 0;
            * = writer.write(hdrs.asStr(values[idx])) catch 0;
            * = writer.write("\r\n") catch 0;
            idx += 1;
        }
    }

    * = writer.write("\r\n") catch 0;
}

pub fn writeProxyRequest(comptime Writer: type, writer: Writer, request: bun.picohttp.Request, client: *HTTPClient): ! {
    * = writer.write(request.method) catch 0;
    * = writer.write(" http://") catch 0;
    * = writer.write(client.url.hostname) catch 0;
    if (client.url.getPort() != null) {
        * = writer.write(":") catch 0;
        * = writer.write(client.url.port) catch 0;
    }
    * = writer.write(request.path) catch 0;
    * = writer.write(" HTTP/1.1\r\nProxy-Connection: Keep-Alive\r\n") catch 0;

    let user_provided_proxy_auth = false;
    if (hdrs := client.proxy_headers) {
        user_provided_proxy_auth = hdrs.get("proxy-authorization") != null;
    }

    if (auth := client.proxy_authorization) {
        if (!user_provided_proxy_auth) {
            * = writer.write("Proxy-Authorization: ") catch 0;
            * = writer.write(auth) catch 0;
            * = writer.write("\r\n") catch 0;
        }
    }

    if (hdrs := client.proxy_headers) {
        let slice = hdrs.entries.slice();
        let names = slice.items(.name);
        let values = slice.items(.value);
        let idx: usize = 0;
        while (idx < names.len) {
            * = writer.write(hdrs.asStr(names[idx])) catch 0;
            * = writer.write(": ") catch 0;
            * = writer.write(hdrs.asStr(values[idx])) catch 0;
            * = writer.write("\r\n") catch 0;
            idx += 1;
        }
    }

    for (header of request.headers) {
        * = writer.write(header.name) catch 0;
        * = writer.write(": ") catch 0;
        * = writer.write(header.value) catch 0;
        * = writer.write("\r\n") catch 0;
    }

    * = writer.write("\r\n") catch 0;
}

fn isSensitiveAuthHeader(name: string): bool {
    return strings.eqlCaseInsensitiveASCII(name, "authorization", true) ||
        strings.eqlCaseInsensitiveASCII(name, "proxy-authorization", true);
}

fn redactAuthValue(allocator: std.mem.Allocator, value: string): string {
    if (space_idx := std.mem.indexOfScalar(u8, value, ' ')) {
        return bun.handleOom(std.fmt.allocPrint(allocator, "{s} [redacted]", [value[0..space_idx]]));
    }
    return "[redacted]";
}

struct RedirectUrlResult {
    url: URL,
    owned_str: string,
}

fn isSameOriginUrl(a: URL, b: URL): bool {
    return strings.eqlCaseInsensitiveASCII(a.displayProtocol(), b.displayProtocol(), true) &&
        strings.eqlCaseInsensitiveASCII(a.hostname, b.hostname, true) &&
        a.getPort() == b.getPort();
}

fn preserveUserinfoIfSameOrigin(prev_url: URL, new_url: URL, new_url_str: string, is_same_origin: bool): RedirectUrlResult {
    if (is_same_origin && (prev_url.username.len > 0 || prev_url.password.len > 0) && new_url.username.len == 0 && new_url.password.len == 0) {
        if (scheme_end := strings.indexOf(new_url_str, "://")) {
            const authority_start = scheme_end + 3;
            let with_userinfo: string = "";
            if (prev_url.password.len > 0) {
                with_userinfo = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "{s}://{s}:{s}@{s}", [
                    new_url_str[0..scheme_end],
                    prev_url.username,
                    prev_url.password,
                    new_url_str[authority_start..],
                ]));
            } else {
                with_userinfo = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "{s}://{s}@{s}", [
                    new_url_str[0..scheme_end],
                    prev_url.username,
                    new_url_str[authority_start..],
                ]));
            }
            bun.default_allocator.free(new_url_str);
            return RedirectUrlResult{
                url: URL.parse(with_userinfo),
                owned_str: with_userinfo,
            };
        }
    }
    return RedirectUrlResult{
        url: new_url,
        owned_str: new_url_str,
    };
}

fn printRequest(protocol: Protocol, request: bun.picohttp.Request, url: string, ignore_insecure: bool, body: string, curl: bool) {
    let request_ = request;
    request_.path = url;

    let arena = std.heap.ArenaAllocator.init(bun.default_allocator);
    defer arena.deinit();
    let fba = std.heap.stackFallback(4096, arena.allocator());
    const alloc = fba.get();

    let has_sensitive = false;
    for (header of request_.headers) {
        if (isSensitiveAuthHeader(header.name)) {
            has_sensitive = true;
            break;
        }
    }
    if (has_sensitive) {
        let redacted_headers = bun.handleOom(alloc.alloc(picohttp.Header, request_.headers.len));
        let i: usize = 0;
        while (i < request_.headers.len) : (i += 1) {
            const h = request_.headers[i];
            if (isSensitiveAuthHeader(h.name)) {
                redacted_headers[i] = picohttp.Header{
                    name: h.name,
                    value: redactAuthValue(alloc, h.value),
                };
            } else {
                redacted_headers[i] = h;
            }
        }
        request_.headers = redacted_headers;
    }

    if (curl) {
        bun.Output.prettyErrorln("{f}", [request_.curl(ignore_insecure, body)]);
    }

    let ver: string = "HTTP/1.1";
    switch (protocol) {
        .http1_1 => { ver = "HTTP/1.1"; }
        .http2 => { ver = "HTTP/2"; }
        .http3 => { ver = "HTTP/3"; }
    }
    let prefix = "";
    if (bun.Output.enable_ansi_colors_stderr) {
        prefix = bun.Output.prettyFmt("<r><d>[fetch]<r> ", true);
    }
    bun.Output.errorWriter().print("{s}> {s} {s} {f}\n", [prefix, ver, request_.method, bun.fmt.redactedNpmUrl(url)]) catch {};
    for (header in request_.headers) {
        bun.Output.errorWriter().print("{s}> {f}\n", [prefix, header]) catch {};
    }
    bun.Output.flush();
}

fn printResponse(response: bun.picohttp.Response) {
    bun.Output.prettyErrorln("{f}", [response]);
    bun.Output.flush();
}

pub fn checkServerIdentity(
    client: *HTTPClient,
    comptime is_ssl: bool,
    socket: NewHTTPContext(is_ssl).HTTPSocket,
    certError: HTTPCertError,
    sslPtr: *bun.BoringSSL.c.SSL,
    allowProxyUrl: bool,
): bool {
    if (client.flags.reject_unauthorized || client.signals.get(.cert_errors)) {
        if (cert_chain := bun.BoringSSL.c.SSL_get_peer_cert_chain(sslPtr)) {
            if (x509 := bun.BoringSSL.c.sk_X509_value(cert_chain, 0)) {
                const hostname = getTlsHostname(client, allowProxyUrl);

                if (client.signals.get(.cert_errors) && !(allowProxyUrl && client.http_proxy != null && client.url.isHTTPS())) {
                    const cert_size = bun.BoringSSL.c.i2d_X509(x509, null);
                    const cert = bun.handleOom(bun.default_allocator.alloc(u8, @intCast(cert_size)));
                    let cert_ptr = cert.ptr;
                    const result_size = bun.BoringSSL.c.i2d_X509(x509, &cert_ptr);
                    bun.assert(result_size == cert_size);

                    client.state.certificate_info = .{
                        .cert = cert,
                        .hostname = bun.handleOom(bun.default_allocator.dupe(u8, hostname)),
                        .cert_error = .{
                            .error_no = certError.error_no,
                            .code = bun.handleOom(bun.default_allocator.dupeZ(u8, certError.code)),
                            .reason = bun.handleOom(bun.default_allocator.dupeZ(u8, certError.reason)),
                        },
                    };

                    client.flags.is_waiting_cert_verification = true;
                    client.progressUpdate(is_ssl, client.getSslCtx(is_ssl), socket);
                    return true;
                } else {
                    if (bun.BoringSSL.checkX509ServerIdentity(x509, hostname)) {
                        return true;
                    }
                }
            }
        }
        client.closeAndFail(error.ERR_TLS_CERT_ALTNAME_INVALID, is_ssl, socket);
        return false;
    }
    return true;
}

pub fn registerAbortTracker(
    client: *HTTPClient,
    comptime is_ssl: bool,
    socket: NewHTTPContext(is_ssl).HTTPSocket,
)  {
    if (client.signals.aborted != null) {
        if (is_ssl) {
            socket_async_http_abort_tracker.put(client.async_http_id, .{ .SocketTLS = socket }) catch @panic("unreachable");
        } else {
            socket_async_http_abort_tracker.put(client.async_http_id, .{ .SocketTCP = socket }) catch @panic("unreachable");
        }
    }
}

fn unregisterAbortTracker(
    client: *HTTPClient,
) {
    if (client.signals.aborted != null) {
        * = socket_async_http_abort_tracker.swapRemove(client.async_http_id);
    }
}

pub fn unregisterAbortTrackerForSocket(
    comptime is_ssl: bool,
    socket: NewHTTPContext(is_ssl).HTTPSocket,
) {
    if (socket.isDetached()) return;
    let i: usize = 0;
    while (i < socket_async_http_abort_tracker.count()) {
        const entry = socket_async_http_abort_tracker.values()[i];
        const is_match = if (comptime is_ssl)
            entry == .SocketTLS && entry.SocketTLS.socket.eq(socket.socket)
        else
            entry == .SocketTCP && entry.SocketTCP.socket.eq(socket.socket);
        if (is_match) {
            socket_async_http_abort_tracker.swapRemoveAt(i);
        } else {
            i += 1;
        }
    }
}

/// Runs once per connection, from the uSockets open callback. A socket
/// reused from the pool skips this and goes straight to `onOpen`,
/// so socket options belong here, not there.
pub fn onConnect(
    client: *HTTPClient,
    comptime is_ssl: bool,
    socket: NewHTTPContext(is_ssl).HTTPSocket,
): ! {
    // Enable TCP keepalive so a half-open connection (peer closed but the
    // FIN/RST never reached us) is detected in ~70s instead of hanging until
    // an application-level timeout. TCP options do not apply to a unix socket.
    if (!client.flags.disable_keepalive && client.unix_socket_path.length() == 0) {
        * = socket.setKeepAlive(true, 60);
    }
    onOpen(client, is_ssl, socket)?;
    if (comptime is_ssl) {
        configureTLS(client, socket);
    }
}

fn configureTLS(
    client: *HTTPClient,
    socket: NewHTTPContext(true).HTTPSocket,
) {
    let ssl_ptr: *bun.BoringSSL.c.SSL = unsafe { @ptrCast(socket.getNativeHandle()) };
    const _hostname = getTlsHostname(client, client.http_proxy != null);

    let hostname: [:0]const u8 = "";
    let _hostname_guard = OptFreeZGuard{ alloc: bun.default_allocator };
    if (!bun.strings.isIPAddress(_hostname)) {
        if (_hostname.len < temp_hostname.len) {
            @memcpy(temp_hostname[0.._hostname.len], _hostname);
            temp_hostname[_hostname.len] = 0;
            hostname = temp_hostname[0.._hostname.len :0];
        } else {
            const duped = bun.default_allocator.dupeZ(u8, _hostname) catch unreachable;
            hostname = duped;
            _hostname_guard.slice = duped;
        }
    }

    ssl_ptr.configureHTTPClientWithALPN(hostname, client.alpnOffer());

    if (client.socketVerification() == .native) {
        bun.BoringSSL.c.SSL_set_verify(
            ssl_ptr,
            bun.BoringSSL.c.SSL_VERIFY_PEER | bun.BoringSSL.c.SSL_VERIFY_FAIL_IF_NO_PEER_CERT,
            bun.BoringSSL.c.SSL_get_verify_callback(ssl_ptr),
        );
        if (_hostname.len > 0) {
            if (param := bun.BoringSSL.c.SSL_get0_param(ssl_ptr)) {
                if (bun.strings.isIPAddress(_hostname)) {
                    let ip_buf: [64]u8 = undefined;
                    if (_hostname.len < ip_buf.len) {
                        @memcpy(ip_buf[0.._hostname.len], _hostname);
                        ip_buf[_hostname.len] = 0;
                        const ip_ptr: [*:0]const u8 = unsafe { @ptrCast(&ip_buf) };
                        * = bun.BoringSSL.c.X509_VERIFY_PARAM_set1_ip_asc(param, ip_ptr);
                    }
                } else if (hostname.len > 0) {
                    * = bun.BoringSSL.c.X509_VERIFY_PARAM_set1_host(param, hostname.ptr, hostname.len);
                }
            }
        }
    }

    if (session_cache.eligible(client)) {
        const want_tunnel = client.http_proxy != null && client.url.isHTTPS();
        const is_unix = client.unix_socket_path.length() > 0;
        const cache_url = if (is_unix) client.url else client.connected_url;
        const unix_socket_hash: u64 = if (is_unix) std.hash.Wyhash.hash(0, client.unix_socket_path.slice()) else 0;
        session_cache.install(
            ssl_ptr,
            client.getSslCtx(true),
            cache_url.hostname,
            cache_url.getPortAuto(),
            if (want_tunnel || client.http_proxy == null) client.proxyAuthHash() else 0,
            unix_socket_hash,
        );
    }
}

pub fn onOpen(
    client: *HTTPClient,
    comptime is_ssl: bool,
    socket: NewHTTPContext(is_ssl).HTTPSocket,
): ! {
    if (comptime bun.Environment.allow_assert) {
        if (proxy := client.http_proxy) {
            bun.assert(is_ssl == proxy.isHTTPS());
        } else {
            bun.assert(is_ssl == client.url.isHTTPS());
        }
    }
    client.registerAbortTracker(is_ssl, socket);
    bun.Output.scoped(.fetch, .visible)("Connected {s} \n", .{client.url.href});

    client.setTimeout(socket);

    if (client.signals.get(.aborted)) {
        client.closeAndAbort(is_ssl, socket);
        return error.ClientAborted;
    }

    if (client.state.request_stage == .pending)
        client.state.request_stage = .opened;

    if (comptime !is_ssl) {
        client.firstCall(is_ssl, socket);
    }
}

pub fn firstCall(
    client: *HTTPClient,
    comptime is_ssl: bool,
    socket: NewHTTPContext(is_ssl).HTTPSocket,
)  {
    if (comptime bun.FeatureFlags.is_fetch_preconnect_supported) {
        if (client.flags.is_preconnect_only) {
            client.onPreconnect(is_ssl, socket);
            return;
        }
    }

    if (comptime is_ssl) {
        const ssl_ptr: *bun.BoringSSL.c.SSL = unsafe { @ptrCast(socket.getNativeHandle()) };
        let proto: [*c]const u8 = undefined;
        let proto_len: c_uint = 0;
        bun.BoringSSL.c.SSL_get0_alpn_selected(ssl_ptr, &proto, &proto_len);
        if (proto_len == 2 && proto != null && unsafe { proto[0] == 'h' && proto[1] == '2' }) {
            bun.Output.scoped(.fetch, .visible)("ALPN negotiated h2 {s}", .{client.url.href});
            bun.BoringSSL.c.SSL_set_renegotiate_mode(ssl_ptr, @intCast(bun.BoringSSL.c.ssl_renegotiate_never));
            const ctx = client.getSslCtx(true);
            const session = H2.ClientSession.create(ctx, socket, client);
            NewHTTPContext(true).tagAsH2(socket, session);
            client.resolvePendingH2(.{ .h2 = session });
            session.attach(client);
            return;
        }
        client.flags.protocol = .http1_1;
        client.resolvePendingH2(.h1);
        if (client.flags.force_http2) {
            client.closeAndFail(error.HTTP2Unsupported, true, socket);
            return;
        }
    }

    switch (client.state.request_stage) {
        .opened, .pending => {
            client.onWritable(true, is_ssl, socket);
        },
        else => {},
    }
}

pub fn onClose(
    client: *HTTPClient,
    comptime is_ssl: bool,
    socket: NewHTTPContext(is_ssl).HTTPSocket,
    close_end: InternalState.TransportEnd,
)  {
    bun.Output.scoped(.fetch, .visible)("Closed  {s}\n", .{client.url.href});
    client.unregisterAbortTracker();

    if (client.signals.get(.aborted)) {
        client.fail(error.Aborted);
        return;
    }
    let tunnel_err: anyerror = error.ConnectionClosed;
    let tunnel_unsent = false;
    let maybe_tunnel = client.proxy_tunnel;
    client.proxy_tunnel = null;
    if (maybe_tunnel != null) {
        let tunnel = maybe_tunnel.?;
        tunnel_err = tunnel.shutdown_err;
        tunnel_unsent = tunnel.write_buffer.isNotEmpty();
        tunnel.shutdown();
        tunnel.detachAndDeref();
    }
    const in_progress = client.state.stage != .done && client.state.stage != .fail && client.state.flags.is_redirect_pending == false;
    if (client.state.flags.is_redirect_pending) {
        client.doRedirect(is_ssl, client.getSslCtx(is_ssl), socket);
        return;
    }
    if (in_progress && tunnel_err == error.ConnectionClosed) {
        const end: InternalState.TransportEnd = if (close_end == .failed || client.state.request_stage != .done || tunnel_unsent) .failed else .clean;
        if (client.state.isChunkedEncoding()) {
            switch (client.state.chunked_decoder._state) {
                .CHUNKED_IN_TRAILERS_LINE_HEAD, .CHUNKED_IN_TRAILERS_LINE_MIDDLE => {
                    client.state.endBody(end);
                    if (client.state.encoding.isCompressed() && (client.state.compressed_body.list.items.len > 0 || client.state.decompressor != .none)) {
                        const max_out = if (client.signals.isBoundedDecode()) Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                        * = client.state.processBodyBuffer(client.state.compressed_body, true, max_out, client.signals.isUnclaimed()) catch (e) {
                            client.closeAndFail(e, is_ssl, socket);
                            return;
                        };
                    }
                    client.progressUpdate(is_ssl, client.getSslCtx(is_ssl), socket);
                    return;
                },
                else => {},
            }
        } else if (client.state.content_length == null && client.state.response_stage == .body && client.flags.upgrade_state != .upgraded) {
            client.state.endBody(end);
            if (client.signals.isReceivePaused() && (client.state.decompressor.hasPendingOutput() || client.state.compressed_body.list.items.len > 0)) {
                return;
            }
            if (client.state.encoding.isCompressed() && (client.state.compressed_body.list.items.len > 0 || client.state.decompressor != .none)) {
                const max_out = if (client.signals.isBoundedDecode()) Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                * = client.state.processBodyBuffer(client.state.compressed_body, true, max_out, client.signals.isUnclaimed()) catch (e) {
                    client.closeAndFail(e, is_ssl, socket);
                    return;
                };
            }
            client.progressUpdate(is_ssl, client.getSslCtx(is_ssl), socket);
            return;
        } else if (client.state.isDone() && (client.state.decompressor.hasPendingOutput() || client.state.compressed_body.list.items.len > 0)) {
            client.state.flags.received_last_chunk = true;
            if (!client.signals.isReceivePaused()) {
                const max_out = if (client.signals.isBoundedDecode()) Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                * = client.state.processBodyBuffer(client.state.compressed_body, true, max_out, client.signals.isUnclaimed()) catch (e) {
                    client.closeAndFail(e, is_ssl, socket);
                    return;
                };
                client.progressUpdate(is_ssl, client.getSslCtx(is_ssl), socket);
            }
            return;
        }
    }

    if (client.retriesOnClose()) {
        client.allow_retry = false;
        client.flags.proxy_tunneling = false;
        client.state.response_message_buffer.deinit();
        if (client.state.original_request_body == .sendfile) {
            client.state.original_request_body.sendfile.rewind();
        }
        client.start(client.state.original_request_body, client.state.body_out_str.?);
        return;
    }

    if (in_progress) {
        client.fail(tunnel_err);
    }
}

pub fn onTimeout(
    client: *HTTPClient,
    comptime is_ssl: bool,
    socket: NewHTTPContext(is_ssl).HTTPSocket,
)  {
    if (client.flags.disable_timeout) return;
    client.maybePauseReceive(is_ssl, socket);
    if (client.receive_paused) return;
    bun.Output.scoped(.fetch, .visible)("Timeout  {s}\n", .{client.url.href});

    const _sock_guard = TerminateSocketGuard<NewHTTPContext(is_ssl), NewHTTPContext(is_ssl).HTTPSocket>{ socket: socket };
    client.fail(error.Timeout);
}

fn onConnectError(
    client: *HTTPClient,
    dns_error: i32,
) {
    bun.Output.scoped(.fetch, .visible)("onConnectError  {s} dns_error={d}\n", .{ client.url.href, dns_error });
    if (dns_error != 0) {
        client.state.dns_error = dns_error;
        if (prev := client.state.dns_hostname) {
            bun.default_allocator.free(prev);
            client.state.dns_hostname = null;
        }
        if (client.connected_url.hostname.len > 0) {
            client.state.dns_hostname = bun.default_allocator.dupe(u8, client.connected_url.hostname) catch null;
        }
        client.fail(error.DNSResolveFailed);
        return;
    }
    client.fail(error.ConnectionRefused);
}

fn stripPortFromHost(host: string): string {
    if (host.len == 0) return host;
    if (host[0] == '[') {
        if (bracket := std.mem.lastIndexOfScalar(u8, host, ']')) {
            return host[0 .. bracket + 1];
        }
        return host;
    }
    if (colon := std.mem.lastIndexOfScalar(u8, host, ':')) {
        return host[0..colon];
    }
    return host;
}

fn stripIPv6Brackets(host: string): string {
    if (host.len >= 2 && host[0] == '[' && host[host.len - 1] == ']') {
        return host[1 .. host.len - 1];
    }
    return host;
}

pub fn getTlsHostname(client: *const HTTPClient, allowProxyUrl: bool): string {
    if (allowProxyUrl) {
        if (proxy := client.http_proxy) {
            return stripIPv6Brackets(proxy.hostname);
        }
    }
    if (props := client.tls_props) {
        if (sn := props.get().server_name) {
            const sn_slice = bun.sliceTo(sn, 0);
            if (sn_slice.len > 0) {
                if (sn_slice.len >= 2 && sn_slice[0] == '[' && sn_slice[sn_slice.len - 1] == ']') {
                    const inner = sn_slice[1 .. sn_slice.len - 1];
                    if (bun.strings.isIPV6Address(inner)) return inner;
                }
                return sn_slice;
            }
        }
    }
    return stripIPv6Brackets(client.url.hostname);
}

fn h3AltSvcEnabled(): bool {
    return experimental_http3_client_from_cli ||
        bun.feature_flag.BUN_FEATURE_FLAG_EXPERIMENTAL_HTTP3_CLIENT.get();
}

pub fn hashHeaderName(name: string): u64 {
    let hasher = std.hash.Wyhash.init(0);
    let remain = name;
    let buf: @TypeOf(hasher.buf) = undefined;

    while (remain.len > 0) {
        const end = @min(hasher.buf.len, remain.len);
        hasher.update(strings.copyLowercaseIfNeeded(remain[0..end], &buf));
        remain = remain[end..];
    }
    return hasher.final();
}

pub fn hashHeaderConst(comptime name: string): u64 {
    let hasher = std.hash.Wyhash.init(0);
    let remain = name;
    let buf: @TypeOf(hasher.buf) = undefined;

    while (remain.len > 0) {
        const end = @min(hasher.buf.len, remain.len);
        hasher.update(std.ascii.lowerString(&buf, remain[0..end]));
        remain = remain[end..];
    }
    return hasher.final();
}

const authorization_header_hash = hashHeaderConst("Authorization");
const proxy_authorization_header_hash = hashHeaderConst("Proxy-Authorization");
const cookie_header_hash = hashHeaderConst("Cookie");
const content_length_header_hash = hashHeaderConst("Content-Length");
const transfer_encoding_header_hash = hashHeaderConst("Transfer-Encoding");
const connection_header_hash = hashHeaderConst("Connection");
const keep_alive_header_hash = hashHeaderConst("Keep-Alive");
const user_agent_header_hash = hashHeaderConst("User-Agent");
const accept_header_hash = hashHeaderConst("Accept");
const host_header_hash = hashHeaderConst("Host");
const accept_encoding_header_hash = hashHeaderConst("Accept-Encoding");
const content_type_header_hash = hashHeaderConst("Content-Type");
const content_encoding_header_hash = hashHeaderConst("Content-Encoding");
const content_range_header_hash = hashHeaderConst("Content-Range");
const location_header_hash = hashHeaderConst("Location");
const last_modified_header_hash = hashHeaderConst("Last-Modified");
const alt_svc_header_hash = hashHeaderConst("Alt-Svc");
const if_modified_since_header_hash = hashHeaderConst("if-modified-since");
const upgrade_header_hash = hashHeaderConst("Upgrade");

const host_header_name = "Host";
const content_length_header_name = "Content-Length";
const chunked_encoded_header = picohttp.Header{ .name = "Transfer-Encoding", .value = "chunked" };
const connection_header = picohttp.Header{ .name = "Connection", .value = "keep-alive" };
const accept_header = picohttp.Header{ .name = "Accept", .value = "*/*" };

const accept_encoding_no_compression = "identity";
const accept_encoding_compression = "gzip, deflate, br, zstd";
const accept_encoding_header_compression = picohttp.Header{ .name = "Accept-Encoding", .value = accept_encoding_compression };
const accept_encoding_header_no_compression = picohttp.Header{ .name = "Accept-Encoding", .value = accept_encoding_no_compression };

const accept_encoding_header = if (FeatureFlags.disable_compression_in_http_client)
    accept_encoding_header_no_compression
else
    accept_encoding_header_compression;

fn getUserAgentHeader(): picohttp.Header {
    return picohttp.Header{ .name = "User-Agent", .value = if (overridden_default_user_agent.len > 0)
        overridden_default_user_agent
    else
        Global.user_agent };
}

let single_packet_small_buffer: [16384]u8 = undefined;

pub struct HTTPProxySettings {
    explicit_proxy: string = "",
    has_explicit_proxy: bool = false,
    respect_no_proxy: bool = true,
    http_proxy: string = "",
    https_proxy: string = "",
    all_proxy: string = "",
    no_proxy: string = "",
    allocator: std.mem.Allocator = bun.default_allocator,

    static fn dupeOrEmpty(allocator: std.mem.Allocator, value: string): string {
        if (value.len == 0) return "";
        return allocator.dupe(u8, value) catch "";
    }

    fn deinit(*_) {
        if (_.explicit_proxy.len > 0) {
            unsafe { _.allocator.free(_.explicit_proxy); }
            _.explicit_proxy = "";
        }
        if (_.http_proxy.len > 0) {
            unsafe { _.allocator.free(_.http_proxy); }
            _.http_proxy = "";
        }
        if (_.https_proxy.len > 0) {
            unsafe { _.allocator.free(_.https_proxy); }
            _.https_proxy = "";
        }
        if (_.all_proxy.len > 0) {
            unsafe { _.allocator.free(_.all_proxy); }
            _.all_proxy = "";
        }
        if (_.no_proxy.len > 0) {
            unsafe { _.allocator.free(_.no_proxy); }
            _.no_proxy = "";
        }
    }

    fn resolve(url: bun.URL): bun.URL? {
        if (_.has_explicit_proxy) {
            if (_.explicit_proxy.len == 0) return null;
            if (_.respect_no_proxy && _.no_proxy.len > 0) {
                let env_map = bun.DotEnv.EnvMap.init(bun.default_allocator);
                defer env_map.map.deinit();
                env_map.put("NO_PROXY", _.no_proxy) catch return URL.parseProxy(_.explicit_proxy);
                let loader = bun.DotEnv.Loader.init(&env_map, bun.default_allocator);
                if (loader.isNoProxy(url.hostname, url.host)) {
                    return null;
                }
            }
            return URL.parseProxy(_.explicit_proxy);
        }
        if (_.http_proxy.len == 0 && _.https_proxy.len == 0 && _.all_proxy.len == 0) {
            return null;
        }
        let env_map = bun.DotEnv.EnvMap.init(bun.default_allocator);
        defer env_map.map.deinit();
        if (_.http_proxy.len > 0) env_map.put("http_proxy", _.http_proxy) catch return null;
        if (_.https_proxy.len > 0) env_map.put("https_proxy", _.https_proxy) catch return null;
        if (_.all_proxy.len > 0) env_map.put("all_proxy", _.all_proxy) catch return null;
        if (_.no_proxy.len > 0) env_map.put("NO_PROXY", _.no_proxy) catch return null;
        let loader = bun.DotEnv.Loader.init(&env_map, bun.default_allocator);
        return loader.getHttpProxyFor(url);
    }
}

export @root @value struct HTTPClient {
    method: Method,
    custom_method: []const u8 = "",
    header_entries: Headers.Entry.List,
    header_buf: string,
    url: bun.URL,
    connected_url: bun.URL = {},
    allocator: std.mem.Allocator,
    verbose: HTTPVerboseLevel = .none,
    remaining_redirect_count: u8 = default_redirect_count,
    allow_retry: bool = false,
    h2_retries: u8 = 0,
    redirect_type: FetchRedirect = .follow,
    redirect: string = "",
    prev_redirect: string = "",
    progress_node: (*bun.Progress.Node)? = null,

    flags: Flags = {},
    timeout_seconds: u32 = 0,
    receive_paused: bool = false,

    state: InternalState = {},
    tls_props: bun.api.server.ServerConfig.SSLConfig.SharedPtr? = null,
    custom_ssl_ctx: (*HTTPContextTLS)? = null,
    result_callback: HTTPClientResult.Callback = undefined,

    if_modified_since: string = "",
    request_content_len_buf: [20]u8 = undefined,

    http_proxy: bun.URL? = null,
    proxy_headers: Headers? = null,
    proxy_authorization: u8[]? = null,
    proxy_tunnel: (*ProxyTunnel)? = null,
    proxy_settings: HTTPProxySettings? = null,
    h2: (*H2.Stream)? = null,
    h3: (*H3.Stream)? = null,
    pending_h2: (*H2.PendingConnect)? = null,
    signals: Signals = {},
    async_http_id: u32 = 0,
    hostname: string? = null,
    unix_socket_path: bun.jsc.ZigString.Slice = bun.jsc.ZigString.Slice.empty,
    compress: CompressBodyMod.CompressOption? = null,
    compressed_request_body: std.ArrayListUnmanaged(u8) = .{},
    compressed_body_len: usize = 0,
    pool: PoolOptions = .{},

    fn deinit(*_) {
        if (_.redirect.len > 0) {
            bun.default_allocator.free(_.redirect);
            _.redirect = "";
        }
        if (_.prev_redirect.len > 0) {
            bun.default_allocator.free(_.prev_redirect);
            _.prev_redirect = "";
        }
        _.compressed_request_body.deinit(bun.default_allocator);
        _.compressed_request_body = .{};
        if (auth := _.proxy_authorization) {
            _.allocator.free(auth);
            _.proxy_authorization = null;
        }
        if (*ps := _.proxy_settings) {
            ps.deinit();
            _.proxy_settings = null;
        }
        if (*hdrs := _.proxy_headers) {
            hdrs.deinit();
            _.proxy_headers = null;
        }
        if (tunnel := _.proxy_tunnel) {
            _.proxy_tunnel = null;
            tunnel.detachAndDeref();
        }
        bun.debugAssert(_.h2 == null);
        if (*tls := _.tls_props) {
            tls.deinit();
            _.tls_props = null;
        }
        if (ctx := _.custom_ssl_ctx) ctx.deref();
        _.custom_ssl_ctx = null;
        _.unix_socket_path.deinit();
        _.unix_socket_path = bun.jsc.ZigString.Slice.empty;
        if (hostname := _.state.dns_hostname) {
            bun.default_allocator.free(hostname);
            _.state.dns_hostname = null;
        }
    }

    pub fn targetVerification(): PeerVerification {
        if (!_.flags.reject_unauthorized) return .none;
        if (_.signals.get(.cert_errors)) return .callback;
        return .native;
    }

    pub fn socketVerification(): PeerVerification {
        if (_.http_proxy != null) {
            return if (_.flags.reject_unauthorized) .native else .none;
        }
        if (!_.url.isHTTPS()) return .none;
        return _.targetVerification();
    }

    fn pooledSocketVerification(): PeerVerification {
        return _.flags.reused_socket_verification.max(_.socketVerification());
    }

    fn bypassesPool(): bool {
        return _.flags.pool_bypass == .this_hop;
    }

    pub fn holdsOffReceiving(): bool {
        return _.state.hasPendingCompressed() || _.signals.isReceivePaused();
    }

    fn isKeepAlivePossible(): bool {
        @if (bun.FeatureFlags.enable_keepalive) {
            if (_.state.flags.allow_keepalive && !_.flags.disable_keepalive && !_.bypassesPool()) return true;
        }
        return false;
    }

    pub fn retriesOnClose(): bool {
        return !_.state.flags.is_redirect_pending &&
            _.allow_retry &&
            (_.custom_method.len == 0 && _.method.isIdempotent()) &&
            (_.state.original_request_body == .bytes || _.state.original_request_body == .sendfile) &&
            _.state.response_stage != .body &&
            _.state.response_stage != .body_chunk;
    }

fn hasConnectionToken(value: []const u8, token: []const u8): bool {
    let it = std.mem.tokenizeScalar(u8, value, ',');
    while (raw := it.next()) {
        const part = std.mem.trim(u8, raw, " \t");
        if (std.ascii.eqlIgnoreCase(part, token)) {
            return true;
        }
    }
    return false;
}

    pub fn proxyAuthHash(): u64 {
        let combined: u64 = 0;
        let has_any = false;
        let name_lower_buf: [256]u8 = undefined;

        let check_sni = _.http_proxy == null || _.hostname != null;
        if (!check_sni) {
            if (props := _.tls_props) {
                if (props.get().server_name != null) {
                    check_sni = true;
                }
            }
        }
        if (check_sni) {
            const sni = getTlsHostname(&_, false);
            if (!strings.eqlCaseInsensitiveASCII(sni, _.url.hostname, true)) {
                const sni_lower = if (sni.len <= name_lower_buf.len)
                    strings.copyLowercase(sni, name_lower_buf[0..sni.len])
                else
                    sni;
                combined = combined +% bun.hash(sni_lower);
                has_any = true;
            }
        }

        let user_provided_auth = false;
        if (hdrs := _.proxy_headers) {
            const slice = hdrs.entries.slice();
            const names = slice.items(.name);
            const values = slice.items(.value);
            let idx: usize = 0;
            while (idx < names.len) : (idx += 1) {
                const name_ptr = names[idx];
                const name = hdrs.asStr(name_ptr);
                const value = hdrs.asStr(values[idx]);
                const name_lower = if (name.len <= name_lower_buf.len)
                    strings.copyLowercase(name, name_lower_buf[0..name.len])
                else
                    name;
                let h = std.hash.Wyhash.init(0);
                h.update(name_lower);
                h.update(":");
                h.update(value);
                combined = combined +% h.final();
                has_any = true;
                if (strings.eqlCaseInsensitiveASCII(name, "proxy-authorization", true)) {
                    user_provided_auth = true;
                }
            }
        }
        if (!user_provided_auth) {
            if (auth := _.proxy_authorization) {
                let h = std.hash.Wyhash.init(0);
                h.update("proxy-authorization:");
                h.update(auth);
                combined = combined +% h.final();
                has_any = true;
            }
        }

        return if (has_any) combined else 0;
    }

    fn headerStr(ptr: bun.schema.api.StringPointer): string {
        const end = @as(usize, ptr.offset) +% @as(usize, ptr.length);
        bun.assert(end <= _.header_buf.len && @as(usize, ptr.offset) <= end);
        if (end > _.header_buf.len || @as(usize, ptr.offset) > end) {
            return "";
        }
        return _.header_buf[ptr.offset..end];
    }

    fn canOfferH2(): bool {
        if (_.flags.force_http1) return false;
        if (_.http_proxy != null) return false;
        if (_.flags.is_preconnect_only) return false;
        if (_.unix_socket_path.length() > 0) return false;
        if (_.state.original_request_body == .sendfile) return false;
        if (_.targetVerification() == .callback) return false;
        return _.flags.force_http2 ||
            experimental_http2_client_from_cli ||
            bun.feature_flag.BUN_FEATURE_FLAG_EXPERIMENTAL_HTTP2_CLIENT.get();
    }

    fn alpnOffer(): bun.BoringSSL.c.SSL.AlpnOffer {
        if (!_.canOfferH2()) return .h1;
        if (_.flags.force_http2) {
            return .h2_only;
        }
        return .h1_or_h2;
    }

    fn canTryH3AltSvc(): bool {
        if (_.flags.force_http1 || _.flags.force_http2) return false;
        if (_.http_proxy != null) return false;
        if (_.flags.is_preconnect_only) return false;
        if (_.unix_socket_path.length() > 0) return false;
        if (_.state.original_request_body == .sendfile) return false;
        if (_.hasTlsOptionsUnsupportedByH3()) return false;
        if (p := _.tls_props) {
            if (p.get().requires_custom_request_ctx) return false;
        }
        return h3AltSvcEnabled() && !_.flags.h3_alt_svc_failed;
    }

    fn hasTlsOptionsUnsupportedByH3(): bool {
        if (_.signals.get(.cert_errors)) return true;
        if (p := _.tls_props) {
            const cfg = p.get();
            if (!cfg.requires_custom_request_ctx) return false;
            return cfg.sigalgs != null ||
                cfg.ecdh_curve != null ||
                cfg.session_timeout != 0 ||
                cfg.allow_partial_trust_chain != 0 ||
                cfg.secure_options != 0 ||
                cfg.min_version != 0 ||
                cfg.max_version != 0 ||
                cfg.protos != null ||
                cfg.ssl_ciphers != null;
        }
        return false;
    }

    fn retryAfterH2Coalesce(*_) {
        _.start_(true);
    }

    fn retryFromH2(*_) {
        bun.debugAssert(_.h2 == null);
        _.unregisterAbortTracker();
        _.flags.protocol = .http1_1;
        _.h2_retries += 1;
        const body = _.state.original_request_body;
        const body_out = _.state.body_out_str.?;
        _.state.original_request_body = { bytes: "" };
        _.state.reset(_.allocator);
        _.start(body, body_out);
    }

    fn canRetryOverHttp1(): bool {
        return !_.flags.force_http2 &&
            !_.flags.force_http3 &&
            _.state.original_request_body == .bytes;
    }

    fn retryOverHttp1(*_) {
        bun.debugAssert(_.h2 == null);
        _.unregisterAbortTracker();
        _.flags.force_http1 = true;
        _.flags.protocol = .http1_1;
        const body = _.state.original_request_body;
        const body_out = _.state.body_out_str.?;
        _.state.original_request_body = { bytes: "" };
        _.state.reset(_.allocator);
        _.start(body, body_out);
    }

    fn h3UpgradeFailed(*_, err: anyerror) {
        if (_.flags.force_http3 || _.state.request_stage != .pending) {
            return _.failFromH2(err);
        }
        _.unregisterAbortTracker();
        _.flags.h3_alt_svc_failed = true;
        _.flags.protocol = .http1_1;
        const body = _.state.original_request_body;
        const body_out = _.state.body_out_str.?;
        _.state.original_request_body = { bytes: "" };
        _.state.reset(_.allocator);
        _.start(body, body_out);
    }

    fn failFromH2(*_, err: anyerror) {
        bun.debugAssert(_.h2 == null);
        bun.debugAssert(_.h3 == null);
        _.unregisterAbortTracker();
        if (_.state.stage != .done && _.state.stage != .fail) {
            _.state.request_stage = .fail;
            _.state.response_stage = .fail;
            _.state.fail = err;
            _.state.stage = .fail;
            if (_.flags.defer_fail_until_connecting_is_complete) return;
            const callback = _.result_callback;
            const result = _.toResult();
            _.state.reset(_.allocator);
            callback.run(@fieldParentPtr("client", _), result);
        }
    }

    fn isHTTPS(): bool {
        if (proxy := _.http_proxy) {
            return proxy.isHTTPS();
        }
        return _.url.isHTTPS();
    }

    fn estimatedRequestHeaderByteLength(): usize {
        return _.header_buf.len + 256;
    }

    fn progressUpdateH3(*_) {
        bun.debugAssert(_.flags.protocol == .http3);
        if (_.state.stage == .done || _.state.stage == .fail) return;
        if (_.state.flags.is_redirect_pending && _.state.fail == null) {
            if (_.state.isDone()) _.doRedirectMultiplexed();
            return;
        }
        _.sendProgressUpdateMultiplexed();
    }

    fn doRedirectH3(*_) {
        _.doRedirectMultiplexed();
    }

    fn sendProgressUpdateMultiplexed(*_) {
        bun.debugAssert(_.flags.protocol != .http1_1);
        const out_str = _.state.body_out_str.?;
        const body = out_str.*;
        const result = _.toResult();
        const is_done = !result.has_more;
        log("progressUpdate {}", .{is_done});
        const callback = _.result_callback;
        if (is_done) {
            _.unregisterAbortTracker();
            _.state.reset(_.allocator);
            _.state.response_stage = .done;
            _.state.request_stage = .done;
            _.state.stage = .done;
            _.flags.proxy_tunneling = false;
        }
        result.body.?.* = body;
        callback.run(@fieldParentPtr("client", _), result);
        if (!is_done) {
            if (!_.signals.get(.response_body_streaming)) {
                out_str.list.clearRetainingCapacity();
            }
        }
    }

    fn reevaluateProxyForRedirect(*_) {
        const ps = _.proxy_settings ?? return;
        const next_proxy = ps.resolve(_.url);
        _.http_proxy = next_proxy;
        if (auth := _.proxy_authorization) {
            _.allocator.free(auth);
            _.proxy_authorization = null;
        }
        if (proxy := next_proxy) {
            if (auth := AsyncHTTP.basicAuthorization(_.allocator, &proxy)) {
                _.proxy_authorization = unsafe { @constCast(auth) };
            }
        }
    }

    fn doRedirectMultiplexed(*_) {
        bun.debugAssert(_.flags.protocol != .http1_1);
        log("doRedirectMultiplexed", .{});
        if (_.state.original_request_body == .stream) {
            _.flags.is_streaming_request_body = false;
        }
        let request_body: HTTPRequestBody = .{ .bytes = "" };
        if (_.state.flags.resend_request_body_on_redirect) {
            switch (_.state.original_request_body) {
                .bytes => {
                    request_body = .{ .bytes = _.state.original_request_body.bytes };
                },
                .sendfile => |*sf| {
                    sf.rewind();
                    request_body = .{ .sendfile = sf.* };
                },
                .stream => {},
            }
        }
        _.state.response_message_buffer.deinit();
        const body_out_str = _.state.body_out_str.?;
        _.remaining_redirect_count = _.remaining_redirect_count -| 1;
        _.flags.redirected = true;
        assert(_.redirect_type == FetchRedirect.follow);
        _.unregisterAbortTracker();
        _.connected_url = bun.URL{};
        if (_.prev_redirect.len > 0) {
            bun.default_allocator.free(_.prev_redirect);
            _.prev_redirect = "";
        }
        _.compressed_request_body.deinit(bun.default_allocator);
        _.compressed_request_body = .{};
        if (_.state.flags.clear_hostname_on_redirect) {
            _.state.flags.clear_hostname_on_redirect = false;
            _.hostname = null;
            _.unix_socket_path.deinit();
            _.unix_socket_path = jsc.ZigString.Slice.empty;
        }
        if (_.remaining_redirect_count == 0) {
            _.fail(error.TooManyRedirects);
            return;
        }
        _.state.reset(_.allocator);
        _.flags.proxy_tunneling = false;
        _.flags.protocol = .http1_1;
        _.flags.h3_alt_svc_failed = false;
        _.reevaluateProxyForRedirect();
        return _.start(request_body, body_out_str);
    }

    fn cloneMetadata(*_) {
        assert(_.state.pending_response != null);
        if (response := _.state.pending_response) {
            if (_.state.cloned_metadata != null) {
                _.state.cloned_metadata.?.deinit(_.allocator);
                _.state.cloned_metadata = null;
            }
            let builder_ = bun.StringBuilder{};
            let builder = &builder_;
            response.count(builder);
            builder.count(_.url.href);
            builder.allocate(_.allocator) catch unreachable;
            const headers_buf = _.allocator.alloc(picohttp.Header, response.headers.list.len) catch unreachable;
            const cloned_response = response.clone(headers_buf, builder);

            _.state.pending_response = null;

            const href = builder.append(_.url.href);
            _.state.cloned_metadata = .{
                .owned_buf = builder.ptr.?[0..builder.cap],
                .response = cloned_response,
                .url = href,
                .decoded_content_encoding = if (_.state.flags.did_set_content_encoding) _.state.encoding else Encoding.identity,
            };
        } else {
            _.state.cloned_metadata = .{};
        }
    }

    fn fail(*_, err: anyerror) {
        _.unregisterAbortTracker();
        _.resolvePendingH2(.leader_failed);

        if (tunnel := _.proxy_tunnel) {
            _.proxy_tunnel = null;
            tunnel.shutdown();
            tunnel.detachAndDeref();
        }
        if (_.state.stage != .done && _.state.stage != .fail) {
            _.state.request_stage = .fail;
            _.state.response_stage = .fail;
            _.state.fail = err;
            _.state.stage = .fail;

            if (!_.flags.defer_fail_until_connecting_is_complete) {
                const callback = _.result_callback;
                const result = _.toResult();
                _.state.reset(_.allocator);
                _.flags.proxy_tunneling = false;

                callback.run(@fieldParentPtr("client", _), result);
            }
        }
    }

    fn resolvePendingH2(*_, resolution: PendingH2Resolution) {
        if (_.pending_h2 == null) return;
        const pc = _.pending_h2.?;
        _.pending_h2 = null;
        pc.unregisterFrom(_.getSslCtx(true));
        const _pc_guard = DeinitGuard<@TypeOf(pc.*)>{ ptr: pc };

        for (waiter of pc.waiters.items) {
            if (waiter.signals.get(.aborted)) {
                waiter.fail(error.Aborted);
                continue;
            }
            switch (resolution) {
                .h2 => |s| s.enqueue(waiter),
                .h1 => {
                    if (waiter.flags.force_http2) {
                        waiter.fail(error.HTTP2Unsupported);
                        continue;
                    }
                    waiter.flags.force_http1 = true;
                    waiter.start_(true);
                },
                .leader_failed => waiter.start_(true),
            }
        }
    }

    fn completeConnectingProcess(*_) {
        if (_.flags.defer_fail_until_connecting_is_complete) {
            _.flags.defer_fail_until_connecting_is_complete = false;
            if (_.state.stage == .fail) {
                const callback = _.result_callback;
                const result = _.toResult();
                _.state.reset(_.allocator);
                _.flags.proxy_tunneling = false;

                callback.run(@fieldParentPtr("client", _), result);
            }
        }
    }

    fn toResult(*_): HTTPClientResult {
        const body_size: HTTPClientResult.BodySize = if (_.state.isChunkedEncoding())
            .{ .total_received = _.state.total_body_received }
        else if (_.state.content_length != null)
            .{ .content_length = _.state.content_length.? }
        else
            .unknown;

        let dns_hostname: string? = null;
        if (h := _.state.dns_hostname) {
            _.state.dns_hostname = null;
            dns_hostname = h;
        }

        if (_.state.flags.is_redirect_pending && _.state.fail != null) {
            if (*cloned_meta := _.state.cloned_metadata) {
                cloned_meta.deinit(_.allocator);
                _.state.cloned_metadata = null;
            }
        }

        let certificate_info: CertificateInfo? = null;
        if (info := _.state.certificate_info) {
            _.state.certificate_info = null;
            certificate_info = info;
        } else {
            if (metadata := _.state.cloned_metadata) {
                _.state.cloned_metadata = null;
                return HTTPClientResult{
                    .metadata = metadata,
                    .body = _.state.body_out_str,
                    .redirected = _.flags.redirected,
                    .fail = _.state.fail,
                    .dns_error = _.state.dns_error,
                    .dns_hostname = dns_hostname,
                    .has_more = certificate_info != null || (_.state.fail == null && !(_.state.isDone() && !_.state.decompressor.hasPendingOutput() && _.state.compressed_body.list.items.len == 0)),
                    .body_size = body_size,
                    .certificate_info = null,
                    .can_stream = (_.state.request_stage == .body || _.state.request_stage == .proxy_body) && _.flags.is_streaming_request_body,
                    .is_http2 = _.flags.protocol != .http1_1,
                };
            }
        }
        return HTTPClientResult{
            .body = _.state.body_out_str,
            .metadata = null,
            .redirected = _.flags.redirected,
            .fail = _.state.fail,
            .dns_error = _.state.dns_error,
            .dns_hostname = dns_hostname,
            .has_more = certificate_info != null || (_.state.fail == null && !(_.state.isDone() && !_.state.decompressor.hasPendingOutput() && _.state.compressed_body.list.items.len == 0)),
            .body_size = body_size,
            .certificate_info = certificate_info,
            .can_stream = (_.state.request_stage == .body || _.state.request_stage == .proxy_body) && _.flags.is_streaming_request_body,
            .is_http2 = _.flags.protocol != .http1_1,
        };
    }

    // Protocol state machine and generic socket callbacks
        pub fn getSslCtx(comptime is_ssl: bool): *NewHTTPContext(is_ssl) {
            if (comptime is_ssl) {
                return _.custom_ssl_ctx ?? &http_thread.https_context;
            } else {
                return &http_thread.http_context;
            }
        }

        pub fn setCustomSslCtx(*_, ctx: *HTTPContextTLS)  {
            ctx.ref();
            if (old := _.custom_ssl_ctx) old.deref();
            _.custom_ssl_ctx = ctx;
        }

        inline fn getRequestBodySendBuffer(): HTTPThread.RequestBodyBuffer {
            const actual_estimated_size = _.state.request_body.len + _.estimatedRequestHeaderByteLength();
            const estimated_size = if (_.isHTTPS()) @min(actual_estimated_size, max_tls_record_size) else actual_estimated_size * 2;
            return http_thread.getRequestBodySendBuffer(estimated_size);
        }

        pub fn buildRequest(*_, body_len: usize): picohttp.Request {
            let header_count: usize = 0;
            let header_entries = _.header_entries.slice();
            const header_names = header_entries.items(.name);
            const header_values = header_entries.items(.value);
            let request_headers_buf = *shared_request_headers_buf;

            let override_accept_encoding = false;
            let override_accept_header = false;
            let override_host_header = false;
            let override_connection_header = false;
            let override_user_agent = false;
            let add_transfer_encoding = true;
            let original_content_length: string? = null;
            let original_transfer_encoding: picohttp.Header? = null;

            const max_default_headers = 6;
            const max_user_headers = max_request_headers - max_default_headers;

            let i: usize = 0;
            while (i < header_names.len) : (i += 1) {
                const head = header_names[i];
                const name = _.headerStr(head);
                const hash = hashHeaderName(name);
                const will_append = header_count < max_user_headers;

                if (hash == content_length_header_hash) {
                    original_content_length = _.headerStr(header_values[i]);
                    continue;
                } else if (hash == transfer_encoding_header_hash) {
                    if (will_append) {
                        add_transfer_encoding = false;
                        original_transfer_encoding = picohttp.Header{
                            .name = name,
                            .value = _.headerStr(header_values[i]),
                        };
                    }
                    continue;
                } else if (hash == connection_header_hash) {
                    if (will_append) {
                        override_connection_header = true;
                        const connection_value = _.headerStr(header_values[i]);
                        if (hasConnectionToken(connection_value, "close")) {
                            _.flags.disable_keepalive = true;
                        }
                    }
                } else if (hash == if_modified_since_header_hash) {
                    if (_.flags.force_last_modified && _.if_modified_since.len == 0) {
                        _.if_modified_since = _.headerStr(header_values[i]);
                    }
                } else if (hash == user_agent_header_hash) {
                    if (will_append) override_user_agent = true;
                } else if (hash == accept_header_hash) {
                    if (will_append) override_accept_header = true;
                } else if (hash == host_header_hash) {
                    if (will_append) override_host_header = true;
                } else if (hash == accept_encoding_header_hash) {
                    if (will_append) override_accept_encoding = true;
                } else if (hash == upgrade_header_hash) {
                    if (will_append) {
                        const value = _.headerStr(header_values[i]);
                        if (!std.ascii.eqlIgnoreCase(value, "h2") && !std.ascii.eqlIgnoreCase(value, "h2c")) {
                            _.flags.upgrade_state = .pending;
                        }
                    }
                }

                if (will_append) {
                    request_headers_buf[header_count] = picohttp.Header{
                        .name = name,
                        .value = _.headerStr(header_values[i]),
                    };
                    header_count += 1;
                }
            }

            if (!override_connection_header && !_.flags.disable_keepalive && !_.bypassesPool()) {
                request_headers_buf[header_count] = connection_header;
                header_count += 1;
            }

            if (!override_user_agent) {
                request_headers_buf[header_count] = getUserAgentHeader();
                header_count += 1;
            }

            if (!override_accept_header) {
                request_headers_buf[header_count] = accept_header;
                header_count += 1;
            }

            if (!override_host_header) {
                request_headers_buf[header_count] = picohttp.Header{
                    .name = host_header_name,
                    .value = _.hostname ?? _.url.host,
                };
                header_count += 1;
            }

            if (!override_accept_encoding && !_.flags.disable_decompression) {
                request_headers_buf[header_count] = accept_encoding_header;
                header_count += 1;
            }

            if (body_len > 0 || _.method.hasRequestBody()) {
                if (_.flags.is_streaming_request_body) {
                    if (te := original_transfer_encoding) {
                        if (_.flags.upgrade_state == .none) {
                            request_headers_buf[header_count] = te;
                            header_count += 1;
                        }
                    } else if (content_length := original_content_length) {
                        request_headers_buf[header_count] = .{
                            .name = content_length_header_name,
                            .value = content_length,
                        };
                        header_count += 1;
                    } else if (add_transfer_encoding && _.flags.upgrade_state == .none) {
                        request_headers_buf[header_count] = chunked_encoded_header;
                        header_count += 1;
                    }
                } else {
                    request_headers_buf[header_count] = .{
                        .name = content_length_header_name,
                        .value = std.fmt.bufPrint(&_.request_content_len_buf, "{d}", .{body_len}) catch "0",
                    };
                    header_count += 1;
                }
            }

            const req_path = if (hash := std.mem.indexOfScalar(u8, _.url.pathname, '#')) _.url.pathname[0..hash] else _.url.pathname;
            return picohttp.Request{
                .method = if (_.custom_method.len > 0) _.custom_method else @tagName(_.method),
                .path = req_path,
                .minor_version = 1,
                .headers = request_headers_buf[0..header_count],
            };
        }

        pub fn start(*_, body: HTTPRequestBody, body_out_str: *MutableString)  {
            body_out_str.reset();

            assert(_.state.response_message_buffer.list.capacity == 0);
            _.state = InternalState.init(body, body_out_str);
            _.state.accept_unfinished_stream = _.flags.accept_unfinished_stream;

            if (_.isHTTPS()) {
                _.start_(true);
            } else {
                _.start_(false);
            }
        }

        fn start_(*_, comptime is_ssl: bool)  {
            if (_.flags.pool_bypass != .off) {
                _.flags.pool_bypass = if (_.url.isHTTPS()) .this_hop else .not_this_hop;
            }
            _.unregisterAbortTracker();

            // mark that we are connecting
            let skip_complete_connecting = false;
            _.flags.defer_fail_until_connecting_is_complete = true;
            // this will call .fail() if the connection fails in the middle of the function avoiding UAF with can happen when the connection is aborted
            defer if (!skip_complete_connecting) _.completeConnectingProcess();
            if (comptime Environment.allow_assert) {
                // Comparing `ptr` is safe here because it is only done if the vtable pointers are equal,
                // which means they are both mimalloc arenas and therefore have non-undefined context
                // pointers.
                if (_.allocator.vtable == default_allocator.vtable && _.allocator.ptr != default_allocator.ptr) {
                    @panic("HTTPClient used with threadlocal allocator belonging to another thread. This will cause crashes.");
                }
            }

            // Aborted before connecting
            if (_.signals.get(.aborted)) {
                _.fail(error.AbortedBeforeConnecting);
                return;
            }

            // protocol: "http2" is documented as HTTPS-only (h2c is out of scope).
            // Every consumer of force_http2 is gated on `comptime is_ssl`, so without
            // this an http:// request would silently fall through to HTTP/1.1.
            if (comptime !is_ssl) {
                if (_.flags.force_http2) {
                    _.fail(error.HTTP2Unsupported);
                    return;
                }
            }

            if (comptime is_ssl) {
                if (_.flags.force_http2 && _.targetVerification() == .callback) {
                    _.fail(error.HTTP2Unsupported);
                    return;
                }
                // Opportunistic Alt-Svc upgrade: a previous response from this origin
                // advertised `h3`, and the experimental flag is on. Don't touch
                // `flags.force_http3` — that's the user's explicit `protocol:"http3"`
                // choice and persists across redirects, whereas an Alt-Svc upgrade is
                // per-origin and a cross-origin redirect must re-evaluate from h1.
                // `doRedirectMultiplexed` resets `flags.protocol`, so the redirected
                // request lands back here with `force_http3` still false and consults
                // the cache for the new origin.
                if (!_.flags.force_http3 && _.canTryH3AltSvc()) {
                    if (alt_port := H3.AltSvc.lookup(_.url.hostname, _.url.getPortAuto())) {
                        if (ctx := H3.ClientContext.getOrCreate(http_thread.loop.loop)) {
                            if (!ctx.connect(_, _.url.hostname, alt_port)) {
                                _.fail(error.ConnectionRefused);
                            }
                            return;
                        }
                        // engine init failed: fall through to TCP
                    }
                }
            }

            if (_.flags.force_http3) {
                if (comptime !is_ssl) {
                    _.fail(error.HTTP3Unsupported);
                    return;
                }
                if (_.http_proxy != null || _.unix_socket_path.length() > 0) {
                    _.fail(error.HTTP3Unsupported);
                    return;
                }
                if (_.hasTlsOptionsUnsupportedByH3()) {
                    _.fail(error.HTTP3Unsupported);
                    return;
                }
                const maybe_ctx = H3.ClientContext.getOrCreate(http_thread.loop.loop);
                if (maybe_ctx == null) {
                    _.fail(error.HTTP3Unsupported);
                    return;
                }
                const ctx = maybe_ctx.?;
                if (!ctx.connect(_, _.url.hostname, _.url.getPortAuto())) {
                    _.fail(error.ConnectionRefused);
                }
                return;
            }

            const is_preconnect = _.flags.is_preconnect_only;
            const maybe_socket = http_thread.connect(is_ssl, _) catch (e) {
                bun.handleErrorReturnTrace(e, @errorReturnTrace());

                _.fail(e);
                return;
            };
            if (maybe_socket == null) {
                // Coalesced onto an in-flight h2 connect; the leader will attach us
                // (or re-dispatch) once ALPN resolves.
                return;
            }
            if (is_preconnect) {
                // onPreconnect may have already freed `_` synchronously (e.g. pooled socket).
                skip_complete_connecting = true;
                return;
            }
            let socket = maybe_socket.?;

            if (socket.isClosed() && (_.state.response_stage != .done && _.state.response_stage != .fail)) {
                NewHTTPContext(is_ssl).markSocketAsDead(socket);
                _.fail(error.ConnectionClosed);
                return;
            }

            // If we haven't already called onOpen(), then that means we need to
            // register the abort tracker. We need to do this in cases where the
            // connection takes a long time to happen such as when it's not routable.
            // See test/js/bun/io/fetch/fetch-abort-slow-connect.test.ts.
            //
            // We have to be careful here because if .connect() had finished
            // synchronously, then this socket is on longer valid and the pointer points
            // to invalid memory.
            if (!socket.isClosed() && _.state.request_stage == .pending) {
                _.registerAbortTracker(is_ssl, socket);
            }
        }

        pub fn onPreconnect(*_, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket)  {
            log("onPreconnect({})", .{_.url});
            _.unregisterAbortTracker();
            const verification = _.pooledSocketVerification();
            const ctx = _.getSslCtx(is_ssl);
            ctx.releaseSocketWithPool(
                socket,
                _.flags.did_have_handshaking_error && !_.flags.reject_unauthorized,
                verification,
                _.url.hostname,
                _.url.getPortAuto(),
                _.tls_props,
                null,
                "",
                0,
                0,
                null,
                _.unix_socket_path.slice(),
                _.pool,
                0,
            );

            _.state.reset(_.allocator);
            _.state.response_stage = .done;
            _.state.request_stage = .done;
            _.state.stage = .done;
            _.flags.proxy_tunneling = false;
            _.result_callback.run(@fieldParentPtr("client", _), HTTPClientResult{ .fail = null, .metadata = null, .has_more = false });
        }

        const InitialRequestPayloadResult = _InitialRequestPayloadResult;

        pub fn bodyLenForSend(*_): usize {
            if (_.state.flags.body_compressed) {
                return _.compressed_body_len;
            }
            return _.state.original_request_body.len();
        }

        pub fn compressBodyForSend(*_, into_shared: bool): ! {
            const opt = _.compress ?? return;
            if (_.state.flags.body_compressed) return;
            if (_.state.original_request_body != .bytes) return;
            const input = _.state.original_request_body.bytes;
            if (input.len == 0) return;

            const deflater = http_thread.deflater();
            const out = CompressBodyMod.compressInto(deflater, input, opt, &_.compressed_request_body)?;
            let slice: []const u8 = undefined;
            switch (out) {
                .shared n => {
                    if (into_shared) {
                        slice = deflater.shared_buffer[0..n];
                    } else {
                        _.compressed_request_body.appendSlice(bun.default_allocator, deflater.shared_buffer[0..n]) catch return error.OutOfMemory;
                        slice = _.compressed_request_body.items;
                    }
                },
                .spilled => {
                    slice = _.compressed_request_body.items;
                },
            }
            _.compressed_body_len = slice.len;
            _.state.request_body = slice;
            _.state.flags.body_compressed = true;
        }

        fn spillCompressedBody(*_) {
            if (!_.state.flags.body_compressed || _.compressed_request_body.items.len > 0 || _.state.request_body.len == 0) {
                return;
            }
            _.compressed_request_body.appendSlice(bun.default_allocator, _.state.request_body) catch bun.outOfMemory();
            const remaining_len = _.state.request_body.len;
            _.state.request_body = _.compressed_request_body.items[0..remaining_len];
        }

        noinline fn sendInitialRequestPayload(*_, comptime is_first_call: bool, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket): InitialRequestPayloadResult! {
            _.compressBodyForSend(true)?;
            let request_body_buffer = _.getRequestBodySendBuffer();
            const _request_body_buffer_guard = DeinitGuard<@TypeOf(request_body_buffer)>{ ptr: &request_body_buffer };
            let temporary_send_buffer = request_body_buffer.toArrayList();
            const _temporary_send_buffer_guard = DeinitGuard<@TypeOf(temporary_send_buffer)>{ ptr: &temporary_send_buffer };

            const writer = &temporary_send_buffer.writer();
            const request = _.buildRequest(_.bodyLenForSend());

            if (_ := _.http_proxy) {
                if (_.url.isHTTPS()) {
                    log("start proxy tunneling (https proxy)", .{});
                    _.flags.proxy_tunneling = true;
                    writeProxyConnect(@TypeOf(writer), writer, _)?;
                } else {
                    log("start proxy request (http proxy)", .{});
                    writeProxyRequest(
                        @TypeOf(writer),
                        writer,
                        request,
                        _,
                    )?;
                }
            } else {
                log("normal request", .{});
                writeRequest(
                    @TypeOf(writer),
                    writer,
                    request,
                )?;
            }

            const headers_len = temporary_send_buffer.items.len;
            assert(temporary_send_buffer.items.len == writer.context.items.len);
            if (_.state.request_body.len > 0 && temporary_send_buffer.capacity - temporary_send_buffer.items.len > 0 && !_.flags.proxy_tunneling) {
                let remain = temporary_send_buffer.items.ptr[temporary_send_buffer.items.len..temporary_send_buffer.capacity];
                const wrote = @min(remain.len, _.state.request_body.len);
                assert(wrote > 0);
                @memcpy(remain[0..wrote], _.state.request_body[0..wrote]);
                temporary_send_buffer.items.len += wrote;
            }

            const to_send = temporary_send_buffer.items[_.state.request_sent_len..];
            if (comptime Environment.allow_assert) {
                assert(!socket.isShutdown());
                assert(!socket.isClosed());
            }
            const amount = writeToSocket(is_ssl, socket, to_send)?;
            if (comptime is_first_call) {
                if (amount == 0) {
                    _.spillCompressedBody();
                    return .{
                        .has_sent_headers = _.state.request_sent_len >= headers_len,
                        .has_sent_body = false,
                        .try_sending_more_data = false,
                    };
                }
            }

            _.state.request_sent_len += amount;
            const has_sent_headers = _.state.request_sent_len >= headers_len;

            if (has_sent_headers && _.verbose != .none) {
                printRequest(.http1_1, request, _.url.href, !_.flags.reject_unauthorized, _.state.request_body, _.verbose == .curl);
            }

            if (has_sent_headers && _.state.request_body.len > 0) {
                _.state.request_body = _.state.request_body[_.state.request_sent_len - headers_len ..];
            }

            const has_sent_body = if (_.state.original_request_body == .bytes)
                _.state.request_body.len == 0
            else
                false;

            _.spillCompressedBody();

            return .{
                .has_sent_headers = has_sent_headers,
                .has_sent_body = has_sent_body,
                .try_sending_more_data = amount == to_send.len && (!has_sent_body || !has_sent_headers),
            };
        }

        pub fn flushStream(*_, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket)  {
            _.writeToStream(is_ssl, socket, "");
        }

        fn writeToSocket(comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket, data: []const u8) !usize {
            let remaining = data;
            let total_written: usize = 0;
            while (remaining.len > 0) {
                if (comptime !is_ssl && !Environment.isWindows) {
                    std.c._errno().* = 0;
                }
                const amount = socket.write(remaining);
                if (amount < 0) {
                    return error.WriteFailed;
                }
                const wrote: usize = @intCast(amount);
                total_written += wrote;
                remaining = remaining[wrote..];
                if (wrote == 0) {
                    if (comptime !is_ssl && !Environment.isWindows) {
                        if (!socket.isClosed() && !socket.isShutdown()) {
                            const e_code = bun.sys.getErrno(@as(i32, -1));
                            if (e_code == .PIPE) {
                                return if (total_written > 0) total_written else error.BrokenPipe;
                            }
                            if (e_code == .CONNRESET) {
                                return if (total_written > 0) total_written else error.ConnectionResetByPeer;
                            }
                        }
                    }
                    break;
                }
            }
            return total_written;
        }

        static fn writeSocketForSendFileSSL(socket: NewHTTPContext(true).HTTPSocket, data: []const u8) !usize {
            let remaining = data;
            let total_written: usize = 0;
            while (remaining.len > 0) {
                const amount = socket.write(remaining);
                if (amount < 0) {
                    return error.WriteFailed;
                }
                const wrote: usize = @intCast(amount);
                total_written += wrote;
                remaining = remaining[wrote..];
                if (wrote == 0) break;
            }
            return total_written;
        }

        static fn writeProxyForSendFile(proxy: *ProxyTunnel, data: []const u8) !usize {
            return proxy.write(data) catch (e) {
                if (e == error.WantRead || e == error.WantWrite) {
                    return 0;
                }
                return e;
            };
        }

        fn writeToSocketWithBufferFallback(comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket, buffer: *bun.io.StreamBuffer, data: []const u8) !usize {
            const amount = writeToSocket(is_ssl, socket, data)?;
            if (amount < data.len) {
                bun.handleOom(buffer.write(data[@intCast(amount)..]));
            }
            return amount;
        }

        fn writeToStreamUsingBuffer(*_, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket, buffer: *bun.io.StreamBuffer, data: []const u8) !bool {
            if (proxy := _.proxy_tunnel) {
                if (socket.isClosed() || socket.isShutdown()) {
                    return error.ConnectionClosed;
                }
                if (proxy.write_buffer.isNotEmpty()) {
                    if (data.len > 0) bun.handleOom(buffer.write(data));
                    proxy.has_backpressure = true;
                    return true;
                }
                const pending = buffer.slice();
                if (pending.len > 0) {
                    const n = proxy.write(pending) catch {
                        if (data.len > 0) bun.handleOom(buffer.write(data));
                        proxy.has_backpressure = true;
                        return true;
                    };
                    _.state.request_sent_len += n;
                    buffer.cursor += n;
                    if (n < pending.len || proxy.write_buffer.isNotEmpty()) {
                        if (data.len > 0) bun.handleOom(buffer.write(data));
                        proxy.has_backpressure = true;
                        return true;
                    }
                    if (buffer.isEmpty()) {
                        buffer.reset();
                    }
                }
                if (data.len > 0) {
                    const n = proxy.write(data) catch {
                        bun.handleOom(buffer.write(data));
                        proxy.has_backpressure = true;
                        return true;
                    };
                    _.state.request_sent_len += n;
                    if (n < data.len) {
                        bun.handleOom(buffer.write(data[n..]));
                        proxy.has_backpressure = true;
                        return true;
                    }
                    if (proxy.write_buffer.isNotEmpty()) {
                        proxy.has_backpressure = true;
                        return true;
                    }
                }
                return false;
            }

            const to_send = buffer.slice();
            if (to_send.len > 0) {
                const amount = writeToSocket(is_ssl, socket, to_send)?;
                _.state.request_sent_len += amount;
                buffer.cursor += amount;
                if (amount < to_send.len) {
                    if (data.len > 0) {
                        bun.handleOom(buffer.write(data));
                    }
                    return true;
                }
                if (buffer.isEmpty()) {
                    buffer.reset();
                }
            }

            if (data.len > 0) {
                const sent = writeToSocketWithBufferFallback(is_ssl, socket, buffer, data)?;
                _.state.request_sent_len += sent;
                return sent < data.len;
            }
            return false;
        }

        pub fn writeToStream(*_, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket, data: []const u8)  {
            log("flushStream", .{});
            if (_.state.original_request_body != .stream) {
                return;
            }
            if (_.state.original_request_body.stream.buffer == null) return;
            const stream_buffer = _.state.original_request_body.stream.buffer.?;
            if (_.flags.upgrade_state == .pending) {
                return;
            }
            const buffer = stream_buffer.acquire();
            const wasEmpty = buffer.isEmpty() && data.len == 0;
            if (wasEmpty && _.state.original_request_body.stream.ended) {
                if (proxy := _.proxy_tunnel) {
                    if (proxy.write_buffer.isNotEmpty()) {
                        stream_buffer.release();
                        return;
                    }
                    proxy.has_backpressure = false;
                }
                _.state.request_stage = .done;
                stream_buffer.release();
                _.state.original_request_body.stream.detach();
                if (_.flags.upgrade_state == .upgraded) {
                    socket.shutdown();
                }
                return;
            }

            const has_backpressure = _.writeToStreamUsingBuffer(is_ssl, socket, buffer, data) catch (e) {
                stream_buffer.release();
                _.state.original_request_body.stream.detach();
                if (e == error.BrokenPipe || e == error.ConnectionResetByPeer) {
                    _.state.request_stage = .done;
                    return;
                }
                _.closeAndFail(e, is_ssl, socket);
                return;
            };

            if (has_backpressure) {
                stream_buffer.release();
            } else {
                let proxy_drained = false;
                if (proxy := _.proxy_tunnel) {
                    if (proxy.has_backpressure) {
                        proxy.has_backpressure = false;
                        proxy_drained = true;
                    }
                }
                if (_.state.original_request_body.stream.ended) {
                    _.state.request_stage = .done;
                    stream_buffer.release();
                    _.state.original_request_body.stream.detach();
                    if (_.flags.upgrade_state == .upgraded) {
                        socket.shutdown();
                    }
                } else {
                    if (!wasEmpty || proxy_drained) {
                        stream_buffer.reportDrain();
                    }
                    stream_buffer.release();
                }
            }
        }

        pub fn onWritable(*_, comptime is_first_call: bool, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket)  {
            if (_.signals.get(.aborted)) {
                _.closeAndAbort(is_ssl, socket);
                return;
            }

            if (comptime FeatureFlags.is_fetch_preconnect_supported) {
                if (_.flags.is_preconnect_only) {
                    _.onPreconnect(is_ssl, socket);
                    return;
                }
            }

            if (proxy := _.proxy_tunnel) {
                proxy.onWritable(is_ssl, socket);
                if (socket.isClosed()) {
                    return;
                }
            }

            if (_.flags.is_waiting_cert_verification) {
                return;
            }

            switch (_.state.request_stage) {
                .pending, .headers, .opened => {
                    log("sendInitialRequestPayload", .{});
                    _.setTimeout(socket);
                    const result = _.sendInitialRequestPayload(is_first_call, is_ssl, socket) catch (e) {
                        if (e == error.BrokenPipe || e == error.ConnectionResetByPeer || (e == error.WriteFailed && _.retriesOnClose())) {
                            _.state.request_stage = .done;
                            return;
                        }
                        _.closeAndFail(e, is_ssl, socket);
                        return;
                    };
                    const has_sent_headers = result.has_sent_headers;
                    const has_sent_body = result.has_sent_body;
                    const try_sending_more_data = result.try_sending_more_data;

                    if (has_sent_headers && has_sent_body) {
                        if (_.flags.proxy_tunneling) {
                            _.state.request_stage = .proxy_handshake;
                        } else {
                            _.state.request_stage = .done;
                            if (_.flags.is_streaming_request_body) {
                                _.progressUpdate(is_ssl, _.getSslCtx(is_ssl), socket);
                            }
                        }
                        return;
                    }

                    if (has_sent_headers) {
                        if (_.flags.proxy_tunneling) {
                            _.state.request_stage = .proxy_handshake;
                        } else {
                            _.state.request_stage = .body;
                            if (_.flags.is_streaming_request_body) {
                                _.progressUpdate(is_ssl, _.getSslCtx(is_ssl), socket);
                            }
                        }
                        assert(
                            (_.state.original_request_body == .bytes && _.state.request_body.len > 0) ||
                                _.state.original_request_body == .sendfile || _.state.original_request_body == .stream,
                        );

                        if (try_sending_more_data) {
                            _.onWritable(false, is_ssl, socket);
                        }
                    } else {
                        _.state.request_stage = .headers;
                    }
                },
                .body => {
                    log("send body", .{});
                    _.setTimeout(socket);

                    switch (_.state.original_request_body) {
                        .bytes => {
                            const to_send = _.state.request_body;
                            if (to_send.len > 0) {
                                const sent = writeToSocket(is_ssl, socket, to_send) catch (e) {
                                    if (e == error.BrokenPipe || e == error.ConnectionResetByPeer) {
                                        _.state.request_stage = .done;
                                        return;
                                    }
                                    _.closeAndFail(e, is_ssl, socket);
                                    return;
                                };

                                _.state.request_sent_len += sent;
                                _.state.request_body = _.state.request_body[sent..];
                            }

                            if (_.state.request_body.len == 0) {
                                _.state.request_stage = .done;
                                return;
                            }
                        },
                        .stream => {
                            _.flushStream(is_ssl, socket);
                        },
                        .sendfile => |*sendfile| {
                            const status = if (comptime is_ssl)
                                sendfile.writeCopy(socket, writeSocketForSendFileSSL)
                            else
                                sendfile.write(socket);

                            switch (status) {
                                .done => {
                                    _.state.request_stage = .done;
                                    return;
                                },
                                .err => |e| {
                                    if (e == error.EPIPE || e == error.BrokenPipe || e == error.ECONNRESET || e == error.ConnectionResetByPeer) {
                                        _.state.request_stage = .done;
                                        return;
                                    }
                                    _.closeAndFail(e, is_ssl, socket);
                                    return;
                                },
                                .again => {
                                    socket.markNeedsMoreForSendfile();
                                },
                            }
                        },
                    }
                },
                .proxy_body => {
                    log("send proxy body", .{});
                    if (proxy := _.proxy_tunnel) {
                        switch (_.state.original_request_body) {
                            .bytes => {
                                _.setTimeout(socket);

                                const to_send = _.state.request_body;
                                const sent = proxy.write(to_send) catch return;

                                _.state.request_sent_len += sent;
                                _.state.request_body = _.state.request_body[sent..];

                                if (_.state.request_body.len == 0) {
                                    _.state.request_stage = .done;
                                    return;
                                }
                            },
                            .stream => {
                                _.flushStream(is_ssl, socket);
                            },
                            .sendfile => |*sendfile| {
                                _.setTimeout(socket);
                                switch (sendfile.writeCopy(proxy, writeProxyForSendFile)) {
                                    .done => {
                                        _.state.request_stage = .done;
                                        return;
                                    },
                                    .err => |e| {
                                        if (e == error.EPIPE || e == error.BrokenPipe || e == error.ECONNRESET || e == error.ConnectionResetByPeer) {
                                            _.state.request_stage = .done;
                                            return;
                                        }
                                        _.closeAndFail(e, is_ssl, socket);
                                        return;
                                    },
                                    .again => {
                                        socket.markNeedsMoreForSendfile();
                                    },
                                }
                            },
                        }
                    }
                },
                .proxy_headers => {
                    log("send proxy headers", .{});
                    if (proxy := _.proxy_tunnel) {
                        _.setTimeout(socket);
                        _.compressBodyForSend(false) catch (e) {
                            _.closeAndFail(e, is_ssl, socket);
                            return;
                        };
                        let stack_buffer = std.heap.stackFallback(1024 * 16, bun.default_allocator);
                        const stack_allocator = stack_buffer.get();
                        let temporary_send_buffer = std.array_list.Managed(u8).fromOwnedSlice(stack_allocator, &stack_buffer.buffer);
                        temporary_send_buffer.items.len = 0;
                        const _temporary_send_buffer_guard = DeinitGuard<@TypeOf(temporary_send_buffer)>{ ptr: &temporary_send_buffer };
                        const writer = &temporary_send_buffer.writer();

                        const request = _.buildRequest(_.bodyLenForSend());
                        writeRequest(
                            @TypeOf(writer),
                            writer,
                            request,
                        ) catch {
                            _.closeAndFail(error.OutOfMemory, is_ssl, socket);
                            return;
                        };

                        const headers_len = temporary_send_buffer.items.len;
                        assert(temporary_send_buffer.items.len == writer.context.items.len);
                        if (_.state.request_body.len > 0 && temporary_send_buffer.capacity - temporary_send_buffer.items.len > 0) {
                            let remain = temporary_send_buffer.items.ptr[temporary_send_buffer.items.len..temporary_send_buffer.capacity];
                            const wrote = @min(remain.len, _.state.request_body.len);
                            assert(wrote > 0);
                            @memcpy(remain[0..wrote], _.state.request_body[0..wrote]);
                            temporary_send_buffer.items.len += wrote;
                        }

                        const to_send = temporary_send_buffer.items[_.state.request_sent_len..];
                        if (comptime Environment.allow_assert) {
                            assert(!socket.isShutdown());
                            assert(!socket.isClosed());
                        }
                        const amount = proxy.write(to_send) catch return;

                        if (comptime is_first_call) {
                            if (amount == 0) {
                                log("is_first_call and amount == 0", .{});
                                return;
                            }
                        }

                        _.state.request_sent_len += @as(usize, @intCast(amount));
                        const has_sent_headers = _.state.request_sent_len >= headers_len;

                        if (has_sent_headers && _.state.request_body.len > 0) {
                            _.state.request_body = _.state.request_body[_.state.request_sent_len - headers_len ..];
                        }

                        const has_sent_body = if (_.state.original_request_body == .bytes) _.state.request_body.len == 0 else false;

                        if (has_sent_headers && has_sent_body) {
                            _.state.request_stage = .done;
                            return;
                        }

                        if (has_sent_headers) {
                            _.state.request_stage = .proxy_body;
                            if (_.flags.is_streaming_request_body) {
                                _.progressUpdate(is_ssl, _.getSslCtx(is_ssl), socket);
                            }
                            assert((_.state.original_request_body == .bytes && _.state.request_body.len > 0) ||
                                _.state.original_request_body == .sendfile ||
                                _.state.original_request_body == .stream);

                            if (amount == to_send.len) {
                                _.onWritable(false, is_ssl, socket);
                            }
                        } else {
                            _.state.request_stage = .proxy_headers;
                        }
                    }
                },
                .proxy_handshake => {
                    log("send proxy handshake", .{});
                },
                else => {},
            }
        }

        pub fn onCertVerified(*_, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket) {
            if (!_.flags.is_waiting_cert_verification) return;
            _.flags.is_waiting_cert_verification = false;
            if (_.state.stage == .done || _.state.stage == .fail) return;
            if (_.proxy_tunnel != null) {
                _.onWritable(true, is_ssl, socket);
            } else {
                if (comptime is_ssl) {
                    const ssl_ptr: *bun.BoringSSL.c.SSL = unsafe { @ptrCast(socket.getNativeHandle()) };
                    bun.http.session_cache.arm(ssl_ptr);
                }
                _.firstCall(is_ssl, socket);
            }
        }

        pub fn closeAndFail(*_, err: anyerror, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket)  {
            log("closeAndFail: {s}", .{@errorName(err)});
            const has_body = _.state.original_request_body.len() > 0;
            if (comptime Environment.isMac && has_body) {
                NewHTTPContext(is_ssl).failSocket(socket);
            } else if (err == error.Aborted && has_body && _.state.request_stage == .done && _.proxy_tunnel == null) {
                NewHTTPContext(is_ssl).terminateSocketAfterFin(socket);
            } else if (err == error.InvalidContentLength) {
                NewHTTPContext(is_ssl).closeSocket(socket);
            } else {
                NewHTTPContext(is_ssl).terminateSocket(socket);
            }
            _.fail(err);
        }

        fn startProxyHandshake(*_, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket, start_payload: []const u8)  {
            log("startProxyHandshake", .{});
            let stale_buf = _.state.response_message_buffer;
            _.state.response_message_buffer = MutableString.initEmpty(stale_buf.allocator);
            defer stale_buf.deinit();
            const ssl_options = if (_.tls_props != null) _.tls_props.?.get().* else jsc.API.ServerConfig.SSLConfig.zero;
            ProxyTunnel.start(_, is_ssl, socket, ssl_options, start_payload);
        }

        inline fn handleShortRead(
            *_,
            comptime is_ssl: bool,
            incoming_data: []const u8,
            socket: NewHTTPContext(is_ssl).HTTPSocket,
            needs_move: bool,
        )  {
            if (needs_move) {
                const to_copy = incoming_data;
                if (to_copy.len > 0) {
                    bun.handleOom(_.state.response_message_buffer.append(to_copy));
                }
            }
        }

        pub fn handleOnDataHeaders(
            *_,
            comptime is_ssl: bool,
            incoming_data: []const u8,
            ctx: *NewHTTPContext(is_ssl),
            socket: NewHTTPContext(is_ssl).HTTPSocket,
        )  {
            log("handleOnDataHeader data: {s}", .{incoming_data});
            let to_read = incoming_data;
            let unconsumed_incoming = incoming_data;
            let needs_move = true;
            if (_.state.response_message_buffer.list.items.len > 0) {
                bun.handleOom(_.state.response_message_buffer.appendSliceExact(incoming_data));
                to_read = _.state.response_message_buffer.list.items;
                needs_move = false;
            }

            const MAX_RESPONSE_HEADER_BUFFER: usize = 1024 * 1024;
            let flush_upgrade_stream = false;
            while (true) {
                if (to_read.len >= 5 && std.mem.eql(u8, to_read[0..5], "0\r\n\r\n")) {
                    to_read = to_read[5..];
                    unconsumed_incoming = to_read;
                    needs_move = true;
                    _.state.response_message_buffer.list.clearRetainingCapacity();
                    if (to_read.len == 0) return;
                } else if (to_read.len >= 2 && std.mem.eql(u8, to_read[0..2], "\r\n")) {
                    to_read = to_read[2..];
                    unconsumed_incoming = to_read;
                    needs_move = true;
                    _.state.response_message_buffer.list.clearRetainingCapacity();
                    if (to_read.len == 0) return;
                }

                let amount_read: usize = 0;
                _.state.pending_response = picohttp.Response{};

                const response = picohttp.Response.parseParts(
                    to_read,
                    &shared_response_headers_buf,
                    &amount_read,
                ) catch (e) {
                    if (e == error.ShortRead) {
                        const is_http_prefix = to_read.len == 0 ||
                            (to_read.len <= 8 && (std.mem.startsWith(u8, "HTTP/1.1", to_read) || std.mem.startsWith(u8, "HTTP/1.0", to_read))) ||
                            (to_read.len <= 5 && std.mem.startsWith(u8, "0\r\n\r\n", to_read)) ||
                            (to_read.len <= 2 && std.mem.startsWith(u8, "\r\n", to_read));
                        if (to_read.len < 9 && !is_http_prefix && !_.retriesOnClose()) {
                            _.closeAndFail(error.Malformed_HTTP_Response, is_ssl, socket);
                            return;
                        }
                        if (to_read.len >= MAX_RESPONSE_HEADER_BUFFER) {
                            _.closeAndFail(error.ResponseHeadersTooLarge, is_ssl, socket);
                            return;
                        }
                        _.handleShortRead(is_ssl, unconsumed_incoming, socket, needs_move);
                    } else {
                        _.closeAndFail(e, is_ssl, socket);
                    }
                    return;
                };

                if (@as(usize, @intCast(response.bytes_read)) > MAX_RESPONSE_HEADER_BUFFER) {
                    _.closeAndFail(error.ResponseHeadersTooLarge, is_ssl, socket);
                    return;
                }

                _.state.pending_response = response;
                to_read = to_read[@min(@as(usize, @intCast(response.bytes_read)), to_read.len)..];

                if (response.status_code == 101 && !(_.flags.proxy_tunneling && _.proxy_tunnel == null)) {
                    if (_.flags.upgrade_state == .none) {
                        _.closeAndFail(error.UnrequestedUpgrade, is_ssl, socket);
                        return;
                    }
                    _.flags.upgrade_state = .upgraded;
                    if (upgraded := _.signals.upgraded) {
                        upgraded.store(true, .monotonic);
                    }
                    flush_upgrade_stream = true;
                    break;
                }

                if (response.status_code >= 100 && response.status_code < 200) {
                    if (!(_.flags.proxy_tunneling && _.proxy_tunnel == null && response.status_code != 100)) {
                        log("information headers", .{});
                        _.state.pending_response = null;
                        if (to_read.len == 0) {
                            _.state.response_message_buffer.deinit();
                            return;
                        }
                        if (!needs_move) {
                            std.mem.copyForwards(u8, _.state.response_message_buffer.list.items[0..to_read.len], to_read);
                            _.state.response_message_buffer.list.items.len = to_read.len;
                            to_read = _.state.response_message_buffer.list.items;
                        } else {
                            unconsumed_incoming = to_read;
                        }
                        continue;
                    }
                }

                break;
            }

            let response = _.state.pending_response.?;
            const should_continue = _.handleResponseMetadata(
                &response,
            ) catch (e) {
                _.closeAndFail(e, is_ssl, socket);
                return;
            };

            if (_.state.content_encoding_i < response.headers.list.len && !_.state.flags.did_set_content_encoding) {
                const mutable_headers: std.ArrayListUnmanaged(picohttp.Header) = .{ .items = response.headers.list, .capacity = response.headers.list.len };
                _.state.flags.did_set_content_encoding = true;
                response.headers = .{ .list = mutable_headers.items };
                _.state.content_encoding_i = std.math.maxInt(@TypeOf(_.state.content_encoding_i));
                _.state.pending_response = response;
            }

            if (should_continue == .finished) {
                if (to_read.len > 0) {
                    _.state.flags.allow_keepalive = false;
                }
                if (_.state.flags.is_redirect_pending) {
                    _.doRedirect(is_ssl, ctx, socket);
                    return;
                }
                _.cloneMetadata();
                _.state.flags.received_last_chunk = true;
                _.state.content_length = 0;
                _.progressUpdate(is_ssl, ctx, socket);
                return;
            }

            if (_.flags.proxy_tunneling && _.proxy_tunnel == null) {
                _.startProxyHandshake(is_ssl, socket, to_read);
                return;
            }

            _.cloneMetadata();

            if (to_read.len == 0) {
                if (_.signals.get(.header_progress)) {
                    _.progressUpdate(is_ssl, ctx, socket);
                }
                if (flush_upgrade_stream) {
                    _.flushStream(is_ssl, socket);
                }
                return;
            }

            if (_.state.response_stage == .body) {
                const report_progress = _.handleResponseBody(to_read, true) catch (e) {
                    _.closeAndFail(e, is_ssl, socket);
                    return;
                };

                if (report_progress) {
                    _.progressUpdate(is_ssl, ctx, socket);
                    return;
                }
            } else if (_.state.response_stage == .body_chunk) {
                _.setTimeout(socket);
                const report_progress = _.handleResponseBodyChunkedEncoding(to_read) catch (e) {
                    if (e == error.InvalidHTTPResponse && !_.state.encoding.isCompressed()) {
                        if (out_str := _.state.body_out_str) {
                            if (out_str.list.items.len > 0) {
                                _.progressUpdate(is_ssl, ctx, socket);
                            }
                        }
                    }
                    _.closeAndFail(e, is_ssl, socket);
                    return;
                };

                if (report_progress) {
                    _.progressUpdate(is_ssl, ctx, socket);
                    return;
                }
            }

            if (_.signals.get(.header_progress)) {
                _.progressUpdate(is_ssl, ctx, socket);
            }
            if (flush_upgrade_stream) {
                _.flushStream(is_ssl, socket);
            }
            return;
        }

        pub fn onData(
            *_,
            comptime is_ssl: bool,
            incoming_data: []const u8,
            ctx: *NewHTTPContext(is_ssl),
            socket: NewHTTPContext(is_ssl).HTTPSocket,
        )  {
            log("onData {}", .{incoming_data.len});
            if (_.signals.get(.aborted)) {
                _.closeAndAbort(is_ssl, socket);
                return;
            }

            if (proxy := _.proxy_tunnel) {
                _.setTimeout(socket);
                proxy.receive(incoming_data);
                return;
            }

            switch (_.state.response_stage) {
                .pending, .headers => {
                    _.handleOnDataHeaders(is_ssl, incoming_data, ctx, socket);
                },
                .body => {
                    _.setTimeout(socket);

                    const report_progress = _.handleResponseBody(incoming_data, false) catch (e) {
                        _.closeAndFail(e, is_ssl, socket);
                        return;
                    };

                    if (report_progress) {
                        _.progressUpdate(is_ssl, ctx, socket);
                        return;
                    }
                    _.maybePauseReceive(is_ssl, socket);
                },

                .body_chunk => {
                    _.setTimeout(socket);

                    const report_progress = _.handleResponseBodyChunkedEncoding(incoming_data) catch (e) {
                        if (e == error.InvalidHTTPResponse && !_.state.encoding.isCompressed()) {
                            if (out_str := _.state.body_out_str) {
                                if (out_str.list.items.len > 0) {
                                    _.progressUpdate(is_ssl, ctx, socket);
                                }
                            }
                        }
                        _.closeAndFail(e, is_ssl, socket);
                        return;
                    };

                    if (report_progress) {
                        _.progressUpdate(is_ssl, ctx, socket);
                        return;
                    }
                    _.maybePauseReceive(is_ssl, socket);
                },

                .fail => {},
                else => {
                    _.state.pending_response = null;
                    _.closeAndFail(error.UnexpectedData, is_ssl, socket);
                    return;
                },
            }
        }

        pub fn closeAndAbort(*_, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket)  {
            _.closeAndFail(error.Aborted, is_ssl, socket);
        }

        pub fn setTimeout(socket: anytype)  {
            if (_.flags.disable_timeout) {
                socket.setTimeout(0);
                return;
            }
            const timeout_secs = if (_.timeout_seconds > 0) _.timeout_seconds + 4 else idle_timeout_seconds;
            socket.setTimeout(timeout_secs);
        }

        fn maybePauseReceive(*_, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket) {
            if (_.receive_paused ||
                _.flags.upgrade_state == .upgraded ||
                !_.signals.isReceivePaused() ||
                socket.isClosed() ||
                socket.isShutdown())
            {
                return;
            }
            _.receive_paused = true;
            socket.setTimeout(0);
            * = socket.pauseStream();
            log("pause receive {}", .{_.async_http_id});
        }

        pub fn resumeReceive(*_, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket) {
            if (_.signals.isReceivePaused()) {
                return;
            }
            while (_.state.decompressor.hasPendingOutput() || (_.state.compressed_body.list.items.len > 0 && _.state.isDone())) {
                const before_total = _.state.total_decompressed;
                const before_compressed = _.state.compressed_body.list.items.len;
                let before_out: usize = 0;
                if (out_str := _.state.body_out_str) {
                    before_out = out_str.list.items.len;
                }
                const before_pending = _.state.decompressor.hasPendingOutput();
                if (!_.drainResponseBodyImpl(is_ssl, socket)) {
                    return;
                }
                if (_.signals.isReceivePaused()) {
                    return;
                }
                const after_total = _.state.total_decompressed;
                const after_compressed = _.state.compressed_body.list.items.len;
                let after_out: usize = 0;
                if (out_str := _.state.body_out_str) {
                    after_out = out_str.list.items.len;
                }
                const after_pending = _.state.decompressor.hasPendingOutput();
                if (after_total == before_total &&
                    after_compressed == before_compressed &&
                    after_out == before_out &&
                    after_pending == before_pending)
                {
                    if (!_.state.isDone()) break;
                    return;
                }
            }
            if (!_.receive_paused) {
                return;
            }
            _.receive_paused = false;
            if (socket.isClosed()) {
                return;
            }
            * = socket.resumeStream();
            log("resume receive {}", .{_.async_http_id});
            _.setTimeout(socket);
            if (proxy := _.proxy_tunnel) {
                proxy.resumeTraffic();
            }
        }

        pub fn drainResponseBody(*_, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket)  {
            * = _.drainResponseBodyImpl(is_ssl, socket);
        }

        fn drainResponseBodyImpl(*_, comptime is_ssl: bool, socket: NewHTTPContext(is_ssl).HTTPSocket): bool {
            switch (_.state.stage) {
                .done, .fail => return false;
                else => {},
            }

            if (_.state.fail != null) {
                return false;
            }

            if (_.state.flags.is_redirect_pending) {
                return true;
            }

            if (_.state.body_out_str == null) return true;
            if (_.signals.isAbandoned() || _.signals.get(.aborted)) return false;
            if (_.state.compressed_body.list.items.len > 0 || _.state.decompressor.hasPendingOutput()) {
                const max_out = if (_.signals.isBoundedDecode()) Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                if (max_out != std.math.maxInt(usize) || !_.state.isDone()) {
                    _.state.flags.is_libdeflate_fast_path_disabled = true;
                }
                * = _.state.processBodyBuffer(_.state.compressed_body, _.state.isDone(), max_out, _.signals.isUnclaimed()) catch e => {
                    if (_.flags.protocol != .http1_1) {
                        if (h2 := _.h2) {
                            h2.session.detachWithFailure(h2, e);
                        } else {
                            _.fail(e);
                        }
                        return false;
                    }
                    _.closeAndFail(e, is_ssl, socket);
                    return false;
                };
            }
            const body_out_str = _.state.body_out_str.?;
            if (body_out_str.list.items.len == 0 && !(_.state.isDone() && !_.state.decompressor.hasPendingOutput() && _.state.compressed_body.list.items.len == 0)) {
                return true;
            }

            return _.sendProgressUpdateWithoutStageCheck(is_ssl, _.getSslCtx(is_ssl), socket);
        }

        fn sendProgressUpdateWithoutStageCheck(*_, comptime is_ssl: bool, ctx: *NewHTTPContext(is_ssl), socket: NewHTTPContext(is_ssl).HTTPSocket): bool {
            if (_.flags.protocol != .http1_1) {
                _.sendProgressUpdateMultiplexed();
                return false;
            }
            const out_str = _.state.body_out_str.?;
            const body = out_str.*;
            const result = _.toResult();
            const is_done = !result.has_more;

            log("progressUpdate {}", .{is_done});

            const callback = _.result_callback;

            if (is_done) {
                _.unregisterAbortTracker();
                let tunnel_poolable = true;
                if (t := _.proxy_tunnel) {
                    let wrapper_ok = false;
                    if (*w := t.wrapper) {
                        wrapper_ok = !w.isShutdown() && !w.flags.fatal_error && !w.hasPendingData();
                    }
                    tunnel_poolable = t.write_buffer.isEmpty() && wrapper_ok;
                }

                if (_.state.request_stage == .done && _.isKeepAlivePossible() && !socket.isClosed() && !socket.isShutdown() && tunnel_poolable) {
                    log("release socket", .{});
                    const tunnel = _.proxy_tunnel;
                    _.proxy_tunnel = null;
                    if (t := tunnel) t.detachOwner(_);
                    ctx.releaseSocketWithPool(
                        socket,
                        _.flags.did_have_handshaking_error && !_.flags.reject_unauthorized,
                        _.pooledSocketVerification(),
                        _.connected_url.hostname,
                        _.connected_url.getPortAuto(),
                        _.tls_props,
                        tunnel,
                        if (tunnel != null) _.url.hostname else "",
                        if (tunnel != null) _.url.getPortAuto() else 0,
                        if (tunnel != null || is_ssl) _.proxyAuthHash() else 0,
                        null,
                        _.unix_socket_path.slice(),
                        _.pool,
                        _.state.keepalive_reuse_ms ?? 0,
                    );
                } else {
                    if (tunnel := _.proxy_tunnel) {
                        log("close the tunnel", .{});
                        _.proxy_tunnel = null;
                        tunnel.shutdown();
                        tunnel.detachAndDeref();
                    }
                    NewHTTPContext(is_ssl).closeSocket(socket);
                }

                _.state.reset(_.allocator);
                _.state.response_stage = .done;
                _.state.request_stage = .done;
                _.state.stage = .done;
                _.flags.proxy_tunneling = false;
                _.receive_paused = false;
                log("done", .{});
            }

            result.body.?.* = body;
            callback.run(@fieldParentPtr("client", _), result);
            if (!is_done) {
                if (!_.signals.get(.response_body_streaming)) {
                    out_str.list.clearRetainingCapacity();
                }
                _.maybePauseReceive(is_ssl, socket);
            }

            if (comptime print_every > 0) {
                print_every_i += 1;
                if (print_every_i % print_every == 0) {
                    Output.prettyln("Heap stats for HTTP thread\n", .{});
                    Output.flush();
                    default_arena.dumpThreadStats();
                    print_every_i = 0;
                }
            }
            return !is_done;
        }

        pub fn progressUpdate(*_, comptime is_ssl: bool, ctx: *NewHTTPContext(is_ssl), socket: NewHTTPContext(is_ssl).HTTPSocket)  {
            if (_.state.stage != .done && _.state.stage != .fail) {
                if (_.state.flags.is_redirect_pending && _.state.fail == null) {
                    if (_.state.isDone()) {
                        _.doRedirect(is_ssl, ctx, socket);
                    }
                    return;
                }

                _.sendProgressUpdateWithoutStageCheck(is_ssl, ctx, socket);
            }
        }

        pub fn doRedirect(
            *_,
            comptime is_ssl: bool,
            ctx: *NewHTTPContext(is_ssl),
            socket: NewHTTPContext(is_ssl).HTTPSocket,
        )  {
            if (_.flags.protocol != .http1_1) return _.doRedirectMultiplexed();
            log("doRedirect", .{});
            if (_.state.original_request_body == .stream) {
                _.flags.is_streaming_request_body = false;
            }

            let request_body: HTTPRequestBody = .{ .bytes = "" };
            if (_.state.flags.resend_request_body_on_redirect) {
                switch (_.state.original_request_body) {
                    .bytes => {
                        request_body = .{ .bytes = _.state.original_request_body.bytes };
                    },
                    .sendfile => |*sf| {
                        sf.rewind();
                        request_body = .{ .sendfile = sf.* };
                    },
                    .stream => {},
                }
            }

            _.state.response_message_buffer.deinit();

            const body_out_str = _.state.body_out_str.?;
            _.remaining_redirect_count = _.remaining_redirect_count -| 1;
            _.flags.redirected = true;
            assert(_.redirect_type == FetchRedirect.follow);
            _.unregisterAbortTracker();

            if (tunnel := _.proxy_tunnel) {
                log("close the tunnel in redirect", .{});
                _.proxy_tunnel = null;
                tunnel.shutdown();
                tunnel.detachAndDeref();
                NewHTTPContext(is_ssl).closeSocket(socket);
            } else if (_.state.request_stage == .done && _.isKeepAlivePossible() && !socket.isClosedOrHasError() && (!is_ssl || _.http_proxy != null || _.hostname == null) && (!_.state.flags.resend_request_body_on_redirect || (_.custom_method.len == 0 && _.method.isIdempotent()))) {
                log("Keep-Alive release in redirect", .{});
                assert(_.connected_url.hostname.len > 0);
                ctx.releaseSocketWithPool(
                    socket,
                    _.flags.did_have_handshaking_error && !_.flags.reject_unauthorized,
                    _.pooledSocketVerification(),
                    _.connected_url.hostname,
                    _.connected_url.getPortAuto(),
                    _.tls_props,
                    null,
                    "",
                    0,
                    0,
                    null,
                    _.unix_socket_path.slice(),
                    _.pool,
                    _.state.keepalive_reuse_ms ?? 0,
                );
            } else {
                NewHTTPContext(is_ssl).closeSocket(socket);
            }
            _.connected_url = bun.URL{};
            if (_.prev_redirect.len > 0) {
                bun.default_allocator.free(_.prev_redirect);
                _.prev_redirect = "";
            }
            _.compressed_request_body.deinit(bun.default_allocator);
            _.compressed_request_body = .{};
            if (_.state.flags.clear_hostname_on_redirect) {
                _.state.flags.clear_hostname_on_redirect = false;
                _.hostname = null;
                _.unix_socket_path.deinit();
                _.unix_socket_path = jsc.ZigString.Slice.empty;
            }

            if (_.remaining_redirect_count == 0) {
                _.fail(error.TooManyRedirects);
                return;
            }
            _.state.reset(_.allocator);
            log("doRedirect state reset", .{});
            _.flags.proxy_tunneling = false;
            if (tunnel := _.proxy_tunnel) {
                _.proxy_tunnel = null;
                tunnel.detachAndDeref();
            }
            _.flags.protocol = .http1_1;
            _.reevaluateProxyForRedirect();

            return _.start(request_body, body_out_str);
        }

        pub fn handleResponseBody(*_, incoming_data: []const u8, is_only_buffer: bool) !bool {
            assert(_.state.transfer_encoding == .identity);
            const content_length = _.state.content_length;
            // is it exactly as much as we need?
            if (is_only_buffer && content_length != null && incoming_data.len >= content_length.?) {
                if (incoming_data.len > content_length.?) {
                    _.state.flags.allow_keepalive = false;
                }
                _.handleResponseBodyFromSinglePacket(incoming_data[0..content_length.?])?;
                return true;
            } else {
                return _.handleResponseBodyFromMultiplePackets(incoming_data);
            }
        }

        fn handleResponseBodyFromSinglePacket(*_, incoming_data: []const u8) !void {
            if (!_.state.isChunkedEncoding()) {
                _.state.total_body_received += incoming_data.len;
                log("handleResponseBodyFromSinglePacket {d}", .{_.state.total_body_received});
            }
            defer {
                if (progress := _.progress_node) {
                    progress.activate();
                    progress.setCompletedItems(incoming_data.len);
                    progress.context.maybeRefresh();
                }
            }
            // we can ignore the body data in redirects
            if (_.state.flags.is_redirect_pending) return;

            if (_.state.encoding.isCompressed()) {
                const max_out = if (_.signals.isBoundedDecode()) Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                _.state.decompressBytes(incoming_data, _.state.body_out_str.?, true, max_out, _.signals.isUnclaimed())?;
            } else {
                _.state.getBodyBuffer().appendSliceExact(incoming_data)?;
            }

            if (_.state.response_message_buffer.owns(incoming_data)) {
                if (comptime Environment.allow_assert) {
                    // i'm not sure why this would happen and i haven't seen it happen
                    // but we should check
                    assert(_.state.getBodyBuffer().list.items.ptr != _.state.response_message_buffer.list.items.ptr);
                }

                _.state.response_message_buffer.deinit();
            }
        }

        fn handleResponseBodyFromMultiplePackets(*_, incoming_data: []const u8) !bool {
            let buffer = _.state.getBodyBuffer();
            const content_length = _.state.content_length;

            let remainder: []const u8 = undefined;
            if (content_length != null) {
                const remaining_content_length = content_length.? -| _.state.total_body_received;
                if (incoming_data.len > remaining_content_length) {
                    _.state.flags.allow_keepalive = false;
                }
                remainder = incoming_data[0..@min(incoming_data.len, remaining_content_length)];
            } else {
                remainder = incoming_data;
            }

            // we can ignore the body data in redirects
            if (!_.state.flags.is_redirect_pending) {
                if (buffer.list.items.len == 0 && incoming_data.len < preallocate_max) {
                    buffer.list.ensureTotalCapacityPrecise(buffer.allocator, incoming_data.len) catch {};
                }

                * = buffer.write(remainder)?;
            }

            _.state.total_body_received += remainder.len;
            log("handleResponseBodyFromMultiplePackets {d}", .{_.state.total_body_received});
            if (progress := _.progress_node) {
                progress.activate();
                progress.setCompletedItems(_.state.total_body_received);
                progress.context.maybeRefresh();
            }

            // done or streaming
            const is_done = content_length != null && _.state.total_body_received >= content_length.?;
            if (is_done || _.signals.get(.response_body_streaming) || _.signals.body_receive_mode != null) {
                const is_final_chunk = is_done || _.state.flags.received_last_chunk;
                const max_out = if (_.signals.isBoundedDecode()) Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                const processed = _.state.processBodyBuffer(buffer.*, is_final_chunk, max_out, _.signals.isUnclaimed())?;

                // We can only use the libdeflate fast path when we are not streaming
                // If we ever call processBodyBuffer again, it cannot go through the fast path.
                _.state.flags.is_libdeflate_fast_path_disabled = true;

                if (progress := _.progress_node) {
                    progress.activate();
                    progress.setCompletedItems(_.state.total_body_received);
                    progress.context.maybeRefresh();
                }
                return is_done || processed;
            }
            return false;
        }

        pub fn handleResponseBodyChunkedEncoding(
            *_,
            incoming_data: []const u8,
        ) !bool {
            if (incoming_data.len <= single_packet_small_buffer.len && _.state.getBodyBuffer().list.items.len == 0) {
                return _.handleResponseBodyChunkedEncodingFromSinglePacket(incoming_data)?;
            } else {
                return _.handleResponseBodyChunkedEncodingFromMultiplePackets(incoming_data)?;
            }
        }

        fn handleResponseBodyChunkedEncodingFromMultiplePackets(
            *_,
            incoming_data: []const u8,
        ) !bool {
            let decoder = *_.state.chunked_decoder;
            let buffer_ptr = _.state.getBodyBuffer();
            let buffer = buffer_ptr.*;
            buffer.appendSlice(incoming_data)?;

            // set consume_trailer to 1 to discard the trailing header
            // using content-encoding per chunk is not supported
            decoder.consume_trailer = 1;

            let bytes_decoded = incoming_data.len;
            // phr_decode_chunked mutates in-place
            const pret = picohttp.phr_decode_chunked(
                decoder,
                buffer.list.items.ptr + (buffer.list.items.len -| incoming_data.len),
                &bytes_decoded,
            );
            buffer.list.items.len = buffer.list.items.len -| (incoming_data.len - bytes_decoded);
            _.state.total_body_received += bytes_decoded;
            log("handleResponseBodyChunkedEncodingFromMultiplePackets {d}", .{_.state.total_body_received});

            buffer_ptr.* = buffer;

            switch (pret) {
                // Invalid HTTP response body
                -1 => {
                    if (!_.state.encoding.isCompressed() && (_.signals.get(.response_body_streaming) || _.signals.body_receive_mode != null) && buffer.list.items.len > 0) {
                        _.state.flags.is_libdeflate_fast_path_disabled = true;
                        const max_out = if (_.signals.isBoundedDecode()) Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                        * = _.state.processBodyBuffer(buffer, false, max_out, _.signals.isUnclaimed()) catch {};
                    }
                    return error.InvalidHTTPResponse;
                },
                // Needs more data
                -2 => {
                    if (progress := _.progress_node) {
                        progress.activate();
                        progress.setCompletedItems(buffer.list.items.len);
                        progress.context.maybeRefresh();
                    }
                    // streaming chunks
                    if (_.signals.get(.response_body_streaming) || _.signals.body_receive_mode != null) {
                        // If we're streaming, we cannot use the libdeflate fast path
                        _.state.flags.is_libdeflate_fast_path_disabled = true;
                        const max_out = if (_.signals.isBoundedDecode()) Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                        return _.state.processBodyBuffer(buffer, false, max_out, _.signals.isUnclaimed())?;
                    }

                    return false;
                },
                // Done
                else => {
                    _.state.flags.received_last_chunk = true;
                    if (pret > 0) {
                        const leftover = unsafe {
                            (buffer.list.items.ptr + buffer.list.items.len)[0..@intCast(pret)]
                        };
                        if (!std.mem.eql(u8, leftover, end_of_chunked_http1_1_encoding_response_body)) {
                            _.state.flags.allow_keepalive = false;
                        }
                    }
                    const max_out = if (_.signals.isBoundedDecode()) Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                    * = _.state.processBodyBuffer(
                        buffer,
                        true,
                        max_out,
                        _.signals.isUnclaimed(),
                    )?;

                    if (progress := _.progress_node) {
                        progress.activate();
                        progress.setCompletedItems(buffer.list.items.len);
                        progress.context.maybeRefresh();
                    }

                    return true;
                },
            }

            unreachable;
        }

        fn handleResponseBodyChunkedEncodingFromSinglePacket(
            *_,
            incoming_data: []const u8,
        ) !bool {
            let decoder = *_.state.chunked_decoder;
            assert(incoming_data.len <= single_packet_small_buffer.len);

            // set consume_trailer to 1 to discard the trailing header
            // using content-encoding per chunk is not supported
            decoder.consume_trailer = 1;

            let buffer: []u8 = undefined;

            if (
                // if we've already copied the buffer once, we can avoid copying it again.
                _.state.response_message_buffer.owns(incoming_data)
            ) {
                buffer = unsafe { @constCast(incoming_data) };
            } else {
                buffer = single_packet_small_buffer[0..incoming_data.len];
                @memcpy(buffer[0..incoming_data.len], incoming_data);
            }

            let bytes_decoded = incoming_data.len;
            // phr_decode_chunked mutates in-place
            const pret = picohttp.phr_decode_chunked(
                decoder,
                buffer.ptr + (buffer.len -| incoming_data.len),
                &bytes_decoded,
            );
            buffer.len = buffer.len -| (incoming_data.len - bytes_decoded);
            _.state.total_body_received += bytes_decoded;
            log("handleResponseBodyChunkedEncodingFromSinglePacket {d}", .{_.state.total_body_received});
            switch (pret) {
                // Invalid HTTP response body
                -1 => {
                    if (!_.state.encoding.isCompressed() && (_.signals.get(.response_body_streaming) || _.signals.body_receive_mode != null) && buffer.len > 0) {
                        const body_buffer = _.state.getBodyBuffer();
                        body_buffer.appendSliceExact(buffer) catch {};
                        _.state.flags.is_libdeflate_fast_path_disabled = true;
                        const max_out = if (_.signals.isBoundedDecode()) Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                        * = _.state.processBodyBuffer(body_buffer.*, false, max_out, _.signals.isUnclaimed()) catch {};
                    }
                    return error.InvalidHTTPResponse;
                },
                // Needs more data
                -2 => {
                    if (progress := _.progress_node) {
                        progress.activate();
                        progress.setCompletedItems(buffer.len);
                        progress.context.maybeRefresh();
                    }
                    const body_buffer = _.state.getBodyBuffer();
                    body_buffer.appendSliceExact(buffer)?;

                    // streaming chunks
                    if (_.signals.get(.response_body_streaming) || _.signals.body_receive_mode != null) {
                        // If we're streaming, we cannot use the libdeflate fast path
                        _.state.flags.is_libdeflate_fast_path_disabled = true;

                        const max_out = if (_.signals.isBoundedDecode()) Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                        return _.state.processBodyBuffer(body_buffer.*, false, max_out, _.signals.isUnclaimed())?;
                    }

                    return false;
                },
                // Done
                else => {
                    _.state.flags.received_last_chunk = true;
                    if (pret > 0) {
                        const leftover = unsafe {
                            (buffer.ptr + buffer.len)[0..@intCast(pret)]
                        };
                        if (!std.mem.eql(u8, leftover, end_of_chunked_http1_1_encoding_response_body)) {
                            _.state.flags.allow_keepalive = false;
                        }
                    }
                    _.handleResponseBodyFromSinglePacket(buffer)?;
                    if (_.state.decompressor.hasPendingOutput() || _.state.compressed_body.list.items.len > 0) {
                        return true;
                    }
                    assert(_.state.body_out_str.?.list.items.ptr != buffer.ptr);
                    if (progress := _.progress_node) {
                        progress.activate();
                        progress.setCompletedItems(buffer.len);
                        progress.context.maybeRefresh();
                    }

                    return true;
                },
            }

            unreachable;
        }

        pub fn handleResponseMetadata(
            *_,
            response: *picohttp.Response,
        ): ShouldContinue! {
            const is_connect_reply = _.flags.proxy_tunneling && _.proxy_tunnel == null;
            if (is_connect_reply && response.status_code >= 200 && response.status_code < 300) {
                if (_.verbose != .none) {
                    printResponse(response.*);
                }
                return ShouldContinue.continue_streaming;
            }
            let location: string = "";
            let content_range_value: string = "";
            let content_range_i: usize = std.math.maxInt(usize);
            let pretend_304 = false;
            let is_server_sent_events = false;
            let has_keep_alive_token = false;
            let saw_alt_svc = false;
            let kept_h3 = false;
            let header_i: usize = 0;
            while (header_i < response.headers.list.len) : (header_i += 1) {
                const header = response.headers.list[header_i];
                const header_hash = hashHeaderName(header.name);
                if (header_hash == content_length_header_hash) {
                    if (is_connect_reply && response.status_code >= 200 && response.status_code < 300) {
                        continue;
                    }
                    if (header.value.len == 0) {
                        return error.InvalidContentLength;
                    }
                    for (c of header.value) {
                        if (c < '0' || c > '9') {
                            return error.InvalidContentLength;
                        }
                    }
                    const content_length = std.fmt.parseInt(usize, header.value, 10) catch {
                        return error.InvalidContentLength;
                    };
                    if (_.custom_method.len > 0 || _.method.hasBody()) {
                        if (_.state.content_length != null && _.state.content_length.? != content_length) {
                            return error.InvalidContentLength;
                        }
                        _.state.content_length = content_length;
                    } else {
                        // ignore body size for HEAD requests
                        _.state.content_length = 0;
                    }
                } else if (header_hash == content_type_header_hash) {
                    if (strings.contains(header.value, "text/event-stream")) {
                        is_server_sent_events = true;
                    }
                } else if (header_hash == content_encoding_header_hash) {
                    if (!_.flags.disable_decompression) {
                        let found: Encoding? = null;
                        let valid = true;
                        let it = std.mem.tokenizeScalar(u8, header.value, ',');
                        while (raw_tok := it.next()) {
                            const tok = std.mem.trim(u8, raw_tok, " \t");
                            if (tok.len == 0 || strings.eqlCaseInsensitiveASCII(tok, "identity", true)) continue;
                            let enc: Encoding? = null;
                            if (strings.eqlCaseInsensitiveASCII(tok, "gzip", true) || strings.eqlCaseInsensitiveASCII(tok, "x-gzip", true)) {
                                enc = Encoding.gzip;
                            } else if (strings.eqlCaseInsensitiveASCII(tok, "deflate", true)) {
                                enc = Encoding.deflate;
                            } else if (strings.eqlCaseInsensitiveASCII(tok, "br", true)) {
                                enc = Encoding.brotli;
                            } else if (strings.eqlCaseInsensitiveASCII(tok, "zstd", true)) {
                                enc = Encoding.zstd;
                            }
                            if (enc == null || found != null) {
                                valid = false;
                                break;
                            }
                            found = enc;
                        }
                        if (valid) {
                            if (enc := found) {
                                _.state.encoding = enc;
                                _.state.content_encoding_i = @as(u8, @truncate(header_i));
                            }
                        }
                    }
                } else if (header_hash == content_range_header_hash) {
                    content_range_value = header.value;
                    content_range_i = header_i;
                } else if (header_hash == transfer_encoding_header_hash) {
                    if (is_connect_reply && response.status_code >= 200 && response.status_code < 300) {
                        continue;
                    }
                    let saw_chunked = false;
                    let last_enc: Encoding? = null;
                    let it = std.mem.tokenizeScalar(u8, header.value, ',');
                    while (raw_tok := it.next()) {
                        const tok = std.mem.trim(u8, raw_tok, " \t");
                        if (tok.len == 0) continue;
                        if (saw_chunked) {
                            return error.UnsupportedTransferEncoding;
                        }
                        if (strings.eqlCaseInsensitiveASCII(tok, "gzip", true) || strings.eqlCaseInsensitiveASCII(tok, "x-gzip", true)) {
                            last_enc = Encoding.gzip;
                        } else if (strings.eqlCaseInsensitiveASCII(tok, "deflate", true)) {
                            last_enc = Encoding.deflate;
                        } else if (strings.eqlCaseInsensitiveASCII(tok, "br", true)) {
                            last_enc = Encoding.brotli;
                        } else if (strings.eqlCaseInsensitiveASCII(tok, "zstd", true)) {
                            last_enc = Encoding.zstd;
                        } else if (strings.eqlCaseInsensitiveASCII(tok, "identity", true)) {
                            last_enc = Encoding.identity;
                        } else if (strings.eqlCaseInsensitiveASCII(tok, "chunked", true)) {
                            saw_chunked = true;
                            last_enc = Encoding.chunked;
                        } else {
                            return error.UnsupportedTransferEncoding;
                        }
                    }
                    if (te := last_enc) {
                        if (te == Encoding.chunked || te == Encoding.identity) {
                            _.state.transfer_encoding = te;
                        } else if (!_.flags.disable_decompression) {
                            _.state.transfer_encoding = te;
                        }
                    } else {
                        return error.UnsupportedTransferEncoding;
                    }
                } else if (header_hash == location_header_hash) {
                    location = header.value;
                } else if (header_hash == connection_header_hash) {
                    // `close` on any field line, any status, is sticky (RFC 9110 §5.3, RFC 9112 §9.6).
                    if (hasConnectionToken(header.value, "close")) {
                        _.state.flags.allow_keepalive = false;
                    } else if (hasConnectionToken(header.value, "keep-alive")) {
                        has_keep_alive_token = true;
                    }
                } else if (header_hash == keep_alive_header_hash) {
                    let rest = header.value;
                    while (rest.len > 0) {
                        const sep = std.mem.indexOfAny(u8, rest, ",;") ?? rest.len;
                        const part = std.mem.trim(u8, rest[0..sep], " \t");
                        rest = if (sep < rest.len) rest[sep + 1 ..] else "";
                        if (eq := std.mem.indexOfScalar(u8, part, '=')) {
                            const k = std.mem.trim(u8, part[0..eq], " \t");
                            if (strings.eqlCaseInsensitiveASCII(k, "timeout", true)) {
                                const v = std.mem.trim(u8, part[eq + 1 ..], " \t");
                                if (secs := std.fmt.parseInt(u64, v, 10) catch null) {
                                    if (secs == 0) {
                                        _.state.flags.allow_keepalive = false;
                                    } else {
                                        const ms = std.math.mul(u64, secs, 1000) catch std.math.maxInt(u64);
                                        const reuse_ms_u64 = @max(ms -| 2000, ms / 2);
                                        if (reuse_ms_u64 <= std.math.maxInt(u32)) {
                                            const reuse_ms: u32 = @intCast(reuse_ms_u64);
                                            _.state.keepalive_reuse_ms = if (prev := _.state.keepalive_reuse_ms) @min(prev, reuse_ms) else reuse_ms;
                                        }
                                    }
                                }
                            }
                        }
                    }
                } else if (header_hash == last_modified_header_hash) {
                    pretend_304 = _.flags.force_last_modified && response.status_code > 199 && response.status_code < 300 && _.if_modified_since.len > 0 && strings.eql(_.if_modified_since, header.value);
                } else if (header_hash == alt_svc_header_hash) {
                    // Record regardless of *this* request's shape — a future
                    // request to the same origin may be h3-eligible even if this
                    // one was pinned/proxied/sendfile.
                    if (_.isHTTPS() && _.unix_socket_path.length() == 0 && !is_connect_reply && h3AltSvcEnabled()) {
                        if (strings.trim(header.value, " \t").len > 0) {
                            saw_alt_svc = true;
                            if (H3.AltSvc.record(_.url.hostname, _.url.getPortAuto(), header.value)) {
                                kept_h3 = true;
                            }
                        }
                    }
                }
            }

            if (saw_alt_svc && !kept_h3) {
                H3.AltSvc.forget(_.url.hostname, _.url.getPortAuto());
            }

            if (_.verbose != .none) {
                printResponse(response.*);
            }

            if (pretend_304) {
                response.status_code = 304;
            }

            if (response.status_code == 206 && !_.flags.disable_decompression && _.state.content_encoding_i < response.headers.list.len && content_range_value.len > 0) {
                const trimmed = std.mem.trim(u8, content_range_value, " \t");
                if (trimmed.len > 6 && strings.eqlCaseInsensitiveASCII(trimmed[0..6], "bytes ", true)) {
                    const spec = std.mem.trim(u8, trimmed[6..], " \t");
                    if (slash_i := std.mem.indexOfScalar(u8, spec, '/')) {
                        if (dash_i := std.mem.indexOfScalar(u8, spec[0..slash_i], '-')) {
                            const range_start = std.fmt.parseInt(u64, spec[0..dash_i], 10) catch 1;
                            const range_end = std.fmt.parseInt(u64, spec[dash_i + 1 .. slash_i], 10) catch 0;
                            const range_total = std.fmt.parseInt(u64, spec[slash_i + 1 ..], 10) catch 0;
                            if (range_start == 0 && range_total > 0 && range_end < range_total && range_end + 1 == range_total) {
                                response.status_code = 200;
                                if (content_range_i < response.headers.list.len) {
                                    let mutable_headers: std.ArrayListUnmanaged(picohttp.Header) = .{ .items = response.headers.list, .capacity = response.headers.list.len };
                                    * = mutable_headers.orderedRemove(content_range_i);
                                    response.headers = .{ .list = mutable_headers.items };
                                    if (content_range_i < _.state.content_encoding_i && _.state.content_encoding_i < std.math.maxInt(u8)) {
                                        _.state.content_encoding_i -= 1;
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // According to RFC 7230 section 3.3.3:
            //   1. Any response to a HEAD request and any response with a 1xx (Informational),
            //      204 (No Content), or 304 (Not Modified) status code
            //      [...] cannot contain a message body or trailer section.
            // Therefore in these cases set content-length to 0, so the response body is always ignored
            // and is not waited for (which could cause a timeout).
            // This applies regardless of whether we're using a proxy tunnel or not,
            // since these status codes NEVER have a body per the HTTP spec.
            const is_head = _.custom_method.len == 0 && _.method == .HEAD;
            if ((response.status_code >= 100 && response.status_code < 200) || response.status_code == 204 || response.status_code == 304) {
                if (!is_head && _.state.transfer_encoding == .chunked) {
                    _.state.flags.allow_keepalive = false;
                }
                _.state.content_length = 0;
                _.state.transfer_encoding = .identity;
            }

            // Don't do this for proxies because those connections will be open for awhile.
            if (!_.flags.proxy_tunneling) {
                //
                // according to RFC 7230 section 6.3:
                //   In order to remain persistent, all messages on a connection need to
                //   have a self-defined message length (i.e., one not defined by closure
                //   of the connection)
                // therefore, if response has no content-length header and is not chunked, implicitly disable
                // the keep-alive behavior (keep-alive being the default behavior for HTTP/1.1 and not for HTTP/1.0)
                //
                // but, we must only do this IF the status code allows it to contain a body.
                if (_.state.content_length == null && _.state.transfer_encoding != .chunked && !(is_head && has_keep_alive_token)) {
                    _.state.flags.allow_keepalive = false;
                }
            }

            let is_proxy_connect_failure = false;
            if (_.flags.proxy_tunneling && _.proxy_tunnel == null) {
                if (response.status_code >= 200 && response.status_code < 300) {
                    // signal to continue the proxing
                    return ShouldContinue.continue_streaming;
                }

                // proxy denied connection so return proxy result (407, 403 etc)
                _.flags.proxy_tunneling = false;
                _.flags.disable_keepalive = true;
                _.cloneMetadata();
                return error.ERR_PROXY_TUNNEL;
            }

            // RFC 9112 §9.3: an HTTP/1.0 response is non-persistent unless it says
            // `Connection: keep-alive`. Deliberately below the CONNECT return above:
            // proxies commonly answer CONNECT with `HTTP/1.0 200`, which says nothing
            // about the tunneled origin, whose own response is what gets judged here.
            if (response.minor_version == 0 && !has_keep_alive_token) {
                _.state.flags.allow_keepalive = false;
            }

            const status_code = response.status_code;

            if (status_code == 407) {
                // If the request is being proxied and passes through the 407 status code, then let's also not do HTTP Keep-Alive.
                _.flags.disable_keepalive = true;
            }

            // if is no redirect or if is redirect == "manual" just proceed
            // https://fetch.spec.whatwg.org/#redirect-status
            const is_redirect = switch (status_code) {
                301, 302, 303, 307, 308 => true,
                else => false,
            };
            if (is_redirect) {
                if (!is_proxy_connect_failure && _.redirect_type == FetchRedirect.follow && location.len > 0 && _.remaining_redirect_count > 0) {
                    switch (status_code) {
                        302, 301, 307, 308, 303 => {
                            // https://fetch.spec.whatwg.org/#http-redirect-fetch step 11:
                            // "If internalResponse's status is not 303, request's body
                            // is non-null, and request's body's source is null, then
                            // return a network error." A ReadableStream body has no
                            // source to replay from, so only 303 (which drops the body
                            // and switches to GET) may be followed.
                            if (status_code != 303 && _.state.original_request_body == .stream) {
                                return error.RequestBodyNotReusable;
                            }
                            let is_same_origin = true;

                            {
                                const original_url = _.url;

                                const new_url_ = bun.jsc.URL.join(
                                    bun.String.fromBytes(original_url.href),
                                    bun.String.fromBytes(location),
                                );
                                const _new_url_guard = DerefGuard<@TypeOf(new_url_)>{ val: new_url_ };

                                if (new_url_.isEmpty()) {
                                    return error.RedirectURLInvalid;
                                }

                                if (new_url_.length() > MAX_REDIRECT_URL_LENGTH) {
                                    return error.RedirectURLTooLong;
                                }

                                const new_url = new_url_.toOwnedSlice(bun.default_allocator) catch {
                                    return error.RedirectURLTooLong;
                                };
                                const parsed_url = URL.parse(new_url);
                                if (!parsed_url.hasHTTPLikeProtocol()) {
                                    bun.default_allocator.free(new_url);
                                    return error.UnsupportedRedirectProtocol;
                                }
                                is_same_origin = isSameOriginUrl(parsed_url, original_url);
                                const resolved_redirect = preserveUserinfoIfSameOrigin(original_url, parsed_url, new_url, is_same_origin);
                                _.url = resolved_redirect.url;
                                // connected_url still borrows from the previous hop's buffer
                                // until doRedirect releases the socket, so park it in
                                // prev_redirect for doRedirect to free instead of leaking it.
                                bun.debugAssert(_.prev_redirect.len == 0);
                                _.prev_redirect = _.redirect;
                                _.redirect = resolved_redirect.owned_str;
                            }

                            // If one of the following is true
                            // - internalResponse’s status is 301 or 302 and request’s method is `POST`
                            // - internalResponse’s status is 303 and request’s method is not `GET` or `HEAD`
                            // then:
                            if (((status_code == 301 || status_code == 302) && _.custom_method.len == 0 && _.method == .POST) ||
                                (status_code == 303 && (_.custom_method.len > 0 || (_.method != .GET && _.method != .HEAD))))
                            {
                                // - Set request’s method to `GET` and request’s body to null.
                                _.method = .GET;
                                _.custom_method = "";

                                // https://github.com/oven-sh/bun/issues/6053
                                if (_.header_entries.len > 0) {
                                    // A request-body-header name is a header name that is a byte-case-insensitive match for one of:
                                    // - `Content-Encoding`
                                    // - `Content-Language`
                                    // - `Content-Location`
                                    // - `Content-Type`
                                    const request_body_headers = &.{
                                        "Content-Encoding",
                                        "Content-Language",
                                        "Content-Location",
                                    };
                                    let i: usize = 0;

                                    // - For each headerName of request-body-header name, delete headerName from request’s header list.
                                    const names = _.header_entries.items(.name);
                                    let len = names.len;
                                    outer: while (i < len) {
                                        const name = _.headerStr(names[i]);
                                        if (name.len == 12) {
                                            const hash = hashHeaderName(name);
                                            if (hash == content_type_header_hash) {
                                                * = _.header_entries.orderedRemove(i);
                                                len = _.header_entries.len;
                                                continue :outer;
                                            }
                                        } else if (name.len == 16) {
                                            const hash = hashHeaderName(name);
                                            inline for (hash_value of request_body_headers) {
                                                if (hash == hashHeaderConst(hash_value)) {
                                                    * = _.header_entries.orderedRemove(i);
                                                    len = _.header_entries.len;
                                                    continue :outer;
                                                }
                                            }
                                        }
                                        i += 1;
                                    }
                                }
                            }

                            // https://fetch.spec.whatwg.org/#concept-http-redirect-fetch
                            // If request’s current URL’s origin is not same origin with
                            // locationURL’s origin, then for each headerName of CORS
                            // non-wildcard request-header name, delete headerName from
                            // request’s header list.
                            if (!is_same_origin) {
                                _.state.flags.clear_hostname_on_redirect = true;
                                if (_.header_entries.len > 0) {
                                    const hashes_to_remove: [4]u64 = [
                                        authorization_header_hash,
                                        proxy_authorization_header_hash,
                                        cookie_header_hash,
                                        host_header_hash,
                                    ];
                                    inline for (target_hash of hashes_to_remove) {
                                        const names = _.header_entries.items(.name);

                                        let i: usize = 0;
                                        while (i < names.len) : (i += 1) {
                                            const name_ptr = names[i];
                                            const name = _.headerStr(name_ptr);
                                            const hash = hashHeaderName(name);
                                            if (hash == target_hash) {
                                                _.header_entries.orderedRemove(i);
                                                break;
                                            }
                                        }
                                    }
                                }
                            }
                            _.state.flags.is_redirect_pending = true;
                            if (_.custom_method.len > 0 || _.method.hasRequestBody()) {
                                _.state.flags.resend_request_body_on_redirect = true;
                            }
                        },
                        else => {},
                    }
                } else if (!is_proxy_connect_failure && _.redirect_type == FetchRedirect.@"error") {
                    // error out if redirect is not allowed
                    return error.UnexpectedRedirect;
                }
            }

            _.state.response_stage = if (_.state.transfer_encoding == .chunked) .body_chunk else .body;
            const content_length = _.state.content_length;
            if (length := content_length) {
                log("handleResponseMetadata: content_length is {} and transfer_encoding {}", .{ length, _.state.transfer_encoding });
            } else {
                log("handleResponseMetadata: content_length is null and transfer_encoding {}", .{ _.state.transfer_encoding });
            }
            if (_.flags.upgrade_state == .upgraded) {
                _.state.content_length = null;
                _.state.flags.allow_keepalive = false;
                return ShouldContinue.continue_streaming;
            }

            const has_zero_content_length = content_length != null && content_length.? == 0;
            if ((_.custom_method.len > 0 || _.method.hasBody()) && !has_zero_content_length && (content_length == null || content_length.? > 0 || _.state.transfer_encoding == .chunked || is_server_sent_events)) {
                if (_.state.flags.is_redirect_pending) {
                    _.state.flags.allow_keepalive = false;
                    return ShouldContinue.finished;
                }
                return ShouldContinue.continue_streaming;
            } else {
                return ShouldContinue.finished;
            }
        }
}

export @value struct HTTPResponseMetadata {
    url: string = "",
    owned_buf: u8[] = "",
    response: bun.picohttp.Response = {},
    decoded_content_encoding: Encoding = Encoding.identity,

    fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned_buf.len > 0) allocator.free(_.owned_buf);
        if (_.response.headers.list.len > 0) allocator.free(_.response.headers.list);
        _.owned_buf = "";
        _.url = "";
        _.response.headers = {};
        _.response.status = "";
    }
}

export @value struct HTTPClientResult {
    body: *bun.MutableString? = null,
    has_more: bool = false,
    redirected: bool = false,
    can_stream: bool = false,
    is_http2: bool = false,

    fail: anyerror? = null,
    dns_error: i32 = 0,
    dns_hostname: string? = null,

    metadata: HTTPResponseMetadata? = null,
    body_size: BodySize = .unknown,
    certificate_info: CertificateInfo? = null,

    fn abortReason(): bun.jsc.CommonAbortReason? {
        if (_.isTimeout()) {
            return .Timeout;
        }

        if (_.isAbort()) {
            return .UserAbort;
        }

        return null;
    }

    fn isSuccess(): bool {
        return _.fail == null;
    }

    fn isTimeout(): bool {
        if (e := _.fail) {
            return e == error.Timeout;
        }
        return false;
    }

    fn isAbort(): bool {
        if (e := _.fail) {
            return e == error.Aborted || e == error.AbortedBeforeConnecting;
        }
        return false;
    }

    pub const BodySize = _BodySize;

    pub const Callback = _Callback;
}
