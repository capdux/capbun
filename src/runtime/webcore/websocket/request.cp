// Source: bun-v1.5.0 src/runtime/webcore/websocket/request.rs | Eco: bun-only

//! What to connect to, and what to ask it.

pub type BunString = *!?;
pub type ParsedUrlHandle = *!?;
pub type HeadersHandle = *!?;
pub type SSLConfigHandle = *!?;
pub type VirtualMachine = *!?;
pub type EnvLoader = *!?;

pub const MAX_QUOTED: usize = 1024;

pub err RequestError {
    OutOfMemory,
    Refusal,
}

pub enum HttpScheme: u8 {
    Http = 0,
    Https = 1,

    fn defaultPort(): u16 {
        return switch (_) {
            .Http => 80,
            .Https => 443,
        };
    }
}

pub @c {
    fn Bun__WsBuf__allocBytes(cap: usize): ([*]u8!)?;
    fn Bun__WsBuf__freeBytes(ptr: ([*]u8!)?, cap: usize);

    fn Bun__String__empty(): BunString;
    fn Bun__String__deref(s: BunString);
    fn Bun__String__length(s: BunString): usize;
    fn Bun__String__isEmpty(s: BunString): bool;
    fn Bun__String__isUtf16(s: BunString): bool;
    fn Bun__String__charAt(s: BunString, index: usize): u16;
    fn Bun__String__latin1(s: BunString, out_len: *usize!): ([*]const u8!)?;
    fn Bun__String__utf16(s: BunString, out_len: *usize!): ([*]const u16!)?;
    fn Bun__String__toUtf8Alloc(s: BunString, out_len: *usize!, out_cap: *usize!): ([*]u8!)?;
    fn Bun__String__trunc(s: BunString, len: usize): BunString;
    fn Bun__String__substring(s: BunString, start: usize): BunString;

    fn Bun__URL__parse(input: BunString): ParsedUrlHandle;
    fn Bun__URL__destroy(url: ParsedUrlHandle);
    fn Bun__URL__href(url: ParsedUrlHandle): BunString;
    fn Bun__URL__protocol(url: ParsedUrlHandle, out_len: *usize!): ([*]const u8!)?;
    fn Bun__URL__setProtocolLatin1(url: ParsedUrlHandle, ptr: [*]const u8!, len: usize);
    fn Bun__URL__hasFragmentIdentifier(url: ParsedUrlHandle): bool;
    fn Bun__URL__encodedUsername(url: ParsedUrlHandle, out_len: *usize!): ([*]const u8!)?;
    fn Bun__URL__encodedPassword(url: ParsedUrlHandle, out_len: *usize!): ([*]const u8!)?;
    fn Bun__URL__removeCredentials(url: ParsedUrlHandle);
    fn Bun__URL__hostOwned(url: ParsedUrlHandle, out_len: *usize!, out_cap: *usize!): ([*]u8!)?;
    fn Bun__URL__port(url: ParsedUrlHandle): i32;
    fn Bun__URL__pathnameUtf8(url: ParsedUrlHandle, out_len: *usize!, out_cap: *usize!): ([*]u8!)?;
    fn Bun__URL__queryWithQuestionMarkUtf8(
        url: ParsedUrlHandle,
        out_len: *usize!,
        out_cap: *usize!,
    ): ([*]u8!)?;

    fn Bun__PercentEncoding__decodeLenient(
        ptr: [*]const u8!,
        len: usize,
        out_len: *usize!,
        out_cap: *usize!,
    ): ([*]u8!)?;
    fn Bun__Base64__encodeLen(input_len: usize): usize;
    fn Bun__Base64__encodeInto(
        src: [*]const u8!,
        src_len: usize,
        dst: [*]u8!,
        dst_cap: usize,
    ): usize;

    fn Bun__Headers__createDefault(): HeadersHandle;
    fn Bun__Headers__destroy(h: HeadersHandle);
    fn Bun__SSLConfig__destroy(cfg: SSLConfigHandle);

    fn Bun__VM__get(): VirtualMachine;
    fn Bun__VM__getTlsRejectUnauthorized(vm: VirtualMachine): bool;
    fn Bun__VM__envLoader(vm: VirtualMachine): EnvLoader;
    fn Bun__EnvLoader__isNoProxy(
        env: EnvLoader,
        host_ptr: [*]const u8!,
        host_len: usize,
        port: u16,
    ): bool;
}

/// Deterministic RAII byte buffer backed by Bun's WS allocator.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn empty(): OwnedBytes {
        return OwnedBytes{};
    }

    static fn fromRaw(ptr: ([*]u8!)?, len: usize, cap: usize): OwnedBytes {
        return OwnedBytes{ ptr: ptr, len: len, cap: cap };
    }

    static fn fromSlice(data: string): OwnedBytes!RequestError {
        let buf = OwnedBytes{};
        buf.appendSlice(data)?;
        return move buf;
    }

    fn asSlice(): string {
        if (_.ptr == null || _.len == 0) {
            return "";
        }
        return unsafe { _.ptr.?[0.._.len] };
    }

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn ensureCapacity(*_, needed: usize)!RequestError {
        if (needed <= _.cap) {
            return;
        }
        let new_cap: usize = if (_.cap == 0) 64 else _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const new_ptr = unsafe { Bun__WsBuf__allocBytes(new_cap) };
        if (new_ptr == null) {
            return error.OutOfMemory;
        }
        if (_.ptr != null && _.len > 0) {
            unsafe {
                let dst = new_ptr.?;
                const src = _.ptr.?;
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    dst[i] = src[i];
                }
            }
        }
        if (_.ptr != null && _.cap > 0) {
            unsafe {
                Bun__WsBuf__freeBytes(_.ptr, _.cap);
            }
        }
        _.ptr = new_ptr;
        _.cap = new_cap;
    }

    fn pushByte(*_, b: u8)!RequestError {
        _.ensureCapacity(_.len + 1)?;
        unsafe {
            _.ptr.?[_.len] = b;
        }
        _.len += 1;
    }

    fn appendSlice(*_, data: string)!RequestError {
        if (data.len == 0) {
            return;
        }
        _.ensureCapacity(_.len + data.len)?;
        unsafe {
            let dst = _.ptr.?;
            let i: usize = 0;
            while (i < data.len) : (i += 1) {
                dst[_.len + i] = data[i];
            }
        }
        _.len += data.len;
    }

    ~init() {
        if (_.ptr != null && _.cap > 0) {
            unsafe {
                Bun__WsBuf__freeBytes(_.ptr, _.cap);
            }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

/// Deterministic RAII wrapper for `BunString`.
pub struct BunStringGuard {
    raw: BunString = null,

    static fn fromRaw(raw: BunString): BunStringGuard {
        return BunStringGuard{ raw: raw };
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__String__deref(_.raw);
            }
            _.raw = null;
        }
    }
}

/// Deterministic RAII wrapper for `bun_url::whatwg::Parsed`.
pub struct ParsedUrlGuard {
    raw: ParsedUrlHandle = null,

    static fn parse(input: BunString): ParsedUrlGuard? {
        const handle = unsafe { Bun__URL__parse(input) };
        if (handle == null) {
            return null;
        }
        return ParsedUrlGuard{ raw: handle };
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__URL__destroy(_.raw);
            }
            _.raw = null;
        }
    }
}

/// Deterministic RAII wrapper for `bun_http::Headers`.
pub struct HeadersGuard {
    raw: HeadersHandle = null,

    static fn createDefault(): HeadersGuard {
        return HeadersGuard{ raw: unsafe { Bun__Headers__createDefault() } };
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__Headers__destroy(_.raw);
            }
            _.raw = null;
        }
    }
}

/// Deterministic RAII wrapper for `Box<SSLConfig>`.
pub struct SSLConfigGuard {
    raw: SSLConfigHandle = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__SSLConfig__destroy(_.raw);
            }
            _.raw = null;
        }
    }
}

/// TLS options passed alongside a target or proxy.
pub struct TlsOptions {
    config: SSLConfigGuard = SSLConfigGuard{},
    has_rejects_unauthorized: bool = false,
    rejects_unauthorized: bool = false,

    ~init() {}
}

fn wsStringToUtf8(s: BunString): OwnedBytes {
    let len: usize = 0;
    let cap: usize = 0;
    const ptr = unsafe { Bun__String__toUtf8Alloc(s, &len, &cap) };
    return OwnedBytes.fromRaw(ptr, len, cap);
}

fn wsAppendShortened(text: BunString, out: *OwnedBytes)!RequestError {
    const length = unsafe { Bun__String__length(text) };
    if (length <= MAX_QUOTED) {
        const utf8 = wsStringToUtf8(text);
        out.appendSlice(utf8.asSlice())?;
        return;
    }
    const start = BunStringGuard.fromRaw(unsafe { Bun__String__trunc(text, MAX_QUOTED / 2 - 1) });
    const end = BunStringGuard.fromRaw(
        unsafe { Bun__String__substring(text, length - (MAX_QUOTED / 2 - 2)) },
    );
    const start_utf8 = wsStringToUtf8(start.raw);
    const end_utf8 = wsStringToUtf8(end.raw);
    out.appendSlice(start_utf8.asSlice())?;
    out.appendSlice("...")?;
    out.appendSlice(end_utf8.asSlice())?;
}

fn wsHexUpper(n: u8): u8 {
    return if (n < 10) ('0' + n) else ('A' + (n - 10));
}

fn wsEscapeProtocol(protocol: BunString): OwnedBytes!RequestError {
    let escaped = OwnedBytes.empty();
    const len = unsafe { Bun__String__length(protocol) };
    let index: usize = 0;
    while (index < len) : (index += 1) {
        if (escaped.len >= MAX_QUOTED) {
            escaped.appendSlice("...")?;
            break;
        }
        const unit = unsafe { Bun__String__charAt(protocol, index) };
        if (unit == '\\') {
            escaped.appendSlice("\\\\")?;
        } else if (unit >= 0x20 && unit <= 0x7E) {
            escaped.pushByte(u8(unit))?;
        } else {
            escaped.appendSlice("\\u")?;
            escaped.pushByte(wsHexUpper(u8((unit >> 12) & 0xF)))?;
            escaped.pushByte(wsHexUpper(u8((unit >> 8) & 0xF)))?;
            escaped.pushByte(wsHexUpper(u8((unit >> 4) & 0xF)))?;
            escaped.pushByte(wsHexUpper(u8(unit & 0xF)))?;
        }
    }
    return move escaped;
}

fn wsIsTokenChar(c: u8): bool {
    if (c >= 'a' && c <= 'z') return true;
    if (c >= 'A' && c <= 'Z') return true;
    if (c >= '0' && c <= '9') return true;
    return switch (c) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => true,
        else => false,
    };
}

fn wsIsToken(text: BunString): bool {
    if (unsafe { Bun__String__isEmpty(text) }) {
        return false;
    }
    const len = unsafe { Bun__String__length(text) };
    let index: usize = 0;
    while (index < len) : (index += 1) {
        const unit = unsafe { Bun__String__charAt(text, index) };
        if (unit > 0xFF || !wsIsTokenChar(u8(unit))) {
            return false;
        }
    }
    return true;
}

fn wsEqAsciiIgnoreCase(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) {
            return false;
        }
    }
    return true;
}

fn wsValidateProtocols(
    protocols: []const BunString,
    out_refusal: *OwnedBytes,
): bool!RequestError {
    let i: usize = 0;
    while (i < protocols.len) : (i += 1) {
        if (!wsIsToken(protocols[i])) {
            const wrong = wsEscapeProtocol(protocols[i])?;
            out_refusal.appendSlice("Wrong protocol for WebSocket '")?;
            out_refusal.appendSlice(wrong.asSlice())?;
            out_refusal.pushByte('\'')?;
            return false;
        }
    }
    i = 0;
    while (i < protocols.len) : (i += 1) {
        const cur = wsStringToUtf8(protocols[i]);
        let j: usize = 0;
        while (j < i) : (j += 1) {
            const prev = wsStringToUtf8(protocols[j]);
            if (wsEqAsciiIgnoreCase(cur.asSlice(), prev.asSlice())) {
                const escaped = wsEscapeProtocol(protocols[i])?;
                out_refusal.appendSlice("WebSocket protocols contain duplicates: '")?;
                out_refusal.appendSlice(escaped.asSlice())?;
                out_refusal.pushByte('\'')?;
                return false;
            }
        }
    }
    return true;
}

pub fn withoutCredentials(url: ParsedUrlHandle): BunStringGuard {
    let user_len: usize = 0;
    let pass_len: usize = 0;
    * = unsafe { Bun__URL__encodedUsername(url, &user_len) };
    * = unsafe { Bun__URL__encodedPassword(url, &pass_len) };
    if (user_len == 0 && pass_len == 0) {
        return BunStringGuard.fromRaw(unsafe { Bun__URL__href(url) });
    }
    const href = BunStringGuard.fromRaw(unsafe { Bun__URL__href(url) });
    if (parsed := ParsedUrlGuard.parse(href.raw)) {
        unsafe {
            Bun__URL__removeCredentials(parsed.raw);
        }
        return BunStringGuard.fromRaw(unsafe { Bun__URL__href(parsed.raw) });
    }
    return BunStringGuard.fromRaw(unsafe { Bun__String__empty() });
}

/// The credentials are bytes, which need not be UTF-8.
fn wsBasicAuthorization(url: ParsedUrlHandle): OwnedBytes?!RequestError {
    let user_len: usize = 0;
    let pass_len: usize = 0;
    const user_ptr = unsafe { Bun__URL__encodedUsername(url, &user_len) };
    const pass_ptr = unsafe { Bun__URL__encodedPassword(url, &pass_len) };
    if (user_len == 0 && pass_len == 0) {
        return null;
    }

    let dec_user = OwnedBytes.empty();
    if (user_ptr != null && user_len > 0) {
        let len: usize = 0;
        let cap: usize = 0;
        const ptr = unsafe { Bun__PercentEncoding__decodeLenient(user_ptr.?, user_len, &len, &cap) };
        dec_user = OwnedBytes.fromRaw(ptr, len, cap);
    }

    let dec_pass = OwnedBytes.empty();
    if (pass_ptr != null && pass_len > 0) {
        let len: usize = 0;
        let cap: usize = 0;
        const ptr = unsafe { Bun__PercentEncoding__decodeLenient(pass_ptr.?, pass_len, &len, &cap) };
        dec_pass = OwnedBytes.fromRaw(ptr, len, cap);
    }

    let combined = OwnedBytes.empty();
    combined.appendSlice(dec_user.asSlice())?;
    combined.pushByte(':')?;
    combined.appendSlice(dec_pass.asSlice())?;

    const encoded_len = unsafe { Bun__Base64__encodeLen(combined.len) };
    let auth = OwnedBytes.empty();
    auth.ensureCapacity(6 + encoded_len)?;
    auth.appendSlice("Basic ")?;
    if (encoded_len > 0 && combined.ptr != null && auth.ptr != null) {
        const written = unsafe {
            Bun__Base64__encodeInto(
                combined.ptr.?,
                combined.len,
                auth.ptr.? + 6,
                encoded_len,
            )
        };
        auth.len = 6 + written;
    }
    return move auth;
}

fn wsPortOrDefault(url: ParsedUrlHandle, scheme: HttpScheme): u16 {
    const raw_port = unsafe { Bun__URL__port(url) };
    if (raw_port >= 0 && raw_port <= 65535) {
        return u16(raw_port);
    }
    return scheme.defaultPort();
}

/// One byte for each code unit, as in `fetch()`.
pub fn isomorphicEncode(text: BunString): OwnedBytes!RequestError {
    if (!unsafe { Bun__String__isUtf16(text) }) {
        let len: usize = 0;
        const ptr = unsafe { Bun__String__latin1(text, &len) };
        if (ptr == null || len == 0) {
            return OwnedBytes.empty();
        }
        return OwnedBytes.fromSlice(unsafe { ptr.?[0..len] });
    }
    let len: usize = 0;
    const ptr = unsafe { Bun__String__utf16(text, &len) };
    if (ptr == null || len == 0) {
        return OwnedBytes.empty();
    }
    let out = OwnedBytes.empty();
    out.ensureCapacity(len)?;
    let i: usize = 0;
    while (i < len) : (i += 1) {
        const unit = unsafe { ptr.?[i] };
        const byte: u8 = if (unit <= 0xFF) u8(unit) else '?';
        out.pushByte(byte)?;
    }
    return move out;
}

fn wsUrlProtocolSlice(url: ParsedUrlHandle): string {
    let len: usize = 0;
    const ptr = unsafe { Bun__URL__protocol(url, &len) };
    if (ptr == null || len == 0) {
        return "";
    }
    return unsafe { ptr.?[0..len] };
}

pub struct Proxy {
    host: OwnedBytes = OwnedBytes{},
    port: u16 = 80,
    scheme: HttpScheme = .Http,
    authorization: OwnedBytes? = null,
    headers: HeadersGuard = HeadersGuard{},
    /// With it, the options of the target are for the target alone.
    tls: TlsOptions? = null,

    static fn create(
        url: BunString,
        move tls: TlsOptions?,
        out_refusal: *OwnedBytes,
    ): Proxy?!RequestError {
        const parsed_opt = ParsedUrlGuard.parse(url);
        if (parsed_opt == null) {
            out_refusal.appendSlice("Invalid proxy URL: ")?;
            wsAppendShortened(url, out_refusal)?;
            return null;
        }
        const parsed = parsed_opt.?;
        const proto = wsUrlProtocolSlice(parsed.raw);
        let scheme: HttpScheme = .Http;
        if (wsEqAsciiIgnoreCase(proto, "https")) {
            scheme = .Https;
        } else if (wsEqAsciiIgnoreCase(proto, "http")) {
            scheme = .Http;
        } else {
            out_refusal.appendSlice("Unsupported proxy protocol \"")?;
            out_refusal.appendSlice(proto)?;
            out_refusal.appendSlice("\" (expected \"http\" or \"https\")")?;
            return null;
        }

        let host_len: usize = 0;
        let host_cap: usize = 0;
        const host_ptr = unsafe { Bun__URL__hostOwned(parsed.raw, &host_len, &host_cap) };
        const host = OwnedBytes.fromRaw(host_ptr, host_len, host_cap);
        const port = wsPortOrDefault(parsed.raw, scheme);
        const auth = wsBasicAuthorization(parsed.raw)?;
        const headers = HeadersGuard.createDefault();

        return Proxy{
            host: move host,
            port: port,
            scheme: scheme,
            authorization: move auth,
            headers: move headers,
            tls: move tls,
        };
    }

    ~init() {}
}

/// The URL and the protocols, validated.
pub struct Target {
    url: ParsedUrlGuard = ParsedUrlGuard{},
    /// Of the opening handshake.
    scheme: HttpScheme = .Http,
    resource: OwnedBytes = OwnedBytes{},
    unix_socket_path: OwnedBytes? = null,
    protocols: OwnedBytes = OwnedBytes{},

    static fn create(
        url: BunString,
        protocols: []const BunString,
        validates_protocols: bool,
        out_refusal: *OwnedBytes,
    ): Target?!RequestError {
        const parsed_opt = ParsedUrlGuard.parse(url);
        if (parsed_opt == null) {
            out_refusal.appendSlice("Invalid url for WebSocket ")?;
            wsAppendShortened(url, out_refusal)?;
            return null;
        }
        const parsed = parsed_opt.?;
        const initial_proto = wsUrlProtocolSlice(parsed.raw);
        if (wsEqAsciiIgnoreCase(initial_proto, "http")) {
            const ws_str: string = "ws";
            unsafe {
                Bun__URL__setProtocolLatin1(parsed.raw, ws_str.ptr, ws_str.len);
            }
        } else if (wsEqAsciiIgnoreCase(initial_proto, "https")) {
            const wss_str: string = "wss";
            unsafe {
                Bun__URL__setProtocolLatin1(parsed.raw, wss_str.ptr, wss_str.len);
            }
        }

        const proto = wsUrlProtocolSlice(parsed.raw);
        let scheme: HttpScheme = .Http;
        let is_unix = false;
        if (std.mem.eql(u8, proto, "ws")) {
            scheme = .Http;
        } else if (std.mem.eql(u8, proto, "wss")) {
            scheme = .Https;
        } else if (std.mem.eql(u8, proto, "ws+unix")) {
            scheme = .Http;
            is_unix = true;
        } else if (std.mem.eql(u8, proto, "wss+unix")) {
            scheme = .Https;
            is_unix = true;
        } else {
            const clean = withoutCredentials(parsed.raw);
            out_refusal.appendSlice("Wrong url scheme for WebSocket ")?;
            wsAppendShortened(clean.raw, out_refusal)?;
            return null;
        }

        if (unsafe { Bun__URL__hasFragmentIdentifier(parsed.raw) }) {
            const clean = withoutCredentials(parsed.raw);
            out_refusal.appendSlice("URL has fragment component ")?;
            wsAppendShortened(clean.raw, out_refusal)?;
            return null;
        }

        if (validates_protocols) {
            if (!wsValidateProtocols(protocols, out_refusal)?) {
                return null;
            }
        }

        let path_len: usize = 0;
        let path_cap: usize = 0;
        const path_ptr = unsafe { Bun__URL__pathnameUtf8(parsed.raw, &path_len, &path_cap) };
        const full_path = OwnedBytes.fromRaw(path_ptr, path_len, path_cap);
        const path_slice = full_path.asSlice();

        let unix_socket_path: OwnedBytes? = null;
        let req_path: string = path_slice;
        if (is_unix) {
            const colon = std.mem.indexOfScalar(u8, path_slice, ':');
            if (idx := colon) {
                unix_socket_path = OwnedBytes.fromSlice(path_slice[0..idx])?;
                req_path = path_slice[(idx + 1)..];
            } else {
                unix_socket_path = OwnedBytes.fromSlice(path_slice)?;
                req_path = "";
            }
            if (unix_socket_path != null && unix_socket_path.?.isEmpty()) {
                const clean = withoutCredentials(parsed.raw);
                out_refusal.appendSlice("Invalid url for WebSocket ")?;
                wsAppendShortened(clean.raw, out_refusal)?;
                out_refusal.appendSlice(" (missing unix socket path)")?;
                return null;
            }
        }

        let query_len: usize = 0;
        let query_cap: usize = 0;
        const query_ptr = unsafe {
            Bun__URL__queryWithQuestionMarkUtf8(parsed.raw, &query_len, &query_cap)
        };
        const query = OwnedBytes.fromRaw(query_ptr, query_len, query_cap);

        let resource = OwnedBytes.empty();
        if (req_path.len == 0 || req_path[0] != '/') {
            resource.pushByte('/')?;
        }
        resource.appendSlice(req_path)?;
        resource.appendSlice(query.asSlice())?;

        let joined = OwnedBytes.empty();
        let idx: usize = 0;
        while (idx < protocols.len) : (idx += 1) {
            if (idx > 0) {
                joined.appendSlice(", ")?;
            }
            const proto_utf8 = wsStringToUtf8(protocols[idx]);
            joined.appendSlice(proto_utf8.asSlice())?;
        }

        return Target{
            url: move parsed,
            scheme: scheme,
            resource: move resource,
            unix_socket_path: move unix_socket_path,
            protocols: move joined,
        };
    }

    ~init() {}
}

pub struct Request {
    url_without_credentials: BunStringGuard = BunStringGuard{},
    host: OwnedBytes = OwnedBytes{},
    port: u16 = 80,
    scheme: HttpScheme = .Http,
    resource: OwnedBytes = OwnedBytes{},
    unix_socket_path: OwnedBytes? = null,
    protocols: OwnedBytes = OwnedBytes{},
    headers: HeadersGuard = HeadersGuard{},
    authorization: OwnedBytes? = null,
    extensions: OwnedBytes? = null,
    ssl_config: SSLConfigGuard = SSLConfigGuard{},
    rejects_unauthorized: bool = true,
    rejects_unauthorized_by_default: bool = true,
    proxy: Proxy? = null,

    /// `NO_PROXY` is for a proxy that script named too.
    fn useProxy(*_, move proxy: Proxy?) {
        if (_.unix_socket_path != null || proxy == null) {
            _.proxy = null;
            return;
        }
        const vm = unsafe { Bun__VM__get() };
        const env = unsafe { Bun__VM__envLoader(vm) };
        const host = _.host.asSlice();
        const is_no_proxy = unsafe {
            Bun__EnvLoader__isNoProxy(env, host.ptr, host.len, _.port)
        };
        if (is_no_proxy) {
            _.proxy = null;
            return;
        }
        _.proxy = move proxy;
    }

    fn proxyRejectsUnauthorized(): bool {
        if (_.proxy != null) {
            if (_.proxy.?.tls != null) {
                const tls = _.proxy.?.tls.?;
                if (tls.has_rejects_unauthorized) {
                    return tls.rejects_unauthorized;
                }
                return _.rejects_unauthorized_by_default;
            }
        }
        return _.rejects_unauthorized;
    }

    ~init() {}
}

pub struct RequestWithUrl {
    request: Request = Request{},
    url: ParsedUrlGuard = ParsedUrlGuard{},

    /// It has no headers and no proxy. The URL is handed back.
    static fn create(
        move target: Target,
        move tls: TlsOptions,
        extensions: BunString?,
    ): RequestWithUrl!RequestError {
        let host_len: usize = 0;
        let host_cap: usize = 0;
        const host_ptr = unsafe { Bun__URL__hostOwned(target.url.raw, &host_len, &host_cap) };
        let host = OwnedBytes.fromRaw(host_ptr, host_len, host_cap);
        if (host.isEmpty() && target.unix_socket_path != null) {
            host.appendSlice("localhost")?;
        }
        const vm = unsafe { Bun__VM__get() };
        const by_default = unsafe { Bun__VM__getTlsRejectUnauthorized(vm) };
        const rejects_unauthorized = if (tls.has_rejects_unauthorized)
            tls.rejects_unauthorized
        else
            by_default;

        let encoded_ext: OwnedBytes? = null;
        if (ext := extensions) {
            encoded_ext = isomorphicEncode(ext)?;
        }

        const clean_url = withoutCredentials(target.url.raw);
        const port = wsPortOrDefault(target.url.raw, target.scheme);
        const auth = wsBasicAuthorization(target.url.raw)?;
        const headers = HeadersGuard.createDefault();

        const req = Request{
            url_without_credentials: move clean_url,
            host: move host,
            port: port,
            scheme: target.scheme,
            resource: move target.resource,
            unix_socket_path: move target.unix_socket_path,
            protocols: move target.protocols,
            headers: move headers,
            authorization: move auth,
            extensions: move encoded_ext,
            ssl_config: move tls.config,
            rejects_unauthorized: rejects_unauthorized,
            rejects_unauthorized_by_default: by_default,
            proxy: null,
        };
        return RequestWithUrl{
            request: move req,
            url: move target.url,
        };
    }

    ~init() {}
}
