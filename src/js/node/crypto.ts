// Hardcoded module "node:crypto"
const StringDecoder = require("node:string_decoder").StringDecoder;
const LazyTransform = require("internal/streams/lazy_transform");
const { defineCustomPromisifyArgs } = require("internal/promisify");
const Writable = require("internal/streams/writable");
const { CryptoHasher } = Bun;
const StringPrototypeToLowerCase = String.prototype.toLowerCase;
const StringPrototypeValueOf = String.prototype.valueOf;
let shakeOutputLengthWarned = false;

function maybeWarnShakeOutputLength(algorithm, hasOutputLength) {
  if (hasOutputLength || shakeOutputLengthWarned || typeof algorithm !== "string" || algorithm.length > 16) return;
  const lower = StringPrototypeToLowerCase.$call(algorithm);
  if (lower === "shake128" || lower === "shake256" || lower === "shake-128" || lower === "shake-256") {
    shakeOutputLengthWarned = true;
    process.emitWarning(
      "Creating SHAKE128/256 digests without an explicit options.outputLength is deprecated.",
      "DeprecationWarning",
      "DEP0198",
    );
  }
}

function callCryptoHasherHash(algorithm, input, encoding) {
  try {
    return CryptoHasher.hash(algorithm, input, encoding);
  } catch (err) {
    if (err?.message === `Unsupported algorithm "${algorithm}"`) {
      try {
        const h = new Hash(algorithm);
        const data = input instanceof ArrayBuffer || input instanceof SharedArrayBuffer ? new Uint8Array(input) : input;
        h.update(data);
        return h.digest(encoding);
      } catch (hashErr) {
        if (hashErr?.message === "Digest method not supported") {
          throw new Error(`Digest method ${algorithm} is not supported`);
        }
        throw hashErr;
      }
    }
    if (
      typeof encoding === "string" &&
      err?.code === "ERR_INVALID_ARG_VALUE" &&
      typeof err?.message === "string" &&
      err.message.startsWith("Unknown encoding:")
    ) {
      throw $ERR_INVALID_ARG_VALUE("outputEncoding", encoding);
    }
    throw err;
  }
}

const {
  getCurves,
  certVerifySpkac,
  certExportPublicKey,
  certExportChallenge,
  getCiphers,
  getCipherInfo,
  Sign: _Sign,
  sign,
  Verify: _Verify,
  verify,
  Hmac: _Hmac,
  Hash: _Hash,
  ECDH,
  DiffieHellman,
  DiffieHellmanGroup,
  diffieHellman,
  checkPrime,
  checkPrimeSync,
  generatePrime,
  generatePrimeSync,
  Cipher,
  hkdf,
  hkdfSync,

  publicEncrypt,
  publicDecrypt,
  privateEncrypt,
  privateDecrypt,

  KeyObject,

  createSecretKey,
  createPublicKey,
  createPrivateKey,

  generateKey,
  generateKeySync,
  generateKeyPair,
  generateKeyPairSync,

  X509Certificate,
} = $cpp("node_crypto_binding.cpp", "createNodeCryptoBinding");

const {
  pbkdf2: _pbkdf2,
  pbkdf2Sync,
  timingSafeEqual,
  randomInt,
  randomUUID,
  randomUUIDv7,
  randomBytes,
  randomFillSync,
  randomFill,
  secureHeapUsed,
  getFips,
  setFips,
  setEngine,
  scrypt,
  scryptSync,
  argon2: _argon2,
  argon2Sync: _argon2Sync,
} = $zig("node_crypto_binding.zig", "createNodeCryptoBindingZig");

const normalizeEncoding = $newZigFunction("node_util_binding.zig", "normalizeEncoding", 1);

const { validateString, validateObject, validateInteger, validateFunction } = require("internal/validators");
const { deprecate } = require("internal/util/deprecate");

const kHandle = Symbol("kHandle");

function verifySpkac(spkac, encoding) {
  return certVerifySpkac(getArrayBufferOrView(spkac, "spkac", encoding));
}
function exportPublicKey(spkac, encoding) {
  return certExportPublicKey(getArrayBufferOrView(spkac, "spkac", encoding));
}
function exportChallenge(spkac, encoding) {
  return certExportChallenge(getArrayBufferOrView(spkac, "spkac", encoding));
}

function Certificate(): void {
  if (!(this instanceof Certificate)) {
    return new Certificate();
  }

  this.verifySpkac = verifySpkac;
  this.exportPublicKey = exportPublicKey;
  this.exportChallenge = exportChallenge;
}
Certificate.prototype = {};
Certificate.verifySpkac = verifySpkac;
Certificate.exportPublicKey = exportPublicKey;
Certificate.exportChallenge = exportChallenge;

const { isAnyArrayBuffer, isArrayBufferView } = require("node:util/types");

function getArrayBufferOrView(buffer, name, encoding?) {
  if (isAnyArrayBuffer(buffer)) return buffer;
  if (typeof buffer === "string") {
    if (encoding === "buffer") encoding = "utf8";
    return Buffer.from(buffer, encoding);
  }
  if (!isArrayBufferView(buffer)) {
    throw $ERR_INVALID_ARG_TYPE(name, "string or an instance of ArrayBuffer, Buffer, TypedArray, or DataView", buffer);
  }
  return buffer;
}

const crypto = globalThis.crypto;

var crypto_exports: any = {};

crypto_exports.getRandomValues = function getRandomValues(value) {
  return crypto.getRandomValues(value);
};
crypto_exports.constants = $processBindingConstants.crypto;

crypto_exports.KeyObject = KeyObject;

crypto_exports.generateKey = generateKey;
crypto_exports.generateKeySync = generateKeySync;
defineCustomPromisifyArgs(generateKeyPair, ["publicKey", "privateKey"]);
crypto_exports.generateKeyPair = generateKeyPair;
crypto_exports.generateKeyPairSync = generateKeyPairSync;

crypto_exports.createSecretKey = createSecretKey;
crypto_exports.createPublicKey = createPublicKey;
crypto_exports.createPrivateKey = createPrivateKey;

var webcrypto = crypto;
var _subtle = webcrypto.subtle;

crypto_exports.hash = function hash(algorithm, input, outputEncoding) {
  let normalizedInput = input;
  if (typeof input !== "string" && !isArrayBufferView(input) && !isAnyArrayBuffer(input)) {
    if (input instanceof String) {
      normalizedInput = StringPrototypeValueOf.$call(input);
    } else if (!(Blob && input instanceof Blob)) {
      throw $ERR_INVALID_ARG_TYPE("input", "string or an instance of Buffer, TypedArray, or DataView", input);
    }
  }
  if (outputEncoding === undefined) {
    maybeWarnShakeOutputLength(algorithm, false);
    return callCryptoHasherHash(algorithm, normalizedInput, "hex");
  }
  if (
    typeof outputEncoding === "object" &&
    outputEncoding !== null &&
    !(outputEncoding instanceof String) &&
    !isArrayBufferView(outputEncoding) &&
    !isAnyArrayBuffer(outputEncoding)
  ) {
    if (outputEncoding.customization !== undefined || outputEncoding.functionName !== undefined) {
      throw new Error("Digest options are not supported");
    }
    const encoding = outputEncoding.outputEncoding ?? "hex";
    if (typeof encoding !== "string") {
      validateString(encoding, "options.outputEncoding");
    }
    const outputLength = outputEncoding.outputLength;
    if (outputLength !== undefined) {
      validateInteger(outputLength, "options.outputLength", 0);
      const data = isAnyArrayBuffer(normalizedInput) ? new Uint8Array(normalizedInput) : normalizedInput;
      try {
        const h = new Hash(algorithm, { outputLength });
        h[kHandle].update(h, data, undefined, true);
        return h.digest(encoding);
      } catch (err) {
        if (err?.code === "ERR_OSSL_EVP_NOT_XOF_OR_INVALID_LENGTH") {
          throw new Error(`Output length ${outputLength} is invalid for ${algorithm}, which does not support XOF`);
        }
        throw err;
      }
    }
    maybeWarnShakeOutputLength(algorithm, false);
    if (encoding === "buffer") {
      return Buffer.from(callCryptoHasherHash(algorithm, normalizedInput, undefined));
    }
    return callCryptoHasherHash(algorithm, normalizedInput, encoding);
  }
  maybeWarnShakeOutputLength(algorithm, false);
  return callCryptoHasherHash(algorithm, normalizedInput, outputEncoding);
};

// TODO: move this to zig
function pbkdf2(password, salt, iterations, keylen, digest, callback) {
  if (typeof digest === "function") {
    callback = digest;
    digest = undefined;
  }

  const promise = _pbkdf2(password, salt, iterations, keylen, digest, callback);
  if (callback) {
    promise.then(
      result => process.nextTick(callback, null, result),
      err => process.nextTick(callback, err),
    );
    return;
  }

  promise.then(() => {});
}

crypto_exports.pbkdf2 = pbkdf2;
crypto_exports.pbkdf2Sync = pbkdf2Sync;

crypto_exports.hkdf = hkdf;
crypto_exports.hkdfSync = hkdfSync;

crypto_exports.getCurves = getCurves;
crypto_exports.getCipherInfo = getCipherInfo;
crypto_exports.timingSafeEqual = timingSafeEqual;
crypto_exports.webcrypto = webcrypto;
crypto_exports.subtle = _subtle;
crypto_exports.X509Certificate = X509Certificate;
crypto_exports.Certificate = Certificate;

function Sign(algorithm, options): void {
  if (!(this instanceof Sign)) {
    return new Sign(algorithm, options);
  }

  validateString(algorithm, "algorithm");
  this[kHandle] = new _Sign();
  this[kHandle].init(algorithm);

  Writable.$apply(this, [options]);
}
$toClass(Sign, "Sign", Writable);

Object.assign(Sign.prototype, {
  _write: function (chunk, encoding, callback) {
    this.update(chunk, encoding);
    callback();
  },
  update: function (data, encoding) {
    return this[kHandle].update(this, data, encoding);
  },
  sign: function (options, encoding) {
    return this[kHandle].sign(options, encoding);
  },
});

crypto_exports.Sign = Sign;
crypto_exports.sign = sign;

function createSign(algorithm, options?) {
  return new Sign(algorithm, options);
}

crypto_exports.createSign = createSign;

function Verify(algorithm, options): void {
  if (!(this instanceof Verify)) {
    return new Verify(algorithm, options);
  }

  validateString(algorithm, "algorithm");
  this[kHandle] = new _Verify();
  this[kHandle].init(algorithm);

  Writable.$apply(this, [options]);
}
$toClass(Verify, "Verify", Writable);

Verify.prototype._write = Sign.prototype._write;
Verify.prototype.update = Sign.prototype.update;

Object.assign(Verify.prototype, {
  verify: function (options, signature, sigEncoding) {
    return this[kHandle].verify(options, signature, sigEncoding);
  },
});

crypto_exports.Verify = Verify;
crypto_exports.verify = verify;

function createVerify(algorithm, options?) {
  return new Verify(algorithm, options);
}

crypto_exports.createVerify = createVerify;

function Hash(algorithm, options?): void {
  if (!new.target) {
    return new Hash(algorithm, options);
  }

  if (typeof algorithm === "string") {
    const hasOutputLength = options !== null && typeof options === "object" && options.outputLength !== undefined;
    maybeWarnShakeOutputLength(algorithm, hasOutputLength);
  }

  const handle = new _Hash(algorithm, options);
  this[kHandle] = handle;

  LazyTransform.$apply(this, [options]);
}
$toClass(Hash, "Hash", LazyTransform);

Object.assign(Hash.prototype, {
  copy: function (options) {
    return new Hash(this[kHandle], options);
  },
  _transform: function (chunk, encoding, callback) {
    try {
      this[kHandle].update(this, chunk, encoding);
    } catch (err) {
      if (err?.code !== "ERR_CRYPTO_HASH_FINALIZED") throw err;
    }
    callback();
  },
  _flush: function (callback) {
    this.push(this[kHandle].digest(null, false));
    callback();
  },
  update: function (data, encoding) {
    return this[kHandle].update(this, data, encoding);
  },
  digest: function (outputEncoding) {
    return this[kHandle].digest(outputEncoding);
  },
});

crypto_exports.Hash = deprecate(Hash, "crypto.Hash constructor is deprecated.", "DEP0179");
crypto_exports.createHash = function createHash(algorithm, options) {
  return new Hash(algorithm, options);
};

function Hmac(hmac, key, options?): void {
  if (!(this instanceof Hmac)) {
    return new Hmac(hmac, key, options);
  }

  const handle = new _Hmac(hmac, key, options);
  this[kHandle] = handle;

  LazyTransform.$apply(this, [options]);
}
$toClass(Hmac, "Hmac", LazyTransform);

Object.assign(Hmac.prototype, {
  update: function (data, encoding) {
    return this[kHandle].update(this, data, encoding);
  },
  digest: function (outputEncoding) {
    return this[kHandle].digest(outputEncoding);
  },
  _transform: function (chunk, encoding, callback) {
    try {
      this[kHandle].update(this, chunk, encoding);
    } catch (err) {
      if (err?.code !== "ERR_CRYPTO_HASH_FINALIZED") throw err;
    }
    callback();
  },
  _flush: function (callback) {
    this.push(this[kHandle].digest());
    callback();
  },
});

crypto_exports.Hmac = deprecate(Hmac, "crypto.Hmac constructor is deprecated.", "DEP0181");
crypto_exports.createHmac = function createHmac(hmac, key, options) {
  return new Hmac(hmac, key, options);
};

const kDigestNames = [
  "RSA-MD5",
  "RSA-RIPEMD160",
  "RSA-SHA1",
  "RSA-SHA1-2",
  "RSA-SHA224",
  "RSA-SHA256",
  "RSA-SHA3-224",
  "RSA-SHA3-256",
  "RSA-SHA3-384",
  "RSA-SHA3-512",
  "RSA-SHA384",
  "RSA-SHA512",
  "RSA-SHA512/224",
  "RSA-SHA512/256",
  "blake2b-512",
  "blake2b512",
  "id-rsassa-pkcs1-v1_5-with-sha3-224",
  "id-rsassa-pkcs1-v1_5-with-sha3-256",
  "id-rsassa-pkcs1-v1_5-with-sha3-384",
  "id-rsassa-pkcs1-v1_5-with-sha3-512",
  "md4",
  "md5",
  "md5-sha1",
  "md5WithRSAEncryption",
  "ripemd",
  "ripemd-160",
  "ripemd160",
  "ripemd160WithRSA",
  "rmd160",
  "sha-1",
  "sha-224",
  "sha-256",
  "sha-384",
  "sha-512",
  "sha-512/224",
  "sha-512/256",
  "sha1",
  "sha1WithRSAEncryption",
  "sha2-224",
  "sha2-256",
  "sha2-384",
  "sha2-512",
  "sha2-512/224",
  "sha2-512/256",
  "sha224",
  "sha224WithRSAEncryption",
  "sha256",
  "sha256WithRSAEncryption",
  "sha3-224",
  "sha3-256",
  "sha3-384",
  "sha3-512",
  "sha384",
  "sha384WithRSAEncryption",
  "sha512",
  "sha512-224",
  "sha512-224WithRSAEncryption",
  "sha512-256",
  "sha512-256WithRSAEncryption",
  "sha512WithRSAEncryption",
  "ssl3-md5",
  "ssl3-sha1",
];
crypto_exports.getHashes = function getHashes() {
  return kDigestNames.slice();
};

crypto_exports.randomInt = randomInt;
crypto_exports.randomFill = randomFill;
crypto_exports.randomFillSync = randomFillSync;
crypto_exports.randomBytes = randomBytes;
crypto_exports.randomUUID = randomUUID;
crypto_exports.randomUUIDv7 = randomUUIDv7;

function getArgon2InputBuffer(value, name) {
  if (typeof value === "string") {
    return Buffer.from(value, "utf8");
  }
  if (isAnyArrayBuffer(value) || isArrayBufferView(value)) {
    return value;
  }
  throw $ERR_INVALID_ARG_TYPE(name, "string or an instance of ArrayBuffer, Buffer, TypedArray, or DataView", value);
}

function validateArgon2(algorithm, parameters) {
  validateString(algorithm, "algorithm");
  let mode;
  if (algorithm === "argon2d") mode = 0;
  else if (algorithm === "argon2i") mode = 1;
  else if (algorithm === "argon2id") mode = 2;
  else {
    throw $ERR_INVALID_ARG_VALUE("algorithm", algorithm, "must be one of: 'argon2d', 'argon2i', 'argon2id'");
  }

  validateObject(parameters, "parameters");

  const message = getArgon2InputBuffer(parameters.message, "parameters.message");
  const nonce = getArgon2InputBuffer(parameters.nonce, "parameters.nonce");
  if (nonce.byteLength < 8 || nonce.byteLength > 4294967295) {
    throw $ERR_OUT_OF_RANGE("parameters.nonce.byteLength", ">= 8 && <= 4294967295", nonce.byteLength);
  }

  const parallelism = parameters.parallelism;
  validateInteger(parallelism, "parameters.parallelism", 1, 16777215);
  const tagLength = parameters.tagLength;
  validateInteger(tagLength, "parameters.tagLength", 4, 4294967295);
  const memory = parameters.memory;
  validateInteger(memory, "parameters.memory", 8 * parallelism, 4294967295);
  const passes = parameters.passes;
  validateInteger(passes, "parameters.passes", 1, 4294967295);

  const secret =
    parameters.secret !== undefined ? getArgon2InputBuffer(parameters.secret, "parameters.secret") : undefined;
  const associatedData =
    parameters.associatedData !== undefined
      ? getArgon2InputBuffer(parameters.associatedData, "parameters.associatedData")
      : undefined;

  return { mode, message, nonce, secret, associatedData, parallelism, tagLength, memory, passes };
}

crypto_exports.argon2 = function argon2(algorithm, parameters, callback) {
  const { mode, message, nonce, secret, associatedData, parallelism, tagLength, memory, passes } = validateArgon2(
    algorithm,
    parameters,
  );
  validateFunction(callback, "callback");
  _argon2(mode, message, nonce, secret, associatedData, parallelism, tagLength, memory, passes, callback);
};
crypto_exports.argon2Sync = function argon2Sync(algorithm, parameters) {
  const { mode, message, nonce, secret, associatedData, parallelism, tagLength, memory, passes } = validateArgon2(
    algorithm,
    parameters,
  );
  return _argon2Sync(mode, message, nonce, secret, associatedData, parallelism, tagLength, memory, passes);
};

crypto_exports.checkPrime = checkPrime;
crypto_exports.checkPrimeSync = checkPrimeSync;
crypto_exports.generatePrime = generatePrime;
crypto_exports.generatePrimeSync = generatePrimeSync;

crypto_exports.secureHeapUsed = secureHeapUsed;
crypto_exports.setEngine = setEngine;
crypto_exports.getFips = getFips;
crypto_exports.setFips = setFips;
Object.defineProperty(crypto_exports, "fips", {
  __proto__: null,
  get: getFips,
  set: setFips,
});

for (const rng of ["pseudoRandomBytes", "prng", "rng"]) {
  Object.defineProperty(crypto_exports, rng, {
    value: deprecate(randomBytes, `crypto.${rng} is deprecated.`, "DEP0115"),
    enumerable: false,
    configurable: true,
  });
}

function createDiffieHellman(sizeOrKey, keyEncoding, generator, genEncoding) {
  return new DiffieHellman(sizeOrKey, keyEncoding, generator, genEncoding);
}
crypto_exports.DiffieHellmanGroup = DiffieHellmanGroup;
crypto_exports.getDiffieHellman = crypto_exports.createDiffieHellmanGroup = DiffieHellmanGroup;
crypto_exports.createDiffieHellman = createDiffieHellman;
crypto_exports.DiffieHellman = DiffieHellman;

crypto_exports.diffieHellman = diffieHellman;

ECDH.prototype.setPublicKey = deprecate(ECDH.prototype.setPublicKey, "ecdh.setPublicKey() is deprecated.", "DEP0031");
crypto_exports.ECDH = ECDH;
crypto_exports.createECDH = function createECDH(curve) {
  return new ECDH(curve);
};

{
  function getDecoder(decoder, encoding) {
    const normalizedEncoding = normalizeEncoding(encoding);
    decoder ||= new StringDecoder(encoding);
    if (decoder.encoding !== normalizedEncoding) {
      if (normalizedEncoding === undefined) {
        throw $ERR_UNKNOWN_ENCODING(encoding);
      }

      // there's a test for this
      // https://github.com/nodejs/node/blob/6b4255434226491449b7d925038008439e5586b2/lib/internal/crypto/cipher.js#L100
      // https://github.com/nodejs/node/blob/6b4255434226491449b7d925038008439e5586b2/test/parallel/test-crypto-encoding-validation-error.js#L31
      throw $ERR_INTERNAL_ASSERTION("Cannot change encoding");
    }
    return decoder;
  }

  function Cipheriv(cipher, key, iv, options): void {
    if (!(this instanceof Cipheriv)) {
      return new Cipheriv(cipher, key, iv, options);
    }

    this[kHandle] = new Cipher(false, cipher, key, iv, options);
    LazyTransform.$apply(this, [options]);
    this._decoder = null;
  }
  $toClass(Cipheriv, "Cipheriv", LazyTransform);

  Object.assign(Cipheriv.prototype, {
    setAutoPadding: function (ap) {
      this[kHandle].setAutoPadding(ap);
      return this;
    },
    getAuthTag: function () {
      return this[kHandle].getAuthTag();
    },
    setAAD: function (aadbuf, options) {
      this[kHandle].setAAD(aadbuf, options);
      return this;
    },
    _transform: function (chunk, encoding, callback) {
      this.push(this[kHandle].update(chunk, encoding));
      callback();
    },
    _flush: function (callback) {
      try {
        this.push(this[kHandle].final());
      } catch (e) {
        callback(e);
        return;
      }
      callback();
    },
    update: function (data, inputEncoding, outputEncoding) {
      const res = this[kHandle].update(data, inputEncoding);

      if (outputEncoding && outputEncoding !== "buffer") {
        this._decoder = getDecoder(this._decoder, outputEncoding);
        return this._decoder.write(res);
      }

      return res;
    },
    final: function (outputEncoding) {
      const res = this[kHandle].final();

      if (outputEncoding && outputEncoding !== "buffer") {
        this._decoder = getDecoder(this._decoder, outputEncoding);
        return this._decoder.end(res);
      }

      return res;
    },
  });

  function Decipheriv(cipher, key, iv, options): void {
    if (!(this instanceof Decipheriv)) {
      return new Decipheriv(cipher, key, iv, options);
    }

    this[kHandle] = new Cipher(true, cipher, key, iv, options);
    LazyTransform.$apply(this, [options]);
    this._decoder = null;
  }
  $toClass(Decipheriv, "Decipheriv", LazyTransform);

  Object.assign(Decipheriv.prototype, {
    setAutoPadding: Cipheriv.prototype.setAutoPadding,
    setAuthTag: function (tagbuf, encoding) {
      this[kHandle].setAuthTag(tagbuf, encoding);
      return this;
    },
    setAAD: Cipheriv.prototype.setAAD,
    _transform: Cipheriv.prototype._transform,
    _flush: Cipheriv.prototype._flush,
    update: Cipheriv.prototype.update,
    final: Cipheriv.prototype.final,
  });

  crypto_exports.Cipheriv = Cipheriv;
  crypto_exports.Decipheriv = Decipheriv;
  crypto_exports.createCipheriv = function createCipheriv(cipher, key, iv, options) {
    return new Cipheriv(cipher, key, iv, options);
  };
  crypto_exports.createDecipheriv = function createDecipheriv(cipher, key, iv, options) {
    return new Decipheriv(cipher, key, iv, options);
  };
  crypto_exports.getCiphers = getCiphers;
}

crypto_exports.scrypt = scrypt;
crypto_exports.scryptSync = scryptSync;

crypto_exports.publicEncrypt = publicEncrypt;
crypto_exports.publicDecrypt = publicDecrypt;
crypto_exports.privateEncrypt = privateEncrypt;
crypto_exports.privateDecrypt = privateDecrypt;

export default crypto_exports;
