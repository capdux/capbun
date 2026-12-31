const EventEmitter = require("node:events");
const { _ReadableFromWeb: ReadableFromWeb } = require("internal/webstreams_adapters");

const ObjectCreate = Object.create;
const kEmptyObject = ObjectCreate(null);

var fetch = Bun.fetch;
const bindings = $cpp("Undici.cpp", "createUndiciInternalBinding");
const Response = bindings[0];
const Request = bindings[1];
const Headers = bindings[2];
const FormData = bindings[3];
const File = bindings[4];
const URL = bindings[5];
const AbortSignal = bindings[6];
const URLSearchParams = bindings[7];
const WebSocket = bindings[8];
const CloseEvent = bindings[9];
const ErrorEvent = bindings[10];
const MessageEvent = bindings[11];

class FileReader extends EventTarget {
  constructor() {
    super();
  }

  static EMPTY = 0;
  static LOADING = 1;
  static DONE = 2;
}

function notImplemented() {
  throw new Error("This function is not yet implemented in Bun");
}

/**
 * An object representing a URL.
 * @typedef {Object} UrlObject
 * @property {string | number} [port]
 * @property {string} [path]
 * @property {string} [pathname]
 * @property {string} [hostname]
 * @property {string} [origin]
 * @property {string} [protocol]
 * @property {string} [search]
 */

/**
 * @typedef {import('http').IncomingHttpHeaders} IncomingHttpHeaders
 * @typedef {'GET' | 'HEAD' | 'POST' | 'PUT' | 'DELETE' | 'CONNECT' | 'OPTIONS' | 'TRACE' | 'PATCH'} HttpMethod
 * @typedef {import('stream').Readable} Readable
 * @typedef {import('events').EventEmitter} EventEmitter
 */

class BodyReadable extends ReadableFromWeb {
  #response;
  #bodyUsed;

  constructor(response, options = {}) {
    var { body } = response;
    if (!body) {
      body = new ReadableStream({
        start(controller) {
          controller.close();
        },
      });
    }
    super(options, body);

    this.#response = response;
    this.#bodyUsed = response.bodyUsed;
  }

  get bodyUsed() {
    // return this.#response.bodyUsed;
    return this.#bodyUsed;
  }

  #consume() {
    if (this.#bodyUsed) throw new TypeError("unusable");
    this.#bodyUsed = true;
  }

  async arrayBuffer() {
    this.#consume();
    return await this.#response.arrayBuffer();
  }

  async blob() {
    this.#consume();
    return await this.#response.blob();
  }

  async bytes() {
    this.#consume();
    return new Uint8Array(await this.#response.arrayBuffer());
  }

  async dump({ limit = 128 * 1024, signal } = {}) {
    if (signal !== undefined && !(signal instanceof AbortSignal)) {
      throw new InvalidArgumentError("signal must be an AbortSignal");
    }
    if (signal?.aborted) {
      throw signal.reason;
    }
    if (this.#bodyUsed || this.destroyed) {
      return null;
    }
    this.#consume();
    const contentLength = Number(this.#response.headers?.get?.("content-length"));
    if (Number.isFinite(contentLength) && contentLength > limit) {
      this.destroy();
      return null;
    }
    const body = this.#response.body;
    if (!body) {
      this.destroy();
      return null;
    }
    const reader = body.getReader();
    let aborted = false;
    let rejectAbort;
    const abortPromise = signal
      ? new Promise((_, reject) => {
          rejectAbort = reject;
        })
      : null;
    const onAbort = () => {
      aborted = true;
      rejectAbort?.(signal.reason);
      reader.cancel(signal.reason).catch(() => {});
      this.destroy();
    };
    signal?.addEventListener("abort", onAbort, { once: true });
    try {
      let total = 0;
      while (true) {
        if (aborted || signal?.aborted) throw signal.reason;
        const { done, value } = abortPromise ? await Promise.race([reader.read(), abortPromise]) : await reader.read();
        if (aborted || signal?.aborted) throw signal.reason;
        if (done) break;
        total += value?.byteLength ?? 0;
        if (total > limit) {
          await reader.cancel().catch(() => {});
          this.destroy();
          return null;
        }
      }
      if (aborted || signal?.aborted) throw signal.reason;
      this.destroy();
      return null;
    } finally {
      signal?.removeEventListener("abort", onAbort);
      try {
        reader.releaseLock();
      } catch {}
    }
  }

  async formData() {
    this.#consume();
    return await this.#response.formData();
  }

  async json() {
    this.#consume();
    return await this.#response.json();
  }

  async text() {
    this.#consume();
    return await this.#response.text();
  }
}

// NOT IMPLEMENTED
// *   idempotent?: boolean;
// *   onInfo?: (info: { statusCode: number, headers: Object<string, string | string[]> }) => void;
// *   opaque?: *;
// *   responseHeader: 'raw' | null;
// *   headersTimeout?: number | null;
// *   bodyTimeout?: number | null;
// *   upgrade?: boolean | string | null;
// *   blocking?: boolean;

/**
 * Performs an HTTP request.
 * @param {string | URL | UrlObject} url
 * @param {{
 *   dispatcher: Dispatcher;
 *   method: HttpMethod;
 *   signal?: AbortSignal | EventEmitter | null;
 *   maxRedirections?: number;
 *   body?: string | Buffer | Uint8Array | Readable | null | FormData;
 *   headers?: IncomingHttpHeaders | string[] | null;
 *   query?: Record<string, any>;
 *   reset?: boolean;
 *   throwOnError?: boolean;
 * }} [options]
 * @returns {{
 *   statusCode: number;
 *   headers: IncomingHttpHeaders;
 *   body: ResponseBody;
 *   trailers: Object<string, string>;
 *   opaque: *;
 *   context: Object<string, *>;
 * }}
 */
async function request(
  url,
  options = {
    method: "GET",
    signal: null,
    headers: null,
    query: null,
    // idempotent: false, // GET and HEAD requests are idempotent by default
    // blocking = false,
    // upgrade = false,
    // headersTimeout: 30000,
    // bodyTimeout: 30000,
    reset: false,
    throwOnError: false,
    body: null,
    // dispatcher,
  },
) {
  let {
    method,
    headers: inputHeaders,
    query,
    signal,
    // idempotent, // GET and HEAD requests are idempotent by default
    // blocking = false,
    // upgrade = false,
    // headersTimeout = 30000,
    // bodyTimeout = 30000,
    reset = false,
    throwOnError = false,
    body: inputBody,
    maxRedirections,
    // dispatcher,
  } = options;

  // TODO: More validations

  if (typeof url === "string") {
    if (query) url = new URL(url);
  } else if (typeof url === "object" && url !== null) {
    if (!(url instanceof URL)) {
      if (typeof url.href === "string" && typeof url.protocol === "string") {
        url = new URL(url.href);
      } else {
        // TODO: Parse undici UrlObject
        throw new Error("not implemented");
      }
    }
  } else throw new TypeError("url must be a string, URL, or UrlObject");

  if (typeof url === "string" && query) url = new URL(url);
  if (typeof url === "object" && url !== null && query) if (query) url.search = new URLSearchParams(query).toString();

  if (method === undefined || method === null || method === "") {
    method = inputBody ? "PUT" : "GET";
  } else if (typeof method !== "string") {
    throw new InvalidArgumentError("method must be a string");
  } else if (!new RegExp("^[!#$%&'*+\\-.^_`|~0-9A-Za-z]+$").test(method)) {
    throw new InvalidArgumentError("invalid request method");
  } else {
    method = method.toUpperCase();
    if (method === "CONNECT") {
      throw new InvalidArgumentError("invalid method");
    }
  }
  // idempotent = idempotent === undefined ? method === "GET" || method === "HEAD" : idempotent;

  if (inputBody && (method === "GET" || method === "HEAD")) {
    throw new Error("Body not allowed for GET or HEAD requests");
  }

  if (maxRedirections !== undefined) {
    if (typeof maxRedirections !== "number" || Number.isNaN(maxRedirections)) {
      throw new Error("maxRedirections must be a number if defined");
    }
    if (maxRedirections < 0) {
      throw new InvalidArgumentError("maxRedirections must be a positive number");
    }
  }

  if (signal && !(signal instanceof AbortSignal)) {
    // TODO: Add support for event emitter signal
    throw new Error("signal must be an instance of AbortSignal");
  }

  let resp;
  let currentUrl = url;
  let currentMethod = method;
  let currentBody = inputBody;
  if (typeof maxRedirections === "number" && maxRedirections > 0) {
    let hops = 0;
    while (true) {
      resp = await fetch(currentUrl, {
        signal,
        mode: "cors",
        method: currentMethod,
        headers: inputHeaders || kEmptyObject,
        body: currentBody,
        redirect: "manual",
        keepalive: !reset,
      });
      const loc = resp.headers?.get?.("location");
      const isRedirect = (resp.status === 301 || resp.status === 302 || resp.status === 303 || resp.status === 307 || resp.status === 308) && loc;
      if (!isRedirect) break;
      if (hops >= maxRedirections) {
        resp.body?.cancel?.().catch(() => {});
        throw new Error("redirected too many times");
      }
      hops++;
      resp.body?.cancel?.().catch(() => {});
      currentUrl = new URL(loc, currentUrl);
      if (resp.status === 303 || ((resp.status === 301 || resp.status === 302) && currentMethod === "POST")) {
        currentMethod = "GET";
        currentBody = undefined;
      }
    }
  } else {
    resp = await fetch(url, {
      signal,
      mode: "cors",
      method,
      headers: inputHeaders || kEmptyObject,
      body: inputBody,
      redirect: maxRedirections === undefined ? "follow" : "manual",
      keepalive: !reset,
    });
  }
  /** @type {Response} */
  const { status: statusCode, headers, trailers } = resp;

  // Throw if received 4xx or 5xx response indicating HTTP error
  if (throwOnError && statusCode >= 400 && statusCode < 600) {
    throw new Error(`Request failed with status code ${statusCode}`);
  }

  const body = new BodyReadable(resp);

  return { statusCode, headers: headers.toJSON(), body, trailers, opaque: kEmptyObject, context: kEmptyObject };
}

function stream() {
  notImplemented();
}
function pipeline() {
  notImplemented();
}
function connect() {
  notImplemented();
}
function upgrade() {
  notImplemented();
}

class MockClient {
  constructor() {}
}
class MockPool {
  constructor() {}
}
class MockAgent {
  constructor() {}
}

function mockErrors() {}

class Dispatcher extends EventEmitter {}
class Agent extends Dispatcher {}
class Pool extends Dispatcher {
  request() {}
}
class BalancedPool extends Dispatcher {}
class Client extends Dispatcher {
  request() {}
}

class DispatcherBase extends EventEmitter {}

class ProxyAgent extends DispatcherBase {
  constructor() {
    super();
  }
}

class EnvHttpProxyAgent extends DispatcherBase {
  constructor() {
    super();
  }
  compose() {
    return this;
  }
}

class RetryAgent extends Dispatcher {
  constructor() {
    super();
  }
}

class RetryHandler {
  constructor() {}
}

class DecoratorHandler {
  constructor() {}
}

class RedirectHandler {
  constructor() {}
}

function createRedirectInterceptor() {
  return new RedirectHandler();
}

const interceptors = {
  redirect: () => {},
  retry: () => {},
  dump: () => {},
  decompress: () => dispatch => {
    throw new Error("This function is not yet implemented in Bun");
  },
};

// Error classes
class UndiciError extends Error {
  constructor(message, options) {
    super(message, options);
    this.name = "UndiciError";
    this.code = "UND_ERR";
  }
}
class AbortError extends UndiciError {
  constructor(message) {
    super(message || "The operation was aborted");
    this.name = "AbortError";
    this.code = "UND_ERR_ABORT";
  }
}
class HTTPParserError extends Error {
  constructor(message, code, data) {
    super(message);
    this.name = "HTTPParserError";
    this.code = code ? `HPE_${code}` : undefined;
    this.data = data ? data.toString() : undefined;
  }
}
class HeadersTimeoutError extends UndiciError {
  constructor(message) {
    super(message || "Headers Timeout Error");
    this.name = "HeadersTimeoutError";
    this.code = "UND_ERR_HEADERS_TIMEOUT";
  }
}
class HeadersOverflowError extends UndiciError {
  constructor(message) {
    super(message || "Headers Overflow Error");
    this.name = "HeadersOverflowError";
    this.code = "UND_ERR_HEADERS_OVERFLOW";
  }
}
class BodyTimeoutError extends UndiciError {
  constructor(message) {
    super(message || "Body Timeout Error");
    this.name = "BodyTimeoutError";
    this.code = "UND_ERR_BODY_TIMEOUT";
  }
}
class RequestContentLengthMismatchError extends UndiciError {
  constructor(message) {
    super(message || "Request body length does not match content-length header");
    this.name = "RequestContentLengthMismatchError";
    this.code = "UND_ERR_REQ_CONTENT_LENGTH_MISMATCH";
  }
}
class ConnectTimeoutError extends UndiciError {
  constructor(message) {
    super(message || "Connect Timeout Error");
    this.name = "ConnectTimeoutError";
    this.code = "UND_ERR_CONNECT_TIMEOUT";
  }
}
class ResponseStatusCodeError extends UndiciError {
  constructor(message, statusCode, headers, body) {
    super(message || "Response Status Code Error");
    this.name = "ResponseStatusCodeError";
    this.code = "UND_ERR_RESPONSE_STATUS_CODE";
    this.status = statusCode;
    this.statusCode = statusCode;
    this.headers = headers;
    this.body = body;
  }
}
class InvalidArgumentError extends UndiciError {
  constructor(message) {
    super(message || "Invalid Argument Error");
    this.name = "InvalidArgumentError";
    this.code = "UND_ERR_INVALID_ARG";
  }
}
class InvalidReturnValueError extends UndiciError {
  constructor(message) {
    super(message || "Invalid Return Value Error");
    this.name = "InvalidReturnValueError";
    this.code = "UND_ERR_INVALID_RETURN_VALUE";
  }
}
class RequestAbortedError extends AbortError {
  constructor(message) {
    super(message || "Request aborted");
    this.name = "AbortError";
    this.code = "UND_ERR_ABORTED";
  }
}
class ClientDestroyedError extends UndiciError {
  constructor(message) {
    super(message || "The client is destroyed");
    this.name = "ClientDestroyedError";
    this.code = "UND_ERR_DESTROYED";
  }
}
class ClientClosedError extends UndiciError {
  constructor(message) {
    super(message || "The client is closed");
    this.name = "ClientClosedError";
    this.code = "UND_ERR_CLOSED";
  }
}
class InformationalError extends UndiciError {
  constructor(message) {
    super(message || "Request information");
    this.name = "InformationalError";
    this.code = "UND_ERR_INFO";
  }
}
class SocketError extends UndiciError {
  constructor(message, socket) {
    super(message || "Socket error");
    this.name = "SocketError";
    this.code = "UND_ERR_SOCKET";
    this.socket = socket;
  }
}
class NotSupportedError extends UndiciError {
  constructor(message) {
    super(message || "Not supported error");
    this.name = "NotSupportedError";
    this.code = "UND_ERR_NOT_SUPPORTED";
  }
}
class ResponseContentLengthMismatchError extends UndiciError {
  constructor(message) {
    super(message || "Response body length does not match content-length header");
    this.name = "ResponseContentLengthMismatchError";
    this.code = "UND_ERR_RES_CONTENT_LENGTH_MISMATCH";
  }
}
class BalancedPoolMissingUpstreamError extends UndiciError {
  constructor(message) {
    super(message || "No upstream has been added to the BalancedPool");
    this.name = "MissingUpstreamError";
    this.code = "UND_ERR_BPL_MISSING_UPSTREAM";
  }
}
class ResponseExceededMaxSizeError extends UndiciError {
  constructor(message) {
    super(message || "Response content exceeded max size");
    this.name = "ResponseExceededMaxSizeError";
    this.code = "UND_ERR_RES_EXCEEDED_MAX_SIZE";
  }
}
class RequestRetryError extends UndiciError {
  constructor(message, code, { headers, data } = {}) {
    super(message || "Request retry error");
    this.name = "RequestRetryError";
    this.code = "UND_ERR_REQ_RETRY";
    this.statusCode = code;
    this.headers = headers;
    this.data = data;
  }
}
class SecureProxyConnectionError extends UndiciError {
  constructor(cause, message, options) {
    super(message || "Secure Proxy Connection failed", { ...options, cause });
    this.name = "SecureProxyConnectionError";
    this.code = "UND_ERR_PRX_TLS";
    this.cause = cause;
  }
}

const errors = {
  AbortError,
  HTTPParserError,
  UndiciError,
  HeadersTimeoutError,
  HeadersOverflowError,
  BodyTimeoutError,
  RequestContentLengthMismatchError,
  ConnectTimeoutError,
  ResponseStatusCodeError,
  InvalidArgumentError,
  InvalidReturnValueError,
  RequestAbortedError,
  ClientDestroyedError,
  ClientClosedError,
  InformationalError,
  SocketError,
  NotSupportedError,
  ResponseContentLengthMismatchError,
  BalancedPoolMissingUpstreamError,
  ResponseExceededMaxSizeError,
  RequestRetryError,
  SecureProxyConnectionError,
};

const util = {
  parseHeaders: () => {
    notImplemented();
  },
  headerNameToString: () => {
    notImplemented();
  },
};

class EventSource extends EventTarget {
  static CONNECTING = 0;
  static OPEN = 1;
  static CLOSED = 2;

  constructor() {
    super();
  }
}

// Add missing cookie functions
function deleteCookie() {
  notImplemented();
}

function getCookies() {
  notImplemented();
}

function getSetCookies() {
  notImplemented();
}

function setCookie() {
  notImplemented();
}

// Add missing MIME type functions
function parseMIMEType() {
  notImplemented();
}

function serializeAMimeType() {
  notImplemented();
}

let globalDispatcher;

// Add missing dispatcher functions
function setGlobalDispatcher(dispatcher) {
  globalDispatcher = dispatcher;
}

function getGlobalDispatcher() {
  return (globalDispatcher ??= new Dispatcher());
}

// Add missing origin functions
function setGlobalOrigin() {}

function getGlobalOrigin() {}

// Create empty CacheStorage
const caches = {};

/**
 * Builds a connector function for making network connections
 * @param {Object} [options] Configuration options for the connector
 * @param {boolean} [options.rejectUnauthorized] Whether to reject unauthorized SSL/TLS connections
 * @param {number} [options.connectTimeout] Connection timeout in milliseconds
 * @param {number} [options.maxCachedSessions] Maximum number of cached TLS sessions
 * @param {boolean} [options.allowH2] Whether to allow HTTP/2 connections
 * @returns {function} A connector function
 */
function buildConnector(_options = {}) {
  /**
   * @param {Object} options
   * @param {string} options.hostname
   * @param {number} options.port
   * @param {string} [options.servername]
   * @param {AbortSignal} [options.signal]
   */
  return function connect(_) {
    notImplemented();
  };
}

function ping(ws, body) {
  if (body !== undefined && !Buffer.isBuffer(body)) {
    throw new TypeError("Expected buffer payload");
  }
  if (!(ws instanceof WebSocket)) {
    throw new TypeError("Expected WebSocket");
  }
  if (body !== undefined && body.byteLength > 125) {
    throw new TypeError("A PING frame cannot have a body larger than 125 bytes.");
  }
  if (ws.readyState !== WebSocket.OPEN) {
    return;
  }
  if (body === undefined) {
    ws.ping();
  } else {
    ws.ping(body);
  }
}

// Update the exports to match the exact structure
const moduleExports = {
  Agent,
  BalancedPool,
  buildConnector,
  caches,
  Client,
  CloseEvent,
  connect,
  createRedirectInterceptor,
  DecoratorHandler,
  deleteCookie,
  Dispatcher,
  EnvHttpProxyAgent,
  ErrorEvent,
  errors,
  EventSource,
  fetch,
  File,
  FileReader,
  FormData,
  getCookies,
  getGlobalDispatcher,
  getGlobalOrigin,
  getSetCookies,
  Headers,
  interceptors,
  MessageEvent,
  MockAgent,
  MockClient,
  mockErrors,
  MockPool,
  parseMIMEType,
  ping,
  pipeline,
  Pool,
  ProxyAgent,
  RedirectHandler,
  Request,
  request,
  Response,
  RetryAgent,
  RetryHandler,
  serializeAMimeType,
  setCookie,
  setGlobalDispatcher,
  setGlobalOrigin,
  stream,
  upgrade,
  util,
  WebSocket,
};

moduleExports.default = moduleExports;
export default moduleExports;
