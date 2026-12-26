// Source: bun-v1.5.0 src/sema/standalone/native_libraries.rs | Eco: standalone
//! Stand-in native C ABI symbols (SHA-256/EVP, OpenSSL, AOT, WTFString, JSC, ICU, Linux trace)
//! linked weakly when building the standalone semantic front-end without the full runtime.

pub @c struct SHA256_CTX {
    h: [8]u32,
    Nl: u32,
    Nh: u32,
    data: [64]u8,
    num: c_uint,
    md_len: c_uint,
}

pub @c struct EVP_MD {
    _opaque: u8,
}

pub @c struct ENGINE {
    _opaque: u8,
}

pub @c struct EVP_MD_CTX {
    digest: (*const EVP_MD!)?,
    engine: (*ENGINE!)?,
    flags: u64,
    md_data: [128]u8,
}

pub @c struct WTFStringImplStruct {
    ref_count: u32,
    length: u32,
}

pub @c struct BunString {
    tag: u8,
    _pad: [7]u8,
    ptr: (*const u8!)?,
    len: usize,
}

const INITIAL_HASH_VALUE: [8]u32 = [
    0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
];

const INITIAL_CONTEXT: SHA256_CTX = SHA256_CTX{
    h: INITIAL_HASH_VALUE,
    Nl: 0,
    Nh: 0,
    data: [0; 64],
    num: 0,
    md_len: 32,
};

const K: [64]u32 = [
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
];

const SHA256_MARKER: usize = 0;

let bun_stdio_tty: [3]std.atomic.Value(i32) = [
    std.atomic.Value(i32).init(0),
    std.atomic.Value(i32).init(0),
    std.atomic.Value(i32).init(0),
];

fn bytesFromRaw(ptr_opt: ([*]const u8!)?, len: usize): []const u8 {
    if (len == 0) return "";
    if (p := ptr_opt) {
        return unsafe { p[0..len] };
    }
    return "";
}

fn readBeU32(bytes: []const u8, offset: usize): u32 {
    return (@as(u32, bytes[offset]) << 24)
        | (@as(u32, bytes[offset + 1]) << 16)
        | (@as(u32, bytes[offset + 2]) << 8)
        | @as(u32, bytes[offset + 3]);
}

fn writeBeU32(dst: []u8, offset: usize, word: u32) {
    dst[offset] = @as(u8, @truncate(word >> 24));
    dst[offset + 1] = @as(u8, @truncate(word >> 16));
    dst[offset + 2] = @as(u8, @truncate(word >> 8));
    dst[offset + 3] = @as(u8, @truncate(word));
}

fn writeBeU64(dst: []u8, offset: usize, value: u64) {
    dst[offset] = @as(u8, @truncate(value >> 56));
    dst[offset + 1] = @as(u8, @truncate(value >> 48));
    dst[offset + 2] = @as(u8, @truncate(value >> 40));
    dst[offset + 3] = @as(u8, @truncate(value >> 32));
    dst[offset + 4] = @as(u8, @truncate(value >> 24));
    dst[offset + 5] = @as(u8, @truncate(value >> 16));
    dst[offset + 6] = @as(u8, @truncate(value >> 8));
    dst[offset + 7] = @as(u8, @truncate(value));
}

pub fn compress(state: *[8]u32, block: []const u8) {
    let schedule: [64]u32 = [0; 64];
    let idx: usize = 0;
    while (idx < 16) : (idx += 1) {
        schedule[idx] = readBeU32(block, idx * 4);
    }
    let t: usize = 16;
    while (t < 64) : (t += 1) {
        const x = schedule[t - 15];
        const y = schedule[t - 2];
        const small_sigma0 = std.math.rotr(u32, x, 7) ^ std.math.rotr(u32, x, 18) ^ (x >> 3);
        const small_sigma1 = std.math.rotr(u32, y, 17) ^ std.math.rotr(u32, y, 19) ^ (y >> 10);
        schedule[t] = schedule[t - 16] +% small_sigma0 +% schedule[t - 7] +% small_sigma1;
    }

    let a = state[0];
    let b = state[1];
    let c = state[2];
    let d = state[3];
    let e = state[4];
    let f = state[5];
    let g = state[6];
    let h = state[7];

    let round: usize = 0;
    while (round < 64) : (round += 1) {
        const big_sigma0 = std.math.rotr(u32, a, 2) ^ std.math.rotr(u32, a, 13) ^ std.math.rotr(u32, a, 22);
        const big_sigma1 = std.math.rotr(u32, e, 6) ^ std.math.rotr(u32, e, 11) ^ std.math.rotr(u32, e, 25);
        const choice = (e & f) ^ ((~e) & g);
        const majority = (a & b) ^ (a & c) ^ (b & c);
        const t1 = h +% big_sigma1 +% choice +% K[round] +% schedule[round];
        const t2 = big_sigma0 +% majority;
        h = g;
        g = f;
        f = e;
        e = d +% t1;
        d = c;
        c = b;
        b = a;
        a = t1 +% t2;
    }

    state[0] +%= a;
    state[1] +%= b;
    state[2] +%= c;
    state[3] +%= d;
    state[4] +%= e;
    state[5] +%= f;
    state[6] +%= g;
    state[7] +%= h;
}

pub fn bitLength(ctx: SHA256_CTX): u64 {
    return (@as(u64, ctx.Nh) << 32) | @as(u64, ctx.Nl);
}

pub fn absorb(ctx: *SHA256_CTX, input_slice: []const u8) {
    let input = input_slice;
    const added_bits: u64 = @as(u64, input.len) << 3;
    const length = bitLength(ctx) +% added_bits;
    ctx.Nl = @as(u32, @truncate(length));
    ctx.Nh = @as(u32, @truncate(length >> 32));

    const buffered: usize = @as(usize, ctx.num);
    if (buffered > 0) {
        const space = 64 - buffered;
        const taken = if (input.len < space) input.len else space;
        let i: usize = 0;
        while (i < taken) : (i += 1) {
            ctx.data[buffered + i] = input[i];
        }
        ctx.num += @as(c_uint, @intCast(taken));
        if (buffered + taken < 64) {
            return;
        }
        compress(*ctx.h, ctx.data[0..64]);
        input = input[taken..];
    }

    let pos: usize = 0;
    while (pos + 64 <= input.len) : (pos += 64) {
        compress(*ctx.h, input[pos..pos + 64]);
    }
    const rest = input[pos..];
    let j: usize = 0;
    while (j < rest.len) : (j += 1) {
        ctx.data[j] = rest[j];
    }
    ctx.num = @as(c_uint, @intCast(rest.len));
}

pub fn finish(ctx: *SHA256_CTX): [32]u8 {
    const length = bitLength(ctx);
    const length_start: usize = 64 - @as(usize, @sizeOf(u64));
    const buffered: usize = @as(usize, ctx.num);
    ctx.data[buffered] = 0x80;
    let i: usize = buffered + 1;
    while (i < 64) : (i += 1) {
        ctx.data[i] = 0;
    }
    if (buffered >= length_start) {
        compress(*ctx.h, ctx.data[0..64]);
        let z: usize = 0;
        while (z < 64) : (z += 1) {
            ctx.data[z] = 0;
        }
    }
    writeBeU64(ctx.data[0..64], length_start, length);
    compress(*ctx.h, ctx.data[0..64]);

    let digest: [32]u8 = [0; 32];
    let w: usize = 0;
    while (w < 8) : (w += 1) {
        writeBeU32(digest[0..32], w * 4, ctx.h[w]);
    }
    return digest;
}

pub fn sha256OneShot(data: []const u8): [32]u8 {
    let ctx = INITIAL_CONTEXT;
    absorb(*ctx, data);
    return finish(*ctx);
}

pub fn SHA256_Init(sha: *SHA256_CTX!): c_int {
    unsafe {
        sha.* = INITIAL_CONTEXT;
    }
    return 1;
}

pub fn SHA256_Update(sha: *SHA256_CTX!, data: (*const u8!)?, len: usize): c_int {
    const raw_ptr: ([*]const u8!)? = if (p := data) unsafe { @ptrCast(p) } else null;
    const slice = bytesFromRaw(raw_ptr, len);
    let ctx = unsafe { sha.* };
    absorb(*ctx, slice);
    unsafe {
        sha.* = ctx;
    }
    return 1;
}

pub fn SHA256_Final(out: [*]u8!, sha: *SHA256_CTX!): c_int {
    let ctx = unsafe { sha.* };
    const digest = finish(*ctx);
    unsafe {
        sha.* = ctx;
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            out[i] = digest[i];
        }
    }
    return 1;
}

pub fn EVP_sha256(): *const EVP_MD! {
    return unsafe { @ptrCast(&SHA256_MARKER) };
}

fn sha256ContextPtr(ctx: *EVP_MD_CTX!): *SHA256_CTX! {
    const expected = EVP_sha256();
    const actual = unsafe { ctx.digest };
    if (a := actual) {
        if (unsafe { @intFromPtr(a) != @intFromPtr(expected) }) {
            @panic("EVP_DigestInit has not run");
        }
    } else {
        @panic("EVP_DigestInit has not run");
    }
    return unsafe { @ptrCast(@alignCast(&ctx.md_data[0])) };
}

fn zeroEvpMdCtx(): EVP_MD_CTX {
    return EVP_MD_CTX{
        digest: null,
        engine: null,
        flags: 0,
        md_data: [0; 128],
    };
}

pub fn EVP_MD_CTX_init(ctx: *EVP_MD_CTX) {
    ctx.digest = null;
    ctx.engine = null;
    ctx.flags = 0;
    let i: usize = 0;
    while (i < 128) : (i += 1) {
        ctx.md_data[i] = 0;
    }
}

pub fn EVP_MD_CTX_cleanup(ctx: *EVP_MD_CTX!): c_int {
    unsafe {
        ctx.* = zeroEvpMdCtx();
    }
    return 1;
}

pub fn EVP_DigestInit(ctx: *EVP_MD_CTX!, md_type: *const EVP_MD!): c_int {
    if (unsafe { @intFromPtr(md_type) != @intFromPtr(EVP_sha256()) }) {
        @panic("only SHA-256 has a stand-in");
    }
    let fresh = zeroEvpMdCtx();
    fresh.digest = md_type;
    unsafe {
        ctx.* = fresh;
        const inner = sha256ContextPtr(ctx);
        inner.* = INITIAL_CONTEXT;
    }
    return 1;
}

pub fn EVP_DigestUpdate(ctx: *EVP_MD_CTX!, data: (*const u8!)?, len: usize): c_int {
    const raw_ptr: ([*]const u8!)? = if (p := data) unsafe { @ptrCast(p) } else null;
    const slice = bytesFromRaw(raw_ptr, len);
    const inner = sha256ContextPtr(ctx);
    let state = unsafe { inner.* };
    absorb(*state, slice);
    unsafe {
        inner.* = state;
    }
    return 1;
}

pub fn EVP_DigestFinal(ctx: *EVP_MD_CTX!, md_out: [*]u8!, out_size: (*c_uint!)?): c_int {
    const inner = sha256ContextPtr(ctx);
    let state = unsafe { inner.* };
    const digest = finish(*state);
    unsafe {
        inner.* = state;
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            md_out[i] = digest[i];
        }
        if (sz := out_size) {
            sz.* = 32;
        }
    }
    return EVP_MD_CTX_cleanup(ctx);
}

pub fn EVP_Digest(
    data: (*const u8!)?,
    len: usize,
    md_out: [*]u8!,
    md_out_size: (*c_uint!)?,
    md_type: *const EVP_MD!,
    _engine: (*ENGINE!)?,
): c_int {
    * = _engine;
    let context = zeroEvpMdCtx();
    const ctx_ptr: *EVP_MD_CTX! = unsafe { &context };
    * = EVP_DigestInit(ctx_ptr, md_type);
    * = EVP_DigestUpdate(ctx_ptr, data, len);
    return EVP_DigestFinal(ctx_ptr, md_out, md_out_size);
}

pub fn CRYPTO_library_init() {}
pub fn SSL_library_init(): c_int { return 1; }
pub fn SSL_load_error_strings() {}
pub fn ERR_load_BIO_strings() {}
pub fn OpenSSL_add_all_algorithms() {}

pub fn Bun__abortForRemovedFeature(feature: u16): noreturn {
    * = feature;
    @panic("removed feature was entered");
}

pub fn Bun__AOT__offsetInCode(_address: (*const u8!)?): i64 {
    * = _address;
    return -1;
}

pub fn Bun__AOT__frameAtReturnAddress(_return_address: (*const u8!)?): i64 {
    * = _return_address;
    return -1;
}

pub fn Bun__AOT__describeAddresses(
    _addresses: (*const usize!)?,
    _count: usize,
    _buffer: (*u8!)?,
    _capacity: usize,
): usize {
    * = _addresses;
    * = _count;
    * = _buffer;
    * = _capacity;
    return 0;
}

pub fn Bun__AOT__addressOfOffsetInCode(offset: usize): usize {
    * = offset;
    @panic("offset is in compiled code, and this program has none");
}

pub fn BunString__fromBytes(_bytes: (*const u8!)?, _len: usize): BunString {
    * = _bytes;
    * = _len;
    @panic("this program has no WTF strings");
}

pub fn BunString__fromLatin1(_bytes: (*const u8!)?, _len: usize): BunString {
    * = _bytes;
    * = _len;
    @panic("this program has no WTF strings");
}

pub fn BunString__fromUTF16(_units: (*const u16!)?, _len: usize): BunString {
    * = _units;
    * = _len;
    @panic("this program has no WTF strings");
}

pub fn BunString__fromUTF16ToLatin1(_units: (*const u16!)?, _len: usize): BunString {
    * = _units;
    * = _len;
    @panic("this program has no WTF strings");
}

pub fn Bun__WTFStringImpl__destroy(_target: (*const WTFStringImplStruct!)?) {
    * = _target;
    @panic("this program has no WTF strings");
}

pub fn bun_initialize_process() {
    let fd: i32 = 0;
    while (fd < 3) : (fd += 1) {
        const is_tty: i32 = if (std.posix.isatty(fd)) 1 else 0;
        bun_stdio_tty[@as(usize, @intCast(fd))].store(is_tty, .monotonic);
    }
}

pub export fn bun_remember_inherited_file_descriptors() {}

pub fn Bun__collateUTF8(
    _is_numeric_and_base: bool,
    _a: (*const u8!)?,
    _a_len: usize,
    _b: (*const u8!)?,
    _b_len: usize,
): i32 {
    * = _is_numeric_and_base;
    * = _a;
    * = _a_len;
    * = _b;
    * = _b_len;
    @panic("this program has no ICU");
}

pub fn Bun__collateUTF16(
    _is_numeric_and_base: bool,
    _a: (*const u16!)?,
    _a_len: usize,
    _b: (*const u16!)?,
    _b_len: usize,
): i32 {
    * = _is_numeric_and_base;
    * = _a;
    * = _a_len;
    * = _b;
    * = _b_len;
    @panic("this program has no ICU");
}

pub fn Bun__JSC__operationMathPow(base: f64, exponent: f64): f64 {
    if (std.math.isNan(exponent) || (@abs(base) == 1.0 && std.math.isInf(exponent))) {
        return std.math.nan(f64);
    }
    return std.math.pow(f64, base, exponent);
}

fn isJsWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0b || b == 0x0c;
}

pub fn jsStringToNumber(input: []const u8): f64 {
    let start: usize = 0;
    let end: usize = input.len;
    while (start < end && isJsWhitespace(input[start])) : (start += 1) {}
    while (end > start && isJsWhitespace(input[end - 1])) : (end -= 1) {}
    if (start == end) return 0.0;
    const trimmed = input[start..end];
    if (std.mem.eql(u8, trimmed, "Infinity") || std.mem.eql(u8, trimmed, "+Infinity")) {
        return std.math.inf(f64);
    }
    if (std.mem.eql(u8, trimmed, "-Infinity")) {
        return -std.math.inf(f64);
    }
    if (trimmed.len >= 2 && trimmed[0] == '0') {
        const prefix = trimmed[1];
        if (prefix == 'x' || prefix == 'X') {
            const parsed = std.fmt.parseInt(u64, trimmed[2..], 16) catch return std.math.nan(f64);
            return @as(f64, @floatFromInt(parsed));
        }
        if (prefix == 'b' || prefix == 'B') {
            const parsed = std.fmt.parseInt(u64, trimmed[2..], 2) catch return std.math.nan(f64);
            return @as(f64, @floatFromInt(parsed));
        }
        if (prefix == 'o' || prefix == 'O') {
            const parsed = std.fmt.parseInt(u64, trimmed[2..], 8) catch return std.math.nan(f64);
            return @as(f64, @floatFromInt(parsed));
        }
    }
    return std.fmt.parseFloat(f64, trimmed) catch std.math.nan(f64);
}

pub fn JSC__jsToNumber(text: (*const u8!)?, len: usize): f64 {
    const raw_ptr: ([*]const u8!)? = if (p := text) unsafe { @ptrCast(p) } else null;
    return jsStringToNumber(bytesFromRaw(raw_ptr, len));
}

pub fn Bun__linux_trace_init(): c_int { return 0; }

pub fn Bun__linux_trace_emit(_event_name: (*const u8!)?, _duration_ns: i64): c_int {
    * = _event_name;
    * = _duration_ns;
    return 0;
}

pub fn URL__getFileURLString(): noreturn {
    @panic("URL__getFileURLString: this program has no JavaScript engine");
}

pub fn formatDigestHex(digest: [32]u8): [64]u8 {
    const HEX = "0123456789abcdef";
    let out: [64]u8 = [0; 64];
    let i: usize = 0;
    while (i < 32) : (i += 1) {
        const b = digest[i];
        out[i * 2] = HEX[@as(usize, b >> 4)];
        out[i * 2 + 1] = HEX[@as(usize, b & 0x0f)];
    }
    return out;
}

pub fn sha256Incremental(p0: []const u8, p1: []const u8, p2: []const u8): [32]u8 {
    let ctx = INITIAL_CONTEXT;
    const sha_ptr: *SHA256_CTX! = unsafe { &ctx };
    let digest: [32]u8 = [0; 32];
    const parts: [3][]const u8 = [p0, p1, p2];
    * = SHA256_Init(sha_ptr);
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        const part = parts[i];
        const ptr: (*const u8!)? = if (part.len == 0) null else unsafe { @ptrCast(part.ptr) };
        * = SHA256_Update(sha_ptr, ptr, part.len);
    }
    const out_ptr: [*]u8! = unsafe { &digest[0] };
    * = SHA256_Final(out_ptr, sha_ptr);
    return digest;
}

pub fn evpOneShot(input: []const u8): [32]u8 {
    let digest: [32]u8 = [0; 32];
    let out_size: c_uint = 0;
    const in_ptr: (*const u8!)? = if (input.len == 0) null else unsafe { @ptrCast(input.ptr) };
    const out_ptr: [*]u8! = unsafe { &digest[0] };
    const size_ptr: *c_uint! = unsafe { &out_size };
    * = EVP_Digest(in_ptr, input.len, out_ptr, size_ptr, EVP_sha256(), null);
    return digest;
}

pub fn evpIncremental(p0: []const u8, p1: []const u8, p2: []const u8): [32]u8 {
    let ctx = zeroEvpMdCtx();
    EVP_MD_CTX_init(*ctx);
    const ctx_ptr: *EVP_MD_CTX! = unsafe { &ctx };
    let digest: [32]u8 = [0; 32];
    const parts: [3][]const u8 = [p0, p1, p2];
    * = EVP_DigestInit(ctx_ptr, EVP_sha256());
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        const part = parts[i];
        const ptr: (*const u8!)? = if (part.len == 0) null else unsafe { @ptrCast(part.ptr) };
        * = EVP_DigestUpdate(ctx_ptr, ptr, part.len);
    }
    const out_ptr: [*]u8! = unsafe { &digest[0] };
    * = EVP_DigestFinal(ctx_ptr, out_ptr, null);
    * = EVP_MD_CTX_cleanup(ctx_ptr);
    return digest;
}

pub fn verifyNistVectors(): bool {
    const empty_hex = formatDigestHex(sha256OneShot(""));
    if (!std.mem.eql(u8, empty_hex[0..64], "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")) {
        return false;
    }
    const abc_hex = formatDigestHex(sha256OneShot("abc"));
    if (!std.mem.eql(u8, abc_hex[0..64], "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")) {
        return false;
    }
    const long_hex = formatDigestHex(sha256OneShot("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"));
    if (!std.mem.eql(u8, long_hex[0..64], "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1")) {
        return false;
    }
    const inc = sha256Incremental("a", "b", "c");
    const evp = evpOneShot("abc");
    const evp_inc = evpIncremental("a", "b", "c");
    const direct = sha256OneShot("abc");
    return std.mem.eql(u8, inc[0..32], direct[0..32])
        && std.mem.eql(u8, evp[0..32], direct[0..32])
        && std.mem.eql(u8, evp_inc[0..32], direct[0..32]);
}
