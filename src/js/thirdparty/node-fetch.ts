// Users may override the global fetch implementation, so we need to ensure these are the originals.
const bindings = $cpp("NodeFetch.cpp", "createNodeFetchInternalBinding");
const WebResponse: typeof globalThis.Response = bindings[0];
const WebRequest: typeof globalThis.Request = bindings[1];
const Blob: typeof globalThis.Blob = bindings[2];
const WebHeaders: typeof globalThis.Headers = bindings[3];
const FormData: typeof globalThis.FormData = bindings[4];
const File: typeof globalThis.File = bindings[5];
const nativeFetch = Bun.fetch;
const JSONParse = JSON.parse;

// node-fetch extends from URLSearchParams in their implementation...
// https://github.com/node-fetch/node-fetch/blob/8b3320d2a7c07bce4afc6b2bf6c3bbddda85b01f/src/headers.js#L44
class Headers extends WebHeaders {
  raw() {
    const obj = this.toJSON();
    for (const key in obj) {
      const val = obj[key];
      if (!$isJSArray(val)) {
        // They must all be arrays.
        obj[key] = [val];
      }
    }

    return obj;
  }

  // node-fetch inherits this due to URLSearchParams.
  // it also throws if you try to use it.
  sort() {
    throw new TypeError("Expected this to be instanceof URLSearchParams");
  }
}

const kHeaders = Symbol("kHeaders");
const kBody = Symbol("kBody");
const kFetched = Symbol("kFetched");
const HeadersPrototype = Headers.prototype;

function closeEmptyBody(controller: ReadableStreamDefaultController) {
  controller.close();
}

function readableFromOldStyleStream(source: any) {
  const { PassThrough } = require("node:stream");
  const passthrough = new PassThrough();
  source.on("error", err => {
    if (!passthrough.writableEnded) passthrough.destroy(err);
  });
  source.pipe(passthrough);
  return passthrough;
}

function webStreamFromOldStyleStream(source: any) {
  const { PassThrough, Readable } = require("node:stream");
  const passthrough = new PassThrough();
  const web = Readable.toWeb(passthrough);
  source.on("error", err => {
    if (!passthrough.writableEnded) passthrough.destroy(err);
  });
  source.pipe(passthrough);
  return web;
}

function lazyWebStreamFromOldStyleStream(source: any) {
  let reader: ReadableStreamDefaultReader | undefined;
  let hasEarlyError = false;
  let earlyError: any;
  const onEarlyError = (err: any) => {
    if (!reader && !hasEarlyError) {
      hasEarlyError = true;
      earlyError = err;
    }
  };
  source.on("error", onEarlyError);
  return new ReadableStream(
    {
      async pull(controller) {
        if (hasEarlyError) {
          source.removeListener("error", onEarlyError);
          controller.error(earlyError);
          return;
        }
        if (!reader) {
          reader = webStreamFromOldStyleStream(source).getReader();
          source.removeListener("error", onEarlyError);
        }
        const { done, value } = await reader!.read();
        if (done) controller.close();
        else controller.enqueue(value);
      },
      cancel(reason) {
        source.removeListener("error", onEarlyError);
        return reader?.cancel(reason);
      },
    },
    { highWaterMark: 0 },
  );
}

function withWebBody(init, toWebStream: typeof webStreamFromOldStyleStream) {
  const body = init?.body;
  return typeof body?.pipe === "function" &&
    !body[Symbol.asyncIterator] &&
    body instanceof require("node:stream").Stream
    ? require("internal/shared").withMembers(init, { body: toWebStream(body) })
    : init;
}

class Response extends WebResponse {
  [kBody]: any;
  [kHeaders];
  [kFetched]: boolean | undefined;

  constructor(body, init) {
    const { Readable, Stream } = require("node:stream");
    if (body && typeof body === "object" && (body instanceof Stream || body instanceof Readable)) {
      body = Readable.toWeb(body instanceof Readable ? body : readableFromOldStyleStream(body));
    }

    super(body, init);
  }

  get body() {
    let body = this[kBody];
    if (!body) {
      var web = super.body;
      if (!web) {
        if (!this[kFetched]) return null;
        web = new ReadableStream({ start: closeEmptyBody });
      }
      body = this[kBody] = new (require("internal/webstreams_adapters")._ReadableFromWeb)({ responseBody: true }, web);
    }

    return body;
  }

  get headers() {
    return (this[kHeaders] ??= Object.setPrototypeOf(super.headers, HeadersPrototype) as any);
  }

  clone() {
    const cloned = Object.setPrototypeOf(super.clone(), ResponsePrototype);
    this[kBody] = undefined;
    if (this[kFetched]) cloned[kFetched] = true;
    return cloned;
  }

  async json() {
    return JSONParse(await super.text());
  }

  // This is a deprecated function in node-fetch
  // but is still used by some libraries and frameworks (like Astro)
  async buffer() {
    return new $Buffer(await super.arrayBuffer());
  }

  static error() {
    return Object.setPrototypeOf(super.error(), ResponsePrototype);
  }

  static json(data, init) {
    return Object.setPrototypeOf(super.json(data, init), ResponsePrototype);
  }

  static redirect(url, status) {
    return Object.setPrototypeOf(super.redirect(url, status), ResponsePrototype);
  }

  get type() {
    return super.type === "error" ? "error" : "default";
  }
}
var ResponsePrototype = Response.prototype;

const kUrl = Symbol("kUrl");

class Request extends WebRequest {
  [kUrl]?: string;

  constructor(input, init) {
    init = withWebBody(init, lazyWebStreamFromOldStyleStream);

    // node-fetch is relaxed with the URL, for example, it allows "/" as a valid URL.
    // If it's not a valid URL, use a placeholder URL during construction.
    // See: https://github.com/oven-sh/bun/issues/4947
    if (typeof input === "string" && !URL.canParse(input)) {
      super(new URL(input, "http://localhost/"), init);
      this[kUrl] = input;
    } else {
      super(input, init);
    }
  }

  get url() {
    return this[kUrl] ?? super.url;
  }
}

/**
 * `node-fetch` works like the browser-fetch API, except it's a little more strict on some features,
 * and uses node streams instead of web streams.
 *
 * It's overall a positive on speed to override the implementation, since most people will use something
 * like `.json()` or `.text()`, which is faster in Bun's native fetch, vs `node-fetch` going
 * through `node:http`, a node stream, then processing the data.
 */
async function fetch(
  // eslint-disable-next-line no-unused-vars
  url: any,

  // eslint-disable-next-line no-unused-vars
  init?: RequestInit & { body?: any; agent?: any; tls?: any },
) {
  if (init && typeof init === "object" && Object.hasOwn(init, "agent")) {
    let agent = init.agent;
    if (typeof agent === "function") {
      const urlStr = typeof url === "string" ? url : url instanceof URL ? url.href : url?.url;
      agent = agent(typeof urlStr === "string" && URL.canParse(urlStr) ? new URL(urlStr) : url);
    }
    const agentOpts = agent && typeof agent === "object" && Object.hasOwn(agent, "options") ? agent.options : undefined;
    if (agentOpts && typeof agentOpts === "object") {
      const tlsFromAgent: Record<string, any> = {};
      let hasTlsFromAgent = false;
      for (const key of [
        "ca",
        "cert",
        "key",
        "pfx",
        "passphrase",
        "servername",
        "checkServerIdentity",
        "ciphers",
        "minVersion",
        "maxVersion",
        "secureOptions",
        "crl",
        "sigalgs",
        "ecdhCurve",
        "secureProtocol",
        "dhparam",
        "honorCipherOrder",
        "secureContext",
        "certFile",
        "keyFile",
        "caFile",
      ]) {
        if (agentOpts[key] !== undefined) {
          tlsFromAgent[key] = agentOpts[key];
          hasTlsFromAgent = true;
        }
      }
      if (agentOpts.rejectUnauthorized !== undefined) {
        tlsFromAgent.rejectUnauthorized = agentOpts.rejectUnauthorized !== false;
        hasTlsFromAgent = true;
      }
      if (agentOpts.allowPartialTrustChain === true) {
        tlsFromAgent.allowPartialTrustChain = true;
        hasTlsFromAgent = true;
      }
      if (hasTlsFromAgent) {
        init = require("internal/shared").withMembers(init, { tls: { ...tlsFromAgent, ...init.tls } });
      }
    }
    if (init.tls && typeof init.tls === "object") {
      const tlsOpts = { ...init.tls };
      const { validateTLSProtocolVersions } = require("node:tls");
      validateTLSProtocolVersions(
        tlsOpts.minVersion || undefined,
        tlsOpts.maxVersion || undefined,
        tlsOpts.secureProtocol || undefined,
      );
      let secureOptions = typeof tlsOpts.secureOptions === "number" ? tlsOpts.secureOptions : 0;
      if (tlsOpts.secureProtocol) {
        switch (tlsOpts.secureProtocol) {
          case "TLS_method":
          case "TLS_server_method":
          case "TLS_client_method":
          case "SSLv23_method":
          case "SSLv23_server_method":
          case "SSLv23_client_method":
            break;
          case "TLSv1_method":
          case "TLSv1_server_method":
          case "TLSv1_client_method":
            secureOptions |= 0x10000000 | 0x08000000 | 0x20000000;
            break;
          case "TLSv1_1_method":
          case "TLSv1_1_server_method":
          case "TLSv1_1_client_method":
            secureOptions |= 0x04000000 | 0x08000000 | 0x20000000;
            break;
          case "TLSv1_2_method":
          case "TLSv1_2_server_method":
          case "TLSv1_2_client_method":
            secureOptions |= 0x04000000 | 0x10000000 | 0x20000000;
            break;
          default:
            throw $ERR_TLS_INVALID_PROTOCOL_METHOD(tlsOpts.secureProtocol);
        }
        delete tlsOpts.secureProtocol;
      }
      if (typeof tlsOpts.ciphers === "string" && tlsOpts.ciphers.length > 0) {
        const filtered = tlsOpts.ciphers
          .split(":")
          .map(c => c.replace(/@SECLEVEL=\d+/g, ""))
          .filter(c => c.length > 0 && !c.startsWith("TLS_"))
          .join(":");
        if (filtered.length > 0) {
          tlsOpts.ciphers = filtered;
        } else {
          delete tlsOpts.ciphers;
          secureOptions |= 0x04000000 | 0x10000000 | 0x08000000;
        }
      }
      if (secureOptions !== 0 || tlsOpts.secureOptions !== undefined) {
        tlsOpts.secureOptions = secureOptions;
      }
      const unwrapPem = val => {
        if (!val) return val;
        if ($isArray(val)) return val.map(item => ($isObject(item) && "pem" in item ? item.pem : item));
        return $isObject(val) && "pem" in val ? val.pem : val;
      };
      if (tlsOpts.passphrase === undefined && tlsOpts.key) {
        const keys = $isArray(tlsOpts.key) ? tlsOpts.key : [tlsOpts.key];
        for (let i = 0; i < keys.length; i++) {
          if ($isObject(keys[i]) && typeof keys[i].passphrase === "string") {
            tlsOpts.passphrase = keys[i].passphrase;
            break;
          }
        }
      }
      if (tlsOpts.ca !== undefined) tlsOpts.ca = unwrapPem(tlsOpts.ca);
      if (tlsOpts.cert !== undefined) tlsOpts.cert = unwrapPem(tlsOpts.cert);
      if (tlsOpts.key !== undefined) tlsOpts.key = unwrapPem(tlsOpts.key);
      if (tlsOpts.crl !== undefined) tlsOpts.crl = unwrapPem(tlsOpts.crl);
      if (tlsOpts.pfx !== undefined) {
        const parsePFX = $newCppFunction("NodeTLS.cpp", "parsePFX", 2);
        const pfxList = $isArray(tlsOpts.pfx) ? tlsOpts.pfx : [tlsOpts.pfx];
        const certs = tlsOpts.cert !== undefined ? ($isArray(tlsOpts.cert) ? [...tlsOpts.cert] : [tlsOpts.cert]) : [];
        const keys = tlsOpts.key !== undefined ? ($isArray(tlsOpts.key) ? [...tlsOpts.key] : [tlsOpts.key]) : [];
        const cas = tlsOpts.ca !== undefined ? ($isArray(tlsOpts.ca) ? [...tlsOpts.ca] : [tlsOpts.ca]) : [];
        for (let i = 0; i < pfxList.length; i++) {
          const entry = pfxList[i];
          if (!entry) continue;
          const isObj = $isObject(entry) && "buf" in entry;
          const buf = isObj ? entry.buf : entry;
          const pass = isObj && typeof entry.passphrase === "string" ? entry.passphrase : tlsOpts.passphrase;
          const parsed = parsePFX(buf, pass);
          if (parsed.cert) certs.push(parsed.cert);
          if (parsed.key) keys.push(parsed.key);
          if (parsed.ca?.length) cas.push(...parsed.ca);
        }
        if (certs.length) tlsOpts.cert = certs;
        if (keys.length) tlsOpts.key = keys;
        if (cas.length) tlsOpts.ca = cas;
        delete tlsOpts.pfx;
      }
      init = require("internal/shared").withMembers(init, { tls: tlsOpts });
    }
  }
  const compress = (init as any)?.compress;
  if (compress !== undefined) {
    const members = compress ? { compress: undefined } : { compress: undefined, decompress: false };
    init = require("internal/shared").withMembers(init!, members);
  }
  init = withWebBody(init, webStreamFromOldStyleStream);
  let response;
  try {
    response = await nativeFetch.$call(undefined, url, init);
  } catch (error) {
    throw toNodeFetchError(error);
  }
  Object.setPrototypeOf(response, ResponsePrototype);
  response[kFetched] = true;
  return response;
}

function toNodeFetchError(error) {
  if (error instanceof DOMException) return error.name === "AbortError" ? new AbortError(error.message) : error;
  if (!(error instanceof TypeError) || typeof (error as any).errno !== "number") return error;
  const { code, path } = error as any;
  const message = `request to ${path} failed, reason: ${error.message}`;
  switch (code) {
    case "UnexpectedRedirect":
      return new FetchError(
        `uri requested responds with a redirect, redirect mode is set to error: ${path}`,
        "no-redirect",
      );
    case "TooManyRedirects":
      return new FetchError(`maximum redirect reached at: ${path}`, "max-redirect");
    case "RedirectURLInvalid":
      return new FetchError(message, "invalid-redirect");
    case "UnsupportedRedirectProtocol":
      return error;
  }
  return new FetchError(message, "system", error);
}

class AbortError extends DOMException {
  type: string;

  constructor(message, type = "aborted") {
    super(message, "AbortError");
    this.type = type;
  }
}

class FetchBaseError extends Error {
  type: string;

  constructor(message, type) {
    super(message);
    this.type = type;
  }

  get name() {
    return this.constructor.name;
  }

  set name(value) {
    Object.defineProperty(this, "name", {
      __proto__: null,
      value,
      writable: true,
      enumerable: true,
      configurable: true,
    });
  }

  get [Symbol.toStringTag]() {
    return this.constructor.name;
  }
}

class FetchError extends FetchBaseError {
  declare code?: string;
  declare errno?: string;
  declare erroredSysCall?: string;

  constructor(message, type, systemError?) {
    super(message, type);
    if (systemError) {
      this.code = this.errno = systemError.code;
      this.erroredSysCall = systemError.syscall;
    }
  }
}

function blobFrom(path, options) {
  return Promise.$resolve(Bun.file(path, options));
}

function blobFromSync(path, options) {
  return Bun.file(path, options);
}

var fileFrom = blobFrom;
var fileFromSync = blobFromSync;

function isRedirect(code) {
  return code === 301 || code === 302 || code === 303 || code === 307 || code === 308;
}

export default Object.assign(fetch, {
  AbortError,
  Blob,
  FetchBaseError,
  FetchError,
  File,
  FormData,
  Headers,
  Request,
  Response,
  blobFrom,
  blobFromSync,
  fileFrom,
  fileFromSync,
  isRedirect,
  fetch,
  default: fetch,
});
