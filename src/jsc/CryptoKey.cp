// Source: bun-v1.5.0 src/jsc/CryptoKey.rs | Eco: bun-only

//! The classes of WebCrypto and `node:crypto` that hold a key, taken apart and put together.

pub type JSValue = i64;
pub type JsHeap = *!?;
pub type JsLocal = *!?;
pub type JSString = *!?;

pub err CryptoKeyError {
    JsException,
}

@opaque pub struct JSCryptoKey {}
@opaque pub struct JSKeyObject {}
@opaque pub struct JSX509Certificate {}
@opaque pub struct RawKeyParts {}

@c pub struct FfiSlice {
    ptr: (*const u8!)? = null,
    len: usize = 0,

    fn asSlice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len] };
        }
        return "";
    }
}

@c pub struct RacyBytes {
    ptr: (*const u8!)? = null,
    len: usize = 0,
}

@c pub struct RacyBytesSlice {
    ptr: (*const RacyBytes!)? = null,
    len: usize = 0,

    static fn fromSlice(items: []const RacyBytes): RacyBytesSlice {
        if (items.len == 0) return RacyBytesSlice{ ptr: null, len: 0 };
        return RacyBytesSlice{
            ptr: unsafe { &items[0] },
            len: items.len,
        };
    }
}

@c pub struct MaybeLocal {
    ptr: *!? = null,

    static fn fromOpt(val: JsLocal?): MaybeLocal {
        if (v := val) {
            return MaybeLocal{ ptr: v };
        }
        return MaybeLocal{ ptr: null };
    }

    fn get(): JsLocal? {
        if (_.ptr == null) return null;
        return _.ptr;
    }
}

/// `WebCore::CryptoKeyType`.
pub enum KeyType: u8 {
    Public = 0,
    Private = 1,
    Secret = 2,
}

/// `WebCore::CryptoKeyClass`.
pub enum KeyClass: i32 {
    Aes = 0,
    Akp = 1,
    Ec = 2,
    Hmac = 3,
    Okp = 4,
    Rsa = 5,
    Raw = 6,
}

/// `WebCore::CryptoAlgorithmIdentifier`.
pub enum Algorithm: u8 {
    None = 0,
    RsaesPkcs1V15 = 1,
    RsassaPkcs1V15 = 2,
    RsaPss = 3,
    RsaOaep = 4,
    Ecdsa = 5,
    Ecdh = 6,
    AesCtr = 7,
    AesCbc = 8,
    AesGcm = 9,
    AesCfb = 10,
    AesKw = 11,
    Hmac = 12,
    Sha1 = 13,
    Sha224 = 14,
    Sha256 = 15,
    Sha384 = 16,
    Sha512 = 17,
    Sha3_256 = 18,
    Sha3_384 = 19,
    Sha3_512 = 20,
    Hkdf = 21,
    Pbkdf2 = 22,
    Ed25519 = 23,
    X25519 = 24,
    ChaCha20Poly1305 = 25,
    MlDsa44 = 26,
    MlDsa65 = 27,
    MlDsa87 = 28,
    MlKem768 = 29,
    MlKem1024 = 30,
}

@c pub struct CryptoKeyProperties {
    /// `WebCore::CryptoKeyUsageBitmap`.
    usages: i32 = 0,
    class: KeyClass = .Raw,
    algorithm: Algorithm = .None,
    /// `None` unless the class is HMAC or RSA.
    hash: Algorithm = .None,
    is_private: bool = false,
    is_extractable: bool = false,
}

pub @c {
    fn Bun__KeyParts__delete(parts: *RawKeyParts!);
    fn Bun__KeyParts__count(parts: *const RawKeyParts!): usize;
    fn Bun__KeyParts__at(parts: *const RawKeyParts!, index: usize): FfiSlice;

    fn WebCore__JSCryptoKey__isInstance(value: JSValue): bool;
    fn WebCore__JSCryptoKey__isExtractable(key: *JSCryptoKey!): bool;
    fn WebCore__JSCryptoKey__export(
        key: *JSCryptoKey!,
        properties: *CryptoKeyProperties!,
    ): (*RawKeyParts!)?;
    fn WebCore__JSCryptoKey__tryImport(
        heap: JsHeap,
        properties: *const CryptoKeyProperties!,
        curve: MaybeLocal,
        parts: *const RacyBytesSlice!,
    ): MaybeLocal;

    fn Bun__JSKeyObject__isInstance(value: JSValue): bool;
    fn Bun__JSKeyObject__type(key: *JSKeyObject!): KeyType;
    fn Bun__JSKeyObject__export(key: *JSKeyObject!): (*RawKeyParts!)?;
    fn Bun__JSKeyObject__tryImport(
        heap: JsHeap,
        kind: KeyType,
        key: *const RacyBytes!,
    ): MaybeLocal;

    fn Bun__JSX509Certificate__isInstance(value: JSValue): bool;
    fn Bun__JSX509Certificate__export(certificate: *JSX509Certificate!): (*RawKeyParts!)?;
    fn Bun__JSX509Certificate__tryImport(
        heap: JsHeap,
        der: *const RacyBytes!,
    ): MaybeLocal;

    fn Bun__JsHeap__hasException(heap: JsHeap): bool;
}

/// Owned handle to exported key parts. Key material is overwritten when dropped via `~init()`.
pub struct KeyParts {
    raw: (*RawKeyParts!)? = null,

    static fn fromRaw(raw: (*RawKeyParts!)?): KeyParts? {
        if (p := raw) {
            return KeyParts{ raw: p };
        }
        return null;
    }

    fn count(): usize {
        if (p := _.raw) {
            return unsafe { Bun__KeyParts__count(p) };
        }
        return 0;
    }

    /// Aborts if there is no such part.
    fn at(index: usize): []const u8 {
        if (p := _.raw) {
            const slice = unsafe { Bun__KeyParts__at(p, index) };
            return slice.asSlice();
        }
        return "";
    }

    ~init() {
        if (p := _.raw) {
            unsafe { Bun__KeyParts__delete(p); }
            _.raw = null;
        }
    }
}

/// Result of exporting a `JSCryptoKey`: its properties and owned `KeyParts`.
pub struct ExportedCryptoKey {
    properties: CryptoKeyProperties = CryptoKeyProperties{},
    parts: KeyParts = KeyParts{},
}

pub struct JSCryptoKeyHandle {
    ptr: *JSCryptoKey!,

    static fn isInstance(value: JSValue): bool {
        return unsafe { WebCore__JSCryptoKey__isInstance(value) };
    }

    fn isExtractable(): bool {
        return unsafe { WebCore__JSCryptoKey__isExtractable(_.ptr) };
    }

    /// An EC key has two parts, the name of its curve first.
    /// An RSA key has its numbers. Any other has one.
    fn exportKey(): ExportedCryptoKey? {
        let props = CryptoKeyProperties{};
        const raw = unsafe { WebCore__JSCryptoKey__export(_.ptr, &props) };
        if (parts := KeyParts.fromRaw(raw)) {
            return ExportedCryptoKey{
                properties: props,
                parts: move parts,
            };
        }
        return null;
    }
}

pub struct JSKeyObjectHandle {
    ptr: *JSKeyObject!,

    static fn isInstance(value: JSValue): bool {
        return unsafe { Bun__JSKeyObject__isInstance(value) };
    }

    fn keyType(): KeyType {
        return unsafe { Bun__JSKeyObject__type(_.ptr) };
    }

    /// One part: the secret, or PEM.
    fn exportKey(): KeyParts? {
        const raw = unsafe { Bun__JSKeyObject__export(_.ptr) };
        return KeyParts.fromRaw(raw);
    }
}

pub struct JSX509CertificateHandle {
    ptr: *JSX509Certificate!,

    static fn isInstance(value: JSValue): bool {
        return unsafe { Bun__JSX509Certificate__isInstance(value) };
    }

    /// One part: DER.
    fn exportKey(): KeyParts? {
        const raw = unsafe { Bun__JSX509Certificate__export(_.ptr) };
        return KeyParts.fromRaw(raw);
    }
}

/// `null` unless all of it makes a key; returns `error.JsException` if JSC threw.
pub fn tryImportCryptoKey(
    heap: JsHeap,
    properties: *const CryptoKeyProperties!,
    curve: JSString?,
    parts: []const RacyBytes,
): (JsLocal?)!CryptoKeyError {
    const ffi_parts = RacyBytesSlice.fromSlice(parts);
    const res = unsafe {
        WebCore__JSCryptoKey__tryImport(heap, properties, MaybeLocal.fromOpt(curve), &ffi_parts)
    };
    if (unsafe { Bun__JsHeap__hasException(heap) }) {
        return error.JsException;
    }
    return res.get();
}

pub fn tryImportKeyObject(
    heap: JsHeap,
    kind: KeyType,
    key: RacyBytes,
): (JsLocal?)!CryptoKeyError {
    const res = unsafe { Bun__JSKeyObject__tryImport(heap, kind, &key) };
    if (unsafe { Bun__JsHeap__hasException(heap) }) {
        return error.JsException;
    }
    return res.get();
}

pub fn tryImportCertificate(
    heap: JsHeap,
    der: RacyBytes,
): (JsLocal?)!CryptoKeyError {
    const res = unsafe { Bun__JSX509Certificate__tryImport(heap, &der) };
    if (unsafe { Bun__JsHeap__hasException(heap) }) {
        return error.JsException;
    }
    return res.get();
}
