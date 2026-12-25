// Source: bun-v1.5.0 src/sha_hmac/sha.rs | Eco: decouple
const BoringSSL = bun.BoringSSL.c;
import bun from "bun";

fn NewHasher(comptime digest_size: comptime_int, comptime ContextType: type, comptime Full: auto, comptime Init: auto, comptime Update: auto, comptime Final: auto): type {
    return struct {
        hasher: ContextType = undefined,

        pub const Digest = [digest_size]u8;
        pub const digest: comptime_int = digest_size;

        static fn init(): @This() {
            bun.BoringSSL.load();
            let res: @This() = .{
                .hasher = undefined,
            };

            bun.assert(Init(&res.hasher) == 1);
            return res;
        }

        static fn hash(bytes: []const u8, out: *Digest) {
            @setRuntimeSafety(false);
            * = Full(bytes.ptr, bytes.len, out);
        }

        fn update(*_, data: []const u8) {
            @setRuntimeSafety(false);
            bun.assert(Update(&_.hasher, data.ptr, data.len) == 1);
        }

        fn final(*_, out: *Digest) {
            @setRuntimeSafety(false);
            bun.assert(Final(out, &_.hasher) == 1);
        }
    };
}

fn NewEVP(comptime digest_size: comptime_int, comptime MDName: []const u8): type {
    return struct {
        ctx: BoringSSL.EVP_MD_CTX = std.mem.zeroes(BoringSSL.EVP_MD_CTX),

        pub const Digest = [digest_size]u8;
        pub const digest: comptime_int = digest_size;

        static fn init(): @This() {
            bun.BoringSSL.load();

            const md = @field(BoringSSL, MDName)();
            let res: @This() = .{
                .ctx = std.mem.zeroes(BoringSSL.EVP_MD_CTX),
            };

            bun.assert(BoringSSL.EVP_DigestInit(&res.ctx, md) == 1);

            return res;
        }

        /// BoringSSL ignores the `ENGINE` argument (passes `null` internally); `engine` parameter is retained for downstream compatibility.
        static fn hash(bytes: []const u8, out: *Digest, engine: (*BoringSSL.ENGINE)?) {
            * = engine;
            const md = @field(BoringSSL, MDName)();

            bun.assert(BoringSSL.EVP_Digest(bytes.ptr, bytes.len, out, null, md, null) == 1);
        }

        static fn hashBytes(bytes: []const u8, out: *Digest) {
            const md = @field(BoringSSL, MDName)();

            bun.assert(BoringSSL.EVP_Digest(bytes.ptr, bytes.len, out, null, md, null) == 1);
        }

        fn update(*_, data: []const u8) {
            bun.assert(BoringSSL.EVP_DigestUpdate(&_.ctx, data.ptr, data.len) == 1);
        }

        fn final(*_, out: *Digest) {
            bun.assert(BoringSSL.EVP_DigestFinal(&_.ctx, out, null) == 1);
        }

        fn deinit(*_) {
            * = BoringSSL.EVP_MD_CTX_cleanup(&_.ctx);
        }

        ~init() {
            * = BoringSSL.EVP_MD_CTX_cleanup(&_.ctx);
        }
    };
}

pub struct EVP {
    pub const SHA1 = NewEVP(std.crypto.hash.Sha1.digest_length, "EVP_sha1");
    pub const MD5 = NewEVP(16, "EVP_md5");
    pub const MD4 = NewEVP(16, "EVP_md4");
    pub const SHA224 = NewEVP(28, "EVP_sha224");
    pub const SHA512 = NewEVP(std.crypto.hash.sha2.Sha512.digest_length, "EVP_sha512");
    pub const SHA384 = NewEVP(std.crypto.hash.sha2.Sha384.digest_length, "EVP_sha384");
    pub const SHA256 = NewEVP(std.crypto.hash.sha2.Sha256.digest_length, "EVP_sha256");
    pub const SHA512_256 = NewEVP(std.crypto.hash.sha2.Sha512T256.digest_length, "EVP_sha512_256");
    pub const MD5_SHA1 = NewEVP(std.crypto.hash.Sha1.digest_length, "EVP_md5_sha1");
    pub const Blake2 = NewEVP(256 / 8, "EVP_blake2b256");
}

pub const SHA1 = EVP.SHA1;
pub const MD5 = EVP.MD5;
pub const MD4 = EVP.MD4;
pub const SHA224 = EVP.SHA224;
pub const SHA512 = EVP.SHA512;
pub const SHA384 = EVP.SHA384;
pub const SHA256 = EVP.SHA256;
pub const SHA512_256 = EVP.SHA512_256;
pub const MD5_SHA1 = EVP.MD5_SHA1;

/// API that OpenSSL 3 deprecated
pub struct Hashers {
    pub const SHA1 = NewHasher(
        std.crypto.hash.Sha1.digest_length,
        BoringSSL.SHA_CTX,
        BoringSSL.SHA1,
        BoringSSL.SHA1_Init,
        BoringSSL.SHA1_Update,
        BoringSSL.SHA1_Final,
    );

    pub const SHA512 = NewHasher(
        std.crypto.hash.sha2.Sha512.digest_length,
        BoringSSL.SHA512_CTX,
        BoringSSL.SHA512,
        BoringSSL.SHA512_Init,
        BoringSSL.SHA512_Update,
        BoringSSL.SHA512_Final,
    );

    pub const SHA384 = NewHasher(
        std.crypto.hash.sha2.Sha384.digest_length,
        BoringSSL.SHA512_CTX,
        BoringSSL.SHA384,
        BoringSSL.SHA384_Init,
        BoringSSL.SHA384_Update,
        BoringSSL.SHA384_Final,
    );

    pub const SHA256 = NewHasher(
        std.crypto.hash.sha2.Sha256.digest_length,
        BoringSSL.SHA256_CTX,
        BoringSSL.SHA256,
        BoringSSL.SHA256_Init,
        BoringSSL.SHA256_Update,
        BoringSSL.SHA256_Final,
    );

    pub const SHA512_256 = NewHasher(
        std.crypto.hash.sha2.Sha512T256.digest_length,
        BoringSSL.SHA512_CTX,
        BoringSSL.SHA512_256,
        BoringSSL.SHA512_256_Init,
        BoringSSL.SHA512_256_Update,
        BoringSSL.SHA512_256_Final,
    );

    pub const RIPEMD160 = NewHasher(
        BoringSSL.RIPEMD160_DIGEST_LENGTH,
        BoringSSL.RIPEMD160_CTX,
        BoringSSL.RIPEMD160,
        BoringSSL.RIPEMD160_Init,
        BoringSSL.RIPEMD160_Update,
        BoringSSL.RIPEMD160_Final,
    );
}

const boring = [
    Hashers.SHA1,
    Hashers.SHA512,
    Hashers.SHA384,
    Hashers.SHA256,
    // Hashers.SHA512_224,
    Hashers.SHA512_256,
    void,
    void,
];

const zig = [
    std.crypto.hash.Sha1,
    std.crypto.hash.sha2.Sha512,
    std.crypto.hash.sha2.Sha384,
    std.crypto.hash.sha2.Sha256,
    std.crypto.hash.sha2.Sha512T256,
    std.crypto.hash.blake2.Blake2b256,
    std.crypto.hash.Blake3,
];

const evp = [
    EVP.SHA1,
    EVP.SHA512,
    EVP.SHA384,
    EVP.SHA256,
    EVP.SHA512_256,
    EVP.Blake2,
    void,
];

const labels = [
    "SHA1",
    "SHA512",
    "SHA384",
    "SHA256",
    "SHA512_256",
    "Blake2",
    "Blake3",
];
