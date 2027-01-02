// Source: bun-v1.5.0 src/runtime/node/quic/tls.rs | Eco: bun-only
import bun from "bun";
import * as ffi from "./ffi.cp";
import * as endpoint from "./endpoint.cp";
import * as session from "./session.cp";

const ByteList = std.array_list.Managed(u8);
const SliceList = std.array_list.Managed([]u8);

fn dupeBytes(bytes: []const u8): []u8 {
    let list = bun.handleOom(ByteList.initCapacity(bun.default_allocator, bytes.len));
    list.appendSliceAssumeCapacity(bytes);
    return bun.handleOom(list.toOwnedSlice());
}

fn dupeBytesZ(bytes: []const u8): []u8 {
    let list = bun.handleOom(ByteList.initCapacity(bun.default_allocator, bytes.len + 1));
    list.appendSliceAssumeCapacity(bytes);
    list.appendAssumeCapacity(0);
    return bun.handleOom(list.toOwnedSlice());
}

const TICKET_FORMAT_VERSION: u32 = 1;
const TRANSPORT_PARAM_ID_INITIAL_MAX_STREAMS_UNI: u64 = 0x09;
const MIN_HTTP3_UNIDIRECTIONAL_STREAMS: u64 = 3;

pub enum EarlyData { not_used, accepted, rejected }

struct SliceCursor {
    data: []const u8,

    fn takeU32BE(*_): u32? {
        if (_.data.len < 4) return null;
        const v = std.mem.readInt(u32, _.data[0..4], .big);
        _.data = _.data[4..];
        return v;
    }

    fn takeLengthPrefixed(*_): ([]const u8)? {
        const len: usize = _.takeU32BE() ?? return null;
        if (_.data.len < len) return null;
        const out = _.data[0..len];
        _.data = _.data[len..];
        return out;
    }

    fn takeVarint(*_): u64? {
        if (_.data.len == 0) return null;
        const first = _.data[0];
        const len_code = first >> 6;
        const n: usize = @as(usize, 1) << @intCast(len_code);
        if (_.data.len < n) return null;
        let v: u64 = @as(u64, first & 0x3f);
        let i: usize = 1;
        while (i < n) : (i += 1) {
            v = (v << 8) | @as(u64, _.data[i]);
        }
        _.data = _.data[n..];
        return v;
    }
}

pub struct SessionTicket {
    raw_session: []const u8,
    transport_params: []const u8,

    pub static fn parse(blob: []const u8): SessionTicket? {
        let cur = SliceCursor{ data: blob };
        const quic_version = cur.takeU32BE() ?? return null;
        const format_version = cur.takeU32BE() ?? return null;
        const raw_session = cur.takeLengthPrefixed() ?? return null;
        const transport_params = cur.takeLengthPrefixed() ?? return null;
        const is_supported = (quic_version == endpoint.QUIC_VERSION_1 || quic_version == endpoint.QUIC_VERSION_2) &&
            format_version == TICKET_FORMAT_VERSION &&
            cur.data.len == 0;
        if (!is_supported) return null;
        return SessionTicket{ raw_session: raw_session, transport_params: transport_params };
    }

    pub fn hasEnoughStreamsForHttp3(): bool {
        if (v := _.initialMaxStreamsUni()) return v >= MIN_HTTP3_UNIDIRECTIONAL_STREAMS;
        return false;
    }

    fn initialMaxStreamsUni(): u64? {
        let cur = SliceCursor{ data: _.transport_params };
        let max_streams: u64? = null;
        while (cur.data.len > 0) {
            const id = cur.takeVarint() ?? return null;
            const len = cur.takeVarint() ?? return null;
            const len_usize: usize = std.math.cast(usize, len) ?? return null;
            if (cur.data.len < len_usize) return null;
            let val = SliceCursor{ data: cur.data[0..len_usize] };
            cur.data = cur.data[len_usize..];
            if (id == TRANSPORT_PARAM_ID_INITIAL_MAX_STREAMS_UNI) {
                const is_duplicate = max_streams != null;
                max_streams = val.takeVarint() ?? return null;
                if (is_duplicate || val.data.len != 0) return null;
            }
        }
        return max_streams;
    }
}

const jsc = bun.jsc;
const ssl = bun.BoringSSL.c;
const uws = bun.uws;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
type OptCstr = cstr?;
const CstrPtrList = std.array_list.Managed(OptCstr);
let empty_ca_sentinel: [1]OptCstr = undefined;

const TLS13_AES_128_GCM_SHA256 = "TLS_AES_128_GCM_SHA256";
const TLS13_AES_256_GCM_SHA384 = "TLS_AES_256_GCM_SHA384";
const TLS13_CHACHA20_POLY1305_SHA256 = "TLS_CHACHA20_POLY1305_SHA256";

const SSL_COMPLIANCE_POLICY_FIPS_202205: c_int = 1;
const SSL_COMPLIANCE_POLICY_WPA3_192_202304: c_int = 2;

const X509_V_FLAG_CRL_CHECK: c_ulong = 0x4;
const X509_V_FLAG_CRL_CHECK_ALL: c_ulong = 0x8;

pub const X509_V_ERR_UNSPECIFIED: i32 = 1;

const SSL_EARLY_DATA_UNKNOWN: c_int = 0;
const SSL_EARLY_DATA_DISABLED: c_int = 1;
const SSL_EARLY_DATA_NO_SESSION_OFFERED: c_int = 5;

const SSL_GROUP_SECP256R1: u16 = 23;
const SSL_GROUP_SECP384R1: u16 = 24;
const SSL_GROUP_SECP521R1: u16 = 25;
const SSL_GROUP_X25519: u16 = 29;
const SSL_GROUP_X448: u16 = 30;

@c {
    fn SSL_early_data_accepted(s: *const ssl.SSL): c_int;
    fn SSL_get_early_data_reason(s: *const ssl.SSL): c_int;
    fn SSL_get_group_id(s: *const ssl.SSL): u16;
    fn SSL_get_group_name(group_id: u16): [*:0]const u8?;
    fn SSL_CTX_set_compliance_policy(ctx: *ssl.SSL_CTX, policy: c_int): c_int;
    fn Bun__X509__validationErrorCode(e: i32): [*:0]const u8?;
    fn us_x509_verify_cert(ctx: (*ssl.X509_STORE_CTX)?, purpose: c_int): c_int;
    fn X509_STORE_CTX_get_ex_data(ctx: (*ssl.X509_STORE_CTX)?, idx: c_int): *!?;
    fn us_ssl_ctx_set_verify_signature_algorithms(ctx: *ssl.SSL_CTX): c_int;
    fn us_ssl_get_certificate(s: *ssl.SSL): (*ssl.X509)?;
}

pub struct TlsConfig {
    is_server: bool = false,
    alpn: ByteList = ByteList.init(bun.default_allocator),
    servername: ([]u8)? = null,
    certs_pem: SliceList = SliceList.init(bun.default_allocator),
    keys_pem: SliceList = SliceList.init(bun.default_allocator),
    ca_pem: SliceList = SliceList.init(bun.default_allocator),
    has_ca: bool = false,
    ca_is_default: bool = false,
    crl_pem: SliceList = SliceList.init(bun.default_allocator),
    verify_peer_strict: bool = false,
    verify_hostname: bool = false,
    verify_client: bool = false,
    keylog: bool = false,
    enable_early_data: bool = true,
    ciphers: ([]u8)? = null,
    groups: ([]u8)? = null,

    ~init() {
        const alloc = bun.default_allocator;
        _.alpn.deinit();
        if (s := _.servername) bun.freeSensitive(alloc, s);
        for (p of _.certs_pem.items) bun.freeSensitive(alloc, p);
        _.certs_pem.deinit();
        for (p of _.keys_pem.items) bun.freeSensitive(alloc, p);
        _.keys_pem.deinit();
        for (p of _.ca_pem.items) bun.freeSensitive(alloc, p);
        _.ca_pem.deinit();
        for (p of _.crl_pem.items) bun.freeSensitive(alloc, p);
        _.crl_pem.deinit();
        if (c := _.ciphers) bun.freeSensitive(alloc, c);
        if (g := _.groups) bun.freeSensitive(alloc, g);
    }

    pub static fn fromJS(global: *JSGlobalObject, tls_val: JSValue, is_server: bool): bun.JSError!TlsConfig {
        let config = TlsConfig{ is_server: is_server };
        const alloc = bun.default_allocator;

        let given_ca = false;
        if (tls_val.isObject()) {
            if (v := tls_val.get(global, "ca")?) {
                if (!v.isUndefined()) {
                    given_ca = true;
                    config.has_ca = true;
                    collectPemZ(global, v, *config.ca_pem)?;
                }
            }
        }
        if (!given_ca) {
            if (default_ca := global.bunVM().rareData().tlsDefaultCA()) {
                config.has_ca = true;
                config.ca_is_default = true;
                for (cstr_ptr of default_ca) {
                    config.ca_pem.append(dupeBytesZ(std.mem.span(cstr_ptr))) catch bun.outOfMemory();
                }
            }
        }

        if (!tls_val.isObject()) {
            config.servername = dupeBytes("localhost\x00");
            return config;
        }

        if (v := tls_val.get(global, "alpn")?) {
            if (bytes := valueToBytes(global, v)?) {
                config.alpn.appendSlice(bytes) catch bun.outOfMemory();
                bun.freeSensitive(alloc, bytes);
            }
        }
        if (v := tls_val.get(global, "servername")?) {
            if (v.isString()) {
                let s = v.toBunString(global)?;
                defer s.deref();
                const utf8 = s.toUTF8(alloc);
                defer utf8.deinit();
                if (std.mem.indexOfScalar(u8, utf8.slice(), 0) != null) {
                    return global.throwInvalidArguments("servername must not contain null bytes", .{});
                }
                config.servername = dupeBytesZ(utf8.slice());
            }
        }
        if (v := tls_val.get(global, "certs")?) {
            collectPemZ(global, v, *config.certs_pem)?;
        }
        if (v := tls_val.get(global, "keys")?) {
            collectPemZ(global, v, *config.keys_pem)?;
        }
        if (v := tls_val.get(global, "crl")?) {
            collectPemZ(global, v, *config.crl_pem)?;
        }
        if (v := tls_val.get(global, "verifyPeerStrict")?) {
            config.verify_peer_strict = v.toBoolean();
        }
        if (v := tls_val.get(global, "verifyHostname")?) {
            config.verify_hostname = v.toBoolean();
        }
        if (v := tls_val.get(global, "verifyClient")?) {
            config.verify_client = v.toBoolean();
        }
        if (v := tls_val.get(global, "keylog")?) {
            config.keylog = v.toBoolean();
        }
        if (v := tls_val.get(global, "enableEarlyData")?) {
            if (!v.isUndefined()) {
                config.enable_early_data = v.toBoolean();
            }
        }
        if (v := tls_val.get(global, "ciphers")?) {
            if (v.isString()) {
                let s = v.toBunString(global)?;
                defer s.deref();
                const utf8 = s.toUTF8(alloc);
                defer utf8.deinit();
                config.ciphers = dupeBytes(utf8.slice());
            }
        }
        if (v := tls_val.get(global, "groups")?) {
            if (v.isString()) {
                let s = v.toBunString(global)?;
                defer s.deref();
                const utf8 = s.toUTF8(alloc);
                defer utf8.deinit();
                if (std.mem.indexOfScalar(u8, utf8.slice(), 0) != null) {
                    return global.throwInvalidArguments("groups must not contain null bytes", .{});
                }
                config.groups = dupeBytesZ(utf8.slice());
            }
        }
        if (config.servername == null) {
            config.servername = dupeBytes("localhost\x00");
        }
        return config;
    }
}

fn valueToBytes(global: *JSGlobalObject, value: JSValue): bun.JSError!([]u8)? {
    if (value.isEmptyOrUndefinedOrNull()) return null;
    const alloc = bun.default_allocator;
    if (value.isString()) {
        let s = value.toBunString(global)?;
        defer s.deref();
        const utf8 = s.toUTF8(alloc);
        defer utf8.deinit();
        return dupeBytes(utf8.slice());
    }
    if (buf := value.asArrayBuffer(global)) {
        return dupeBytes(buf.byteSlice());
    }
    return null;
}

fn valueToBytesZ(global: *JSGlobalObject, value: JSValue): bun.JSError!([]u8)? {
    if (value.isEmptyOrUndefinedOrNull()) return null;
    const alloc = bun.default_allocator;
    if (value.isString()) {
        let s = value.toBunString(global)?;
        defer s.deref();
        const utf8 = s.toUTF8(alloc);
        defer utf8.deinit();
        return dupeBytesZ(utf8.slice());
    }
    if (buf := value.asArrayBuffer(global)) {
        return dupeBytesZ(buf.byteSlice());
    }
    return null;
}

fn collectPemZ(global: *JSGlobalObject, value: JSValue, out: *SliceList)! {
    if (value.isArray()) {
        const len = value.getLength(global)?;
        let i: u32 = 0;
        while (i < len) : (i += 1) {
            const elem = value.getIndex(global, i)?;
            if (bytes := valueToBytesZ(global, elem)?) {
                out.append(bytes) catch bun.outOfMemory();
            }
        }
    } else if (bytes := valueToBytesZ(global, value)?) {
        out.append(bytes) catch bun.outOfMemory();
    }
}

fn toCstrPtrs(items: [][]u8): CstrPtrList {
    let list = bun.handleOom(CstrPtrList.initCapacity(bun.default_allocator, items.len));
    for (item of items) {
        list.appendAssumeCapacity(unsafe { item.ptr as [*:0]const u8 });
    }
    return list;
}

fn clientSessionIdContext(
    options: *const uws.SocketContext.BunSocketContextOptions,
    config: *const TlsConfig,
): [32]u8 {
    let id = options.digest();
    let hasher = bun.sha.Hashers.SHA256.init();
    hasher.update(&id);
    if (!config.has_ca) {
        hasher.update(uws.SocketContext.BunSocketContextOptions.defaultCaStoreDigest());
    }
    const flags: [2]u8 = [
        if (config.verify_peer_strict) @as(u8, 1) else @as(u8, 0),
        if (config.verify_hostname) @as(u8, 1) else @as(u8, 0),
    ];
    hasher.update(&flags);
    if (sn := config.servername) {
        hasher.update(sn);
    }
    hasher.final(&id);
    return id;
}

fn bindHostOrIp(param: *ssl.X509_VERIFY_PARAM, host: []const u8): c_int {
    if (ip4 := std.net.Address.parseIp4(host, 0) catch null) {
        let addr_val = ip4.in.sa.addr;
        const bytes = std.mem.asBytes(unsafe { &addr_val });
        return ssl.X509_VERIFY_PARAM_set1_ip(param, unsafe { &bytes[0] }, 4);
    }
    if (std.mem.indexOfScalar(u8, host, '%') == null) {
        if (ip6 := std.net.Address.parseIp6(host, 0) catch null) {
            const bytes = ip6.in6.sa.addr;
            return ssl.X509_VERIFY_PARAM_set1_ip(param, unsafe { &bytes[0] }, 16);
        }
    }
    return ssl.X509_VERIFY_PARAM_set1_host(param, unsafe { host.ptr as [*]const u8 }, host.len);
}

fn tls13PolicyForCiphers(ciphers: []const u8): c_int? {
    let has_128 = false;
    let has_256 = false;
    let has_chacha = false;
    let it = std.mem.splitScalar(u8, ciphers, ':');
    while (name := it.next()) {
        if (std.mem.eql(u8, name, TLS13_AES_128_GCM_SHA256)) {
            has_128 = true;
        } else if (std.mem.eql(u8, name, TLS13_AES_256_GCM_SHA384)) {
            has_256 = true;
        } else if (std.mem.eql(u8, name, TLS13_CHACHA20_POLY1305_SHA256)) {
            has_chacha = true;
        }
    }
    if (has_256 && !has_128 && !has_chacha) {
        return SSL_COMPLIANCE_POLICY_WPA3_192_202304;
    } else if (!has_chacha && (has_128 || has_256)) {
        return SSL_COMPLIANCE_POLICY_FIPS_202205;
    }
    return null;
}

pub struct EarlyDataInfo {
    attempted: bool,
    accepted: bool,
}

pub fn earlyDataInfo(ssl_ptr: (*ssl.SSL)?): EarlyDataInfo {
    const s = ssl_ptr ?? return EarlyDataInfo{ attempted: false, accepted: false };
    const accepted = SSL_early_data_accepted(s) != 0;
    const reason = SSL_get_early_data_reason(s);
    const attempted = accepted ||
        (reason != SSL_EARLY_DATA_UNKNOWN &&
            reason != SSL_EARLY_DATA_DISABLED &&
            reason != SSL_EARLY_DATA_NO_SESSION_OFFERED);
    return EarlyDataInfo{ attempted: attempted, accepted: accepted };
}

pub struct AlpnBox {
    bytes: []u8,
    ~init() {
        if (_.bytes.len > 0) {
            bun.freeSensitive(bun.default_allocator, _.bytes);
            _.bytes = "";
        }
    }
}

pub struct TlsContext {
    ctx: (*ssl.SSL_CTX)? = null,
    _alpn: (*AlpnBox)? = null,
    is_client: bool = false,
    session_id_context: [32]u8 = @splat(0),

    ~init() {
        if (c := _.ctx) {
            ssl.SSL_CTX_free(c);
            _.ctx = null;
        }
        if (a := _._alpn) {
            bun.destroy(a);
            _._alpn = null;
        }
    }

    pub static fn create(global: *JSGlobalObject, config: *const TlsConfig): bun.JSError!TlsContext {
        let reason: []const u8 = "";
        return TlsContext.initWithReason(config, *reason) catch {
            return global.ERR(.INVALID_STATE, "Failed to create TLS context: {s}", .{reason}).throw();
        };
    }

    pub static fn init(config: *const TlsConfig): TlsContext! {
        let ignored: []const u8 = "";
        return TlsContext.initWithReason(config, *ignored);
    }

    static fn initWithReason(config: *const TlsConfig, out_reason: *([]const u8)): TlsContext! {
        let cert_ptrs = toCstrPtrs(config.certs_pem.items);
        defer cert_ptrs.deinit();
        let key_ptrs = toCstrPtrs(config.keys_pem.items);
        defer key_ptrs.deinit();
        let ca_ptrs = toCstrPtrs(config.ca_pem.items);
        defer ca_ptrs.deinit();
        let crl_ptrs = toCstrPtrs(config.crl_pem.items);
        defer crl_ptrs.deinit();

        let opts = uws.SocketContext.BunSocketContextOptions{
            .min_version = @intCast(ssl.TLS1_3_VERSION),
            .max_version = @intCast(ssl.TLS1_3_VERSION),
        };
        if (cert_ptrs.items.len > 0) {
            opts.cert = unsafe { @ptrCast(cert_ptrs.items.ptr) };
            opts.cert_count = @intCast(cert_ptrs.items.len);
        }
        if (key_ptrs.items.len > 0) {
            opts.key = unsafe { @ptrCast(key_ptrs.items.ptr) };
            opts.key_count = @intCast(key_ptrs.items.len);
        }
        if (config.has_ca) {
            if (ca_ptrs.items.len > 0) {
                opts.ca = unsafe { @ptrCast(ca_ptrs.items.ptr) };
                opts.ca_count = @intCast(ca_ptrs.items.len);
            } else {
                opts.ca = unsafe { @ptrCast(&empty_ca_sentinel[0]) };
                opts.ca_count = 0;
            }
        }
        if (crl_ptrs.items.len > 0) {
            opts.crl = unsafe { @ptrCast(crl_ptrs.items.ptr) };
            opts.crl_count = @intCast(crl_ptrs.items.len);
        }

        let uws_err: uws.create_bun_socket_error_t = .none;
        const ctx_opt = uws.SocketContext.BunSocketContextOptions.createSSLContext(opts, unsafe { &uws_err });
        if (ctx_opt == null) {
            const err_code = ssl.ERR_get_error();
            const reason_ptr: [*:0]const u8? = ssl.ERR_reason_error_string(err_code);
            ssl.ERR_clear_error();
            if (r := uws_err.message()) {
                out_reason.* = r;
            } else if (rp := reason_ptr) {
                out_reason.* = std.mem.span(rp);
            }
            return error.TlsContextError;
        }
        const ctx = ctx_opt.?;
        let res = TlsContext{ ctx: ctx };
        errdefer res.~init();

        ssl.SSL_CTX_set_cert_verify_callback(ctx, quicCertVerifyCb, null);

        if (!config.is_server) {
            const sid_ctx = clientSessionIdContext(unsafe { &opts }, config);
            if (ssl.SSL_CTX_set_session_id_context(ctx, unsafe { &sid_ctx[0] }, sid_ctx.len) != 1) {
                out_reason.* = "failed to set session ID context";
                return error.TlsContextError;
            }
            res.is_client = true;
            res.session_id_context = sid_ctx;
        } else if (config.ca_is_default) {
            ssl.SSL_CTX_set_client_CA_list(ctx, null);
        }

        if (ciphers := config.ciphers) {
            if (policy := tls13PolicyForCiphers(ciphers)) {
                if (SSL_CTX_set_compliance_policy(ctx, policy) != 1 ||
                    ssl.SSL_CTX_set_min_proto_version(ctx, ssl.TLS1_3_VERSION) != 1 ||
                    ssl.SSL_CTX_set_max_proto_version(ctx, ssl.TLS1_3_VERSION) != 1 ||
                    us_ssl_ctx_set_verify_signature_algorithms(ctx) != 1)
                {
                    out_reason.* = "failed to apply cipher policy";
                    return error.TlsContextError;
                }
            }
        }
        if (groups := config.groups) {
            if (ssl.SSL_CTX_set1_groups_list(ctx, unsafe { groups.ptr as [*:0]const u8 }) != 1) {
                out_reason.* = "invalid TLS groups list";
                return error.TlsContextError;
            }
        }

        ssl.SSL_CTX_set_early_data_enabled(ctx, if (config.enable_early_data) 1 else 0);
        if (config.keylog) {
            ssl.SSL_CTX_set_keylog_callback(ctx, keylogCb);
        }

        if (config.is_server) {
            if (config.verify_client) {
                ssl.SSL_CTX_set_verify(ctx, ssl.SSL_VERIFY_PEER, null);
            }
            if (config.alpn.items.len > 0) {
                const copy = dupeBytes(config.alpn.items);
                const boxed = bun.@"new"(AlpnBox, .{ .bytes = copy });
                ssl.SSL_CTX_set_alpn_select_cb(ctx, alpnSelectCb, unsafe { boxed as *! });
                res._alpn = boxed;
            }
        } else {
            if (config.alpn.items.len > 0) {
                if (ssl.SSL_CTX_set_alpn_protos(ctx, config.alpn.items.ptr, @intCast(config.alpn.items.len)) != 0) {
                    out_reason.* = "failed to set ALPN protocols";
                    return error.TlsContextError;
                }
            }
            const mode: c_int = if (config.verify_peer_strict) ssl.SSL_VERIFY_PEER else ssl.SSL_VERIFY_NONE;
            ssl.SSL_CTX_set_verify(ctx, mode, null);
            if (config.verify_hostname) {
                if (config.servername == null) {
                    out_reason.* = "verifyHostname requires a non-empty servername";
                    return error.TlsContextError;
                }
                const servername = config.servername.?;
                const host = if (servername.len > 0 && servername[servername.len - 1] == 0)
                    servername[0 .. servername.len - 1]
                else
                    servername;
                if (host.len == 0) {
                    out_reason.* = "verifyHostname requires a non-empty servername";
                    return error.TlsContextError;
                }
                const param = ssl.SSL_CTX_get0_param(ctx) ?? return error.TlsContextError;
                if (bindHostOrIp(param, host) != 1) {
                    out_reason.* = "failed to bind hostname for certificate verification";
                    return error.TlsContextError;
                }
            }
        }

        ssl.ERR_clear_error();
        return res;
    }

    pub fn raw(): (*ffi.SSL_CTX)? {
        return unsafe { @ptrCast(_.ctx) };
    }

    pub fn canResume(ticket: *const SessionTicket): bool {
        if (!_.is_client) return false;
        if (ticket.raw_session.len == 0) return false;
        let p: [*c]const u8 = unsafe { ticket.raw_session.ptr };
        const sess = ssl.d2i_SSL_SESSION(null, unsafe { &p }, @intCast(ticket.raw_session.len));
        ssl.ERR_clear_error();
        const s = sess ?? return false;
        defer ssl.SSL_SESSION_free(s);
        let id_len: c_uint = 0;
        const id_ptr = ssl.SSL_SESSION_get0_id_context(s, unsafe { &id_len });
        if (id_ptr == null || id_len != 32) return false;
        const slice = unsafe { id_ptr[0..32] };
        const expected: [32]u8 = _.session_id_context;
        return std.mem.eql(u8, slice, &expected);
    }

    pub static fn alpnCstr(config: *const TlsConfig): []u8 {
        if (config.alpn.items.len < 2) return "";
        const n = @min(@as(usize, config.alpn.items[0]), config.alpn.items.len - 1);
        return dupeBytesZ(config.alpn.items[1 .. 1 + n]);
    }
}

fn quicCertVerifyCb(ctx: (*ssl.X509_STORE_CTX)?, arg: *!?) callconv(.c): c_int {
    * = arg;
    if (c := ctx) {
        * = ssl.X509_VERIFY_PARAM_clear_flags(ssl.X509_STORE_CTX_get0_param(c), ssl.X509_V_FLAG_TRUSTED_FIRST);
    }
    const s = X509_STORE_CTX_get_ex_data(ctx, ssl.SSL_get_ex_data_X509_STORE_CTX_idx());
    const purpose: c_int = if (s != null && ssl.SSL_is_server(unsafe { @ptrCast(s) }) != 0) 1 else 2;
    const ok = us_x509_verify_cert(ctx, purpose);
    if (ok != 1) {
        if (c := ctx) {
            if (ssl.X509_STORE_CTX_get_error(c) == ssl.X509_V_ERR_UNABLE_TO_VERIFY_LEAF_SIGNATURE) {
                ssl.X509_STORE_CTX_set_error(c, ssl.X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY);
            }
        }
    }
    return ok;
}

fn keylogCb(ssl_ptr: (*const ssl.SSL)?, line: [*:0]const u8?) callconv(.c) {
    const l = line ?? return;
    const s = ssl_ptr ?? return;
    const line_slice = std.mem.span(l);
    const bytes = dupeBytes(line_slice);
    const conn_opt = ffi.lsquic_ssl_to_conn(unsafe { s as *const ! });
    if (conn_opt == null) {
        bun.freeSensitive(bun.default_allocator, bytes);
        return;
    }
    const conn = conn_opt.?;
    const ctx = ffi.lsquic_conn_get_ctx(conn);
    if (ctx == null) {
        const peer_ctx = ffi.lsquic_conn_get_peer_ctx(conn, null);
        if (ep := ffi.ctxRef(endpoint.QuicEndpoint, peer_ctx)) {
            let local: *const std.posix.sockaddr = undefined;
            let peer: *const std.posix.sockaddr = undefined;
            if (ffi.lsquic_conn_get_sockaddr(conn, unsafe { &local }, unsafe { &peer }) == 0) {
                const peer_addr = endpoint.storedAddrFromSockaddr(peer);
                ep.bufferEarlyKeylog(unsafe { @constCast(s) as *! }, peer_addr, bytes);
                return;
            }
        }
        bun.freeSensitive(bun.default_allocator, bytes);
        return;
    }
    if (sess := ffi.ctxRef(session.QuicSession, ctx)) {
        sess.pushKeylogEvent(bytes);
    } else {
        bun.freeSensitive(bun.default_allocator, bytes);
    }
}

fn alpnSelectCb(
    _ssl: (*ssl.SSL)?,
    out: [*c][*c]const u8,
    outlen: [*c]u8,
    inbuf: [*c]const u8,
    inlen: c_uint,
    arg: *!?,
) callconv(.c): c_int {
    * = _ssl;
    const alpn_box = ffi.ctxRef(AlpnBox, arg) ?? return ssl.SSL_TLSEXT_ERR_NOACK;
    if (ssl.SSL_select_next_proto(
        unsafe { @as([*c][*c]u8, @ptrCast(out)) },
        outlen,
        alpn_box.bytes.ptr,
        @intCast(alpn_box.bytes.len),
        inbuf,
        inlen,
    ) == ssl.OPENSSL_NPN_NEGOTIATED) {
        return ssl.SSL_TLSEXT_ERR_OK;
    }
    return ssl.SSL_TLSEXT_ERR_ALERT_FATAL;
}

pub fn negotiatedAlpn(ssl_ptr: (*ssl.SSL)?): ([]u8)? {
    const s = ssl_ptr ?? return null;
    let data: [*c]const u8 = undefined;
    let len: u32 = 0;
    ssl.SSL_get0_alpn_selected(s, unsafe { &data }, unsafe { &len });
    if (data == null || len == 0) return null;
    const slice = unsafe { data[0..len] };
    return dupeBytes(slice);
}

pub struct ValidationErrorStrings {
    name: []const u8,
    reason: []const u8,
}

pub fn validationErrorStrings(code: i32): ValidationErrorStrings {
    const name_ptr = Bun__X509__validationErrorCode(code);
    const name = if (p := name_ptr) std.mem.span(p) else "UNSPECIFIED";
    const reason_ptr = ssl.X509_verify_cert_error_string(@intCast(code));
    const reason = if (p := reason_ptr) std.mem.span(p) else "";
    return ValidationErrorStrings{ name: name, reason: reason };
}

pub fn validationError(ssl_ptr: (*ssl.SSL)?): ValidationErrorStrings? {
    const s = ssl_ptr ?? return null;
    const code = ssl.SSL_get_verify_result(s);
    if (code == 0) return null;
    return validationErrorStrings(@intCast(code));
}

pub struct EphemeralKeyInfo {
    kind: []const u8,
    name: ([]const u8)?,
    bits: u32,
}

pub fn ephemeralKeyInfo(ssl_ptr: (*ssl.SSL)?): EphemeralKeyInfo? {
    const s = ssl_ptr ?? return null;
    const group = SSL_get_group_id(s);
    if (group == 0) return null;
    const name_ptr = SSL_get_group_name(group);
    const name: ([]const u8)? = if (p := name_ptr) std.mem.span(p) else null;
    const bits: u32 = switch (group) {
        SSL_GROUP_X25519 => 253,
        SSL_GROUP_X448 => 448,
        SSL_GROUP_SECP256R1 => 256,
        SSL_GROUP_SECP384R1 => 384,
        SSL_GROUP_SECP521R1 => 521,
        else => 0,
    };
    return EphemeralKeyInfo{ kind: "ECDH", name: name, bits: bits };
}

pub fn localCertificateDer(ssl_ptr: (*ssl.SSL)?): ([]u8)? {
    const s = ssl_ptr ?? return null;
    const cert = us_ssl_get_certificate(s) ?? return null;
    let der: [*]u8? = null;
    const len = ssl.i2d_X509(cert, unsafe { @ptrCast(&der) });
    if (len <= 0 || der == null) return null;
    const slice = unsafe { der.?[0..@intCast(len)] };
    const copy = dupeBytes(slice);
    ssl.OPENSSL_free(unsafe { der.? as *! });
    return copy;
}

pub fn peerCertificateDer(ssl_ptr: (*ssl.SSL)?): ([]u8)? {
    const s = ssl_ptr ?? return null;
    const cert = ssl.SSL_get_peer_certificate(s) ?? return null;
    defer ssl.X509_free(cert);
    let der: [*]u8? = null;
    const len = ssl.i2d_X509(cert, unsafe { @ptrCast(&der) });
    if (len <= 0 || der == null) return null;
    const slice = unsafe { der.?[0..@intCast(len)] };
    const copy = dupeBytes(slice);
    ssl.OPENSSL_free(unsafe { der.? as *! });
    return copy;
}

pub fn leafCertificateDer(stack: *!?): ([]u8)? {
    const st = stack ?? return null;
    const sk = unsafe { st as *ssl.struct_stack_st_X509 };
    defer ssl.sk_X509_pop_free(sk, ssl.X509_free);
    const cert = ssl.sk_X509_value(sk, 0) ?? return null;
    let der: [*]u8? = null;
    const len = ssl.i2d_X509(cert, unsafe { @ptrCast(&der) });
    if (len <= 0 || der == null) return null;
    const slice = unsafe { der.?[0..@intCast(len)] };
    const copy = dupeBytes(slice);
    ssl.OPENSSL_free(unsafe { der.? as *! });
    return copy;
}
