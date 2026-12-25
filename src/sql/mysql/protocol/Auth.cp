// Source: bun-v1.5.0 src/sql/mysql/protocol/Auth.rs | Eco: standalone
import bun from "bun";
import DataMod from "../../shared/Data.zig";
import NewReaderMod from "./NewReader.zig";
import NewWriterMod from "./NewWriter.zig";
import PacketWriterMod from "./PacketWriter.cp";

const Data = DataMod.Data;
const NewReader = NewReaderMod.NewReader;
const decoderWrap = NewReaderMod.decoderWrap;
const NewWriter = NewWriterMod.NewWriter;
const writeWrap = NewWriterMod.writeWrap;
const ByteBuf = PacketWriterMod.ByteBuf;
const BoringSSL = bun.BoringSSL;
const jsc = bun.jsc;
const debug = bun.Output.scoped(.Auth, .hidden);

pub const NONCE_LENGTH: usize = 20;
pub type Nonce = [20]u8;

pub fn extractNonce(plugin_data: []const u8): Nonce! {
    if (plugin_data.len < NONCE_LENGTH) return error.MissingAuthData;
    let out: Nonce = [0; 20];
    @memcpy(&out, plugin_data[0..NONCE_LENGTH]);
    return out;
}

struct DeinitGuard<T> {
    ptr: (*T!)? = null,
    ~init() {
        if (p := _.ptr) unsafe { p.deinit(); }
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
        if (password.len == 0) return result;
        if (nonce.len < NONCE_LENGTH) return error.MissingAuthData;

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
        while (idx < 20) : (idx += 1) {
            result[idx] = stage3[idx] ^ stage1[idx];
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

    pub fn deinit(*_) {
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
        if (_.nonce.len == 0) return error.MissingAuthData;
        if (_.public_key.len == 0) return error.InvalidPublicKey;

        let password_buf: [1024]u8 = undefined;
        let pw_heap = ByteBuf.init();
        const needed_len = _.password.len + 1;
        let plain_password: []u8 = password_buf[0..0];
        if (needed_len > password_buf.len) {
            pw_heap.resizeZero(needed_len)?;
            plain_password = pw_heap.sliceMut();
        } else {
            plain_password = password_buf[0..needed_len];
        }
        @memcpy(plain_password[0.._.password.len], _.password);
        plain_password[_.password.len] = 0;

        let i: usize = 0;
        while (i < plain_password.len) : (i += 1) {
            plain_password[i] ^= _.nonce[i % _.nonce.len];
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

        const rsa_size: usize = @intCast(BoringSSL.c.RSA_size(rsa));
        let enc_heap = ByteBuf.init();
        let encrypted_password_buf: [4096]u8 = undefined;
        let encrypted_password: []u8 = encrypted_password_buf[0..0];
        if (rsa_size > encrypted_password_buf.len) {
            enc_heap.resizeZero(rsa_size)?;
            encrypted_password = enc_heap.sliceMut();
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
        if (encrypted_password_len == -1) return error.FailedToEncryptPassword;
        const encrypted_password_slice = encrypted_password[0..@intCast(encrypted_password_len)];

        let packet = writer.start(_.sequence_id)?;
        writer.write(encrypted_password_slice)?;
        packet.end()?;
    }

    pub const write = writeWrap(AuthEncryptedPassword, writeInternal).write;
}

export struct AuthPublicKeyResponse {
    data: Data = .empty,

    pub fn deinit(*_) {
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
        const self_ref = _;
        * = self_ref;
        writer.int1(0x02)?;
    }

    pub const write = writeWrap(AuthPublicKeyRequest, writeInternal).write;
}

export struct caching_sha2_password {
    pub const FAST_AUTH_SUCCESS: u8 = 0x03;
    pub const PERFORM_FULL_AUTHENTICATION: u8 = 0x04;

    pub static fn scramble(password: []const u8, nonce: []const u8): anyerror![32]u8 {
        if (nonce.len < NONCE_LENGTH) return error.MissingAuthData;
        let digest1: [32]u8 = [0; 32];
        let digest2: [32]u8 = [0; 32];
        let digest3: [32]u8 = [0; 32];
        let result: [32]u8 = [0; 32];

        const vm: *jsc.VirtualMachine = jsc.VirtualMachine.get();
        bun.sha.SHA256.hash(password, &digest1, vm.rareData().boringEngine());
        bun.sha.SHA256.hash(&digest1, &digest2, vm.rareData().boringEngine());

        let sha256 = bun.sha.SHA256.init();
        const _sha256_guard = DeinitGuard<@TypeOf(sha256)>{ ptr: unsafe { &sha256 } };
        sha256.update(&digest2);
        sha256.update(nonce);
        sha256.final(&digest3);

        let idx: usize = 0;
        while (idx < 32) : (idx += 1) {
            result[idx] = digest1[idx] ^ digest3[idx];
        }
        return result;
    }

    pub const FastAuthStatus = AuthFastStatus;
    pub const Response = AuthResponse;
    pub const EncryptedPassword = AuthEncryptedPassword;
    pub const PublicKeyResponse = AuthPublicKeyResponse;
    pub const PublicKeyRequest = AuthPublicKeyRequest;
}
