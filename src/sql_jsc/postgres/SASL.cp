import PostgresSQLConnection from "./PostgresSQLConnection.zig";
import std from "std";
import bun from "bun";

const assert = bun.assert;
const jsc = bun.jsc;
const Crypto = jsc.API.Bun.Crypto;

const nonce_byte_len = 18;
const nonce_base64_len = bun.base64.encodeLenFromSize(nonce_byte_len);
const server_signature_byte_len = 32;
const server_signature_base64_len = bun.base64.encodeLenFromSize(server_signature_byte_len);
const salted_password_byte_len = 32;
const cbind_input_max_len = 24 + bun.BoringSSL.c.EVP_MAX_MD_SIZE;
const cbind_input_base64_max_len = bun.base64.encodeLenFromSize(cbind_input_max_len);

pub enum SASLStatus {
    init,
    @"continue",
}

fn hmac(password: []const u8, data: []const u8): ([32]u8)? {
    let buf = std.mem.zeroes([bun.BoringSSL.c.EVP_MAX_MD_SIZE]u8);
    const result_opt = bun.hmac.generate(password, data, .sha256, &buf);
    if (result_opt == null) return null;
    const result = result_opt.?;
    assert(result.len == 32);
    return unsafe { buf[0..32].* };
}

@root struct SASL {
    nonce_base64_bytes: [nonce_base64_len]u8 = std.mem.zeroes([nonce_base64_len]u8),
    nonce_len: u8 = 0,

    server_signature_base64_bytes: [server_signature_base64_len]u8 = std.mem.zeroes([server_signature_base64_len]u8),
    server_signature_len: u8 = 0,

    salted_password_bytes: [salted_password_byte_len]u8 = std.mem.zeroes([salted_password_byte_len]u8),
    salted_password_created: bool = false,

    cbind_input_base64_bytes: [cbind_input_base64_max_len]u8 = std.mem.zeroes([cbind_input_base64_max_len]u8),
    cbind_input_len: u8 = 0,

    status: SASLStatus = .init,

    pub fn cbindInputBase64(*_): []const u8 {
        assert(_.cbind_input_len > 0);
        return _.cbind_input_base64_bytes[0.._.cbind_input_len];
    }

    pub fn computeSaltedPassword(*_, salt_bytes: []const u8, iteration_count: u32, connection: *PostgresSQLConnection): void! {
        _.salted_password_created = true;
        if (Crypto.EVP.pbkdf2(&_.salted_password_bytes, connection.scram_password, salt_bytes, iteration_count, .sha256) == null) {
            return err.PBKDFD2;
        }
    }

    pub fn saltedPassword(*_): []const u8 {
        assert(_.salted_password_created);
        return _.salted_password_bytes[0..salted_password_byte_len];
    }

    pub fn serverSignature(*_): []const u8 {
        assert(_.server_signature_len > 0);
        return _.server_signature_base64_bytes[0.._.server_signature_len];
    }

    pub fn computeServerSignature(*_, auth_string: []const u8): void! {
        assert(_.server_signature_len == 0);

        const server_key_opt = hmac(_.saltedPassword(), "Server Key");
        if (server_key_opt == null) return err.InvalidServerKey;
        const server_key = server_key_opt.?;
        const server_signature_bytes_opt = hmac(&server_key, auth_string);
        if (server_signature_bytes_opt == null) return err.InvalidServerSignature;
        const server_signature_bytes = server_signature_bytes_opt.?;
        _.server_signature_len = @intCast(bun.base64.encode(&_.server_signature_base64_bytes, &server_signature_bytes));
    }

    pub fn clientKey(*_): [32]u8 {
        return hmac(_.saltedPassword(), "Client Key").?;
    }

    pub fn clientKeySignature(client_key: []const u8, auth_string: []const u8): [32]u8 {
        const __unused_self = _; * = __unused_self;
        let sha_digest = std.mem.zeroes(bun.sha.SHA256.Digest);
        bun.sha.SHA256.hash(client_key, &sha_digest, jsc.VirtualMachine.get().rareData().boringEngine());
        return hmac(&sha_digest, auth_string).?;
    }

    pub fn nonce(*_): []const u8 {
        if (_.nonce_len == 0) {
            let bytes: [nonce_byte_len]u8 = std.mem.zeroes([nonce_byte_len]u8);
            bun.csprng(&bytes);
            _.nonce_len = @intCast(bun.base64.encode(&_.nonce_base64_bytes, &bytes));
        }
        return _.nonce_base64_bytes[0.._.nonce_len];
    }

    pub fn deinit(*_) {
        _.nonce_len = 0;
        _.salted_password_created = false;
        _.server_signature_len = 0;
        _.cbind_input_len = 0;
        _.status = .init;
    }
}
