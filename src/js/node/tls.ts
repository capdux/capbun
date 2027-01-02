// Hardcoded module "node:tls"
const { isArrayBuffer, isArrayBufferView, isTypedArray } = require("node:util/types");
const net = require("node:net");
const Duplex = require("internal/streams/duplex");
const addServerName = $newZigFunction("Listener.zig", "jsAddServerName", 3);
const upgradeDuplexToTLS = $newZigFunction("runtime/socket/socket.zig", "jsUpgradeDuplexToTLS", 2);
const { throwNotImplemented, ConnResetException } = require("internal/shared");
const ObjectPrototypeHasOwnProperty = Object.prototype.hasOwnProperty;
const { throwOnInvalidTLSArray, readPskOptions } = require("internal/tls");
const { validateString, validateFunction, validateArray, validateNumber } = require("internal/validators");

const kBytesRead = Symbol.for("::bunnetBytesRead::");
const { Server: NetServer, Socket: NetSocket } = net;

const getBundledRootCertificates = $newCppFunction("NodeTLS.cpp", "getBundledRootCertificates", 1);
const getExtraCACertificates = $newCppFunction("NodeTLS.cpp", "getExtraCACertificates", 1);
const maybeWarnAboutExtraCACerts = $newCppFunction("NodeTLS.cpp", "loadExtraCACertificates", 0);
const getSystemCACertificates = $newCppFunction("NodeTLS.cpp", "getSystemCACertificates", 1);
const validateCACertificate = $newCppFunction("NodeTLS.cpp", "validateCACertificate", 1);
const setNativeDefaultCACertificates = $newCppFunction("NodeTLS.cpp", "setDefaultCACertificates", 1);
const canonicalizeIP = $newCppFunction("NodeTLS.cpp", "Bun__canonicalizeIP", 1);
const domainToASCIIPure = $newCppFunction("NodeURL.cpp", "jsDomainToASCIIPure", 1);

const getTLSDefaultCiphers = $newCppFunction("NodeTLS.cpp", "getDefaultCiphers", 0);
const getSupportedCiphers = $newCppFunction("NodeTLS.cpp", "getCiphers", 0);
const setTLSDefaultCiphers = $newCppFunction("NodeTLS.cpp", "setDefaultCiphers", 1);
let _VALID_CIPHERS_SET: Set<string> | undefined;
function getValidCiphersSet() {
  if (!_VALID_CIPHERS_SET) {
    _VALID_CIPHERS_SET = new Set([
      "EXP1024-RC4-MD5",
      "EXP1024-RC2-CBC-MD5",
      "EXP1024-DES-CBC-SHA",
      "EXP1024-DHE-DSS-DES-CBC-SHA",
      "EXP1024-RC4-SHA",
      "EXP1024-DHE-DSS-RC4-SHA",
      "DHE-DSS-RC4-SHA",

      // AES ciphersuites from RFC 3268
      "AES128-SHA",
      "DH-DSS-AES128-SHA",
      "DH-RSA-AES128-SHA",
      "DHE-DSS-AES128-SHA",
      "DHE-RSA-AES128-SHA",
      "ADH-AES128-SHA",
      "AES256-SHA",
      "DH-DSS-AES256-SHA",
      "DH-RSA-AES256-SHA",
      "DHE-DSS-AES256-SHA",
      "DHE-RSA-AES256-SHA",
      "ADH-AES256-SHA",

      // ECC ciphersuites from RFC 4492
      "ECDH-ECDSA-NULL-SHA",
      "ECDH-ECDSA-RC4-SHA",
      "ECDH-ECDSA-DES-CBC3-SHA",
      "ECDH-ECDSA-AES128-SHA",
      "ECDH-ECDSA-AES256-SHA",
      "ECDHE-ECDSA-NULL-SHA",
      "ECDHE-ECDSA-RC4-SHA",
      "ECDHE-ECDSA-DES-CBC3-SHA",
      "ECDHE-ECDSA-AES128-SHA",
      "ECDHE-ECDSA-AES256-SHA",

      "ECDH-RSA-NULL-SHA",
      "ECDH-RSA-RC4-SHA",
      "ECDH-RSA-DES-CBC3-SHA",
      "ECDH-RSA-AES128-SHA",
      "ECDH-RSA-AES256-SHA",
      "ECDHE-RSA-NULL-SHA",
      "ECDHE-RSA-RC4-SHA",
      "ECDHE-RSA-DES-CBC3-SHA",
      "ECDHE-RSA-AES128-SHA",
      "ECDHE-RSA-AES256-SHA",
      "ECDHE-RSA-AES128-SHA256",
      "AECDH-NULL-SHA",
      "AECDH-RC4-SHA",
      "AECDH-DES-CBC3-SHA",
      "AECDH-AES128-SHA",
      "AECDH-AES256-SHA",

      // PSK ciphersuites from RFC 4279
      "PSK-RC4-SHA",
      "PSK-3DES-EDE-CBC-SHA",
      "PSK-AES128-CBC-SHA",
      "PSK-AES256-CBC-SHA",

      // PSK ciphersuites from RFC 5489
      "ECDHE-PSK-AES128-CBC-SHA",
      "ECDHE-PSK-AES256-CBC-SHA",

      // SRP ciphersuite from RFC 5054
      "SRP-3DES-EDE-CBC-SHA",
      "SRP-RSA-3DES-EDE-CBC-SHA",
      "SRP-DSS-3DES-EDE-CBC-SHA",
      "SRP-AES-128-CBC-SHA",
      "SRP-RSA-AES-128-CBC-SHA",
      "SRP-DSS-AES-128-CBC-SHA",
      "SRP-AES-256-CBC-SHA",
      "SRP-RSA-AES-256-CBC-SHA",
      "SRP-DSS-AES-256-CBC-SHA",

      // Camellia ciphersuites from RFC 4132
      "CAMELLIA128-SHA",
      "DH-DSS-CAMELLIA128-SHA",
      "DH-RSA-CAMELLIA128-SHA",
      "DHE-DSS-CAMELLIA128-SHA",
      "DHE-RSA-CAMELLIA128-SHA",
      "ADH-CAMELLIA128-SHA",

      "CAMELLIA256-SHA",
      "DH-DSS-CAMELLIA256-SHA",
      "DH-RSA-CAMELLIA256-SHA",
      "DHE-DSS-CAMELLIA256-SHA",
      "DHE-RSA-CAMELLIA256-SHA",
      "ADH-CAMELLIA256-SHA",

      // SEED ciphersuites from RFC 4162
      "SEED-SHA",
      "DH-DSS-SEED-SHA",
      "DH-RSA-SEED-SHA",
      "DHE-DSS-SEED-SHA",
      "DHE-RSA-SEED-SHA",
      "ADH-SEED-SHA",

      // TLS v1.2 ciphersuites
      "NULL-SHA256",
      "AES128-SHA256",
      "AES256-SHA256",
      "DH-DSS-AES128-SHA256",
      "DH-RSA-AES128-SHA256",
      "DHE-DSS-AES128-SHA256",
      "DHE-RSA-AES128-SHA256",
      "DH-DSS-AES256-SHA256",
      "DH-RSA-AES256-SHA256",
      "DHE-DSS-AES256-SHA256",
      "DHE-RSA-AES256-SHA256",
      "ADH-AES128-SHA256",
      "ADH-AES256-SHA256",

      // TLS v1.2 GCM ciphersuites from RFC 5288
      "AES128-GCM-SHA256",
      "AES256-GCM-SHA384",
      "DHE-RSA-AES128-GCM-SHA256",
      "DHE-RSA-AES256-GCM-SHA384",
      "DH-RSA-AES128-GCM-SHA256",
      "DH-RSA-AES256-GCM-SHA384",
      "DHE-DSS-AES128-GCM-SHA256",
      "DHE-DSS-AES256-GCM-SHA384",
      "DH-DSS-AES128-GCM-SHA256",
      "DH-DSS-AES256-GCM-SHA384",
      "ADH-AES128-GCM-SHA256",
      "ADH-AES256-GCM-SHA384",

      // ECDH HMAC based ciphersuites from RFC 5289

      "ECDHE-ECDSA-AES128-SHA256",
      "ECDHE-ECDSA-AES256-SHA384",
      "ECDH-ECDSA-AES128-SHA256",
      "ECDH-ECDSA-AES256-SHA384",
      "ECDHE-RSA-AES128-SHA256",
      "ECDHE-RSA-AES256-SHA384",
      "ECDH-RSA-AES128-SHA256",
      "ECDH-RSA-AES256-SHA384",

      // ECDH GCM based ciphersuites from RFC 5289
      "ECDHE-ECDSA-AES128-GCM-SHA256",
      "ECDHE-ECDSA-AES256-GCM-SHA384",
      "ECDH-ECDSA-AES128-GCM-SHA256",
      "ECDH-ECDSA-AES256-GCM-SHA384",
      "ECDHE-RSA-AES128-GCM-SHA256",
      "ECDHE-RSA-AES256-GCM-SHA384",
      "ECDH-RSA-AES128-GCM-SHA256",
      "ECDH-RSA-AES256-GCM-SHA384",
      "ECDHE-RSA-CHACHA20-POLY1305",
      "ECDHE-ECDSA-CHACHA20-POLY1305",
      "ECDHE-PSK-CHACHA20-POLY1305",

      // TLS 1.3 ciphersuites from RFC 8446.
      "TLS_AES_128_GCM_SHA256",
      "TLS_AES_256_GCM_SHA384",
      "TLS_CHACHA20_POLY1305_SHA256",

      // Configurations include in the default cipher list
      "ALL",
      "HIGH",
      "!aNULL",
      "!eNULL",
      "!EXPORT",
      "!DES",
      "!RC4",
      "!MD5",
      "!PSK",
      "PSK",
      "!SRP",
      "!CAMELLIA",
    ]);
  }
  return _VALID_CIPHERS_SET;
}

function validateCiphers(ciphers: string, name: string = "options") {
  // Set the cipher list and cipher suite before anything else because
  // @SECLEVEL=<n> changes the security level and that affects subsequent
  // operations.
  if (ciphers !== undefined && ciphers !== null) {
    validateString(ciphers, `${name}.ciphers`);

    // TODO: right now we need this because we dont create the CTX before listening/connecting
    // we need to change that in the future and let BoringSSL do the validation
    const ciphersSet = getValidCiphersSet();
    const requested = ciphers.split(":");
    for (const r of requested) {
      if (r && !StringPrototypeStartsWith.$call(r, "TLS_") && !ciphersSet.has(r)) {
        throw $ERR_SSL_NO_CIPHER_MATCH();
      }
    }
  }
}

const SymbolReplace = Symbol.replace;
const RegExpPrototypeSymbolReplace = RegExp.prototype[SymbolReplace];
const RegExpPrototypeExec = RegExp.prototype.exec;
const ObjectAssign = Object.assign;

const StringPrototypeStartsWith = String.prototype.startsWith;
const StringPrototypeSlice = String.prototype.slice;
const StringPrototypeIncludes = String.prototype.includes;
const StringPrototypeSplit = String.prototype.split;
const StringPrototypeIndexOf = String.prototype.indexOf;
const StringPrototypeSubstring = String.prototype.substring;
const StringPrototypeEndsWith = String.prototype.endsWith;
const StringFromCharCode = String.fromCharCode;
const StringPrototypeCharCodeAt = String.prototype.charCodeAt;

const ArrayPrototypeIncludes = Array.prototype.includes;
const ArrayPrototypeJoin = Array.prototype.join;
const ArrayPrototypeForEach = Array.prototype.forEach;
const ArrayPrototypePush = Array.prototype.push;
const ArrayPrototypeSome = Array.prototype.some;
const ArrayPrototypeReduce = Array.prototype.reduce;

const ObjectFreeze = Object.freeze;

function parseCertString() {
  // Removed since JAN 2022 Node v18.0.0+ https://github.com/nodejs/node/pull/41479
  throwNotImplemented("Not implemented");
}

let warnedRejectUnauthorized = false;
function getRejectUnauthorizedDefault() {
  const v = process.env.NODE_TLS_REJECT_UNAUTHORIZED;
  if (v === "0" && !warnedRejectUnauthorized) {
    warnedRejectUnauthorized = true;
    process.emitWarning(
      "Setting the NODE_TLS_REJECT_UNAUTHORIZED environment variable to '0' makes TLS connections and HTTPS requests insecure by disabling certificate verification.",
    );
  }
  return v !== "0" && v !== "false";
}

function unfqdn(host) {
  return RegExpPrototypeSymbolReplace.$call(/[.]$/, host, "");
}
// String#toLowerCase() is locale-sensitive so we use
// a conservative version that only lowercases A-Z.
function toLowerCase(c) {
  return StringFromCharCode(32 + StringPrototypeCharCodeAt.$call(c, 0));
}

function splitHost(host) {
  return StringPrototypeSplit.$call(RegExpPrototypeSymbolReplace.$call(/[A-Z]/g, unfqdn(host), toLowerCase), ".");
}

function check(hostParts, pattern, wildcards) {
  // Empty strings, null, undefined, etc. never match.
  if (!pattern) return false;

  if (ArrayPrototypeIncludes.$call(hostParts, "")) return false;
  const isBadHost = s => RegExpPrototypeExec.$call(/[^a-z0-9_-]/, s) !== null;
  if (ArrayPrototypeSome.$call(hostParts, isBadHost)) return false;

  const patternParts = splitHost(pattern);

  if (hostParts.length !== patternParts.length) return false;

  // Pattern has empty components, e.g. "bad..example.com".
  if (ArrayPrototypeIncludes.$call(patternParts, "")) return false;

  // RFC 6125 allows IDNA U-labels (Unicode) in names but we have no
  // good way to detect their encoding or normalize them so we simply
  // reject them.  Control characters and blanks are rejected as well
  // because nothing good can come from accepting them.
  const isBad = s => RegExpPrototypeExec.$call(/[^\u0021-\u007F]/u, s) !== null;
  if (ArrayPrototypeSome.$call(patternParts, isBad)) return false;

  // Check host parts from right to left first.
  for (let i = hostParts.length - 1; i > 0; i -= 1) {
    if (hostParts[i] !== patternParts[i]) return false;
  }

  const hostSubdomain = hostParts[0];
  const patternSubdomain = patternParts[0];
  const patternSubdomainParts = StringPrototypeSplit.$call(patternSubdomain, "*");

  // Short-circuit when the subdomain does not contain a wildcard.
  // RFC 6125 does not allow wildcard substitution for components
  // containing IDNA A-labels (Punycode) so match those verbatim.
  if (patternSubdomainParts.length === 1 || StringPrototypeIncludes.$call(patternSubdomain, "xn--"))
    return hostSubdomain === patternSubdomain;

  if (!wildcards) return false;

  // More than one wildcard is always wrong.
  if (patternSubdomainParts.length > 2) return false;

  // *.tld wildcards are not allowed.
  if (patternParts.length <= 2) return false;

  const { 0: prefix, 1: suffix } = patternSubdomainParts;

  if (prefix.length + suffix.length > hostSubdomain.length) return false;

  if (!StringPrototypeStartsWith.$call(hostSubdomain, prefix)) return false;

  if (!StringPrototypeEndsWith.$call(hostSubdomain, suffix)) return false;

  return true;
}

// This pattern is used to determine the length of escaped sequences within
// the subject alt names string. It allows any valid JSON string literal.
// This MUST match the JSON specification (ECMA-404 / RFC8259) exactly.
const jsonStringPattern =
  // eslint-disable-next-line no-control-regex
  /^"(?:[^"\\\u0000-\u001f]|\\(?:["\\/bfnrt]|u[0-9a-fA-F]{4}))*"/;

function splitEscapedAltNames(altNames) {
  const result = [];
  let currentToken = "";
  let offset = 0;
  while (offset !== altNames.length) {
    const nextSep = StringPrototypeIndexOf.$call(altNames, ", ", offset);
    const nextQuote = StringPrototypeIndexOf.$call(altNames, '"', offset);
    if (nextQuote !== -1 && (nextSep === -1 || nextQuote < nextSep)) {
      // There is a quote character and there is no separator before the quote.
      currentToken += StringPrototypeSubstring.$call(altNames, offset, nextQuote);
      const match = RegExpPrototypeExec.$call(jsonStringPattern, StringPrototypeSubstring.$call(altNames, nextQuote));
      if (!match) {
        throw $ERR_TLS_CERT_ALTNAME_FORMAT();
      }
      currentToken += JSON.parse(match[0]);
      offset = nextQuote + match[0].length;
    } else if (nextSep !== -1) {
      // There is a separator and no quote before it.
      currentToken += StringPrototypeSubstring.$call(altNames, offset, nextSep);
      ArrayPrototypePush.$call(result, currentToken);
      currentToken = "";
      offset = nextSep + 2;
    } else {
      currentToken += StringPrototypeSubstring.$call(altNames, offset);
      offset = altNames.length;
    }
  }
  ArrayPrototypePush.$call(result, currentToken);
  return result;
}

function isNonCanonicalIPv4(host) {
  const parts = StringPrototypeSplit.$call(host, ".");
  if (parts.length === 0 || parts.length > 4) return false;
  for (let i = 0; i < parts.length; i++) {
    const p = parts[i];
    if (p.length === 0 || RegExpPrototypeExec.$call(/^(?:[0-9]+|0[xX][0-9a-fA-F]*)$/, p) === null) return false;
  }
  return true;
}

function checkServerIdentity(hostname, cert) {
  const subject = cert.subject;
  const altNames = cert.subjectaltname;
  const dnsNames = [];
  const ips = [];

  hostname = "" + hostname;

  if (altNames) {
    const splitAltNames = StringPrototypeIncludes.$call(altNames, '"')
      ? splitEscapedAltNames(altNames)
      : StringPrototypeSplit.$call(altNames, ", ");
    ArrayPrototypeForEach.$call(splitAltNames, name => {
      if (StringPrototypeStartsWith.$call(name, "DNS:")) {
        ArrayPrototypePush.$call(dnsNames, StringPrototypeSlice.$call(name, 4));
      } else if (StringPrototypeStartsWith.$call(name, "IP Address:")) {
        const canon = canonicalizeIP(StringPrototypeSlice.$call(name, 11));
        if (typeof canon === "string") ArrayPrototypePush.$call(ips, canon);
      }
    });
  }

  let valid = false;
  let reason = "Unknown reason";

  hostname = unfqdn(hostname); // Remove trailing dot for error messages.
  const hasUrlDelimiter = RegExpPrototypeExec.$call(/[\/\\?#@\uFF0F]/, hostname) !== null;
  if (hasUrlDelimiter) {
    if (dnsNames.length > 0) {
      reason = `Host: ${hostname}. is not in the cert's altnames: ${altNames}`;
    } else if (subject?.CN) {
      reason = `Host: ${hostname}. is not cert's CN: ${subject.CN}`;
    } else {
      reason = "Cert does not contain a DNS name";
    }
  } else if (net.isIP(hostname)) {
    const pct = StringPrototypeIndexOf.$call(hostname, "%");
    const addr = pct === -1 ? hostname : StringPrototypeSlice.$call(hostname, 0, pct);
    const canon = canonicalizeIP(addr);
    valid = typeof canon === "string" && ArrayPrototypeIncludes.$call(ips, canon);
    if (!valid) reason = `IP: ${hostname} is not in the cert's list: ` + ArrayPrototypeJoin.$call(ips, ", ");
  } else if (isNonCanonicalIPv4(hostname)) {
    reason = `IP: ${hostname} is not in the cert's list: ` + ArrayPrototypeJoin.$call(ips, ", ");
  } else if (dnsNames.length > 0 || subject?.CN) {
    let normalizedHost = hostname;
    if (RegExpPrototypeExec.$call(/[^\x00-\x7F]/, normalizedHost) !== null) {
      normalizedHost = domainToASCIIPure(normalizedHost);
    }
    const normalizedUnfqdn = unfqdn(normalizedHost);
    if (isNonCanonicalIPv4(normalizedUnfqdn)) {
      reason = `IP: ${hostname} is not in the cert's list: ` + ArrayPrototypeJoin.$call(ips, ", ");
    } else {
      const hostParts = splitHost(normalizedUnfqdn);
      const wildcard = pattern => check(hostParts, pattern, true);

      if (dnsNames.length > 0) {
        valid = ArrayPrototypeSome.$call(dnsNames, wildcard);
        if (!valid) reason = `Host: ${hostname}. is not in the cert's altnames: ${altNames}`;
      } else {
        // Match against Common Name only if no supported identifiers exist.
        const cn = subject.CN;

        if (Array.isArray(cn)) valid = ArrayPrototypeSome.$call(cn, wildcard);
        else if (cn) valid = wildcard(cn);

        if (!valid) reason = `Host: ${hostname}. is not cert's CN: ${cn}`;
      }
    }
  } else {
    reason = "Cert does not contain a DNS name";
  }
  if (!valid) {
    return $ERR_TLS_CERT_ALTNAME_INVALID(reason, hostname, cert);
  }
}

// Native SSL_CTX wrapper. `intern()` is WeakGCMap-memoised by config digest
// (the native `SSLContextCache` underneath is shared with every Zig consumer
// — Postgres, Valkey, `Bun.connect`, …), so identical options return the same
// native handle and the same `SSL_CTX*`. Replaces the SHA-256/WeakRef cache
// that used to live in this file.
const NativeSecureContext = $zig("SecureContext.zig", "js.getConstructor");

// Node treats any falsy key/cert/ca as "not provided" (test-tls-options-
// boolean-check.js exercises false/0/""). The bindgen SSLConfigFile union only
// accepts null|string|ArrayBuffer|Blob|array, so coerce falsy → null before
// crossing into native so `{ key: false }` etc. doesn't throw
// ERR_INVALID_ARG_TYPE from the bindgen layer.
function newNativeSecureContext(options, interned = false) {
  maybeWarnAboutExtraCACerts();
  options = options ?? {};
  const defaultCurve = tlsExports.DEFAULT_ECDH_CURVE;
  const needsDefaultCurve = (!options || options.ecdhCurve === undefined) && defaultCurve !== "auto";
  const defaultCA = defaultCACertificatesOverride;
  const needsDefaultCA = defaultCA !== undefined && (!options || !options.ca);
  const serverName = options?.serverName;
  const servername = options?.servername;
  const nulIdx = typeof serverName === "string" ? StringPrototypeIndexOf.$call(serverName, "\0") : -1;
  const nulIdxLower = typeof servername === "string" ? StringPrototypeIndexOf.$call(servername, "\0") : -1;
  if (
    needsDefaultCurve ||
    needsDefaultCA ||
    nulIdx !== -1 ||
    nulIdxLower !== -1 ||
    (options &&
      (!options.key ||
        !options.cert ||
        !options.ca ||
        options.pfx !== undefined ||
        options.ALPNProtocols != null ||
        typeof options.ciphers === "string" ||
        (options.rejectUnauthorized !== undefined && typeof options.rejectUnauthorized !== "boolean")))
  ) {
    options = {
      ...options,
      key: options?.key || null,
      cert: options?.cert || null,
      ca: options?.ca || (needsDefaultCA ? defaultCA : null),
      ...(options?.rejectUnauthorized !== undefined && typeof options.rejectUnauthorized !== "boolean"
        ? { rejectUnauthorized: options.rejectUnauthorized !== false }
        : undefined),
      ...(needsDefaultCurve ? { ecdhCurve: defaultCurve } : undefined),
      ...(nulIdx !== -1 ? { serverName: StringPrototypeSlice.$call(serverName, 0, nulIdx) } : undefined),
      ...(nulIdxLower !== -1 ? { servername: StringPrototypeSlice.$call(servername, 0, nulIdxLower) } : undefined),
    };
    if (options.pfx !== undefined) {
      const parsePFX = $newCppFunction("NodeTLS.cpp", "parsePFX", 2);
      const pfxList = Array.isArray(options.pfx) ? options.pfx : [options.pfx];
      const certs: any[] = options.cert ? (Array.isArray(options.cert) ? [...options.cert] : [options.cert]) : [];
      const keys: any[] = options.key ? (Array.isArray(options.key) ? [...options.key] : [options.key]) : [];
      const cas: any[] = options.ca ? (Array.isArray(options.ca) ? [...options.ca] : [options.ca]) : [];
      for (let i = 0; i < pfxList.length; i++) {
        const entry = pfxList[i];
        if (!entry) continue;
        const isObj = typeof entry === "object" && "buf" in entry;
        const buf = isObj ? entry.buf : entry;
        const pass = isObj && typeof entry.passphrase === "string" ? entry.passphrase : options.passphrase;
        const parsed = parsePFX(buf, pass);
        if (parsed.cert) {
          certs.push(parsed.ca?.length ? parsed.cert + "\n" + parsed.ca.join("\n") : parsed.cert);
        }
        if (parsed.key) keys.push(parsed.key);
        if (parsed.ca?.length) cas.push(...parsed.ca);
      }
      if (certs.length) options.cert = certs;
      if (keys.length) options.key = keys;
      if (cas.length) options.ca = cas;
      delete options.pfx;
    }
    if (typeof options.ciphers === "string") {
      const filtered = options.ciphers.split(":").filter(tlsCipherFilter).join(":");
      options.ciphers = filtered || undefined;
    }
    if (options.ALPNProtocols != null) {
      const rawALPN = options.ALPNProtocols;
      options.ALPNProtocols = undefined;
      convertALPNProtocols(rawALPN, options);
    }
  }
  return interned ? NativeSecureContext.intern(options) : new NativeSecureContext(options);
}

function isValidTLSProtocolVersion(version: unknown): boolean {
  return version === "TLSv1" || version === "TLSv1.1" || version === "TLSv1.2" || version === "TLSv1.3";
}

function validateTLSProtocolVersions(minVersion: unknown, maxVersion: unknown, secureProtocol: unknown): void {
  if (secureProtocol != null) {
    if (minVersion != null) {
      throw $ERR_TLS_PROTOCOL_VERSION_CONFLICT(
        JSON.stringify(minVersion) ?? String(minVersion),
        JSON.stringify(secureProtocol) ?? String(secureProtocol),
      );
    }
    if (maxVersion != null) {
      throw $ERR_TLS_PROTOCOL_VERSION_CONFLICT(
        JSON.stringify(maxVersion) ?? String(maxVersion),
        JSON.stringify(secureProtocol) ?? String(secureProtocol),
      );
    }
  }
  if (minVersion != null && !isValidTLSProtocolVersion(minVersion)) {
    throw $ERR_TLS_INVALID_PROTOCOL_VERSION(JSON.stringify(minVersion) ?? String(minVersion), "minimum");
  }
  if (maxVersion != null && !isValidTLSProtocolVersion(maxVersion)) {
    throw $ERR_TLS_INVALID_PROTOCOL_VERSION(JSON.stringify(maxVersion) ?? String(maxVersion), "maximum");
  }
}

var InternalSecureContext = class SecureContext {
  context;
  servername;

  constructor(options, interned = false) {
    if (options) {
      validateTLSProtocolVersions(options.minVersion, options.maxVersion, options.secureProtocol);
      if (options.cert) throwOnInvalidTLSArray("options.cert", options.cert);
      if (options.key) throwOnInvalidTLSArray("options.key", options.key);
      if (options.ca) throwOnInvalidTLSArray("options.ca", options.ca);
      if (options.crl != null) throwOnInvalidTLSArray("options.crl", options.crl);
      if (options.ecdhCurve !== undefined) validateString(options.ecdhCurve, "options.ecdhCurve");
      if (options.sigalgs !== undefined) {
        validateString(options.sigalgs, "options.sigalgs");
        if (options.sigalgs === "") {
          throw $ERR_INVALID_ARG_VALUE("options.sigalgs", options.sigalgs);
        }
      }
      if (options.passphrase != null && typeof options.passphrase !== "string")
        throw new TypeError("passphrase argument must be an string");
      if (options.servername != null && typeof options.servername !== "string")
        throw $ERR_INVALID_ARG_TYPE("options.servername", "string", options.servername);
      if (options.secureOptions != null && typeof options.secureOptions !== "number")
        throw $ERR_INVALID_ARG_TYPE("options.secureOptions", "number", options.secureOptions);
      if (!$isUndefinedOrNull(options.privateKeyIdentifier)) {
        if ($isUndefinedOrNull(options.privateKeyEngine))
          throw $ERR_INVALID_ARG_VALUE("options.privateKeyEngine", options.privateKeyEngine);
        if (typeof options.privateKeyIdentifier !== "string")
          throw $ERR_INVALID_ARG_TYPE(
            "options.privateKeyIdentifier",
            "string or one of null or undefined",
            options.privateKeyIdentifier,
          );
        if (typeof options.privateKeyEngine !== "string")
          throw $ERR_INVALID_ARG_TYPE(
            "options.privateKeyEngine",
            "string or one of null or undefined",
            options.privateKeyEngine,
          );
        if (options.key) {
          throw $ERR_INVALID_ARG_VALUE("options.privateKeyIdentifier", options.privateKeyIdentifier);
        }
        throw $ERR_CRYPTO_CUSTOM_ENGINE_NOT_SUPPORTED();
      }
      if (options.pfx !== undefined) {
        if ((isArrayBuffer(options.pfx) || isArrayBufferView(options.pfx)) && options.pfx.byteLength === 0) {
          throw new Error("PFX certificate argument is mandatory");
        }
      }
    }
    // The native handle (SSL_CTX wrapper) is what's memoised — not this JS
    // object — so per-call fields like `servername` come from THIS call's
    // options while the expensive SSL_CTX is shared.
    this.context = newNativeSecureContext(options, interned);
    this.servername = options?.servername;
  }
};

const SecureContext = new Proxy(InternalSecureContext, {
  apply(target, _thisArg, args) {
    return new (target as any)(...args);
  },
});
Object.defineProperty(InternalSecureContext.prototype, "constructor", {
  value: SecureContext,
  writable: true,
  enumerable: false,
  configurable: true,
});

function createSecureContext(options) {
  if (options instanceof InternalSecureContext) return options;
  return new InternalSecureContext(options);
}

function createInternedSecureContext(options) {
  if (options instanceof InternalSecureContext) return options;
  return new InternalSecureContext(options, true);
}

// Translate some fields from the handle's C-friendly format into more idiomatic
// javascript object representations before passing them back to the user.  Can
// be used on any cert object, but changing the name would be semver-major.
function translatePeerCertificate(c) {
  return c;
}

const ksecureContext = Symbol("ksecureContext");
const kcheckServerIdentity = Symbol("kcheckServerIdentity");
const ksession = Symbol("ksession");
const krenegotiationDisabled = Symbol("renegotiationDisabled");

const buntls = Symbol.for("::buntls::");
const kUpgradeServerTLS = Symbol.for("::bunUpgradeServerTLS::");
const kUpgradeClientTLS = Symbol.for("::bunUpgradeClientTLS::");
const kStandaloneWrap = Symbol.for("::bunStandaloneWrap::");
const kVerifyError = Symbol.for("::bunTLSVerifyError::");
let netClientSocketChannel;
const kerrorEmitted = Symbol.for("::buntlsErrorEmitted::");
const khandshakeTimer = Symbol.for("::buntlsHandshakeTimer::");
const kOrigServername = Symbol("kOrigServername");
const kPsk = Symbol.for("::bunPsk::");

function TLSSocket(socket?, options?) {
  this[ksecureContext] = undefined;
  this.ALPNProtocols = undefined;
  this[kcheckServerIdentity] = undefined;
  this[ksession] = undefined;
  this.alpnProtocol = null;
  this.ALPNCallback = undefined;
  this._secureEstablished = false;
  this._rejectUnauthorized = getRejectUnauthorizedDefault();
  this[kVerifyError] = null;
  this.ssl = { verifyError: () => this[kVerifyError] ?? null };
  this._securePending = true;
  this._newSessionPending = undefined;
  this._controlReleased = false;
  this.secureConnecting = false;
  this._SNICallback = undefined;
  this.servername = undefined;
  this.authorized = false;
  this.authorizationError = null;
  this[krenegotiationDisabled] = undefined;
  this.encrypted = true;
  this.clientRenegotiationLimit = undefined;
  this.clientRenegotiationWindow = undefined;
  this[kPsk] = undefined;

  const isStreamLike = s =>
    s != null &&
    typeof s === "object" &&
    (s instanceof Duplex ||
      (typeof s.on === "function" &&
        typeof s.write === "function" &&
        typeof s.end === "function" &&
        typeof s.pause === "function" &&
        typeof s.resume === "function"));

  const isNetSocketOrDuplex = isStreamLike(socket);

  if (isNetSocketOrDuplex) {
    options = { ...options, allowHalfOpen: options?.allowHalfOpen ?? (socket instanceof NetSocket ? socket.allowHalfOpen : false), onread: null };
  } else if (socket !== undefined && options !== undefined) {
    throw new TypeError("socket must be an instance of net.Socket or Duplex");
  } else {
    options = options || socket || {};
    const wrapped = options.socket;
    if (wrapped !== undefined && !isStreamLike(wrapped)) {
      throw new TypeError("socket must be an instance of net.Socket or Duplex");
    }
    if (wrapped) {
      options = { ...options, allowHalfOpen: options.allowHalfOpen ?? (wrapped instanceof NetSocket ? wrapped.allowHalfOpen : false), onread: null };
    }
  }

  NetSocket.$call(
    this,
    options.readable === undefined && options.writable === undefined && options.typeOfService === undefined
      ? options
      : { ...options, readable: undefined, writable: undefined, typeOfService: undefined },
  );

  this.on("error", this._tlsError);

  this.ciphers = options.ciphers;
  if (this.ciphers) {
    validateCiphers(options.ciphers);
  }
  this.secureOptions = options.secureOptions;
  this.minVersion = options.minVersion;
  this.maxVersion = options.maxVersion;

  const psk = readPskOptions(options, Boolean(options.isServer));
  if (psk) this[kPsk] = psk;

  if (typeof options === "object") {
    const { ALPNProtocols, ALPNCallback } = options;
    if (ALPNCallback !== undefined) {
      validateFunction(ALPNCallback, "options.ALPNCallback");
      if (ALPNProtocols) {
        throw $ERR_TLS_ALPN_CALLBACK_WITH_PROTOCOLS();
      }
      this.ALPNCallback = ALPNCallback;
    }
    if (ALPNProtocols) {
      convertALPNProtocols(ALPNProtocols, this);
      if (!this.ALPNProtocols && typeof ALPNProtocols !== "string" && !isArrayBuffer(ALPNProtocols)) {
        throw new TypeError("Must give a Buffer as first argument");
      }
    }

    if (isNetSocketOrDuplex) {
      this._handle = socket;
      // keep compatibility with http2-wrapper or other places that try to grab JSStreamSocket in node.js, with here is just the TLSSocket
      this._handle._parentWrap = this;
    }
  }
  if (options.secureContext !== undefined && !(options.secureContext instanceof InternalSecureContext)) {
    throw $ERR_TLS_INVALID_CONTEXT();
  }
  this[ksecureContext] = options.secureContext || createInternedSecureContext(options);
  this.authorized = false;
  this.secureConnecting = true;
  this._secureEstablished = false;
  this._securePending = true;
  if (options.checkServerIdentity !== undefined) {
    validateFunction(options.checkServerIdentity, "options.checkServerIdentity");
  }
  this[kcheckServerIdentity] = options.checkServerIdentity || checkServerIdentity;
  this[ksession] = options.session || null;
  this.clientRenegotiationLimit = options.clientRenegotiationLimit ?? CLIENT_RENEG_LIMIT;
  this.clientRenegotiationWindow = options.clientRenegotiationWindow ?? CLIENT_RENEG_WINDOW;

  if (isNetSocketOrDuplex) {
    if (options.isServer) {
      this.isServer = true;
      this.server = options.server;
      this._requestCert = Boolean(options.requestCert);
      if (options.rejectUnauthorized !== undefined) {
        this._rejectUnauthorized = options.rejectUnauthorized;
      } else {
        this._rejectUnauthorized = true;
      }
      if (options.SNICallback != null) {
        validateFunction(options.SNICallback, "options.SNICallback");
      }
      this._SNICallback = options.SNICallback;
      const sniCallback = this._SNICallback;
      const resolveSNI = $newZigFunction("Listener.zig", "jsResolveSNI", 3);
      const wrappedSNICallback =
        typeof sniCallback === "function"
          ? (servername: string, socket: any) => {
              let settled = false;
              sniCallback.$call(this, servername, (err: any, context: any) => {
                if (settled) return;
                settled = true;
                if (err) {
                  resolveSNI(socket, err, undefined);
                  return;
                }
                if (context == null) {
                  resolveSNI(socket, null, undefined);
                  return;
                }
                const innerContext = typeof context === "object" ? context.context : undefined;
                resolveSNI(socket, null, innerContext ?? context);
              });
            }
          : undefined;
      const contextsEntries =
        options.contexts instanceof Map
          ? Array.from(options.contexts, ([name, ctx]) => [name, ctx?.context ?? ctx])
          : options.contexts;

      const alpnBuf = this.ALPNProtocols
        ? Buffer.isBuffer(this.ALPNProtocols)
          ? this.ALPNProtocols.buffer.slice(
              this.ALPNProtocols.byteOffset,
              this.ALPNProtocols.byteOffset + this.ALPNProtocols.byteLength,
            )
          : this.ALPNProtocols
        : null;

      this[kUpgradeServerTLS](
        socket,
        {
          key: options.key,
          cert: options.cert,
          ca: options.ca,
          passphrase: options.passphrase,
          secureOptions: options.secureOptions,
          minVersion: options.minVersion,
          maxVersion: options.maxVersion,
          requestCert: this._requestCert,
          rejectUnauthorized: this._rejectUnauthorized,
          ALPNProtocols: alpnBuf,
          ALPNCallback: this.ALPNCallback ? this.ALPNCallback.bind(this) : undefined,
          SNICallback: wrappedSNICallback,
          contexts: contextsEntries,
          ciphers: this.ciphers ?? options.ciphers,
          sigalgs: this.sigalgs ?? options.sigalgs,
          secureContext: this[ksecureContext]?.context ?? options.secureContext?.context ?? options.secureContext,
        },
        {
          open(s) {
            const self = s.data?.self;
            if (!self) return;
            self.connecting = false;
          },
          data(s, buffer) {
            const self = s.data?.self;
            if (!self) return;
            self._unrefTimer();
            self[kBytesRead] = (self[kBytesRead] || 0) + buffer.length;
            if (!self.push(buffer)) s.pause();
          },
          drain(s) {
            const self = s.data?.self;
            if (!self) return;
            self.emit("drain");
          },
          end(s) {
            const self = s.data?.self;
            if (!self || self.destroyed || self._readableState?.ended) return;
            self.push(null);
            self.read(0);
          },
          close(s, err) {
            const self = s.data?.self;
            if (!self) return;
            if (!err && !self.destroyed && !self._hadError) {
              if (!self._readableState?.ended && !self._readableState?.endEmitted && !self.readableEnded) {
                self.push(null);
                self.read(0);
              }
              if (self.allowHalfOpen) {
                return;
              }
              const onEnd = () => {
                if (self.destroyed) return;
                if (!self.writableFinished) {
                  if (self.writableEnded || self.writableEnding) {
                    self.once("finish", () => !self.destroyed && self.destroy());
                  } else {
                    process.nextTick(() => {
                      if (self.destroyed) return;
                      if (!self.writableFinished) {
                        self.once("finish", () => !self.destroyed && self.destroy());
                        if (!self.writableEnded) {
                          self.end();
                        }
                      } else {
                        self.destroy();
                      }
                    });
                  }
                } else {
                  self.destroy();
                }
              };
              if (self.readableEnded) {
                onEnd();
              } else {
                self.once("end", onEnd);
              }
              return;
            }
            self.destroy(err);
          },
          handshake(s, success, verifyError) {
            const self = s.data?.self;
            if (!self) return;
            if (!success && verifyError?.code === "ECONNRESET") {
              const err = new Error("socket hang up");
              (err as any).code = "ECONNRESET";
              self._hadError = true;
              self.destroy(err);
              return;
            }
            if (!success && !(self.isServer && !self._rejectUnauthorized && verifyError)) {
              self._securePending = false;
              self.secureConnecting = false;
              self._secureEstablished = false;
              if (verifyError) {
                self.authorized = false;
                self.authorizationError = verifyError.code || verifyError.message;
                if (self._rejectUnauthorized) {
                  self._emitTLSError(verifyError);
                }
              }
              self.destroy();
              return;
            }
            self._securePending = false;
            self.secureConnecting = false;
            self._secureEstablished = !!success || Boolean(self.isServer && !self._rejectUnauthorized && verifyError);
            const origServername = self.servername;
            self.servername = s.getServername() || false;
            self.alpnProtocol = s.alpnProtocol;
            if (!verifyError && !self.isServer && (self._rejectUnauthorized || self._requestCert) && typeof origServername === "string" && origServername.length > 0 && typeof self[kcheckServerIdentity] === "function") {
              verifyError = self[kcheckServerIdentity](origServername, self.getPeerCertificate(true));
            }
            if (self.isServer ? self._requestCert : self._requestCert || self._rejectUnauthorized) {
              if (verifyError) {
                self.authorized = false;
                self.authorizationError = verifyError.code || verifyError.message;
                if (self._rejectUnauthorized) {
                  self._emitTLSError(verifyError);
                  self.emit("secure", self);
                  self.destroy();
                  return;
                }
              } else {
                self.authorized = true;
              }
            } else {
              self.authorized = false;
            }
            self.emit("secure", self);
            if (self.isPaused() && !self._readableState.reading && !self.destroyed) {
              s.pause();
            }
          },
          session(s, session) {
            const self = s.data?.self;
            if (!self) return;
            self.emit("session", session);
          },
          error(s, error) {
            const self = s.data?.self;
            if (!self) return;
            if (error?.code === "EPROTO" && error?.syscall === "ssl" && typeof error?.message === "string") {
              const colonIdx = error.message.lastIndexOf(":");
              const reason = colonIdx !== -1 ? error.message.slice(colonIdx + 1) : "";
              if (reason.length > 0 && !reason.includes(" ")) {
                error.code = `ERR_SSL_${reason}`;
              }
            }
            self._hadError = true;
            self.emit("error", error);
            if (!self.destroyed) {
              self._readableState.errorEmitted = true;
              self._writableState.errorEmitted = true;
              self.destroy(error);
            }
          },
        },
      );
    } else {
      this._rejectUnauthorized = ObjectPrototypeHasOwnProperty.$call(options, "rejectUnauthorized")
        ? options.rejectUnauthorized !== false
        : getRejectUnauthorizedDefault();
      this[kStandaloneWrap] = true;
      this[kUpgradeClientTLS](socket, options.servername, this[kcheckServerIdentity]);
    }
  }
}
$toClass(TLSSocket, "TLSSocket", NetSocket);

TLSSocket.prototype._tlsError = function _tlsError(err) {
  this.emit("_tlsError", err);
  if (this._controlReleased) return err;
  return null;
};

TLSSocket.prototype._emitTLSError = function _emitTLSError(err) {
  const e = this._tlsError(err);
  if (e) this.emit("error", e);
};

TLSSocket.prototype._releaseControl = function _releaseControl() {
  if (this._controlReleased) return false;
  this._controlReleased = true;
  this.removeListener("error", this._tlsError);
  return true;
};

TLSSocket.prototype._start = function _start() {
  // some frameworks uses this _start internal implementation is suposed to start TLS handshake/connect
  if (this._handle || this.connecting) return;
  this.connect();
};

TLSSocket.prototype.getSession = function getSession() {
  return this._handle?.getSession?.();
};

TLSSocket.prototype.getEphemeralKeyInfo = function getEphemeralKeyInfo() {
  return this._handle?.getEphemeralKeyInfo?.();
};

TLSSocket.prototype.getCipher = function getCipher() {
  return this._handle?.getCipher?.();
};

TLSSocket.prototype.getSharedSigalgs = function getSharedSigalgs() {
  return this._handle?.getSharedSigalgs?.();
};

TLSSocket.prototype.getProtocol = function getProtocol() {
  return this._handle?.getTLSVersion?.();
};

TLSSocket.prototype.getFinished = function getFinished() {
  return this._handle?.getTLSFinishedMessage?.() || undefined;
};

TLSSocket.prototype.getPeerFinished = function getPeerFinished() {
  return this._handle?.getTLSPeerFinishedMessage?.() || undefined;
};

TLSSocket.prototype.isSessionReused = function isSessionReused() {
  return this._handle?.isSessionReused?.() ?? false;
};

TLSSocket.prototype.renegotiate = function renegotiate(options, callback) {
  if (this[krenegotiationDisabled]) {
    // if renegotiation is disabled should emit error event in nextTick for nodejs compatibility
    const error = $ERR_TLS_RENEGOTIATION_DISABLED();
    if (typeof callback === "function") process.nextTick(callback, error);
    return false;
  }

  const socket = this._handle;
  // if the socket is detached we can't renegotiate, nodejs do a noop too (we should not return false or true here)
  if (!socket) return;

  if (options) {
    let requestCert = !!this._requestCert;
    let rejectUnauthorized = !!this._rejectUnauthorized;

    if (options.requestCert !== undefined) requestCert = !!options.requestCert;
    if (options.rejectUnauthorized !== undefined) rejectUnauthorized = !!options.rejectUnauthorized;

    if (requestCert !== this._requestCert || rejectUnauthorized !== this._rejectUnauthorized) {
      socket.setVerifyMode?.(requestCert, rejectUnauthorized);
      this._requestCert = requestCert;
      this._rejectUnauthorized = rejectUnauthorized;
    }
  }
  try {
    socket.renegotiate?.();
    // if renegotiate is successful should emit secure event when done
    if (typeof callback === "function") this.once("secure", () => callback(null));
    return true;
  } catch (err) {
    // if renegotiate fails should emit error event in nextTick for nodejs compatibility
    if (typeof callback === "function") process.nextTick(callback, err);
    return false;
  }
};

TLSSocket.prototype.disableRenegotiation = function disableRenegotiation() {
  this[krenegotiationDisabled] = true;
  // disable renegotiation on the socket
  return this._handle?.disableRenegotiation?.();
};

TLSSocket.prototype.getTLSTicket = function getTLSTicket() {
  return this._handle?.getTLSTicket?.();
};

TLSSocket.prototype.exportKeyingMaterial = function exportKeyingMaterial(length, label, context) {
  if (context) {
    return this._handle?.exportKeyingMaterial?.(length, label, context);
  }
  return this._handle?.exportKeyingMaterial?.(length, label);
};

TLSSocket.prototype.setMaxSendFragment = function setMaxSendFragment(size) {
  return this._handle?.setMaxSendFragment?.(size) || false;
};

TLSSocket.prototype.enableTrace = function enableTrace() {
  // only for debug purposes so we just mock for now
};

TLSSocket.prototype.setServername = function setServername(name) {
  if (this.isServer) {
    throw $ERR_TLS_SNI_FROM_SERVER();
  }
  // if the socket is detached we can't set the servername but we set this property so when open will auto set to it
  this.servername = name;
  this._handle?.setServername?.(name);
};

TLSSocket.prototype.setSession = function setSession(session) {
  this[ksession] = session;
  if (this[kStandaloneWrap]) return;
  if (typeof session === "string") session = Buffer.from(session, "latin1");
  return this._handle?.setSession?.(session);
};

TLSSocket.prototype.setKeyCert = function setKeyCert(context) {
  const nativeCtx =
    context && typeof context === "object" && context.context
      ? context.context
      : context?.constructor?.name === "SecureContext"
        ? context
        : createSecureContext(context).context;
  return this._handle?.setKeyCert?.(nativeCtx);
};

TLSSocket.prototype.getPeerCertificate = function getPeerCertificate(abbreviated) {
  if (this._handle) {
    const cert =
      arguments.length < 1 ? this._handle.getPeerCertificate?.() : this._handle.getPeerCertificate?.(abbreviated);
    if (cert) {
      return translatePeerCertificate(cert);
    }
    return {};
  }
  return null;
};

TLSSocket.prototype.getCertificate = function getCertificate() {
  // need to implement certificate on socket.zig
  const cert = this._handle?.getCertificate?.();
  if (cert) {
    // It's not a peer cert, but the formatting is identical.
    return translatePeerCertificate(cert);
  }
};

TLSSocket.prototype.getPeerX509Certificate = function getPeerX509Certificate() {
  return this._handle?.getPeerX509Certificate?.();
};

TLSSocket.prototype.getX509Certificate = function getX509Certificate() {
  return this._handle?.getX509Certificate?.();
};

TLSSocket.prototype[buntls] = function (port, host) {
  const ctx = this[ksecureContext];
  // RFC 6066 forbids IP literals in SNI. Match Node.js: only default servername to host
  // when host is not an IP. For IP hosts, pass "" so the native layer skips SNI instead of
  // falling back to the connection host.
  let servername = this[kOrigServername] ?? (this.servername || ctx?.servername);
  if (servername == null) {
    servername = host && !net.isIP(host) ? host : "";
  }
  const hasExplicitServername = servername !== "";
  const isIPHost = !hasExplicitServername && Boolean(host && net.isIP(host));
  const sniNulIdx = typeof servername === "string" ? StringPrototypeIndexOf.$call(servername, "\0") : -1;
  if (sniNulIdx !== -1) {
    this[kOrigServername] = servername;
    this.servername = servername;
  }
  const sniServername = sniNulIdx !== -1 ? StringPrototypeSlice.$call(servername, 0, sniNulIdx) : servername;
  const hasSpecialServername =
    typeof servername === "string" && RegExpPrototypeExec.$call(/[\/\\?#@\u3002\uFF0E\uFF61\uFF0F]/, servername) !== null;
  const checkServerIdentityBase = this[kcheckServerIdentity];
  const customCheckServerIdentity =
    checkServerIdentityBase !== checkServerIdentity || sniNulIdx !== -1 || isIPHost || hasSpecialServername
      ? sniNulIdx !== -1
        ? (_hostname: string, cert: any) => checkServerIdentityBase(servername, cert)
        : isIPHost
          ? (_hostname: string, cert: any) => checkServerIdentityBase(host, cert)
          : checkServerIdentityBase
      : undefined;
  return {
    socket: this._handle,
    ALPNProtocols: this.ALPNProtocols,
    checkServerIdentity: customCheckServerIdentity,
    session: this[ksession],
    rejectUnauthorized: this._rejectUnauthorized,
    requestCert: this._requestCert,
    allowPartialTrustChain: this.allowPartialTrustChain,
    ciphers: this.ciphers,
    secureOptions: this.secureOptions,
    minVersion: this.minVersion,
    maxVersion: this.maxVersion,
    // Hand the native SSL_CTX wrapper to upgradeTLS so it can up_ref instead
    // of rebuilding from raw cert/key bytes.
    secureContext: ctx?.context,
    servername: sniServername,
    clientRenegotiationLimit: this.clientRenegotiationLimit,
    clientRenegotiationWindow: this.clientRenegotiationWindow,
  };
};

let CLIENT_RENEG_LIMIT = 3,
  CLIENT_RENEG_WINDOW = 600;

function onSocketTLSError(err) {
  if (!this._controlReleased && !this[kerrorEmitted]) {
    this[kerrorEmitted] = true;
    this.server?.emit("tlsClientError", err, this);
  }
}

function onSocketTLSClose(hadError) {
  if (this[khandshakeTimer]) {
    clearTimeout(this[khandshakeTimer]);
    this[khandshakeTimer] = undefined;
  }
  if (hadError) return;
  if (!this._controlReleased && !this[kerrorEmitted]) {
    this[kerrorEmitted] = true;
    this.server?.emit("tlsClientError", new ConnResetException("socket hang up"), this);
  }
}

function onHandshakeDeadline(socket) {
  socket[khandshakeTimer] = undefined;
  if (socket.destroyed) return;
  socket._emitTLSError($ERR_TLS_HANDSHAKE_TIMEOUT());
  socket.emit("timeout");
}

function armHandshakeDeadline(server, socket) {
  const handshakeTimeout = server._handshakeTimeout;
  if (!(handshakeTimeout > 0)) return;
  const timer = setTimeout(onHandshakeDeadline, handshakeTimeout, socket);
  timer.unref?.();
  socket[khandshakeTimer] = timer;
}

function initAcceptedTLSSocket(server, socket) {
  socket[kerrorEmitted] = false;
  socket.on("_tlsError", onSocketTLSError);
  socket.on("error", onSocketTLSError);
  socket.on("close", onSocketTLSClose);
  armHandshakeDeadline(server, socket);
}

function Server(options, secureConnectionListener): void {
  if (!(this instanceof Server)) {
    return new Server(options, secureConnectionListener);
  }

  if (typeof options === "function") {
    secureConnectionListener = options;
    options = undefined;
  }

  NetServer.$apply(this, [options]);
  if (typeof secureConnectionListener === "function") {
    this.on("secureConnection", secureConnectionListener);
  }

  this.key = undefined;
  this.cert = undefined;
  this.ca = undefined;
  this.passphrase = undefined;
  this.secureOptions = undefined;
  this.minVersion = undefined;
  this.maxVersion = undefined;
  this._rejectUnauthorized = true;
  this._requestCert = undefined;
  this.servername = undefined;
  this.ALPNProtocols = undefined;
  this.ALPNCallback = undefined;
  this._SNICallback = undefined;
  const psk = options != null && typeof options === "object" ? readPskOptions(options, true) : undefined;
  this[kPsk] = psk;

  if (options != null && typeof options === "object") {
    const sniCallback = options.SNICallback;
    if (sniCallback != null) {
      validateFunction(sniCallback, "options.SNICallback");
      this._SNICallback = sniCallback;
    }
    const alpnCallback = options.ALPNCallback;
    if (alpnCallback !== undefined) {
      validateFunction(alpnCallback, "options.ALPNCallback");
      if (options.ALPNProtocols) {
        throw $ERR_TLS_ALPN_CALLBACK_WITH_PROTOCOLS();
      }
      this.ALPNCallback = alpnCallback;
    }
  }

  let contexts: Map<string, typeof InternalSecureContext> | null = null;
  const handshakeTimeout = (options && options.handshakeTimeout) || 120 * 1000;
  validateNumber(handshakeTimeout, "options.handshakeTimeout");
  this._handshakeTimeout = handshakeTimeout;

  this.on("connection", socket => {
    if (socket instanceof TLSSocket && !socket._secureEstablished && !socket._controlReleased) {
      initAcceptedTLSSocket(this, socket);
      return;
    }
    const tlsSocket = new TLSSocket(socket, {
      isServer: true,
      server: this,
      key: this.key,
      cert: this.cert,
      ca: this.ca,
      passphrase: this.passphrase,
      secureOptions: this.secureOptions,
      minVersion: this.minVersion,
      maxVersion: this.maxVersion,
      rejectUnauthorized: this._rejectUnauthorized,
      requestCert: this._requestCert,
      allowPartialTrustChain: this.allowPartialTrustChain,
      ALPNProtocols: this.ALPNProtocols,
      ALPNCallback: this.ALPNCallback,
      SNICallback: this._SNICallback,
      pskCallback: psk?.callback,
      pskIdentityHint: psk?.identityHint,
      ciphers: this.ciphers,
      sigalgs: this.sigalgs,
      secureContext: this._secureContext,
      contexts: contexts,
      clientRenegotiationLimit: CLIENT_RENEG_LIMIT,
      clientRenegotiationWindow: CLIENT_RENEG_WINDOW,
    });
    initAcceptedTLSSocket(this, tlsSocket);
    tlsSocket.on("secure", () => {
      if (tlsSocket[khandshakeTimer]) {
        clearTimeout(tlsSocket[khandshakeTimer]);
        tlsSocket[khandshakeTimer] = undefined;
      }
      if (!tlsSocket.destroyed && tlsSocket._releaseControl()) {
        this.emit("secureConnection", tlsSocket);
      }
    });
  });

  this.addContext = function (hostname, context) {
    if (typeof hostname !== "string") {
      throw new TypeError("hostname must be a string");
    }
    if (!(context instanceof InternalSecureContext)) {
      context = createInternedSecureContext(context);
    }
    if (!contexts) contexts = new Map();
    contexts.set(hostname, context);
    if (this._handle) {
      // Pass the native SSL_CTX wrapper, not the JS InternalSecureContext —
      // the Zig side detects it via SecureContext.fromJS and up_refs.
      addServerName(this._handle, hostname, context.context);
    }
  };

  this.setSecureContext = function (options) {
    if (options instanceof InternalSecureContext) {
      options = options.context;
    }
    if (options) {
      const { ALPNProtocols, ALPNCallback } = options;

      if (ALPNCallback !== undefined) {
        validateFunction(ALPNCallback, "options.ALPNCallback");
        if (ALPNProtocols || this.ALPNProtocols) {
          throw $ERR_TLS_ALPN_CALLBACK_WITH_PROTOCOLS();
        }
        this.ALPNCallback = ALPNCallback;
      }

      if (ALPNProtocols) {
        if (this.ALPNCallback) {
          throw $ERR_TLS_ALPN_CALLBACK_WITH_PROTOCOLS();
        }
        convertALPNProtocols(ALPNProtocols, this);
      }

      let cert = options.cert;
      if (cert) {
        throwOnInvalidTLSArray("options.cert", cert);
        this.cert = cert;
      }

      let key = options.key;
      if (key) {
        throwOnInvalidTLSArray("options.key", key);
        this.key = key;
      }

      let ca = options.ca;
      if (ca) {
        throwOnInvalidTLSArray("options.ca", ca);
        this.ca = ca;
      } else if (defaultCACertificatesOverride !== undefined) {
        this.ca = defaultCACertificatesOverride;
      }

      let passphrase = options.passphrase;
      if (passphrase && typeof passphrase !== "string") {
        throw $ERR_INVALID_ARG_TYPE("options.passphrase", "string", passphrase);
      }
      this.passphrase = passphrase;

      let servername = options.servername;
      if (servername && typeof servername !== "string") {
        throw $ERR_INVALID_ARG_TYPE("options.servername", "string", servername);
      }
      this.servername = servername;

      let secureOptions = options.secureOptions || 0;
      if (secureOptions && typeof secureOptions !== "number") {
        throw $ERR_INVALID_ARG_TYPE("options.secureOptions", "number", secureOptions);
      }
      this.secureOptions = secureOptions;

      const requestCert = options.requestCert || false;

      if (requestCert) this._requestCert = requestCert;
      else this._requestCert = undefined;
      this.allowPartialTrustChain = options.allowPartialTrustChain ? true : undefined;

      const rejectUnauthorized = options.rejectUnauthorized;

      if (typeof rejectUnauthorized !== "undefined") {
        this._rejectUnauthorized = rejectUnauthorized;
      } else this._rejectUnauthorized = true;

      if (typeof options.ciphers !== "undefined") {
        if (typeof options.ciphers !== "string") {
          throw $ERR_INVALID_ARG_TYPE("options.ciphers", "string", options.ciphers);
        }

        validateCiphers(options.ciphers);

        const filtered = options.ciphers.split(":").filter(tlsCipherFilter).join(":");
        if (filtered) {
          this.ciphers = filtered;
        }
      }

      if (options.sigalgs !== undefined) {
        validateString(options.sigalgs, "options.sigalgs");
        if (options.sigalgs === "") {
          throw $ERR_INVALID_ARG_VALUE("options.sigalgs", options.sigalgs);
        }
        this.sigalgs = options.sigalgs;
      }

      if (options.ecdhCurve !== undefined) {
        if (typeof options.ecdhCurve !== "string") {
          throw $ERR_INVALID_ARG_TYPE("options.ecdhCurve", "string", options.ecdhCurve);
        }
        this.ecdhCurve = options.ecdhCurve;
      }

      if (options.crl) {
        throwOnInvalidTLSArray("options.crl", options.crl);
      }
      this.crl = options.crl || undefined;

      validateTLSProtocolVersions(
        options.minVersion || undefined,
        options.maxVersion || undefined,
        options.secureProtocol || undefined,
      );
      this.minVersion = options.minVersion || undefined;
      this.maxVersion = options.maxVersion || undefined;

      if (
        options.key ||
        options.cert ||
        options.ca ||
        options.ciphers !== undefined ||
        options.sigalgs !== undefined ||
        options.ecdhCurve !== undefined ||
        tlsExports.DEFAULT_ECDH_CURVE !== "auto" ||
        !$isUndefinedOrNull(options.privateKeyIdentifier)
      ) {
        this._secureContext = createInternedSecureContext({
          ...options,
          ecdhCurve: options.ecdhCurve ?? tlsExports.DEFAULT_ECDH_CURVE,
        });
        this._sharedCreds = this._secureContext;
      }
    }
  };

  this[buntls] = function (port, host, isClient) {
    return [
      {
        serverName: this.servername || host || "localhost",
        key: this.key,
        cert: this.cert,
        ca: this.ca,
        passphrase: this.passphrase,
        secureOptions: this.secureOptions,
        minVersion: this.minVersion,
        maxVersion: this.maxVersion,
        rejectUnauthorized: this._rejectUnauthorized,
        requestCert: isClient ? true : this._requestCert,
        allowPartialTrustChain: this.allowPartialTrustChain,
        ALPNProtocols: this.ALPNProtocols,
        ALPNCallback: this.ALPNCallback,
        clientRenegotiationLimit: CLIENT_RENEG_LIMIT,
        clientRenegotiationWindow: CLIENT_RENEG_WINDOW,
        contexts: contexts,
        ciphers: this.ciphers,
        sigalgs: this.sigalgs,
        secureContext: this._secureContext?.context,
        [kPsk]: psk,
      },
      TLSSocket,
    ];
  };

  this.setSecureContext(options);
}
$toClass(Server, "Server", NetServer);
Server.prototype.getTicketKeys = function () {
  throw Error("Not implented in Bun yet");
};
Server.prototype.setTicketKeys = function () {
  throw Error("Not implented in Bun yet");
};
Server.prototype[Symbol.for("::buntlsnativesecurecontextctor::")] = NativeSecureContext;

function createServer(options, connectionListener) {
  return new Server(options, connectionListener);
}
const DEFAULT_ECDH_CURVE = "auto",
  // https://github.com/Jarred-Sumner/uSockets/blob/fafc241e8664243fc0c51d69684d5d02b9805134/src/crypto/openssl.c#L519-L523
  DEFAULT_MIN_VERSION = "TLSv1.2",
  DEFAULT_MAX_VERSION = "TLSv1.3";

function normalizeConnectArgs(listArgs) {
  const args = net._normalizeArgs(listArgs);
  $assert($isObject(args[0]));

  // If args[0] was options, then normalize dealt with it.
  // If args[0] is port, or args[0], args[1] is host, port, we need to
  // find the options and merge them in, normalize's options has only
  // the host/port/path args that it knows about, not the tls options.
  // This means that options.host overrides a host arg.
  if (listArgs[1] !== null && typeof listArgs[1] === "object") {
    ObjectAssign(args[0], listArgs[1]);
  } else if (listArgs[2] !== null && typeof listArgs[2] === "object") {
    ObjectAssign(args[0], listArgs[2]);
  }

  return args;
}

// tls.connect(options[, callback])
// tls.connect(path[, options][, callback])
// tls.connect(port[, host][, options][, callback])
function connect(...args) {
  let normal = normalizeConnectArgs(args);
  const options = (normal[0] = ObjectAssign({}, normal[0]));
  delete options.isServer;
  const { ALPNProtocols, servername } = options as { ALPNProtocols?: unknown; servername?: unknown };

  if (servername && net.isIP(servername)) {
    throw $ERR_INVALID_ARG_VALUE(
      "options.servername",
      servername,
      "Setting the TLS ServerName to an IP address is not permitted.",
    );
  }

  if (ALPNProtocols) {
    convertALPNProtocols(ALPNProtocols, options);
  }

  const tlssock = new TLSSocket(options);
  if (!netClientSocketChannel) {
    netClientSocketChannel = require("node:diagnostics_channel").channel("net.client.socket");
  }
  if (netClientSocketChannel.hasSubscribers) {
    netClientSocketChannel.publish({ socket: tlssock });
  }
  tlssock._releaseControl();
  try {
    return tlssock.connect(normal);
  } catch (err) {
    tlssock.destroy();
    throw err;
  }
}

function getCiphers() {
  return getSupportedCiphers();
}

// Convert protocols array into valid OpenSSL protocols list
// ("\x06spdy/2\x08http/1.1\x08http/1.0")
function convertProtocols(protocols) {
  const lens = new Array(protocols.length);
  const buff = Buffer.allocUnsafe(
    ArrayPrototypeReduce.$call(
      protocols,
      (p, c, i) => {
        const len = Buffer.byteLength(c);
        if (len > 255) {
          throw new RangeError(
            `The byte length of the protocol at index ${i} exceeds the maximum length. It must be <= 255. Received ${len}`,
          );
        }
        lens[i] = len;
        return p + 1 + len;
      },
      0,
    ),
  );

  let offset = 0;
  for (let i = 0, c = protocols.length; i < c; i++) {
    buff[offset++] = lens[i];
    buff.write(protocols[i], offset);
    offset += lens[i];
  }

  return buff;
}

function convertALPNProtocols(protocols, out) {
  // If protocols is Array - translate it into buffer
  if (Array.isArray(protocols)) {
    out.ALPNProtocols = convertProtocols(protocols);
  } else if (isTypedArray(protocols)) {
    // Copy new buffer not to be modified by user.
    out.ALPNProtocols = Buffer.from(protocols);
  } else if (isArrayBufferView(protocols)) {
    out.ALPNProtocols = Buffer.from(
      protocols.buffer.slice(protocols.byteOffset, protocols.byteOffset + protocols.byteLength),
    );
  } else if (Buffer.isBuffer(protocols)) {
    out.ALPNProtocols = protocols;
  }
}

let bundledRootCertificates: string[] | undefined;
function cacheBundledRootCertificates(): string[] {
  bundledRootCertificates ||= getBundledRootCertificates() as string[];
  return bundledRootCertificates;
}
const getUseSystemCA = $newZigFunction("bun.zig", "getUseSystemCA", 0);
const getOpenSSLDefaultCertificates = $newCppFunction("NodeTLS.cpp", "getOpenSSLDefaultCertificates", 0);

let defaultCACertificates: string[] | undefined;
function cacheDefaultCACertificates() {
  if (defaultCACertificates) return defaultCACertificates;
  defaultCACertificates = [];

  const store = getUseSystemCA(); // 0=bundled, 1=openssl, 2=system
  if (store !== 1) {
    const bundled = cacheBundledRootCertificates();
    for (let i = 0; i < bundled.length; ++i) {
      ArrayPrototypePush.$call(defaultCACertificates, bundled[i]);
    }
    if (store === 2) {
      const system = cacheSystemCACertificates();
      for (let i = 0; i < system.length; ++i) {
        ArrayPrototypePush.$call(defaultCACertificates, system[i]);
      }
    }
    const opensslDefault = getOpenSSLDefaultCertificates() as string[];
    for (let i = 0; i < opensslDefault.length; ++i) {
      const cert = opensslDefault[i];
      if (!ArrayPrototypeIncludes.$call(defaultCACertificates, cert)) {
        ArrayPrototypePush.$call(defaultCACertificates, cert);
      }
    }
  }

  if (process.env.NODE_EXTRA_CA_CERTS) {
    const extra = cacheExtraCACertificates();
    for (let i = 0; i < extra.length; ++i) {
      const cert = extra[i];
      if (!ArrayPrototypeIncludes.$call(defaultCACertificates, cert)) {
        ArrayPrototypePush.$call(defaultCACertificates, cert);
      }
    }
  }

  ObjectFreeze(defaultCACertificates);
  return defaultCACertificates;
}

let systemCACertificates: string[] | undefined;
function cacheSystemCACertificates(): string[] {
  systemCACertificates ||= getSystemCACertificates() as string[];
  return systemCACertificates;
}

let extraCACertificates: string[] | undefined;
function cacheExtraCACertificates(): string[] {
  extraCACertificates ||= getExtraCACertificates() as string[];
  return extraCACertificates;
}

let defaultCACertificatesOverride: string[] | undefined;

function getCACertificates(type = "default") {
  validateString(type, "type");

  switch (type) {
    case "default":
      return defaultCACertificatesOverride ?? cacheDefaultCACertificates();
    case "bundled":
      return cacheBundledRootCertificates();
    case "system":
      return cacheSystemCACertificates();
    case "extra":
      return cacheExtraCACertificates();
    default:
      throw $ERR_INVALID_ARG_VALUE("type", type);
  }
}

function setDefaultCACertificates(certs) {
  if (certs === undefined) {
    defaultCACertificatesOverride = undefined;
    setNativeDefaultCACertificates(undefined);
    return;
  }
  validateArray(certs, "certs");
  throwOnInvalidTLSArray("certs", certs);
  for (let i = 0; i < certs.length; i++) {
    validateCACertificate(certs[i]);
  }
  if (certs === defaultCACertificates) {
    defaultCACertificatesOverride = undefined;
    setNativeDefaultCACertificates(undefined);
    return;
  }
  const copy = certs.slice();
  ObjectFreeze(copy);
  defaultCACertificatesOverride = copy;
  setNativeDefaultCACertificates(copy);
}

function tlsCipherFilter(a: string) {
  return !a.startsWith("TLS_");
}

function getDefaultCiphers() {
  // TLS_ will always be present until SSL_CTX_set_cipher_list is supported see default_ciphers.h
  const ciphers = getTLSDefaultCiphers();
  return `TLS_AES_256_GCM_SHA384:TLS_CHACHA20_POLY1305_SHA256:TLS_AES_128_GCM_SHA256${ciphers ? ":" + ciphers : ""}`;
}

const tlsExports = {
  CLIENT_RENEG_LIMIT,
  CLIENT_RENEG_WINDOW,
  connect,
  convertALPNProtocols,
  createSecureContext,
  createServer,
  get DEFAULT_CIPHERS() {
    return getDefaultCiphers();
  },
  set DEFAULT_CIPHERS(value) {
    if (value) {
      validateCiphers(value, "value");
      // filter out TLS_ ciphers
      const ciphers = value.split(":");
      value = ciphers.filter(tlsCipherFilter).join(":");
    }
    setTLSDefaultCiphers(value);
  },
  DEFAULT_ECDH_CURVE,
  DEFAULT_MAX_VERSION,
  DEFAULT_MIN_VERSION,
  getCiphers,
  parseCertString,
  SecureContext,
  Server,
  TLSSocket,
  checkServerIdentity,
  getCACertificates,
  setDefaultCACertificates,
  validateTLSProtocolVersions,
} as any as typeof import("node:tls");

Object.defineProperty(tlsExports, "rootCertificates", {
  enumerable: true,
  configurable: false,
  get() {
    return cacheBundledRootCertificates();
  },
});

Object.defineProperty(tlsExports, Symbol.for("::bunDefaultCACertificatesOverride::"), {
  enumerable: false,
  configurable: false,
  get() {
    return defaultCACertificatesOverride;
  },
});

export default tlsExports;
