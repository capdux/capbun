// Source: bun-v1.5.0 src/sql/postgres/handshake.rs | Eco: decouple
//! From the dial to the first ReadyForQuery: TLS negotiation, StartupMessage, authentication.

import SSLModeMod from "./SSLMode.cp";

const SSLMode = SSLModeMod.SSLMode;

const PROTOCOL_3_0: u32 = 3 << 16;
const SSL_REQUEST: [8]u8 = [0, 0, 0, 8, 4, 210, 22, 47];

// libpq's `AUTH_REQ_*`.
const AUTH_OK: u32 = 0;
const AUTH_KERBEROS_V5: u32 = 2;
const AUTH_CLEARTEXT: u32 = 3;
const AUTH_MD5_HASH: u32 = 5;
const AUTH_GSS: u32 = 7;
const AUTH_GSS_CONTINUE: u32 = 8;
const AUTH_SSPI: u32 = 9;
const AUTH_SASL: u32 = 10;
const AUTH_SASL_CONTINUE: u32 = 11;
const AUTH_SASL_FINAL: u32 = 12;

pub err HandshakeError {
    InvalidCharacter, InvalidMessage, InvalidMessageLength, InvalidServerKey, InvalidServerSignature,
    OutOfMemory, PBKDFD2, SASL_SIGNATURE_MISMATCH, SASL_SIGNATURE_INVALID_BASE64, TLSNotAvailable,
    UnexpectedMessage, UNKNOWN_AUTHENTICATION_METHOD, UNSUPPORTED_AUTHENTICATION_METHOD,
    ChannelBindingRequired, ChannelBindingFailed, SASLNoKnownMechanism, SASLIterationCountOutOfRange,
}

/// RAII dynamic byte buffer isolating allocator calls inside `unsafe`.
pub struct OwnedBuf {
    ptr: [*]u8!? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn init(): OwnedBuf { return OwnedBuf{}; }
    static fn fromSlice(data: []const u8): OwnedBuf! { let b = OwnedBuf{}; b.append(data)?; return b; }

    ~init() {
        if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }

    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len] }; return ""; }

    fn sliceMut(*_): []u8 {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }

    fn ensure(*_, extra: usize)! {
        const needed = _.len + extra;
        if (needed <= _.cap) return;
        let next_cap = if (_.cap == 0) @as(usize, 64) else _.cap * 2;
        while (next_cap < needed) next_cap *= 2;
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, next_cap)?;
            if (p := _.ptr) {
                if (_.len > 0) @memcpy(mem[0.._.len], p[0.._.len]);
                std.heap.c_allocator.free(p[0.._.cap]);
            }
            _.ptr = mem.ptr;
            _.cap = next_cap;
        }
    }

    fn push(*_, b: u8)! {
        _.ensure(1)?;
        if (p := _.ptr) { let q = p; unsafe { q[_.len] = b; } _.len += 1; }
    }

    fn append(*_, data: []const u8)! {
        if (data.len == 0) return;
        _.ensure(data.len)?;
        if (p := _.ptr) { unsafe { @memcpy(p[_.len .. _.len + data.len], data); } _.len += data.len; }
    }

    fn secureZero(*_) {
        if (p := _.ptr) unsafe { std.crypto.secureZero(u8, p[0.._.cap]); }
    }
}

/// libpq's `channel_binding`.
pub enum ChannelBinding: u8 { Disable, Prefer, Require }
pub const CHANNEL_BINDING_ALL: [3]ChannelBinding = [.Disable, .Prefer, .Require];

/// Holds all connection credential strings in a single zero-on-drop buffer.
pub struct ConnectionStrings {
    buf: OwnedBuf,
    ends: [6]usize,

    static fn init(
        user_in: []const u8, password_in: []const u8, scram_password_in: []const u8,
        database_in: []const u8, options_in: []const u8, path_in: []const u8,
    ): ConnectionStrings! {
        let buf = OwnedBuf.init();
        let ends: [6]usize = [0, 0, 0, 0, 0, 0];
        const parts: [6][]const u8 = [user_in, password_in, scram_password_in, database_in, options_in, path_in];
        let end: usize = 0;
        let idx: usize = 0;
        while (idx < 6) : (idx += 1) {
            buf.append(parts[idx])?;
            end += parts[idx].len;
            ends[idx] = end;
        }
        return ConnectionStrings{ buf: move buf, ends: ends };
    }

    ~init() { _.buf.secureZero(); _.buf.~init(); }

    fn user(): []const u8 { return _.buf.slice()[0.._.ends[0]]; }
    fn password(): []const u8 { return _.buf.slice()[_.ends[0].._.ends[1]]; }
    /// SASLprep(password), which is what SCRAM hashes.
    fn scramPassword(): []const u8 { return _.buf.slice()[_.ends[1].._.ends[2]]; }
    fn database(): []const u8 { return _.buf.slice()[_.ends[2].._.ends[3]]; }
    fn options(): []const u8 { return _.buf.slice()[_.ends[3].._.ends[4]]; }
    fn path(): []const u8 { return _.buf.slice()[_.ends[4].._.ends[5]]; }
}

pub union(enum) RefusalMessage {
    Static: string,
    Owned: OwnedBuf,

    ~init() { switch (_) { .Owned => |*b| b.~init(), .Static => {} } }
    fn slice(): string { switch (_) { .Static => |s| return s, .Owned => |b| return b.slice() } }
}

/// What the connection fails with.
pub struct Refusal {
    err_code: HandshakeError,
    message: RefusalMessage,

    static fn fromError(err_code: HandshakeError): Refusal { return Refusal{ err_code: err_code, message: RefusalMessage{ Static: "Failed to read data" } }; }
    static fn withStatic(err_code: HandshakeError, msg: string): Refusal { return Refusal{ err_code: err_code, message: RefusalMessage{ Static: msg } }; }
    static fn withOwned(err_code: HandshakeError, move msg: OwnedBuf): Refusal { return Refusal{ err_code: err_code, message: RefusalMessage{ Owned: move msg } }; }
    ~init() { _.message.~init(); }
}

pub union(enum) BoolOutcome {
    Ok: bool,
    Refused: Refusal,

    ~init() { switch (_) { .Refused => |*r| r.~init(), .Ok => {} } }
}

fn refuseBool(code: HandshakeError, msg: string): BoolOutcome { return BoolOutcome{ Refused: Refusal.withStatic(code, msg) }; }
fn errBool(code: HandshakeError): BoolOutcome { return BoolOutcome{ Refused: Refusal.fromError(code) }; }
fn errAuth(code: HandshakeError): AuthOutcome { return AuthOutcome{ Refused: Refusal.fromError(code) }; }

/// Optional TLS channel-binding context supplied by the transport layer.
pub struct TlsContext {
    has_cert_hash: bool,
    cert_hash: [64]u8,
    cert_hash_len: usize,

    fn endPointHash(): ([]const u8)? {
        if (!_.has_cert_hash) return null;
        return _.cert_hash[0.._.cert_hash_len];
    }
}

/// The channel binding flag of the GS2 header (RFC 5802 §7).
pub union(enum) Gs2 {
    N,
    Y,
    TlsServerEndPoint: OwnedBuf,

    ~init() { switch (_) { .TlsServerEndPoint => |*b| b.~init(), .N, .Y => {} } }
    fn mechanism(): []const u8 { return switch (_) { .N, .Y => "SCRAM-SHA-256", .TlsServerEndPoint => "SCRAM-SHA-256-PLUS" }; }
    fn header(): []const u8 { return switch (_) { .N => "n,,", .Y => "y,,", .TlsServerEndPoint => "p=tls-server-end-point,," }; }
    fn bindingData(): []const u8 { switch (_) { .N, .Y => return "", .TlsServerEndPoint => |b| return b.slice() } }
}

pub union(enum) Gs2Outcome {
    Ok: Gs2,
    Refused: Refusal,

    ~init() { switch (_) { .Ok => |*g| g.~init(), .Refused => |*r| r.~init() } }
}

fn offersMechanism(mechanisms: []const u8, name: []const u8): bool {
    let it = std.mem.splitScalar(u8, mechanisms, 0);
    while (offer := it.next()) { if (std.mem.eql(u8, offer, name)) return true; }
    return false;
}

/// Mirrors libpq's `pg_SASL_init` selection and refusal messages.
fn chooseGs2(mechanisms: []const u8, binding: ChannelBinding, tls: TlsContext?, asked_for_tls: bool): Gs2Outcome {
    const plus = offersMechanism(mechanisms, "SCRAM-SHA-256-PLUS") && binding != .Disable;
    const required = binding == .Require;
    if (ctx := tls) {
        if (plus) {
            if (hash := ctx.endPointHash()) {
                const owned = OwnedBuf.fromSlice(hash) catch return Gs2Outcome{ Refused: Refusal.fromError(error.OutOfMemory) };
                return Gs2Outcome{ Ok: Gs2{ TlsServerEndPoint: move owned } };
            }
            return Gs2Outcome{ Refused: Refusal.withStatic(error.ChannelBindingFailed, "could not get the hash of the server's certificate for channel binding: its signature algorithm doesn't specify a digest. Pass channelBinding: \"disable\" to connect without channel binding") };
        }
        if (required) return Gs2Outcome{ Refused: Refusal.withStatic(error.ChannelBindingRequired, "channel binding is required, but server did not offer an authentication method that supports channel binding") };
        if (!offersMechanism(mechanisms, "SCRAM-SHA-256")) return Gs2Outcome{ Refused: Refusal.withStatic(error.SASLNoKnownMechanism, "none of the server's SASL authentication mechanisms are supported") };
        return Gs2Outcome{ Ok: if (binding == .Prefer) .Y else .N };
    }
    if (required) return Gs2Outcome{ Refused: Refusal.withStatic(error.ChannelBindingRequired, "channel binding required, but SSL not in use") };
    if (plus && asked_for_tls) return Gs2Outcome{ Refused: Refusal.withStatic(error.ChannelBindingFailed, "server offered SCRAM-SHA-256-PLUS authentication over a non-SSL connection. channelBinding: \"disable\" connects without channel binding") };
    if (!offersMechanism(mechanisms, "SCRAM-SHA-256")) return Gs2Outcome{ Refused: Refusal.withStatic(error.SASLNoKnownMechanism, "none of the server's SASL authentication mechanisms are supported") };
    return Gs2Outcome{ Ok: .N };
}

struct ServerFirst {
    nonce: []const u8,
    salt: []const u8,
    iterations: []const u8,

    static fn parse(message: []const u8): ServerFirst! {
        let r: ([]const u8)? = null;
        let s: ([]const u8)? = null;
        let iter: ([]const u8)? = null;
        let it = std.mem.splitScalar(u8, message, ',');
        while (item := it.next()) {
            // RFC 5802 §5.1: mandatory extension unsupported.
            if (item.len >= 2 && item[0] == 'm' && item[1] == '=') return error.InvalidMessage;
            if (item.len <= 2) continue;
            if (item[0] == 'r') { r = item[2..]; } else if (item[0] == 's') { s = item[2..]; } else if (item[0] == 'i') { iter = item[2..]; }
        }
        return ServerFirst{ nonce: r ?? return error.InvalidMessage, salt: s ?? return error.InvalidMessage, iterations: iter ?? return error.InvalidMessage };
    }
}

pub struct ClientFirst {
    nonce: OwnedBuf,
    binding: Gs2,

    ~init() { _.nonce.~init(); _.binding.~init(); }

    static fn send(move binding: Gs2, out: *OwnedBuf): ClientFirst! {
        let random: [18]u8 = undefined;
        std.crypto.random.bytes(&random);
        let nonce_raw: [24]u8 = undefined;
        let nonce = OwnedBuf.fromSlice(std.base64.standard.Encoder.encode(&nonce_raw, &random))?;
        let data = OwnedBuf.init();
        data.append(binding.header())?;
        data.append("n=*,r=")?;
        data.append(nonce.slice())?;
        let data_len_be: [4]u8 = undefined;
        std.mem.writeInt(u32, &data_len_be, @intCast(data.len), .big);
        const parts: [4][]const u8 = [binding.mechanism(), "\x00", &data_len_be, data.slice()];
        writeFrontendMessage(out, 'p', &parts)?;
        return ClientFirst{ nonce: move nonce, binding: move binding };
    }

    fn prove(server: ServerFirst, password: []const u8, out: *OwnedBuf): AuthOutcome {
        // RFC 5802 §5.1
        if (!std.mem.startsWith(u8, server.nonce, _.nonce.slice())) return errAuth(error.InvalidMessage);
        const iterations = std.fmt.parseInt(u32, server.iterations, 10) catch return errAuth(error.InvalidCharacter);
        if (iterations < 4096 || iterations > 10_000_000) {
            let msg = OwnedBuf.init();
            let num_buf: [16]u8 = undefined;
            const num_s = std.fmt.bufPrint(&num_buf, "{d}", .{iterations}) catch "0";
            msg.append("SCRAM-SHA-256 iteration count ") catch {};
            msg.append(num_s) catch {};
            msg.append(" is out of range: it must be between 4096 and 10000000") catch {};
            return AuthOutcome{ Refused: Refusal.withOwned(error.SASLIterationCountOutOfRange, move msg) };
        }
        if (server.salt.len > 2048) return errAuth(error.InvalidMessage);
        const decoded_size = std.base64.standard.Decoder.calcSizeForSlice(server.salt) catch return errAuth(error.SASL_SIGNATURE_INVALID_BASE64);
        if (decoded_size < 1 || decoded_size > 1024) return errAuth(error.InvalidMessage);
        let salt_buf: [1024]u8 = undefined;
        std.base64.standard.Decoder.decode(salt_buf[0..decoded_size], server.salt) catch return errAuth(error.SASL_SIGNATURE_INVALID_BASE64);
        let salted: [32]u8 = undefined;
        std.crypto.pwhash.pbkdf2(&salted, password, salt_buf[0..decoded_size], iterations, std.crypto.auth.hmac.sha2.HmacSha256) catch return errAuth(error.PBKDFD2);

        let cbind_raw = OwnedBuf.init();
        cbind_raw.append(_.binding.header()) catch return errAuth(error.OutOfMemory);
        cbind_raw.append(_.binding.bindingData()) catch return errAuth(error.OutOfMemory);
        const cbind_b64_len = std.base64.standard.Encoder.calcSize(cbind_raw.len);
        let cbind_b64 = OwnedBuf.init();
        cbind_b64.ensure(cbind_b64_len) catch return errAuth(error.OutOfMemory);
        cbind_b64.len = cbind_b64_len;
        * = std.base64.standard.Encoder.encode(cbind_b64.sliceMut(), cbind_raw.slice());

        let auth_msg = OwnedBuf.init();
        const msg_parts: [12][]const u8 = [
            "n=*,r=", _.nonce.slice(), ",r=", server.nonce, ",s=", server.salt,
            ",i=", server.iterations, ",c=", cbind_b64.slice(), ",r=", server.nonce,
        ];
        for (mp of msg_parts) auth_msg.append(mp) catch return errAuth(error.OutOfMemory);

        const server_key = hmacSha256(&salted, "Server Key");
        const signature = hmacSha256(&server_key, auth_msg.slice());
        let proof = hmacSha256(&salted, "Client Key");
        let stored_key: [32]u8 = undefined;
        std.crypto.hash.sha2.Sha256.hash(&proof, &stored_key, .{});
        const client_signature = hmacSha256(&stored_key, auth_msg.slice());
        let bi: usize = 0;
        while (bi < 32) : (bi += 1) proof[bi] ^= client_signature[bi];

        let proof_b64: [44]u8 = undefined;
        const proof_slice = std.base64.standard.Encoder.encode(&proof_b64, &proof);
        let client_final = OwnedBuf.init();
        const cf_parts: [5][]const u8 = ["c=", cbind_b64.slice(), ",r=", server.nonce, ",p="];
        for (cp of cf_parts) client_final.append(cp) catch return errAuth(error.OutOfMemory);
        const final_parts: [2][]const u8 = [client_final.slice(), proof_slice];
        writeFrontendMessage(out, 'p', &final_parts) catch return errAuth(error.OutOfMemory);

        let is_bound = false;
        switch (_.binding) { .TlsServerEndPoint => is_bound = true, else => {} }
        return AuthOutcome{ Ok: Auth{ ScramFinal: .{ signature: signature, bound: is_bound } } };
    }
}

pub union(enum) Auth {
    Pending,
    PasswordSent,
    ScramFirst: ClientFirst,
    ScramFinal: struct { signature: [32]u8, bound: bool },
    ScramVerified: struct { bound: bool },
    Ok,

    ~init() { switch (_) { .ScramFirst => |*cf| cf.~init(), else => {} } }
}

union(enum) AuthOutcome {
    Ok: Auth,
    Refused: Refusal,

    ~init() { switch (_) { .Ok => |*a| a.~init(), .Refused => |*r| r.~init() } }
}

pub union(enum) Phase {
    Dialing,
    SslRequest: struct { sent: usize },
    TlsHandshake,
    Startup: Auth,
    CancelSent,
    Ready: struct { announced: bool },
    Closed: struct { in_sasl: bool },

    ~init() { switch (_) { .Startup => |*a| a.~init(), else => {} } }
}

fn writeFrontendMessage(out: *OwnedBuf, tag: u8, parts: []const []const u8)! {
    let total: usize = 4;
    for (p of parts) total += p.len;
    if (total > std.math.maxInt(u32)) return error.InvalidMessageLength;
    out.push(tag)?;
    let len_be: [4]u8 = undefined;
    std.mem.writeInt(u32, &len_be, @intCast(total), .big);
    out.append(&len_be)?;
    for (p of parts) out.append(p)?;
}

fn hmacSha256(key: []const u8, data: []const u8): [32]u8 {
    let out: [32]u8 = undefined;
    std.crypto.auth.hmac.sha2.HmacSha256.create(&out, data, key);
    return out;
}

fn md5Hex(first: []const u8, second: []const u8): [32]u8 {
    let h = std.crypto.hash.Md5.init(.{});
    h.update(first);
    h.update(second);
    let digest: [16]u8 = undefined;
    h.final(&digest);
    const hex_chars = "0123456789abcdef";
    let out: [32]u8 = undefined;
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        out[i * 2] = hex_chars[digest[i] >> 4];
        out[i * 2 + 1] = hex_chars[digest[i] & 0x0f];
    }
    return out;
}

fn unsupportedAuth(method: string): AuthOutcome {
    let msg = OwnedBuf.init();
    msg.append(method) catch {};
    msg.append(" authentication is not supported") catch {};
    return AuthOutcome{ Refused: Refusal.withOwned(error.UNSUPPORTED_AUTHENTICATION_METHOD, move msg) };
}

pub struct Handshake {
    phase: Phase,
    strings: ConnectionStrings,
    ssl_mode: SSLMode,
    channel_binding: ChannelBinding,

    static fn init(move strings: ConnectionStrings, ssl_mode: SSLMode, binding: ChannelBinding): Handshake {
        return Handshake{ phase: .Dialing, strings: move strings, ssl_mode: ssl_mode, channel_binding: binding };
    }

    ~init() { _.phase.~init(); _.strings.~init(); }

    /// Of the login that is under way or was refused.
    fn inSasl(): bool {
        switch (_.phase) {
            .Startup => |a| return switch (a) { .ScramFirst, .ScramFinal, .ScramVerified => true, else => false },
            .Closed => |c| return c.in_sasl,
            else => return false,
        }
    }

    fn pendingSslRequest(): []const u8 {
        switch (_.phase) {
            .Dialing => return &SSL_REQUEST,
            .SslRequest => |s| return if (s.sent < SSL_REQUEST.len) SSL_REQUEST[s.sent..] else "",
            else => return "",
        }
    }

    fn onSslRequestWritten(*_, written: usize) {
        let prev: usize = 0;
        switch (_.phase) {
            .Dialing => prev = 0,
            .SslRequest => |s| prev = s.sent,
            else => { return; },
        }
        _.phase = Phase{ SslRequest: .{ sent: prev + written } };
    }

    /// `true`: the TLS handshake comes next; `false`: send StartupMessage directly.
    fn onSslReply(*_, reply: u8): BoolOutcome {
        switch (_.phase) { .SslRequest => {}, else => return errBool(error.UnexpectedMessage) }
        if (reply == 'S') { _.phase = .TlsHandshake; return BoolOutcome{ Ok: true }; }
        if (reply == 'N') {
            if (_.ssl_mode == .disable || _.ssl_mode == .prefer) return BoolOutcome{ Ok: false };
            return refuseBool(error.TLSNotAvailable, "Server does not support SSL");
        }
        return errBool(error.UnexpectedMessage);
    }

    fn mayStart(): bool {
        return switch (_.phase) {
            .Dialing => _.ssl_mode == .disable,
            .SslRequest => _.ssl_mode == .disable || _.ssl_mode == .prefer,
            .TlsHandshake => true,
            else => false,
        };
    }

    fn sendStartup(*_, out: *OwnedBuf)! {
        if (!_.mayStart()) return;
        _.phase.~init();
        _.phase = Phase{ Startup: .Pending };
        const db = if (_.strings.database().len == 0) _.strings.user() else _.strings.database();
        let proto_be: [4]u8 = undefined;
        std.mem.writeInt(u32, &proto_be, PROTOCOL_3_0, .big);

        const len_offset = out.len;
        const z: u8 = 0;
        const zeros: [4]u8 = [z, z, z, z];
        out.append(&zeros)?;
        const parts: [8][]const u8 = [
            &proto_be, "user\x00", _.strings.user(), "\x00database\x00", db,
            // Startup params override server defaults (ISO, MDY for deterministic date formatting).
            "\x00client_encoding\x00UTF8\x00DateStyle\x00ISO, MDY\x00", _.strings.options(), "\x00",
        ];
        for (p of parts) out.append(p)?;
        const total = out.len - len_offset;
        if (total > std.math.maxInt(u32)) return error.InvalidMessageLength;
        let len_be: [4]u8 = undefined;
        std.mem.writeInt(u32, &len_be, @intCast(total), .big);
        @memcpy(out.sliceMut()[len_offset .. len_offset + 4], &len_be);
    }

    fn sendCancel(*_, packet: [16]u8, out: *OwnedBuf)! {
        if (_.mayStart()) { _.phase.~init(); _.phase = .CancelSent; out.append(&packet)?; }
    }

    @inline fn onReadyForQuery(*_): bool! {
        switch (_.phase) {
            .Ready => return false,
            .Startup => |a| {
                switch (a) {
                    .Ok => { _.phase.~init(); _.phase = Phase{ Ready: .{ announced: false } }; return true; },
                    else => return error.UnexpectedMessage,
                }
            },
            else => return error.UnexpectedMessage,
        }
    }

    @inline fn announce(*_): bool {
        switch (_.phase) {
            .Ready => |r| {
                if (r.announced) return false;
                _.phase = Phase{ Ready: .{ announced: true } };
                return true;
            },
            else => return false,
        }
    }

    fn close(*_) {
        const was_sasl = _.inSasl();
        _.phase.~init();
        _.phase = Phase{ Closed: .{ in_sasl: was_sasl } };
    }

    fn isStartupPending(): bool {
        return switch (_.phase) {
            .Startup => |a| switch (a) { .Pending => true, else => false },
            else => false,
        };
    }

    /// `body`: of an Authentication message. Returns `true` if a reply was written to `out`.
    fn authenticate(*_, body: []const u8, tls: TlsContext?, out: *OwnedBuf): BoolOutcome {
        let is_startup = false;
        switch (_.phase) { .Startup => is_startup = true, .Ready => {}, else => return errBool(error.UnexpectedMessage) }
        if (body.len < 4) return errBool(error.InvalidMessageLength);
        const method = std.mem.readInt(u32, body[0..4], .big);
        const data = body[4..];
        const required = _.channel_binding == .Require;
        const before = out.len;

        if ((method == AUTH_OK || method == AUTH_KERBEROS_V5 || method == AUTH_CLEARTEXT ||
            method == AUTH_GSS || method == AUTH_SSPI) && data.len > 0) return errBool(error.InvalidMessageLength);
        if ((method == AUTH_GSS_CONTINUE || method == AUTH_SASL || method == AUTH_SASL_CONTINUE ||
            method == AUTH_SASL_FINAL) && data.len == 0) return errBool(error.InvalidMessageLength);
        if (method == AUTH_MD5_HASH && data.len != 4) return errBool(error.InvalidMessageLength);

        let outcome: AuthOutcome = errAuth(error.UnexpectedMessage);
        if (method == AUTH_OK) {
            const cb_msg = "channel binding required, but server authenticated client without channel binding";
            if (is_startup) {
                switch (_.phase) {
                    .Startup => |a| {
                        switch (a) {
                            .ScramFirst, .ScramFinal => return errBool(error.UnexpectedMessage),
                            .ScramVerified => |sv| {
                                if (!sv.bound && required) return refuseBool(error.ChannelBindingRequired, cb_msg);
                                outcome = AuthOutcome{ Ok: .Ok };
                            },
                            else => {
                                if (required) return refuseBool(error.ChannelBindingRequired, cb_msg);
                                outcome = AuthOutcome{ Ok: .Ok };
                            },
                        }
                    },
                    else => {},
                }
            } else {
                if (required) return refuseBool(error.ChannelBindingRequired, cb_msg);
                outcome = AuthOutcome{ Ok: .Ok };
            }
        } else if (method == AUTH_CLEARTEXT || method == AUTH_MD5_HASH) {
            if (!_.isStartupPending()) return errBool(error.UnexpectedMessage);
            if (required) return refuseBool(error.ChannelBindingRequired, "channel binding required but not supported by server's authentication request");
            if (method == AUTH_CLEARTEXT) {
                const parts: [2][]const u8 = [_.strings.password(), "\x00"];
                writeFrontendMessage(out, 'p', &parts) catch return errBool(error.OutOfMemory);
            } else {
                const inner = md5Hex(_.strings.password(), _.strings.user());
                const outer = md5Hex(&inner, data);
                const parts: [3][]const u8 = ["md5", &outer, "\x00"];
                writeFrontendMessage(out, 'p', &parts) catch return errBool(error.OutOfMemory);
            }
            outcome = AuthOutcome{ Ok: .PasswordSent };
        } else if (method == AUTH_SASL) {
            if (!_.isStartupPending()) return errBool(error.UnexpectedMessage);
            let chosen = chooseGs2(data, _.channel_binding, tls, _.ssl_mode != .disable);
            switch (chosen) {
                .Refused => |r| return BoolOutcome{ Refused: move r },
                .Ok => |gs2| {
                    let cf = ClientFirst.send(move gs2, out) catch return errBool(error.OutOfMemory);
                    outcome = AuthOutcome{ Ok: Auth{ ScramFirst: move cf } };
                },
            }
        } else if (method == AUTH_SASL_CONTINUE) {
            const server_first = ServerFirst.parse(data) catch return errBool(error.InvalidMessage);
            switch (_.phase) {
                .Startup => |a| {
                    switch (a) {
                        .ScramFirst => |cf| outcome = cf.prove(server_first, _.strings.scramPassword(), out),
                        else => return errBool(error.UnexpectedMessage),
                    }
                },
                else => return errBool(error.UnexpectedMessage),
            }
        } else if (method == AUTH_SASL_FINAL) {
            switch (_.phase) {
                .Startup => |a| {
                    switch (a) {
                        .ScramFinal => |sf| {
                            let expected_buf: [44]u8 = undefined;
                            const expected = std.base64.standard.Encoder.encode(&expected_buf, &sf.signature);
                            if (data.len == 2 + expected.len && std.crypto.timing_safe.eql([44]u8, expected_buf, data[2..46].*)) {
                                outcome = AuthOutcome{ Ok: Auth{ ScramVerified: .{ bound: sf.bound } } };
                            } else {
                                return refuseBool(error.SASL_SIGNATURE_MISMATCH, "The server did not return the correct signature");
                            }
                        },
                        else => return errBool(error.UnexpectedMessage),
                    }
                },
                else => return errBool(error.UnexpectedMessage),
            }
        } else if (method == AUTH_KERBEROS_V5) {
            outcome = unsupportedAuth("Kerberos V5");
        } else if (method == AUTH_GSS || method == AUTH_GSS_CONTINUE) {
            outcome = unsupportedAuth("GSSAPI");
        } else if (method == AUTH_SSPI) {
            outcome = unsupportedAuth("SSPI");
        } else {
            return refuseBool(error.UNKNOWN_AUTHENTICATION_METHOD, "Unknown authentication method");
        }

        switch (outcome) {
            .Refused => |r| return BoolOutcome{ Refused: move r },
            .Ok => |next_auth| {
                if (is_startup) {
                    _.phase.~init();
                    _.phase = Phase{ Startup: move next_auth };
                }
                return BoolOutcome{ Ok: out.len != before };
            },
        }
    }
}
