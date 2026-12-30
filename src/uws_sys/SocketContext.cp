// Source: bun-v1.5.0 src/uws_sys/SocketContext.rs | Eco: decouple
import bun from "bun";

@c {
    fn us_ssl_ctx_from_options(options: BunSocketContextOptions, err: *bun.uws.create_bun_socket_error_t): (*bun.BoringSSL.c.SSL_CTX)?;
    fn us_ssl_ctx_live_count(): i64;
    fn us_get_default_ca_store_digest(): *const [32]u8!;
    fn us_ssl_ctx_set_has_session_name(ctx: *bun.BoringSSL.c.SSL_CTX, has_name: i32);
    fn us_ssl_ctx_add_ca_cert(ctx: *bun.BoringSSL.c.SSL_CTX, content: cstr): i32;
    fn us_ssl_parse_pkcs12(
        data: [*]const u8!, len: usize, pass: cstr?,
        out_key: *([*]u8!)?, out_key_len: *usize,
        out_cert: *([*]u8!)?, out_cert_len: *usize,
        out_ca: *([*]u8!)?, out_ca_len: *usize,
        err_reason: *cstr?,
    ): i32;
}

export @extern @value class BunSocketContextOptions {
    key_file_name: cstr? = null,
    cert_file_name: cstr? = null,
    passphrase: cstr? = null,
    dh_params_file_name: cstr? = null,
    ca_file_name: cstr? = null,
    ssl_ciphers: cstr? = null,
    ssl_prefer_low_memory_usage: i32 = 0,
    key: OptCstrArr? = null,
    key_count: u32 = 0,
    cert: OptCstrArr? = null,
    cert_count: u32 = 0,
    ca: OptCstrArr? = null,
    ca_count: u32 = 0,
    secure_options: u32 = 0,
    reject_unauthorized: i32 = 0,
    request_cert: i32 = 0,
    client_renegotiation_limit: u32 = 3,
    client_renegotiation_window: u32 = 600,
    allow_partial_trust_chain: i32 = 0,
    crl: OptCstrArr? = null,
    crl_count: u32 = 0,
    sigalgs: cstr? = null,
    ecdh_curve: cstr? = null,
    session_timeout: u32 = 0,
    min_version: u16 = 0,
    max_version: u16 = 0,

    pub type SSLCtxPtr = *bun.BoringSSL.c.SSL_CTX;
    pub type OptCstr = cstr?;
    pub type OptCstrArr = [*]OptCstr;

    pub static fn createSSLContext(options: BunSocketContextOptions, err: *auto): SSLCtxPtr? {
        return us_ssl_ctx_from_options(options, err);
    }
    pub static fn liveCount(): i64 { return us_ssl_ctx_live_count(); }
    pub static fn defaultCaStoreDigest(): *const [32]u8! { return us_get_default_ca_store_digest(); }
    pub static fn setHasSessionName(ctx: *bun.BoringSSL.c.SSL_CTX, has_name: bool) {
        us_ssl_ctx_set_has_session_name(ctx, if (has_name) 1 else 0);
    }
    pub static fn addCaCert(ctx: *bun.BoringSSL.c.SSL_CTX, content: cstr): bool {
        return us_ssl_ctx_add_ca_cert(ctx, content) != 0;
    }

    pub fn readsFiles(): bool {
        return _.key_file_name != null || _.cert_file_name != null || _.dh_params_file_name != null || _.ca_file_name != null;
    }

    static fn feedZ(hp: *bun.sha.Hashers.SHA256, s: cstr?) {
        let flag: [1]u8 = .{(if (s != null) 1 else 0)};
        hp.update(&flag);
        if (p := s) hp.update(bun.sliceTo(p, 0));
        const z: u8 = 0;
        let term: [1]u8 = [z];
        hp.update(&term);
    }

    static fn feedArr(hp: *bun.sha.Hashers.SHA256, arr: OptCstrArr?, n: u32) {
        let flag: [1]u8 = .{(if (arr != null) 1 else 0)};
        hp.update(&flag);
        hp.update(std.mem.asBytes(&n));
        if (a := arr) {
            for (s of a[0..n]) feedZ(hp, s);
        }
        const z: u8 = 0;
        let term: [1]u8 = [z];
        hp.update(&term);
    }

    static fn feedPath(hp: *bun.sha.Hashers.SHA256, s: cstr?) {
        let flag: [1]u8 = .{(if (s != null) 1 else 0)};
        hp.update(&flag);
        if (p := s) {
            let path = bun.sliceTo(p, 0);
            hp.update(path);
            let meta: [3]i64 = .{0, 0, 0};
            if (path.len > 0) {
                switch (bun.sys.stat(path)) {
                    .result(st) => {
                        let mt = st.mtime();
                        meta = .{ mt.sec as i64, mt.nsec as i64, st.size as i64 };
                    },
                    .err => {},
                }
            }
            hp.update(std.mem.asBytes(&meta));
        }
        const z: u8 = 0;
        let term: [1]u8 = [z];
        hp.update(&term);
    }

    pub fn digest(): [32]u8 {
        let h = bun.sha.Hashers.SHA256.init();
        feedPath(&h, _.key_file_name);
        feedPath(&h, _.cert_file_name);
        feedZ(&h, _.passphrase);
        feedPath(&h, _.dh_params_file_name);
        feedPath(&h, _.ca_file_name);
        feedZ(&h, _.ssl_ciphers);
        h.update(std.mem.asBytes(&_.ssl_prefer_low_memory_usage));
        feedArr(&h, _.key, _.key_count);
        feedArr(&h, _.cert, _.cert_count);
        feedArr(&h, _.ca, _.ca_count);
        if (_.ca == null || _.ca_count == 0) {
            h.update(BunSocketContextOptions.defaultCaStoreDigest());
        }
        h.update(std.mem.asBytes(&_.secure_options));
        h.update(std.mem.asBytes(&_.reject_unauthorized));
        h.update(std.mem.asBytes(&_.request_cert));
        h.update(std.mem.asBytes(&_.client_renegotiation_limit));
        h.update(std.mem.asBytes(&_.client_renegotiation_window));
        h.update(std.mem.asBytes(&_.session_timeout));
        h.update(std.mem.asBytes(&_.min_version));
        h.update(std.mem.asBytes(&_.max_version));
        feedArr(&h, _.crl, _.crl_count);
        h.update(std.mem.asBytes(&_.allow_partial_trust_chain));
        feedZ(&h, _.sigalgs);
        feedZ(&h, _.ecdh_curve);
        let out: [32]u8 = undefined;
        h.final(&out);
        return out;
    }

    static fn sumArr(arr: OptCstrArr?, count: u32): usize {
        let n: usize = 0;
        if (a := arr) {
            for (k of a[0..count]) {
                if (kp := k) n += bun.sliceTo(kp, 0).len;
            }
        }
        return n;
    }

    pub fn approxCertBytes(): usize {
        return sumArr(_.key, _.key_count) + sumArr(_.cert, _.cert_count) + sumArr(_.ca, _.ca_count) + sumArr(_.crl, _.crl_count);
    }
}
