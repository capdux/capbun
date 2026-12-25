// Source: bun-v1.5.0 src/jsc/webcore/structured_clone/crypto_key.rs | Eco: bun-only

//! The record of a `CryptoKey`. What makes a valid key is for WebCrypto to say.

pub type JsHeap = *!?;
pub type JsString = *!?;
pub type JsCryptoKey = *!?;
pub type RawWriter = *!?;
pub type RawKeyParts = *!?;
pub type RawKeyPartsBuf = *!?;

pub const FORMAT_VERSION: u32 = 14;
pub const KEY_FORMAT_VERSION: u32 = 2;
/// The tag of a usage is the number of its bit.
pub const USAGES: u8 = 12;

pub const CURVE_X25519: u8 = 0;
pub const CURVE_ED25519: u8 = 1;

pub err CloneError {
    Invalid,
    OutOfMemory,
    Thrown,
    TerminationTaken,
}

pub enum KeyClass: u8 {
    hmac = 0,
    aes = 1,
    rsa = 2,
    ec = 3,
    raw = 4,
    okp = 5,
    akp = 6,
}

pub enum Algorithm: u8 {
    none = 0,
    rsaes_pkcs1_v15 = 1,
    rsassa_pkcs1_v15 = 2,
    rsa_pss = 3,
    rsa_oaep = 4,
    ecdsa = 5,
    ecdh = 6,
    aes_ctr = 7,
    aes_cbc = 8,
    aes_gcm = 9,
    aes_cfb = 10,
    aes_kw = 11,
    hmac = 12,
    sha1 = 13,
    sha224 = 14,
    sha256 = 15,
    sha384 = 16,
    sha512 = 17,
    hkdf = 18,
    pbkdf2 = 19,
    ed25519 = 20,
    x25519 = 21,
    sha3_256 = 22,
    sha3_384 = 23,
    sha3_512 = 24,
    chacha20_poly1305 = 25,
    ml_dsa_44 = 26,
    ml_dsa_65 = 27,
    ml_dsa_87 = 28,
    ml_kem_768 = 29,
    ml_kem_1024 = 30,
}

/// By tag.
pub const CLASSES: [7]KeyClass = [
    KeyClass.hmac,
    KeyClass.aes,
    KeyClass.rsa,
    KeyClass.ec,
    KeyClass.raw,
    KeyClass.okp,
    KeyClass.akp,
];

/// By tag.
pub const ALGORITHMS: [33]Algorithm = [
    Algorithm.rsaes_pkcs1_v15,
    Algorithm.rsassa_pkcs1_v15,
    Algorithm.rsa_pss,
    Algorithm.rsa_oaep,
    Algorithm.ecdsa,
    Algorithm.ecdh,
    Algorithm.aes_ctr,
    Algorithm.aes_cbc,
    Algorithm.none,
    Algorithm.aes_gcm,
    Algorithm.aes_cfb,
    Algorithm.aes_kw,
    Algorithm.hmac,
    Algorithm.none,
    Algorithm.sha1,
    Algorithm.sha224,
    Algorithm.sha256,
    Algorithm.sha384,
    Algorithm.sha512,
    Algorithm.none,
    Algorithm.hkdf,
    Algorithm.pbkdf2,
    Algorithm.ed25519,
    Algorithm.x25519,
    Algorithm.sha3_256,
    Algorithm.sha3_384,
    Algorithm.sha3_512,
    Algorithm.chacha20_poly1305,
    Algorithm.ml_dsa_44,
    Algorithm.ml_dsa_65,
    Algorithm.ml_dsa_87,
    Algorithm.ml_kem_768,
    Algorithm.ml_kem_1024,
];

@c pub struct RacyBytes {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
}

@c pub struct InlineText {
    bytes: RacyBytes = RacyBytes{},
    is_utf16: bool = false,
}

@c pub struct CryptoKeyProperties {
    usages: u16 = 0,
    class: KeyClass = KeyClass.hmac,
    algorithm: Algorithm = Algorithm.hmac,
    hash: Algorithm = Algorithm.none,
    is_private: bool = false,
    is_extractable: bool = false,
}

pub @c {
    fn SC__Writer__len(writer: RawWriter): usize;
    fn SC__Writer__hasFailed(writer: RawWriter): bool;
    fn SC__Writer__u32(writer: RawWriter, value: u32);
    fn SC__Writer__u8(writer: RawWriter, value: u8);
    fn SC__Writer__boolean(writer: RawWriter, value: bool);
    fn SC__Writer__slice(writer: RawWriter, ptr: [*]const u8!, len: usize);
    fn SC__Writer__counted(writer: RawWriter, bytes: RacyBytes);
    fn SC__Writer__latin1Text(writer: RawWriter, bytes: RacyBytes);
    fn SC__Writer__patchU32(writer: RawWriter, offset: usize, value: u32);

    fn SC__KeyParts__count(parts: RawKeyParts): usize;
    fn SC__KeyParts__at(parts: RawKeyParts, index: usize): RacyBytes;

    fn SC__KeyPartsBuf__create(): RawKeyPartsBuf;
    fn SC__KeyPartsBuf__push(buf: RawKeyPartsBuf, part: RacyBytes): bool;
    fn SC__KeyPartsBuf__destroy(buf: RawKeyPartsBuf);

    fn SC__JsHeap__copyText(heap: JsHeap, text: InlineText, out_err: *u8!): JsString;
    fn SC__JsHeap__tryImportCryptoKey(
        heap: JsHeap,
        props: *const CryptoKeyProperties!,
        curve: JsString,
        parts: RawKeyPartsBuf,
        out_err: *u8!,
    ): JsCryptoKey;
}

/// RAII owner for a native `KeyParts` buffer used during deserialization.
pub struct KeyPartsBuf {
    raw: RawKeyPartsBuf = null,

    static fn create(): KeyPartsBuf!CloneError {
        const ptr = unsafe { SC__KeyPartsBuf__create() };
        if (ptr == null) return CloneError.OutOfMemory;
        return KeyPartsBuf{ raw: ptr };
    }

    fn push(*_, part: RacyBytes)!CloneError {
        if (!unsafe { SC__KeyPartsBuf__push(_.raw, part) }) {
            return CloneError.OutOfMemory;
        }
    }

    fn rawHandle(): RawKeyPartsBuf {
        return _.raw;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { SC__KeyPartsBuf__destroy(_.raw); }
            _.raw = null;
        }
    }
}

/// Little-endian cursor over `RacyBytes`.
pub struct Reader {
    rest: RacyBytes,
    offset: usize = 0,

    fn remaining(): usize {
        if (_.offset >= _.rest.len) return 0;
        return _.rest.len - _.offset;
    }

    fn readByte(*_): u8!CloneError {
        if (_.remaining() < 1) return CloneError.Invalid;
        if (p := _.rest.ptr) {
            const b = unsafe { p[_.offset] };
            _.offset += 1;
            return b;
        }
        return CloneError.Invalid;
    }

    fn readU32(*_): u32!CloneError {
        if (_.remaining() < 4) return CloneError.Invalid;
        if (p := _.rest.ptr) {
            const b0: u32 = unsafe { p[_.offset] };
            const b1: u32 = unsafe { p[_.offset + 1] };
            const b2: u32 = unsafe { p[_.offset + 2] };
            const b3: u32 = unsafe { p[_.offset + 3] };
            _.offset += 4;
            return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
        }
        return CloneError.Invalid;
    }

    fn readBytes(*_, len: usize): RacyBytes!CloneError {
        if (_.remaining() < len) return CloneError.Invalid;
        if (p := _.rest.ptr) {
            const start = _.offset;
            _.offset += len;
            return RacyBytes{
                ptr: unsafe { p + start },
                len: len,
            };
        }
        if (len == 0) return RacyBytes{ ptr: null, len: 0 };
        return CloneError.Invalid;
    }

    fn readCounted(*_): RacyBytes!CloneError {
        const count = _.readU32()?;
        return _.readBytes(usize(count));
    }

    fn readInlineText(*_): InlineText!CloneError {
        const raw_len = _.readU32()?;
        const is_8bit = (raw_len & 0x8000_0000) != 0;
        const char_len = usize(raw_len & 0x7FFF_FFFF);
        if (is_8bit) {
            const bytes = _.readBytes(char_len)?;
            return InlineText{ bytes: bytes, is_utf16: false };
        }
        if (char_len > (0x7FFF_FFFF / 2)) return CloneError.Invalid;
        const bytes = _.readBytes(char_len * 2)?;
        return InlineText{ bytes: bytes, is_utf16: true };
    }
}

fn tagInClasses(item: KeyClass): u8 {
    let i: usize = 0;
    while (i < CLASSES.len) : (i += 1) {
        if (CLASSES[i] == item) return u8(i);
    }
    return 0;
}

fn tagInAlgorithms(item: Algorithm): u8 {
    let i: usize = 0;
    while (i < ALGORITHMS.len) : (i += 1) {
        if (ALGORITHMS[i] == item) return u8(i);
    }
    return 0;
}

fn boolToU8(v: bool): u8 {
    if (v) return 1;
    return 0;
}

fn popcountU16(v: u16): u32 {
    let x = v;
    let count: u32 = 0;
    while (x != 0) {
        count += u32(x & 1);
        x >>= 1;
    }
    return count;
}

fn mapFfiError(code: u8): CloneError {
    if (code == 2) return CloneError.OutOfMemory;
    if (code == 3) return CloneError.Thrown;
    if (code == 4) return CloneError.TerminationTaken;
    return CloneError.Invalid;
}

pub fn write(writer: RawWriter, key: CryptoKeyProperties, parts: RawKeyParts) {
    const alg_tag = tagInAlgorithms(key.algorithm);
    const length_at = unsafe { SC__Writer__len(writer) };
    unsafe {
        SC__Writer__u32(writer, 0);
        SC__Writer__u32(writer, FORMAT_VERSION);
        SC__Writer__u32(writer, KEY_FORMAT_VERSION);
        SC__Writer__boolean(writer, key.is_extractable);
        SC__Writer__u32(writer, popcountU16(key.usages));
    }
    let usage: u8 = 0;
    while (usage < USAGES) : (usage += 1) {
        const shift: u4 = @intCast(usage);
        if (((key.usages >> shift) & 1) != 0) {
            unsafe { SC__Writer__u8(writer, usage); }
        }
    }
    unsafe { SC__Writer__u8(writer, tagInClasses(key.class)); }

    switch (key.class) {
        .hmac => {
            const p0 = unsafe { SC__KeyParts__at(parts, 0) };
            unsafe {
                SC__Writer__counted(writer, p0);
                SC__Writer__u8(writer, tagInAlgorithms(key.hash));
            }
        },
        .aes, .raw => {
            const p0 = unsafe { SC__KeyParts__at(parts, 0) };
            unsafe {
                SC__Writer__u8(writer, alg_tag);
                SC__Writer__counted(writer, p0);
            }
        },
        .ec => {
            const p0 = unsafe { SC__KeyParts__at(parts, 0) };
            const p1 = unsafe { SC__KeyParts__at(parts, 1) };
            unsafe {
                SC__Writer__u8(writer, alg_tag);
                SC__Writer__latin1Text(writer, p0);
                SC__Writer__u8(writer, boolToU8(key.is_private));
                SC__Writer__counted(writer, p1);
            }
        },
        .akp => {
            const hdr: [2]u8 = [alg_tag, boolToU8(key.is_private)];
            const p0 = unsafe { SC__KeyParts__at(parts, 0) };
            unsafe {
                SC__Writer__slice(writer, &hdr[0], 2);
                SC__Writer__counted(writer, p0);
            }
        },
        .okp => {
            // Only the length of an Ed25519 key says which half of the pair it is.
            if (key.algorithm == Algorithm.x25519) {
                const hdr3: [3]u8 = [alg_tag, CURVE_X25519, boolToU8(key.is_private)];
                unsafe { SC__Writer__slice(writer, &hdr3[0], 3); }
            } else {
                const hdr2: [2]u8 = [alg_tag, CURVE_ED25519];
                unsafe { SC__Writer__slice(writer, &hdr2[0], 2); }
            }
            const p0 = unsafe { SC__KeyParts__at(parts, 0) };
            unsafe { SC__Writer__counted(writer, p0); }
        },
        .rsa => {
            unsafe {
                SC__Writer__u8(writer, alg_tag);
                SC__Writer__boolean(writer, key.hash != Algorithm.none);
            }
            if (key.hash != Algorithm.none) {
                unsafe { SC__Writer__u8(writer, tagInAlgorithms(key.hash)); }
            }
            unsafe { SC__Writer__u8(writer, boolToU8(key.is_private)); }
            const total = unsafe { SC__KeyParts__count(parts) };
            const primes_start: usize = if (total < 3) total else 3;
            let idx: usize = 0;
            while (idx < primes_start) : (idx += 1) {
                const part = unsafe { SC__KeyParts__at(parts, idx) };
                unsafe { SC__Writer__counted(writer, part); }
            }
            if (key.is_private) {
                // Three numbers each, but two for the first.
                const primes_len = total - primes_start;
                const prime_count: u32 = u32((primes_len + 2) / 3);
                unsafe { SC__Writer__u32(writer, prime_count); }
                let pidx = primes_start;
                while (pidx < total) : (pidx += 1) {
                    const part = unsafe { SC__KeyParts__at(parts, pidx) };
                    unsafe { SC__Writer__counted(writer, part); }
                }
            }
        },
    }

    if (!unsafe { SC__Writer__hasFailed(writer) }) {
        const end_len = unsafe { SC__Writer__len(writer) };
        unsafe { SC__Writer__patchU32(writer, length_at, u32(end_len - length_at - 4)); }
    }
}

fn readAlgorithm(input: *Reader): Algorithm!CloneError {
    const idx = usize(input.readByte()?);
    if (idx >= ALGORITHMS.len) return CloneError.Invalid;
    const alg = ALGORITHMS[idx];
    if (alg == Algorithm.none) return CloneError.Invalid;
    return alg;
}

fn readIsPrivate(input: *Reader): bool!CloneError {
    const b = input.readByte()?;
    if (b == 0) return false;
    if (b == 1) return true;
    return CloneError.Invalid;
}

pub fn read(heap: JsHeap, record: RacyBytes): JsCryptoKey!CloneError {
    let input = Reader{ rest: record, offset: 0 };
    * = input.readU32()?;
    if (input.readU32()? > KEY_FORMAT_VERSION) {
        return CloneError.Invalid;
    }
    const is_extractable = input.readU32()? != 0;
    let usages: u16 = 0;
    const usage_bytes = input.readCounted()?;
    if (up := usage_bytes.ptr) {
        let ui: usize = 0;
        while (ui < usage_bytes.len) : (ui += 1) {
            const u = unsafe { up[ui] };
            if (u >= USAGES) return CloneError.Invalid;
            const shift: u4 = @intCast(u);
            usages |= (@as(u16, 1) << shift);
        }
    }

    const class_idx = usize(input.readByte()?);
    if (class_idx >= CLASSES.len) return CloneError.Invalid;

    let key = CryptoKeyProperties{
        usages: usages,
        class: CLASSES[class_idx],
        algorithm: Algorithm.hmac,
        hash: Algorithm.none,
        is_private: false,
        is_extractable: is_extractable,
    };

    if (key.class != KeyClass.hmac) {
        key.algorithm = readAlgorithm(*input)?;
    }

    let has_curve: bool = false;
    let curve_text = InlineText{};

    switch (key.class) {
        .hmac, .aes, .raw => {},
        .akp => {
            key.is_private = readIsPrivate(*input)?;
        },
        .ec => {
            curve_text = input.readInlineText()?;
            has_curve = true;
            key.is_private = readIsPrivate(*input)?;
        },
        .okp => {
            const curve_tag = input.readByte()?;
            if (curve_tag == CURVE_X25519 && key.algorithm == Algorithm.x25519) {
                key.is_private = readIsPrivate(*input)?;
            } else if (curve_tag == CURVE_ED25519 && key.algorithm == Algorithm.ed25519) {
                // Ed25519 key direction is determined by key byte length.
            } else {
                return CloneError.Invalid;
            }
        },
        .rsa => {
            // Only an RSAES-PKCS1-v1_5 key has no hash, and nothing can create one.
            if (input.readU32()? == 0) {
                return CloneError.Invalid;
            }
            key.hash = readAlgorithm(*input)?;
            key.is_private = readIsPrivate(*input)?;
        },
    }

    let parts = KeyPartsBuf.create()?;
    parts.push(input.readCounted()?)?;

    switch (key.class) {
        .hmac => {
            key.hash = readAlgorithm(*input)?;
        },
        .rsa => {
            parts.push(input.readCounted()?)?;
            if (key.is_private) {
                parts.push(input.readCounted()?)?;
                const primes = input.readU32()?;
                let numbers: u64 = 0;
                if (primes == 0) {
                    numbers = 0;
                } else if (primes == 1) {
                    return CloneError.Invalid;
                } else {
                    numbers = u64(primes) * 3 - 1;
                }
                let n: u64 = 0;
                while (n < numbers) : (n += 1) {
                    parts.push(input.readCounted()?)?;
                }
            }
        },
        .aes, .ec, .raw, .okp, .akp => {},
    }

    let curve_str: JsString = null;
    if (has_curve) {
        let copy_err: u8 = 0;
        curve_str = unsafe { SC__JsHeap__copyText(heap, curve_text, &copy_err) };
        if (copy_err != 0) return mapFfiError(copy_err);
    }

    let import_err: u8 = 0;
    const imported = unsafe {
        SC__JsHeap__tryImportCryptoKey(heap, &key, curve_str, parts.rawHandle(), &import_err)
    };
    if (import_err != 0) return mapFfiError(import_err);
    if (imported == null) return CloneError.Invalid;
    return imported;
}
