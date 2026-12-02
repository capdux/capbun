import bun from "bun";
import DataMod from "../../shared/Data.zig";
import NewReaderMod from "./NewReader.zig";
import NewWriterMod from "./NewWriter.zig";

const Data = DataMod.Data;
const NewReader = NewReaderMod.NewReader;
const decoderWrap = NewReaderMod.decoderWrap;
const NewWriter = NewWriterMod.NewWriter;
const writeWrap = NewWriterMod.writeWrap;
const BoringSSL = bun.BoringSSL;
const jsc = bun.jsc;
const debug = bun.Output.scoped(.Auth, .hidden);

struct DeinitGuard<T> {
    ptr: (*T!)? = null,
    ~init() {
        if (p := _.ptr) unsafe { p.deinit(); }
    }
}

struct AllocFreeGuard {
    slice: ([]u8)? = null,
    ~init() {
        if (s := _.slice) bun.default_allocator.free(s);
    }
}

struct BioFreeGuard<T> {
    ptr: T,
    ~init() {
        * = BoringSSL.c.BIO_free(_.ptr);
    }
}

struct RsaFreeGuard<T> {
    ptr: T,
    ~init() {
        BoringSSL.c.RSA_free(_.ptr);
    }
}

export struct mysql_native_password {
    pub static fn scramble(password: []const u8, nonce: []const u8): anyerror![20]u8 {
        let stage1: [20]u8 = [0; 20];
        let stage2: [20]u8 = [0; 20];
        let stage3: [20]u8 = [0; 20];
        let result: [20]u8 = [0; 20];
        if (password.len == 0) {
            return result;
        }
        if (nonce.len < 20) {
            return error.MissingAuthData;
        }

        const vm: *jsc.VirtualMachine = jsc.VirtualMachine.get();
        bun.sha.SHA1.hash(password, &stage1, vm.rareData().boringEngine());
        bun.sha.SHA1.hash(&stage1, &stage2, vm.rareData().boringEngine());

        let sha1 = bun.sha.SHA1.init();
        const _sha1_guard = DeinitGuard<@TypeOf(sha1)>{ ptr: unsafe { &sha1 } };
        sha1.update(nonce[0..8]);
        sha1.update(nonce[8..20]);
        sha1.update(&stage2);
        sha1.final(&stage3);

        let idx: usize = 0;
        while (idx < 20) {
            result[idx] = stage3[idx] ^ stage1[idx];
            idx += 1;
        }

        return result;
    }
}

export enum AuthFastStatus: u8 {
    success = 0x03,
    continue_auth = 0x04,
    _,
}

export struct AuthResponse {
    status: AuthFastStatus = .success,
    data: Data = .empty,

    pub fn deinit(*_)  {
        _.data.deinit();
    }

    pub fn decodeInternal(*_, comptime Context: type, reader: NewReader(Context)): anyerror!void {
        const status = reader.int(u8)?;
        debug("FastAuthStatus: {d}", .{status});
        _.status = @enumFromInt(status);

        const remaining: []const u8 = reader.peek();
        if (remaining.len > 0) {
            _.data = reader.read(remaining.len)?;
        }
    }

    pub const decode = decoderWrap(AuthResponse, decodeInternal).decode;
}

export struct AuthEncryptedPassword {
    password: []const u8,
    public_key: []const u8,
    nonce: []const u8,
    sequence_id: u8,

    pub fn writeInternal(comptime Context: type, writer: NewWriter(Context)): anyerror!void {
        if (_.nonce.len == 0) {
            return error.MissingAuthData;
        }
        if (_.public_key.len == 0) {
            return error.InvalidPublicKey;
        }
        let password_buf: [1024]u8 = undefined;
        let _pw_guard = AllocFreeGuard{};
        const needed_len = _.password.len + 1;
        let plain_password: []u8 = password_buf[0..0];
        if (needed_len > password_buf.len) {
            plain_password = bun.default_allocator.alloc(u8, needed_len)?;
            _pw_guard.slice = plain_password;
        } else {
            plain_password = password_buf[0..needed_len];
        }
        @memcpy(plain_password[0.._.password.len], _.password);
        plain_password[_.password.len] = 0;

        let i: usize = 0;
        while (i < plain_password.len) {
            plain_password[i] ^= _.nonce[i % _.nonce.len];
            i += 1;
        }
        BoringSSL.load();
        BoringSSL.c.ERR_clear_error();
        const bio_opt = BoringSSL.c.BIO_new_mem_buf(&_.public_key[0], @intCast(_.public_key.len));
        if (bio_opt == null) return error.InvalidPublicKey;
        const bio = bio_opt.?;
        const _bio_guard = BioFreeGuard<@TypeOf(bio)>{ ptr: bio };

        const rsa_opt = BoringSSL.c.PEM_read_bio_RSA_PUBKEY(bio, null, null, null);
        if (rsa_opt == null) {
            if (bun.Environment.isDebug) {
                BoringSSL.c.ERR_load_ERR_strings();
                BoringSSL.c.ERR_load_crypto_strings();
                let buf: [256]u8 = undefined;
                debug("Failed to read public key: {s}", .{BoringSSL.c.ERR_error_string(BoringSSL.c.ERR_get_error(), &buf)});
            }
            return error.InvalidPublicKey;
        }
        const rsa = rsa_opt.?;
        const _rsa_guard = RsaFreeGuard<@TypeOf(rsa)>{ ptr: rsa };

        const rsa_size = BoringSSL.c.RSA_size(rsa);
        let _enc_guard = AllocFreeGuard{};
        let encrypted_password_buf: [4096]u8 = undefined;
        let encrypted_password: []u8 = encrypted_password_buf[0..0];
        if (rsa_size > encrypted_password_buf.len) {
            encrypted_password = bun.default_allocator.alloc(u8, rsa_size)?;
            _enc_guard.slice = encrypted_password;
        } else {
            encrypted_password = encrypted_password_buf[0..rsa_size];
        }

        const encrypted_password_len = BoringSSL.c.RSA_public_encrypt(
            @intCast(plain_password.len),
            plain_password.ptr,
            encrypted_password.ptr,
            rsa,
            BoringSSL.c.RSA_PKCS1_OAEP_PADDING,
        );
        if (encrypted_password_len == -1) {
            return error.FailedToEncryptPassword;
        }
        const encrypted_password_slice = encrypted_password[0..@intCast(encrypted_password_len)];

        let packet = writer.start(_.sequence_id)?;
        writer.write(encrypted_password_slice)?;
        packet.end()?;
    }

    pub const write = writeWrap(AuthEncryptedPassword, writeInternal).write;
}

export struct AuthPublicKeyResponse {
    data: Data = .empty,

    pub fn deinit(*_)  {
        _.data.deinit();
    }

    pub fn decodeInternal(*_, comptime Context: type, reader: NewReader(Context)): anyerror!void {
        const remaining: []const u8 = reader.peek();
        if (remaining.len > 0) {
            _.data = reader.read(remaining.len)?;
        }
    }

    pub const decode = decoderWrap(AuthPublicKeyResponse, decodeInternal).decode;
}

export struct AuthPublicKeyRequest {
    pub fn writeInternal(comptime Context: type, writer: NewWriter(Context)): anyerror!void {
        const self_ref = _; * = self_ref;
        writer.int1(0x02)?;
    }

    pub const write = writeWrap(AuthPublicKeyRequest, writeInternal).write;
}

export struct caching_sha2_password {
    pub static fn scramble(password: []const u8, nonce: []const u8): anyerror![32]u8 {
        if (nonce.len < 20) {
            return error.MissingAuthData;
        }
        let digest1: [32]u8 = [0; 32];
        let digest2: [32]u8 = [0; 32];
        let digest3: [32]u8 = [0; 32];
        let result: [32]u8 = [0; 32];

        const vm: *jsc.VirtualMachine = jsc.VirtualMachine.get();
        bun.sha.SHA256.hash(password, &digest1, vm.rareData().boringEngine());
        bun.sha.SHA256.hash(&digest1, &digest2, vm.rareData().boringEngine());

        const combined = bun.default_allocator.alloc(u8, digest2.len + nonce.len)?;
        const _comb_guard = AllocFreeGuard{ slice: combined };
        @memcpy(combined[0..digest2.len], &digest2);
        @memcpy(combined[digest2.len..], nonce);
        bun.sha.SHA256.hash(combined, &digest3, vm.rareData().boringEngine());

        let idx: usize = 0;
        while (idx < 32) {
            result[idx] = digest1[idx] ^ digest3[idx];
            idx += 1;
        }

        return result;
    }

    pub const FastAuthStatus = AuthFastStatus;
    pub const Response = AuthResponse;
    pub const EncryptedPassword = AuthEncryptedPassword;
    pub const PublicKeyResponse = AuthPublicKeyResponse;
    pub const PublicKeyRequest = AuthPublicKeyRequest;
}

