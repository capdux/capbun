// Hardcoded module "node:_http_server"
const EventEmitter: typeof import("node:events").EventEmitter = require("node:events");
const { Duplex, Stream } = require("node:stream");
const net = require("node:net");
const OriginalNetSocket = net.Socket;
const kSocketCtor = Symbol("kSocketCtor");
const kIsNodeHTTPServerSocket = Symbol.for("bun.kIsNodeHTTPServerSocket");
const customSocketProtoCache = new WeakMap<object, object>();
const {
  _checkInvalidHeaderChar: checkInvalidHeaderChar,
  validateHeaderName,
  validateHeaderValue,
  HTTPParser,
  calculateLenientFlags,
} = require("node:_http_common");
const { allMethods } = process.binding("http_parser");
const { validateObject, validateLinkHeaderValue, validateBoolean, validateInteger, validateFunction, isUint8Array } = require("internal/validators");
const { kTimeout, getTimerDuration, setRealTimeout } = require("internal/timers");
const { addServerAbortSignalOption } = require("internal/net/server_abort_signal");
const { ConnResetException, ErrnoException, isFrameOfStoppedModuleGraph } = require("internal/shared");
const { UV_ECANCELED } = process.binding("uv");
const { AsyncLocalStorage } = require("node:async_hooks");

const { throwOnInvalidTLSArray } = require("internal/tls");
const {
  kInternalSocketData,
  serverSymbol,
  kHandle,
  kLeaveHttp,
  kUpgradeStream,
  kRealListen,
  tlsSymbol,
  optionsSymbol,
  kDeferredTimeouts,
  kDeprecatedReplySymbol,
  headerStateSymbol,
  NodeHTTPHeaderState,
  kPendingCallbacks,
  kRequest,
  kCloseCallback,
  NodeHTTPResponseFlags,
  headersSymbol,
  rawHeaderNamesSymbol,
  kDeferredHeaders,
  setHeader,
  emitErrorNextTickIfErrorListenerNT,
  getIsNextIncomingMessageHTTPS,
  setIsNextIncomingMessageHTTPS,
  callCloseCallback,
  emitCloseNT,
  NodeHTTPResponseAbortEvent,
  STATUS_CODES,
  isTlsSymbol,
  hasServerResponseFinished,
  NodeHTTPBodyReadState,
  controllerSymbol,
  firstWriteSymbol,
  deferredSymbol,
  eofInProgress,
  runSymbol,
  drainMicrotasks,
  setServerIdleTimeout,
  setServerCustomOptions,
  setServerMaxHeadersCount,
  getMaxHTTPHeaderSize,
  kMaxHeadersCount,
  kConnections,
  emitEOFIncomingMessage,
  noBodySymbol,
  kPausedByReadStop,
} = require("internal/http");
const NumberIsNaN = Number.isNaN;

const { format } = require("internal/util/inspect");

const { IncomingMessage } = require("node:_http_incoming");
const { OutgoingMessage, OutgoingMessagePrototype } = require("node:_http_outgoing");
const { kIncomingMessage } = require("node:_http_common");
const kConnectionsCheckingInterval = Symbol("http.server.connectionsCheckingInterval");

const getBunServerAllClosedPromise = $newZigFunction("node_http_binding.zig", "getBunServerAllClosedPromise", 1);
const sendHelper = $newZigFunction("node_cluster_binding.zig", "sendHelperChild", 3);
const BlockList = $zig("node_net_binding.zig", "BlockList");

const kServerResponse = Symbol("ServerResponse");
const kRejectNonStandardBodyWrites = Symbol("kRejectNonStandardBodyWrites");
const kNeedDrain = Symbol("kNeedDrain");
const kHighWaterMark = Symbol("kHighWaterMark");
const kPendingEndFinish = Symbol("kPendingEndFinish");
const kPipelineQueue = Symbol("kPipelineQueue");
const kPipelinePending = Symbol("kPipelinePending");
const kQueued = Symbol("kQueued");
const kNeedsPipelineReset = Symbol("kNeedsPipelineReset");
const kActiveResponseHandle = Symbol("kActiveResponseHandle");
const kPipelineQueuedBytes = Symbol("kPipelineQueuedBytes");
const kPipelineBackpressurePaused = Symbol("kPipelineBackpressurePaused");
const kParser = Symbol("kParser");
const kHeadersStartTime = Symbol("kHeadersStartTime");
const kWritableLength = Symbol("kWritableLength");
const kRequestStartTime = Symbol("kRequestStartTime");
const kKeepAliveTimerArmed = Symbol("keepAliveTimeoutSet");
const kClosingServers = Symbol("kClosingServers");
const kCloseGeneration = Symbol("kCloseGeneration");
const kUpgraded = Symbol("kUpgraded");
const kRawUpgraded = Symbol("kRawUpgraded");
const kSocket = Symbol("kSocket");
const GlobalPromise = globalThis.Promise;
const kEmptyBuffer = Buffer.alloc(0);
const ObjectKeys = Object.keys;
const MathMin = Math.min;

let cluster;
const kInRequestListener = Symbol("kInRequestListener");
const kPausedAfterListener = Symbol("kPausedAfterListener");
const kInReadStop = Symbol.for("bun.http.inReadStop");

function emitCloseServer(self: Server, closeGeneration?: number) {
  if (
    closeGeneration !== undefined &&
    (self.listening || self[serverSymbol] || self[kCloseGeneration] !== closeGeneration)
  ) {
    return;
  }
  callCloseCallback(self);
  self.emit("close");
}
function emitCloseNTServer(this: Server, closeGeneration?: number) {
  if (
    closeGeneration !== undefined &&
    (this.listening || this[serverSymbol] || this[kCloseGeneration] !== closeGeneration)
  ) {
    return;
  }
  process.nextTick(emitCloseServer, this, closeGeneration);
}

function emitCloseNotRunning(self: Server) {
  self.emit("close");
}

const activeBunServerCloseFrames = new WeakMap<object, unknown>();

function queueCloseNTServer(stopped, frame, onClosed: () => void) {
  if (frame !== undefined && isFrameOfStoppedModuleGraph(frame)) {
    return;
  }
  const current = $getInternalField($asyncContext, 0);
  if (current !== undefined) $putInternalField($asyncContext, 0, undefined);
  try {
    stopped.$then(onClosed);
  } finally {
    if (current !== undefined) $putInternalField($asyncContext, 0, current);
  }
}

function onBunServerAllClosed(bunServer: object) {
  const owner = activeBunServerOwners.get(bunServer)?.deref();
  const frame = activeBunServerCloseFrames.get(bunServer);
  activeBunServerOwners.delete(bunServer);
  activeBunServerCloseFrames.delete(bunServer);
  if (!owner) return;
  if (frame !== undefined && isFrameOfStoppedModuleGraph(frame)) return;
  const current = $getInternalField($asyncContext, 0);
  if (frame !== current) $putInternalField($asyncContext, 0, frame);
  try {
    onBunServerClosed(owner, bunServer, owner[kCloseGeneration]);
  } finally {
    if (frame !== current) $putInternalField($asyncContext, 0, current);
  }
}

function setCloseCallback(self, callback) {
  if (callback === self[kCloseCallback]) {
    return;
  }
  if (self[kCloseCallback]) {
    throw new Error("Close callback already set");
  }
  self[kCloseCallback] = callback;
}

function assignSocketInternal(self, socket) {
  if (socket._httpMessage) {
    throw $ERR_HTTP_SOCKET_ASSIGNED("Socket already assigned");
  }
  socket._httpMessage = self;
  setCloseCallback(socket, onServerResponseClose);
  self.socket = socket;
  self.emit("socket", socket);
}

function onServerResponseClose() {
  // EventEmitter.emit makes a copy of the 'close' listeners array before
  // calling the listeners. detachSocket() unregisters onServerResponseClose
  // but if detachSocket() is called, directly or indirectly, by a 'close'
  // listener, onServerResponseClose is still in that copy of the listeners
  // array. That is, in the example below, b still gets called even though
  // it's been removed by a:
  //
  //   const EventEmitter = require('events');
  //   const obj = new EventEmitter();
  //   obj.on('event', a);
  //   obj.on('event', b);
  //   function a() { obj.removeListener('event', b) }
  //   function b() { throw "BAM!" }
  //   obj.emit('event');  // throws
  //
  // Ergo, we need to deal with stale 'close' events and handle the case
  // where the ServerResponse object has already been deconstructed.
  // Fortunately, that requires only a single if check. :-)
  const httpMessage = this._httpMessage;
  if (httpMessage) {
    process.nextTick(emitCloseNT, httpMessage);
  }
}

function strictContentLength(response) {
  if (response.strictContentLength) {
    let contentLength = response._contentLength ?? response.getHeader("content-length");
    if (
      contentLength &&
      response._hasBody &&
      !response._removedContLen &&
      !response.chunkedEncoding &&
      !response.hasHeader("transfer-encoding")
    ) {
      if (typeof contentLength === "number") {
        return contentLength;
      } else if (typeof contentLength === "string") {
        contentLength = parseInt(contentLength, 10);
        if (NumberIsNaN(contentLength)) {
          return;
        }
        return contentLength;
      }
    }
  }
}

const ServerResponse_writeDeprecated = function _write(chunk, encoding, callback) {
  if ($isCallable(encoding)) {
    callback = encoding;
    encoding = undefined;
  }
  if (!$isCallable(callback)) {
    callback = undefined;
  }
  if (encoding && encoding !== "buffer") {
    chunk = Buffer.from(chunk, encoding);
  }
  if (this.destroyed || this.finished) {
    if (chunk) {
      emitErrorNextTickIfErrorListenerNT(this, $ERR_STREAM_WRITE_AFTER_END(), callback);
    }
    return false;
  }
  if (this[firstWriteSymbol] === undefined && !this.headersSent) {
    this[firstWriteSymbol] = chunk;
    if (callback) callback();
    return;
  }

  ensureReadableStreamController.$call(this, controller => {
    controller.write(chunk);
    if (callback) callback();
  });
};

function onNodeHTTPServerSocketTimeout() {
  const queue = this[kPipelineQueue];
  const req = queue?.length > 0 ? queue[queue.length - 1].http_req : this[kRequest];
  const reqTimeout = req && !req.complete && !req.destroyed && req.emit("timeout", this);
  const res = this._httpMessage;
  const resTimeout = res && res.emit("timeout", this);
  const serverTimeout = this.server.emit("timeout", this);

  if (!reqTimeout && !resTimeout && !serverTimeout) this.destroy();
}

function emitRequestCloseNT(self) {
  callCloseCallback(self);
  self.emit("close");
}

function emitListeningNextTick(self, hostname, port) {
  if ((self.listening = !!self[serverSymbol])) {
    // TODO: remove the arguments
    // Note does not pass any arguments.
    self.emit("listening", null, hostname, port);
  }
}

// Node.js only requests a client certificate when `requestCert: true`.
// The uSockets SSL context treats `ca` alone as "verify peer", so without
// these two flags an `https.Server({ ca })` would reject every client that
// doesn't present a cert. Mirror tls.Server (net.ts): default `requestCert`
// to false and, when not requesting, force `rejectUnauthorized` to false so
// the CA is loaded into the trust store without requiring a client cert.
function normalizeServerTls(tls) {
  const requestCert = !!tls.requestCert;
  tls.requestCert = requestCert;
  tls.rejectUnauthorized = requestCert ? tls.rejectUnauthorized !== false : false;
  return tls;
}

function unwrapPem(val) {
  if (!val) return val;
  if ($isArray(val)) {
    let changed = false;
    const out = new Array(val.length);
    for (let i = 0; i < val.length; i++) {
      const item = val[i];
      if ($isObject(item) && "pem" in item) {
        out[i] = item.pem;
        changed = true;
      } else {
        out[i] = item;
      }
    }
    return changed ? out : val;
  }
  if ($isObject(val) && "pem" in val) {
    return val.pem;
  }
  return val;
}

function extractKeyPassphrase(key) {
  if (!key) return undefined;
  if ($isArray(key)) {
    for (let i = 0; i < key.length; i++) {
      const item = key[i];
      if ($isObject(item) && typeof item.passphrase === "string") {
        return item.passphrase;
      }
    }
  } else if ($isObject(key) && typeof key.passphrase === "string") {
    return key.passphrase;
  }
  return undefined;
}

function Server(options, callback): void {
  if (!(this instanceof Server)) return new Server(options, callback);
  EventEmitter.$call(this);
  this[kConnectionsCheckingInterval] = { _destroyed: false };
  this[kConnections] = new Set();
  this[kClosingServers] = new Set();
  this[kCloseGeneration] = 0;
  this[kSocketCtor] = net.Socket;

  this.listening = false;
  this.timeout = 0;
  this._unref = false;
  this.maxRequestsPerSocket = 0;
  this[kMaxHeadersCount] = null;
  this[kInternalSocketData] = undefined;
  this[tlsSymbol] = null;
  this.noDelay = true;
  this.blockList = undefined;
  if (typeof options === "function") {
    callback = options;
    options = {};
  } else if (options == null) {
    options = {};
  } else {
    validateObject(options, "options");
    options = { ...options };

    let cert = options.cert;
    if (cert) {
      throwOnInvalidTLSArray("options.cert", cert);
      this[isTlsSymbol] = true;
    }

    let key = options.key;
    if (key) {
      throwOnInvalidTLSArray("options.key", key);
      this[isTlsSymbol] = true;
    }

    let ca = options.ca;
    if (ca) {
      throwOnInvalidTLSArray("options.ca", ca);
      this[isTlsSymbol] = true;
    }

    if (options.crl) {
      throwOnInvalidTLSArray("options.crl", options.crl);
    }

    if (options.sigalgs !== undefined) {
      if (typeof options.sigalgs !== "string") {
        throw $ERR_INVALID_ARG_TYPE("options.sigalgs", "string", options.sigalgs);
      }
      if (options.sigalgs === "") {
        throw $ERR_INVALID_ARG_VALUE("options.sigalgs", options.sigalgs);
      }
    }

    if (options.sessionTimeout) {
      validateInteger(options.sessionTimeout, "options.sessionTimeout", 0, 2147483647);
    }

    let passphrase = options.passphrase;
    if (passphrase && typeof passphrase !== "string") {
      throw $ERR_INVALID_ARG_TYPE("options.passphrase", "string", passphrase);
    }

    let serverName = options.servername;
    if (serverName && typeof serverName !== "string") {
      throw $ERR_INVALID_ARG_TYPE("options.servername", "string", serverName);
    }

    let secureOptions = options.secureOptions || 0;
    if (secureOptions && typeof secureOptions !== "number") {
      throw $ERR_INVALID_ARG_TYPE("options.secureOptions", "number", secureOptions);
    }

    if (this[isTlsSymbol] && options.blockList !== undefined) {
      if (!BlockList.isBlockList(options.blockList)) {
        throw $ERR_INVALID_ARG_TYPE("options.blockList", "net.BlockList", options.blockList);
      }
      this.blockList = options.blockList;
    }
  }

  if (this[isTlsSymbol]) {
    const tlsMod = require("node:tls");
    if (options.ecdhCurve !== undefined && typeof options.ecdhCurve !== "string") {
      throw $ERR_INVALID_ARG_TYPE("options.ecdhCurve", "string", options.ecdhCurve);
    }
    const ecdhCurve = options.ecdhCurve ?? tlsMod.DEFAULT_ECDH_CURVE;
    if (ecdhCurve && ecdhCurve !== "auto") {
      tlsMod.createSecureContext({ ecdhCurve });
    }

    let secureOptions = options.secureOptions || 0;
    if (options.honorCipherOrder ?? true) {
      secureOptions |= 0x00400000;
    }

    tlsMod.validateTLSProtocolVersions(options.minVersion || undefined, options.maxVersion || undefined, options.secureProtocol || undefined);
    if (options.secureProtocol) {
      switch (options.secureProtocol) {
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
        case "TLSv1_3_method":
        case "TLSv1_3_server_method":
        case "TLSv1_3_client_method":
          secureOptions |= 0x04000000 | 0x10000000 | 0x08000000;
          break;
        default:
          throw $ERR_TLS_INVALID_PROTOCOL_METHOD(options.secureProtocol);
      }
    }

    const passphrase = typeof options.passphrase === "string" ? options.passphrase : extractKeyPassphrase(options.key);

    let ciphers = typeof options.ciphers === "string" ? options.ciphers : undefined;
    if (typeof ciphers === "string" && ciphers.length > 0) {
      const filtered = ciphers
        .split(":")
        .filter(c => c.length > 0 && !c.startsWith("TLS_"))
        .join(":");
      if (filtered.length > 0) {
        ciphers = filtered;
      } else {
        ciphers = undefined;
        secureOptions |= 0x04000000 | 0x10000000 | 0x08000000;
      }
    }

    this[tlsSymbol] = normalizeServerTls({
      serverName: options.servername,
      key: unwrapPem(options.key),
      cert: unwrapPem(options.cert),
      ca: unwrapPem(options.ca),
      crl: options.crl ? unwrapPem(options.crl) : undefined,
      passphrase,
      secureOptions,
      requestCert: options.requestCert,
      rejectUnauthorized: options.rejectUnauthorized,
      ciphers,
      sigalgs: options.sigalgs,
      minVersion: options.minVersion || undefined,
      maxVersion: options.maxVersion || undefined,
      ecdhCurve: ecdhCurve && ecdhCurve !== "auto" ? ecdhCurve : undefined,
      sessionTimeout: typeof options.sessionTimeout === "number" && options.sessionTimeout > 0 ? options.sessionTimeout : undefined,
      ALPNProtocols: options.ALPNProtocols,
      allowPartialTrustChain: options.allowPartialTrustChain,
    });
  } else {
    this[tlsSymbol] = null;
  }

  this[optionsSymbol] = options;
  storeHTTPOptions.$call(this, options);

  if (callback) this.on("request", callback);
  this.on("listening", () => {
    if (this.connectionsCheckingInterval > 0) {
      const server = this[serverSymbol];
      if (!server || activeBunServerOwners.get(server)?.deref() !== this) {
        return;
      }
      const interval = setInterval(checkConnections.bind(this), this.connectionsCheckingInterval);
      interval.unref();
      this[kConnectionsCheckingInterval] = interval;
    }
  });
  return this;
}
$toClass(Server, "Server", EventEmitter);

function normalizeMaxHeadersCount(value) {
  if (typeof value === "number" && value > 0 && Number.isFinite(value)) {
    const n = Math.floor(value);
    return n > 0 ? n : 0;
  }
  return 0;
}

Object.defineProperty(Server.prototype, "maxHeadersCount", {
  get() {
    return this[kMaxHeadersCount];
  },
  set(value) {
    this[kMaxHeadersCount] = value;
    const server = this[serverSymbol];
    if (server) {
      setServerMaxHeadersCount(server, normalizeMaxHeadersCount(value));
    }
  },
  configurable: true,
  enumerable: true,
});

Server.prototype[kIncomingMessage] = undefined;

// ws.handleUpgrade() while uWS still owns the connection: from a 'request' listener, or before the body of an Upgrade request has ended.
Server.prototype[kLeaveHttp] = function (socket, req) {
  const http = socket?.[kHandle];
  if (http === undefined) return;
  if (req && req[kHandle] === undefined) {
    req = socket.parser?.incoming ?? socket[kUpgradeStream]?.[kIncomingMessage] ?? socket[kRequest] ?? req;
  }
  const resHandle = req?.[kHandle] ?? socket._httpMessage?.[kHandle];
  if (resHandle) {
    resHandle.resume?.();
    if (socket[kHandle] === undefined) return;
    if (typeof resHandle.leaveHttp === "function") {
      resHandle.leaveHttp(false);
    }
  } else if (typeof http.leaveHttp === "function") {
    http.leaveHttp(false);
  }
  socket[kUpgraded] = true;
  socket[kUpgradeStream] = undefined;
  socket[kEnableStreaming]?.(true);
  socket[kHandle]?.resume?.();
  if (req && !req.complete) {
    emitEOFIncomingMessage(req);
  }
};

class UpgradeStream extends Duplex {
  [kSocket];
  [kIncomingMessage];

  constructor(socket, req) {
    super({
      allowHalfOpen: Boolean(socket.allowHalfOpen),
    });

    this[kSocket] = socket;
    this[kIncomingMessage] = req;

    socket.on("error", err => this.destroy(err));
    socket.on("close", () => this.destroy());
    this.on("close", () => socket.destroy());
    socket.on("timeout", () => this.emit("timeout"));

    socket.on("end", () => {
      this.push(null);
      if (this.readableLength === 0) {
        this.resume();
      }
    });
  }

  requestBodyCompleted(upgradeHead) {
    this[kIncomingMessage] = null;

    if (upgradeHead?.length > 0) {
      if (!this.push(upgradeHead)) {
        this[kSocket].pause();
      }
    }

    this[kSocket].on("data", data => {
      if (!this.push(data)) {
        this[kSocket].pause();
      }
    });
  }

  _read(_size) {
    this[kIncomingMessage]?.resume?.();
    this[kSocket].resume();
  }

  _final(callback) {
    const socket = this[kSocket];
    if (socket.writableEnded) callback();
    else socket.end(callback);
  }

  _write(chunk, encoding, callback) {
    const socket = this[kSocket];
    socket.write(chunk, encoding, callback);
  }

  _destroy(err, callback) {
    this[kSocket].destroy(err);
    callback(err);
  }

  setTimeout(msecs, callback) {
    this[kSocket].setTimeout?.(msecs);
    if (callback !== undefined) {
      if (msecs === 0) this.removeListener("timeout", callback);
      else this.once("timeout", callback);
    }
    return this;
  }
  setNoDelay(enable) {
    this[kSocket].setNoDelay?.(enable);
    return this;
  }
  setKeepAlive(enable, initialDelay) {
    this[kSocket].setKeepAlive?.(enable, initialDelay);
    return this;
  }
  ref() {
    this[kSocket].ref?.();
    return this;
  }
  unref() {
    this[kSocket].unref?.();
    return this;
  }
  address() {
    return this[kSocket].address?.();
  }
  resetAndDestroy() {
    this[kSocket].resetAndDestroy?.();
    return this.destroy();
  }
  destroySoon() {
    if (this.writable) this.end();
    if (this.writableFinished) this.destroy();
    else this.once("finish", this.destroy);
  }
  get bytesRead() {
    return this[kSocket].bytesRead;
  }
  get bytesWritten() {
    return this[kSocket].bytesWritten;
  }
  get connecting() {
    return this[kSocket].connecting;
  }
  get localAddress() {
    return this[kSocket].localAddress;
  }
  get localFamily() {
    return this[kSocket].localFamily;
  }
  get localPort() {
    return this[kSocket].localPort;
  }
  get pending() {
    return this[kSocket].pending;
  }
  get readyState() {
    return this[kSocket].readyState;
  }
  get remoteAddress() {
    return this[kSocket].remoteAddress;
  }
  get remoteFamily() {
    return this[kSocket].remoteFamily;
  }
  get remotePort() {
    return this[kSocket].remotePort;
  }
  get timeout() {
    return this[kSocket].timeout;
  }
}

Server.prototype[kServerResponse] = undefined;

Server.prototype[kConnectionsCheckingInterval] = undefined;

Server.prototype.ref = function () {
  this._unref = false;
  this[serverSymbol]?.ref?.();
  return this;
};

Server.prototype.unref = function () {
  this._unref = true;
  this[serverSymbol]?.unref?.();
  return this;
};

Server.prototype.getConnections = function getConnections(callback) {
  if (typeof callback === "function") {
    callback(null, this[serverSymbol] || this[kClosingServers]?.size > 0 ? (this[kConnections]?.size ?? 0) : 0);
  }
  return this;
};

function isUpgradedSocket(socket) {
  return Boolean(socket?.[kUpgraded] || socket?.[kHandle]?.upgraded || socket?._httpMessage?.req?.upgrade);
}

function isIdleExternalSocket(socket) {
  const res = socket._httpMessage;
  const req = socket[kRequest];
  const incoming = socket.parser?.incoming;
  return (
    (!res || res.finished) &&
    (!req || req.complete) &&
    !(socket[kPipelineQueue]?.length > 0) &&
    (!incoming || incoming.complete)
  );
}

function trackExternalConnection(server: Server, socket) {
  if (!socket || socket.destroyed) {
    return;
  }
  const connections = (server[kConnections] ??= new Set());
  if (connections.has(socket)) {
    return;
  }
  connections.add(socket);
  socket.once("close", () => {
    server[kConnections]?.delete(socket);
  });
}

function hasUpgradedConnectionForServer(connections, bunServer) {
  if (!connections || !bunServer) {
    return false;
  }
  for (const socket of connections) {
    if (!socket.destroyed && socket[kBunServer] === bunServer && isUpgradedSocket(socket)) {
      return true;
    }
  }
  return false;
}

function createExternalResponseHandle(socket, shouldKeepAlive, keepAliveTimeout) {
  let head = null;
  let deferredHeaders = null;
  let headWritten = false;
  let chunked = false;
  let drainCallback = null;
  let endWritePending = false;
  let endWriteCbPending = false;
  let closedWhileEndPending = false;
  let endCompleted = false;

  const completeEnd = handle => {
    if (endCompleted) return;
    endCompleted = true;
    handle.finished = true;
    handle.flags |= NodeHTTPResponseFlags.closed_or_completed;
    socket.removeListener("drain", onSocketDrain);
    socket.removeListener("finish", onSocketDrain);
    socket.removeListener("close", onSocketClose);
    const onwritable = handle.onwritable;
    if (onwritable) {
      handle.onwritable = null;
      onwritable();
    }
    const onfinished = handle.onfinished;
    if (onfinished) {
      handle.onfinished = null;
      onfinished();
    }
  };

  let handleRef = null;
  const onEndWrite = err => {
    endWriteCbPending = false;
    if (closedWhileEndPending) {
      closedWhileEndPending = false;
      if (handleRef) handleRef.hasEndWriteCallback = false;
      const onendwriteerror = handleRef?.onendwriteerror;
      if (onendwriteerror) {
        handleRef.onendwriteerror = null;
        onendwriteerror(err);
      }
      return;
    }
    if (handleRef && endWritePending && !endCompleted && (socket.writableLength ?? 0) === 0) {
      endWritePending = false;
      completeEnd(handleRef);
    }
    if (handleRef) handleRef.hasEndWriteCallback = false;
  };
  const onSocketDrain = () => {
    const cb = drainCallback;
    drainCallback = null;
    if (cb) cb(undefined, socket.writableEnded);
    if (handleRef && endWritePending && (socket.writableLength ?? 0) === 0) {
      endWritePending = false;
      completeEnd(handleRef);
    }
  };
  const onSocketClose = () => {
    const cb = drainCallback;
    drainCallback = null;
    if (cb) cb(socket.errored ?? new ConnResetException("aborted"));
    if (handleRef && endWritePending) {
      endWritePending = false;
      if (endWriteCbPending) {
        closedWhileEndPending = true;
        endCompleted = true;
        handleRef.finished = true;
        handleRef.flags |= NodeHTTPResponseFlags.closed_or_completed;
        socket.removeListener("drain", onSocketDrain);
        socket.removeListener("finish", onSocketDrain);
        handleRef.onwritable = null;
        const onfinished = handleRef.onfinished;
        if (onfinished) {
          handleRef.onfinished = null;
          onfinished();
        }
        const onclosependingend = handleRef.onclosependingend;
        if (onclosependingend) {
          handleRef.onclosependingend = null;
          onclosependingend();
        }
      } else {
        completeEnd(handleRef);
      }
    }
  };
  socket.on("drain", onSocketDrain);
  socket.once("finish", onSocketDrain);
  socket.once("close", onSocketClose);

  function writeHeadToSocket(contentLength, onWrite) {
    if (headWritten) return true;
    headWritten = true;
    const statusCode = head?.statusCode ?? 200;
    let statusMessage = head?.statusMessage;
    if (typeof statusMessage !== "string" || statusMessage === "") {
      statusMessage = STATUS_CODES[statusCode] || "unknown";
    }
    let out = `HTTP/1.1 ${statusCode} ${statusMessage}\r\n`;
    let hasContentLength = false;
    let hasTransferEncoding = false;
    let hasDate = false;
    let hasConnection = false;
    const headersArg = head?.headers;
    const headers = Array.isArray(headersArg) ? headersArg[0] : headersArg;
    const rawNames = Array.isArray(headersArg) ? headersArg[1] : undefined;
    if (headers) {
      for (const { 0: name, 1: value } of headers) {
        const lower = name.toLowerCase();
        switch (lower) {
          case "content-length":
            hasContentLength = true;
            break;
          case "transfer-encoding":
            hasTransferEncoding = true;
            if (String(value).toLowerCase().includes("chunked")) chunked = true;
            break;
          case "date":
            hasDate = true;
            break;
          case "connection":
            hasConnection = true;
            break;
        }
        const outName = (rawNames instanceof Map ? rawNames.get(lower) : rawNames?.[lower]) ?? name;
        const deferredEntry =
          lower !== "set-cookie" && deferredHeaders && lower in deferredHeaders ? deferredHeaders[lower] : undefined;
        const outValue = deferredEntry ? deferredEntry.value : value;
        if (lower === "cookie" && Array.isArray(outValue)) {
          out += `${outName}: ${outValue.join("; ")}\r\n`;
        } else if (Array.isArray(outValue)) {
          for (const item of outValue) {
            out += `${outName}: ${item}\r\n`;
          }
        } else {
          out += `${outName}: ${outValue}\r\n`;
        }
      }
    }
    if (!hasDate && socket._httpMessage?.sendDate !== false) {
      out += `Date: ${new Date().toUTCString()}\r\n`;
    }
    if (!hasConnection) {
      if (shouldKeepAlive) {
        out += "Connection: keep-alive\r\n";
        if (keepAliveTimeout > 0) {
          out += `Keep-Alive: timeout=${Math.floor(keepAliveTimeout / 1000)}\r\n`;
        }
      } else {
        out += "Connection: close\r\n";
      }
    }
    const noBodyStatus = statusCode === 204 || statusCode === 304 || (statusCode >= 100 && statusCode <= 199);
    if (!hasContentLength && !hasTransferEncoding && !noBodyStatus) {
      if (contentLength === null) {
        chunked = true;
        out += "Transfer-Encoding: chunked\r\n";
      } else {
        out += `Content-Length: ${contentLength}\r\n`;
      }
    }
    out += "\r\n";
    return onWrite ? socket.write(out, onWrite) : socket.write(out);
  }

  function toBuffer(chunk, encoding) {
    if (chunk == null) return null;
    if (typeof chunk === "string") return Buffer.from(chunk, encoding || "utf8");
    return chunk;
  }

  function writeBody(buf, onWrite) {
    const length = buf ? (buf.byteLength ?? buf.length) : 0;
    let ok = !socket.writableNeedDrain;
    if (length) {
      if (chunked) {
        if (!socket.write(length.toString(16) + "\r\n")) ok = false;
        if (!socket.write(buf)) ok = false;
        if (!socket.write("\r\n")) ok = false;
      } else {
        if (!(onWrite ? socket.write(buf, onWrite) : socket.write(buf))) ok = false;
      }
    }
    return { length, ok };
  }

  handleRef = {
    flags: 0,
    ended: false,
    finished: false,
    aborted: false,
    hasEndWriteCallback: false,
    get bufferedAmount() {
      return this.finished || socket.destroyed ? 0 : (socket.writableLength ?? 0);
    },
    shouldKeepAlive,
    onfinished: null,
    onwritable: null,
    onclosependingend: null,
    onendwriteerror: null,
    cork(callback) {
      return callback();
    },
    setDeferredHeaders(deferred) {
      deferredHeaders = deferred;
    },
    writeHead(statusCode, statusMessage, headers) {
      head = { statusCode, statusMessage, headers };
    },
    flushHeaders() {
      writeHeadToSocket(null);
    },
    write(chunk, encoding, callback, _strictContentLength) {
      const buf = toBuffer(chunk, encoding);
      const headOk = writeHeadToSocket(null);
      const { length, ok } = writeBody(buf);
      if (!headOk || !ok || socket.writableNeedDrain || (!socket.writableCorked && (socket.writableLength ?? 0) > 0)) {
        if (callback) drainCallback = callback;
        return -1;
      }
      return length;
    },
    end(chunk, encoding, _callback, _strictContentLength) {
      if (this.ended) return 0;
      const buf = toBuffer(chunk, encoding);
      const length = buf ? (buf.byteLength ?? buf.length) : 0;
      const willWriteHead = !headWritten;
      let attached = false;
      const attachHead = !chunked && length === 0 && willWriteHead;
      const attachBody = !chunked && length > 0;
      const attachTerm = false; // computed after writeHeadToSocket determines `chunked`
      if (attachHead || attachBody) {
        endWriteCbPending = true;
        this.hasEndWriteCallback = true;
        attached = true;
      }
      const headOk = writeHeadToSocket(length, attachHead ? onEndWrite : undefined);
      const { ok } = writeBody(buf, attachBody ? onEndWrite : undefined);
      let termOk = true;
      if (chunked) {
        if (!attached) {
          endWriteCbPending = true;
          this.hasEndWriteCallback = true;
          attached = true;
        }
        termOk = socket.write("0\r\n\r\n", onEndWrite);
      }
      this.ended = true;
      if (!headOk || !ok || !termOk || socket.writableNeedDrain || (socket.writableLength ?? 0) > 0) {
        endWritePending = true;
        if (socket.writableEnded && (socket.writableLength ?? 0) > 0) {
          socket.once("finish", onSocketDrain);
        }
      } else {
        endWriteCbPending = false;
        this.hasEndWriteCallback = false;
        completeEnd(this);
      }
      return length;
    },
    pauseReads() {
      if (!socket.destroyed && socket.readable && !socket[kUpgraded]) {
        socket.pause();
      }
    },
    resumeReads() {
      if (!socket.destroyed && socket.readable && !socket[kUpgraded]) {
        socket.resume();
      }
    },
    abort() {
      this.aborted = true;
      this.flags |= NodeHTTPResponseFlags.closed_or_completed;
      socket.removeListener("drain", onSocketDrain);
      socket.removeListener("finish", onSocketDrain);
      socket.removeListener("close", onSocketClose);
      if (!socket.destroyed) socket.destroy();
    },
  };
  return handleRef;
}

function attachExternalSocketParser(
  server: Server,
  socket,
  options?: {
    IncomingMessage?: typeof IncomingMessage;
    ServerResponse?: typeof ServerResponse;
    onRequestStart?: (socket: any) => void;
    onRequestEnd?: (socket: any) => void;
  },
) {
  if (!socket || socket.destroyed || socket[kParser] || socket.parser || typeof socket.on !== "function") {
    return;
  }

  const IncomingMessageClass = options?.IncomingMessage || server[kIncomingMessage] || IncomingMessage;
  const ServerResponseClass = options?.ServerResponse || server[kServerResponse] || ServerResponse;
  const keepAliveTimeout = typeof server.keepAliveTimeout === "number" ? server.keepAliveTimeout : 5000;

  const kOnMessageBegin = HTTPParser.kOnMessageBegin | 0;
  const kOnHeaders = HTTPParser.kOnHeaders | 0;
  const kOnHeadersComplete = HTTPParser.kOnHeadersComplete | 0;
  const kOnBody = HTTPParser.kOnBody | 0;
  const kOnMessageComplete = HTTPParser.kOnMessageComplete | 0;

  const parser = new HTTPParser();
  parser._headers = [];
  parser._url = "";
  parser.socket = socket;
  parser.incoming = null;
  parser.maxHeaderPairs =
    typeof server.maxHeadersCount === "number"
      ? Number.isFinite(server.maxHeadersCount) && server.maxHeadersCount > 0
        ? server.maxHeadersCount << 1
        : 0
      : 2000;

  parser.initialize(
    HTTPParser.REQUEST,
    {},
    server.maxHeaderSize || getMaxHTTPHeaderSize(),
    calculateLenientFlags(server.httpValidation, server.insecureHTTPParser),
  );

  socket.parser = parser;
  socket[kParser] = parser;

  let pendingIncoming = null;
  let activeReq = null;
  let closed = false;
  let pausedInRequestListener = false;

  parser[kOnMessageBegin] = function () {
    pendingIncoming = new IncomingMessageClass(socket);
    parser.incoming = pendingIncoming;
  };

  parser[kOnHeaders] = function (headers, url) {
    if (this.maxHeaderPairs <= 0 || this._headers.length < this.maxHeaderPairs) {
      this._headers.push(...headers);
    }
    this._url += url;
  };

  parser[kOnHeadersComplete] = function (
    versionMajor,
    versionMinor,
    rawHeaders,
    methodNum,
    url,
    _statusCode,
    _statusMessage,
    upgrade,
    shouldKeepAlive,
  ) {
    if (rawHeaders === undefined) {
      rawHeaders = parser._headers;
      parser._headers = [];
    }
    if (url === undefined) {
      url = parser._url;
      parser._url = "";
    }

    const req = pendingIncoming || new IncomingMessageClass(socket);
    pendingIncoming = null;
    activeReq = req;
    parser.incoming = req;
    socket[kRequest] = req;

    req.socket = socket;
    req.httpVersionMajor = versionMajor;
    req.httpVersionMinor = versionMinor;
    req.httpVersion = `${versionMajor}.${versionMinor}`;
    req.url = url;
    req.method = typeof methodNum === "number" ? allMethods[methodNum] : methodNum;
    req.upgrade = upgrade;
    req.rawHeaders = rawHeaders;

    const joinDuplicateHeaders = server.joinDuplicateHeaders;
    const headers = {};
    for (let i = 0; i < rawHeaders.length; i += 2) {
      const name = rawHeaders[i].toLowerCase();
      const value = rawHeaders[i + 1];
      const existing = headers[name];
      if (existing === undefined) {
        headers[name] = name === "set-cookie" ? [value] : value;
      } else if (name === "set-cookie") {
        existing.push(value);
      } else if (joinDuplicateHeaders || (name !== "content-length" && name !== "host")) {
        headers[name] = `${existing}, ${value}`;
      }
    }
    req.headers = headers;
    req._read = function (_size) {
      if (!req._consuming) {
        req._readableState.readingMore = false;
        req._consuming = true;
      }
      if (socket.readable && !socket[kPipelineBackpressurePaused]) {
        socket[kPausedByReadStop] = false;
        socket.resume();
      }
    };

    if (req.method === "CONNECT") {
      if (server.listenerCount("connect") > 0) {
        socket[kUpgraded] = true;
        req[noBodySymbol] = true;
        req.push(null);
        req.complete = true;
        server.emit("connect", req, socket, kEmptyBuffer);
        return 1;
      }
      socket.destroy();
      return 1;
    }

    const isUpgrade = Boolean(upgrade) && server.listenerCount("upgrade") > 0;
    if (isUpgrade) {
      pendingUpgradeReq = req;
      if (req._readableState) req._readableState.autoDestroy = false;
      req.push(null);
      req.complete = true;
      return 2;
    }

    const createExternalRes = (queuedReq, shouldKeepAlive) => {
      const res = new ServerResponseClass(queuedReq, {
        [kHandle]: createExternalResponseHandle(socket, shouldKeepAlive, keepAliveTimeout),
        [kRejectNonStandardBodyWrites]: server.rejectNonStandardBodyWrites,
        highWaterMark: server[optionsSymbol]?.highWaterMark,
      });
      res._keepAliveTimeout = keepAliveTimeout;
      return res;
    };

    const emitExternalRequest = (queuedReq, res) => {
      const wasFlowing = socket._readableState?.flowing !== false;
      pausedInRequestListener = false;
      try {
        if (
          queuedReq.httpVersionMajor === 1 &&
          queuedReq.httpVersionMinor === 1 &&
          queuedReq.headers.expect !== undefined &&
          typeof queuedReq.headers.expect === "string" &&
          /(?:^|\W)100-continue(?:$|\W)/i.test(queuedReq.headers.expect)
        ) {
          if (server.listenerCount("checkContinue") > 0) {
            server.emit("checkContinue", queuedReq, res);
          } else {
            res.writeContinue();
            server.emit("request", queuedReq, res);
          }
        } else {
          server.emit("request", queuedReq, res);
        }
      } finally {
        if (wasFlowing && socket._readableState?.flowing === false) {
          pausedInRequestListener = true;
        }
      }
    };

    const activateExternalRequest = (queuedReq, res, shouldKeepAlive) => {
      options?.onRequestStart?.(socket);
      res[kQueued] = false;
      let requestTracked = true;
      const finishRequestTrack = () => {
        if (!requestTracked) return;
        requestTracked = false;
        options?.onRequestEnd?.(socket);
      };
      const advancePipeline = () => {
        if (socket[kRequest] === queuedReq && queuedReq.complete) {
          socket[kRequest] = null;
        }
        if (socket.parser?.incoming === queuedReq && queuedReq.complete) {
          socket.parser.incoming = null;
        }
        if (socket._httpMessage === res) {
          socket._httpMessage = null;
        }
        if (!shouldKeepAlive) {
          externalPipelineQueue.length = 0;
          if (!socket.destroyed && !socket.writableEnded) {
            socket.end();
          }
          return;
        }
        if (externalPipelineQueue.length > 0 && !socket._httpMessage && !socket.destroyed) {
          const next = externalPipelineQueue.shift();
          activateExternalRequest(next.req, next.res, next.shouldKeepAlive);
          if (
            socket[kPipelineBackpressurePaused] &&
            !socket.destroyed &&
            !socket[kUpgraded] &&
            !socket._writableState?.needDrain &&
            !socket._httpMessage?.[kNeedDrain] &&
            (socket[kActiveResponseHandle]?.bufferedAmount ?? 0) === 0 &&
            (socket[kPipelineQueuedBytes] || 0) < (socket.writableHighWaterMark || 16384)
          ) {
            socket[kPipelineBackpressurePaused] = false;
            if (socket.readable) socket.resume();
          }
        } else {
          if (socket[kPipelineBackpressurePaused] && !socket._httpMessage && !socket.destroyed && !socket[kUpgraded]) {
            socket[kPipelineBackpressurePaused] = false;
            socket[kPipelineQueuedBytes] = 0;
            if (socket.readable) socket.resume();
          }
          if (externalSocketEnded && !socket._httpMessage && externalPipelineQueue.length === 0 && !socket.destroyed && !socket.writableEnded) {
            socket.end();
          }
        }
      };
      const handle = res[kHandle];
      if (handle) {
        socket[kActiveResponseHandle] = handle;
        handle.onfinished = function () {
          finishRequestTrack();
          if (!res._closed) {
            res.once("close", advancePipeline);
          } else {
            advancePipeline();
          }
        };
      }
      queuedReq.once("close", () => {
        if (
          !queuedReq.complete &&
          (socket[kPausedByReadStop] || pausedInRequestListener) &&
          !socket.destroyed &&
          socket.readable &&
          !socket[kUpgraded] &&
          !socket[kPipelineBackpressurePaused]
        ) {
          socket[kPausedByReadStop] = false;
          pausedInRequestListener = false;
          socket.resume();
        }
      });
      res.assignSocket(socket);
      res.once("close", finishRequestTrack);
      res.once("finish", () => {
        if (handle?.finished) {
          if (!res._closed) {
            res.once("close", advancePipeline);
          } else {
            advancePipeline();
          }
        }
      });
      replayPipelinePending(res, socket);
    };

    if (socket._httpMessage || externalPipelineQueue.length > 0) {
      const res = createExternalRes(req, shouldKeepAlive);
      res[kQueued] = true;
      res.socket = null;
      externalPipelineQueue.push({ req, res, shouldKeepAlive });
      if (
        !socket[kPipelineBackpressurePaused] &&
        (socket._writableState?.needDrain || socket._httpMessage?.[kNeedDrain])
      ) {
        socket[kPipelineBackpressurePaused] = true;
        socket.pause();
      }
      emitExternalRequest(req, res);
    } else {
      const res = createExternalRes(req, shouldKeepAlive);
      activateExternalRequest(req, res, shouldKeepAlive);
      emitExternalRequest(req, res);
    }
    return 0;
  };

  parser[kOnBody] = function (chunk) {
    const stream = parser.incoming || activeReq;
    if (stream && !stream._dumped && !stream.destroyed) {
      if (!stream.push(chunk)) {
        socket[kPausedByReadStop] = true;
        socket.pause();
      }
    } else if (stream?.destroyed && socket[kPausedByReadStop]) {
      socket[kPausedByReadStop] = false;
      if (!socket.destroyed && socket.readable && !socket[kUpgraded]) {
        socket.resume();
      }
    }
  };

  parser[kOnMessageComplete] = function () {
    const stream = parser.incoming || activeReq;
    activeReq = null;
    if (stream) {
      stream.complete = true;
      if (parser.incoming === stream) {
        parser.incoming = null;
      }
      if (socket[kRequest] === stream) {
        socket[kRequest] = null;
      }
      if (socket[kPausedByReadStop] || pausedInRequestListener) {
        socket[kPausedByReadStop] = false;
        pausedInRequestListener = false;
        if (socket.readable && !socket.destroyed && !socket[kUpgraded] && !socket[kPipelineBackpressurePaused]) socket.resume();
      }
      if (parser._headers.length) {
        if (typeof stream._addHeaderLines === "function") {
          stream._addHeaderLines(parser._headers, parser._headers.length);
        } else {
          stream.rawTrailers = parser._headers;
        }
        parser._headers = [];
        parser._url = "";
      }
      stream.push(null);
    }
  };

  let handledClientError: any = undefined;
  let pendingUpgradeReq: any = null;

  const boundOnData = AsyncLocalStorage.bind(onData);
  function onData(chunk) {
    if (closed || socket[kUpgraded]) return;
    const buf = typeof chunk === "string" ? Buffer.from(chunk) : chunk;
    const ret = parser.execute(buf);
    if (pendingUpgradeReq && !(ret instanceof Error)) {
      const req = pendingUpgradeReq;
      pendingUpgradeReq = null;
      const head = typeof ret === "number" && ret >= 0 && ret < buf.length ? buf.subarray(ret) : kEmptyBuffer;
      socket[kUpgraded] = true;
      socket[kRawUpgraded] = true;
      socket.removeListener("data", boundOnData);
      server.emit("upgrade", req, socket, head);
      return;
    }
    if (ret instanceof Error) {
      const failedReq = activeReq || parser.incoming;
      pendingIncoming = null;
      if (parser.incoming === activeReq || !socket._httpMessage) {
        parser.incoming = null;
      }
      activeReq = null;
      (ret as any).rawPacket = buf;
      if (typeof (ret as any).reason === "string") {
        ret.message = `Parse Error: ${(ret as any).reason}`;
      }
      handledClientError = ret;
      if (!server.emit("clientError", ret, socket)) {
        if ((ret as any).code === "HPE_HEADER_OVERFLOW") {
          socket.end("HTTP/1.1 431 Request Header Fields Too Large\r\nConnection: close\r\n\r\n");
        } else {
          socket.destroy(ret);
        }
      }
      if (socket.destroyed && failedReq && !failedReq.complete && !failedReq.destroyed) {
        if (failedReq.listenerCount("error") > 0) {
          failedReq.destroy(new ConnResetException("aborted"));
        } else {
          failedReq.destroy();
        }
      }
    }
  }

  let externalSocketEnded = false;
  const externalPipelineQueue = [];
  socket[kPipelineQueue] = externalPipelineQueue;

  function onEnd() {
    if (closed) return;
    externalSocketEnded = true;
    try {
      parser.finish();
    } catch {}
    if (!server.httpAllowHalfOpen && typeof socket.setNoDelay !== "function") {
      if (!socket.destroyed && !socket.writableEnded) {
        socket.end();
      }
    } else if (!socket._httpMessage && externalPipelineQueue.length === 0 && !socket.destroyed && !socket.writableEnded) {
      socket.end();
    }
  }

  function onClose() {
    if (closed) return;
    closed = true;
    socket[kPipelineQueuedBytes] = 0;
    socket[kPipelineBackpressurePaused] = false;
    if (externalPipelineQueue.length > 0) {
      const err = $ERR_STREAM_DESTROYED("write");
      const activeRes = socket._httpMessage;
      for (let i = 0; i < externalPipelineQueue.length; i++) {
        const queuedReq = externalPipelineQueue[i].req;
        if (queuedReq && !queuedReq.destroyed) {
          if (!queuedReq.complete && queuedReq.listenerCount("error") > 0) {
            queuedReq.destroy(new ConnResetException("aborted"));
          } else {
            queuedReq.destroy();
          }
        }
        const queuedRes = externalPipelineQueue[i].res;
        if (!queuedRes) continue;
        queuedRes[kQueued] = false;
        const pending = queuedRes[kPipelinePending];
        if (pending) {
          queuedRes[kPipelinePending] = undefined;
          for (let j = 0; j < pending.length; j++) {
            const cb = pending[j].callback;
            if ($isCallable(cb)) cb(err);
          }
        }
        if (!queuedRes._closed) {
          if (activeRes && !activeRes._closed) {
            activeRes.once("close", () => {
              if (!queuedRes._closed) emitCloseNT(queuedRes);
            });
          } else {
            process.nextTick(emitCloseNT, queuedRes);
          }
        }
      }
      externalPipelineQueue.length = 0;
    }
    const activeHttpReq = socket._httpMessage?.req;
    if (activeHttpReq && !activeHttpReq.destroyed) {
      if (!activeHttpReq.complete && activeHttpReq.listenerCount("error") > 0) {
        activeHttpReq.destroy(new ConnResetException("aborted"));
      } else {
        activeHttpReq.destroy();
      }
    }
    const req = activeReq || parser.incoming;
    if (req && !req.complete && !req.destroyed) {
      if (req.listenerCount("error") > 0) {
        req.destroy(new ConnResetException("aborted"));
      } else {
        req.destroy();
      }
    }
    pendingIncoming = null;
    activeReq = null;
    socket.removeListener("data", boundOnData);
    socket.removeListener("end", onEnd);
    socket.removeListener("error", onSocketError);
    if (socket.parser === parser) {
      socket.parser = null;
    }
    if (socket[kParser] === parser) {
      socket[kParser] = null;
    }
    try {
      parser.close();
    } catch {}
  }

  function onSocketError(err) {
    if (err === handledClientError) {
      handledClientError = undefined;
      if (!socket.destroyed) {
        socket.destroy();
      }
      return;
    }
    if (socket.listenerCount("error") <= 1) {
      if (!server.emit("clientError", err, socket)) {
        socket.destroy(err);
      } else if (!socket.destroyed) {
        socket.destroy();
      }
    }
  }

  socket.on("data", boundOnData);
  socket.on("end", onEnd);
  socket.on("error", onSocketError);
  socket.once("close", onClose);
}

Server.prototype.emit = function (event, socket) {
  const isExternalConn = event === "connection" && socket && !Boolean(socket?.[kIsNodeHTTPServerSocket]);
  if (isExternalConn) {
    trackExternalConnection(this, socket);
    attachExternalSocketParser(this, socket);
  }
  const ret = EventEmitter.prototype.emit.$apply(this, arguments);
  if (
    isExternalConn &&
    socket.readable &&
    !socket.destroyed &&
    !socket[kUpgraded] &&
    socket.parser &&
    !socket[kRequest] &&
    !socket[kPausedByReadStop] &&
    !socket[kPipelineBackpressurePaused]
  ) {
    socket.resume();
  }
  return ret;
};

Server.prototype.closeAllConnections = function () {
  const connections = this[kConnections];
  if (connections) {
    for (const socket of Array.from(connections)) {
      if (socket.destroyed) {
        connections.delete(socket);
        continue;
      }
      if (socket[kRawUpgraded]) {
        continue;
      }
      // Close upgraded sockets created via 'request' listeners too on closeAllConnections()
      connections.delete(socket);
      socket.destroy();
    }
  }

  const server = this[serverSymbol];
  if (server) {
    server.closeIdleConnections?.();
    server.closeAllConnections?.();
  }

  const closingServers = this[kClosingServers];
  if (closingServers && closingServers.size > 0) {
    for (const closingServer of Array.from(closingServers)) {
      closingServer.closeIdleConnections?.();
      closingServer.closeAllConnections?.();
      if (!hasUpgradedConnectionForServer(connections, closingServer)) {
        closingServer.stop?.(true);
      }
    }
  }
};

Server.prototype.closeIdleConnections = function () {
  const connections = this[kConnections];
  if (connections) {
    for (const socket of Array.from(connections)) {
      if (socket.destroyed) {
        connections.delete(socket);
        continue;
      }
      if (Boolean(socket?.[kIsNodeHTTPServerSocket])) {
        continue;
      }
      if (isUpgradedSocket(socket) || !isIdleExternalSocket(socket)) {
        continue;
      }
      connections.delete(socket);
      socket.destroy();
    }
  }

  const server = this[serverSymbol];
  server?.closeIdleConnections?.();

  const closingServers = this[kClosingServers];
  if (closingServers && closingServers.size > 0) {
    for (const closingServer of closingServers) {
      closingServer.closeIdleConnections?.();
    }
  }
};

Server.prototype.close = function (optionalCallback?) {
  const server = this[serverSymbol];
  const connectionsCheckingInterval = this[kConnectionsCheckingInterval];
  if (connectionsCheckingInterval) {
    clearInterval(connectionsCheckingInterval);
    this[kConnectionsCheckingInterval] = undefined;
  }
  if (!server) {
    if (typeof optionalCallback === "function") {
      this.once("close", () => optionalCallback($ERR_SERVER_NOT_RUNNING()));
    }
    if ((this[kConnections]?.size ?? 0) === 0) {
      process.nextTick(emitCloseNotRunning, this);
    }
    return this;
  }
  (this[kClosingServers] ??= new Set()).add(server);
  this[serverSymbol] = undefined;
  if (typeof optionalCallback === "function") this.once("close", optionalCallback);
  this.listening = false;
  this.closeIdleConnections();
  const closeGeneration = this[kCloseGeneration];
  const isReplaced = activeBunServerOwners.get(server)?.deref() !== this;
  const frame = $getInternalField($asyncContext, 0);
  server.stop();
  if (isReplaced) {
    queueCloseNTServer(getBunServerAllClosedPromise(server), frame, () => {
      onBunServerClosed(this, server, closeGeneration);
    });
  }
  return this;
};

Server.prototype[EventEmitter.captureRejectionSymbol] = function (err, event, ...args) {
  switch (event) {
    case "request": {
      const { 1: res } = args;
      if (!res.headersSent && !res.writableEnded) {
        // Don't leak headers.
        const names = res.getHeaderNames();
        for (let i = 0; i < names.length; i++) {
          res.removeHeader(names[i]);
        }
        res.statusCode = 500;
        res.end(STATUS_CODES[500]);
      } else {
        res.destroy();
      }
      break;
    }
    default:
      // net.Server.prototype[EventEmitter.captureRejectionSymbol].apply(this, arguments);
      //   .apply(this, arguments);
      const { 1: res } = args;
      res?.socket?.destroy();
      break;
  }
};

Server.prototype[Symbol.asyncDispose] = function () {
  const { resolve, reject, promise } = Promise.withResolvers();
  this.close(function (err, ...args) {
    if (err) {
      reject(err);
    } else resolve(...args);
  });
  return promise;
};

Server.prototype.address = function () {
  if (!this[serverSymbol]) return null;
  return this[serverSymbol].address;
};

Server.prototype.listen = function () {
  if (this[serverSymbol] || this.listening) {
    throw $ERR_SERVER_ALREADY_LISTEN();
  }
  const server = this;
  let port, host, onListen;
  let socketPath;
  let tls = this[tlsSymbol];

  // This logic must align with:
  // - https://github.com/nodejs/node/blob/2eff28fb7a93d3f672f80b582f664a7c701569fb/lib/net.js#L274-L307
  if (arguments.length > 0) {
    if (($isObject(arguments[0]) || $isCallable(arguments[0])) && arguments[0] !== null) {
      // (options[...][, cb])
      port = arguments[0].port;
      host = arguments[0].host;
      socketPath = arguments[0].path;

      const otherTLS = arguments[0].tls;
      if (otherTLS && $isObject(otherTLS)) {
        tls = Array.isArray(otherTLS)
          ? otherTLS.map(item => (item && $isObject(item) ? normalizeServerTls({ ...item }) : item))
          : normalizeServerTls({ ...otherTLS });
      }
      addServerAbortSignalOption(this, arguments[0]);
    } else if (typeof arguments[0] === "string" && !(Number(arguments[0]) >= 0)) {
      // (path[...][, cb])
      socketPath = arguments[0];
    } else {
      // ([port][, host][...][, cb])
      port = arguments[0];
      if (arguments.length > 1 && typeof arguments[1] === "string") {
        host = arguments[1];
      }
    }
  }

  // Bun defaults to port 3000.
  // Node defaults to port 0.
  if (port === undefined && !socketPath) {
    port = 0;
  }

  if (typeof port === "string") {
    const portNumber = parseInt(port);
    if (!Number.isNaN(portNumber)) {
      port = portNumber;
    }
  }

  if ($isCallable(arguments[arguments.length - 1])) {
    onListen = arguments[arguments.length - 1];
    this.once("listening", onListen);
  }

  let lastHost = host;
  try {
    // listenInCluster

    if (cluster === undefined && (Bun.env.NODE_UNIQUE_ID != null || process.channel != null)) {
      cluster = require("node:cluster");
    }
    const isPrimary = cluster ? cluster.isPrimary : Bun.env.NODE_UNIQUE_ID == null;

    const listenHere = (reuse: boolean) => {
      if (host || socketPath) {
        server[kRealListen](tls, port, host, socketPath, reuse, onListen);
      } else {
        lastHost = "::";
        try {
          server[kRealListen](tls, port, "::", socketPath, reuse, onListen);
        } catch (err: any) {
          if (err?.code === "EADDRINUSE") throw err;
          lastHost = "0.0.0.0";
          server[kRealListen](tls, port, "0.0.0.0", socketPath, reuse, onListen);
        }
      }
    };

    if (isPrimary) {
      listenHere(false);
      return this;
    }

    if (cluster === undefined) cluster = require("node:cluster");

    server.once("listening", () => {
      cluster.worker.state = "listening";
      const addr = server.address();
      const isUnix = Boolean(socketPath) || typeof addr === "string";
      const resolvedAddress = isUnix ? (typeof addr === "string" ? addr : socketPath) : addr?.address ?? host;
      const resolvedPort = isUnix ? -1 : (addr && addr.port) || port;
      const addressType = isUnix ? -1 : addr?.family === "IPv6" ? 6 : 4;
      const message = {
        act: "listening",
        address: resolvedAddress,
        port: resolvedPort,
        data: null,
        addressType,
      };
      sendHelper(message, null);
    });

    listenHere(true);
  } catch (err: any) {
    const address = socketPath ?? lastHost ?? null;
    const errPort = socketPath ? -1 : port;
    let outErr = err;
    if (err?.syscall !== "getaddrinfo") {
      let code = err?.code;
      if (address === null && (code === "EBADF" || code === "ENOTSOCK" || code === "EOPNOTSUPP")) code = "EINVAL";
      else if (errPort === -1) {
        if (code === "ENAMETOOLONG") code = "EINVAL";
        else if (code === "ENOENT") code = "EACCES";
      }
      const errno = process.binding("uv")[`UV_${code}`];
      if (errno !== undefined) {
        const { getSystemErrorMessage, getSystemErrorName } = require("node:util");
        const name = getSystemErrorName(errno);
        const details = errPort && errPort > 0 ? ` ${address}:${errPort}` : address ? ` ${address}` : "";
        const e: any = new Error(`listen ${name}: ${getSystemErrorMessage(errno)}${details}`);
        e.code = name;
        e.errno = errno;
        e.syscall = "listen";
        e.address = address;
        if (errPort) e.port = errPort;
        outErr = e;
      }
    }
    process.nextTick(() => server.emit("error", outErr));
  }

  return this;
};

Server.prototype[kRealListen] = function (tls, port, host, socketPath, reusePort, onListen) {
  {
    const ResponseClass = this[optionsSymbol].ServerResponse || ServerResponse;
    const RequestClass = this[optionsSymbol].IncomingMessage || IncomingMessage;
    const canUseInternalAssignSocket = ResponseClass?.prototype.assignSocket === ServerResponse.prototype.assignSocket;
    let isHTTPS = false;
    let server = this;

    if (tls) {
      this.serverName = tls.serverName || host || "localhost";
    }
    this[serverSymbol] = Bun.serve<any>({
      idleTimeout: 0, // nodejs dont have a idleTimeout by default
      tls,
      port,
      hostname: host,
      unix: socketPath,
      reusePort,
      // Bindings to be used for WS Server
      websocket: {
        open(ws) {
          ws.data.open(ws);
        },
        message(ws, message) {
          ws.data.message(ws, message);
        },
        close(ws, code, reason) {
          ws.data.close(ws, code, reason);
        },
        drain(ws) {
          ws.data.drain(ws);
        },
        ping(ws, data) {
          ws.data.ping(ws, data);
        },
        pong(ws, data) {
          ws.data.pong(ws, data);
        },
        __omitOOMCloseReason: true,
      },
      maxRequestBodySize: Number.MAX_SAFE_INTEGER,

      onNodeHTTPRequest(
        bunServer,
        url: string,
        method: string,
        headersObject: Record<string, string>,
        headersArray: string[],
        handle,
        hasBody: boolean,
        socketHandle,
        isSocketNew,
        socket,
        isAncientHTTP: boolean,
        connectHead?: Buffer,
      ) {
        const prevIsNextIncomingMessageHTTPS = getIsNextIncomingMessageHTTPS();
        setIsNextIncomingMessageHTTPS(isHTTPS);
        if (!socket && checkServerBlockList(server, socketHandle)) {
          setIsNextIncomingMessageHTTPS(prevIsNextIncomingMessageHTTPS);
          return;
        }
        if (!socket) {
          socket = createNodeHTTPServerSocket(server, socketHandle, !!tls);
        }
        socket[kHeadersStartTime] = 0;
        if (socket[kKeepAliveTimerArmed]) {
          socket[kKeepAliveTimerArmed] = false;
          socket.setTimeout(server.timeout);
        } else {
          socket._unrefTimer();
        }

        const highWaterMark = server[optionsSymbol]?.highWaterMark;
        const http_req =
          highWaterMark !== undefined
            ? new RequestClass(kHandle, url, method, headersObject, headersArray, handle, hasBody, socket, {
                highWaterMark,
              })
            : new RequestClass(kHandle, url, method, headersObject, headersArray, handle, hasBody, socket);
        if (!hasBody) {
          socket[kRequestStartTime] = 0;
        } else {
          if (!socket[kRequestStartTime]) {
            socket[kRequestStartTime] = Date.now();
          }
          const clearRequestTimer = () => {
            const activeReq = socket[kRequest];
            if (
              (!activeReq || activeReq === http_req || activeReq.complete || activeReq.destroyed) &&
              !socket[kPipelineQueue]?.some(e => e.http_req !== http_req && !e.http_req.complete && !e.http_req.destroyed)
            ) {
              socket[kRequestStartTime] = 0;
            }
          };
          http_req.once("end", () => {
            clearRequestTimer();
            if (
              !socket.destroyed &&
              socket.readable &&
              !http_req.upgrade &&
              !socket[kUpgraded] &&
              socket[kRequest] === http_req &&
              socket._readableState?.flowing === false
            ) {
              socket.resume();
            } else if (
              !socket.destroyed &&
              socket.readable &&
              socket[kUpgraded] &&
              socket[kPausedByReadStop] &&
              socket._readableState?.flowing === false
            ) {
              socket[kPausedByReadStop] = false;
              if (socket.listenerCount("data") > 0) {
                socket.resume();
              } else {
                socket._readableState.flowing = null;
              }
            }
          });
          http_req.once("close", clearRequestTimer);
        }
        if (isAncientHTTP) {
          http_req.httpVersion = "1.0";
        }
        if (method === "CONNECT") {
          // Handle CONNECT method for HTTP tunneling/proxy
          if (server.listenerCount("connect") > 0) {
            // For CONNECT, emit the event and let the handler respond
            // Don't assign the socket to a response for CONNECT
            // The handler should write the raw response
            socket[kUpgraded] = true;
            socket[kEnableStreaming](true);
            const promise = $newPromise();
            socket.once("close", () => $resolvePromiseWithFirstResolvingFunctionCallCheck(promise, undefined));
            // Pass the pipelined data (head buffer) if any was received with the CONNECT request
            const head = connectHead ? connectHead : kEmptyBuffer;
            http_req[noBodySymbol] = true;
            http_req.push(null);
            http_req.complete = true;
            socket[kRequestStartTime] = 0;
            if (socket.readableLength < socket.readableHighWaterMark) {
              socket[kHandle]?.resume?.();
            }
            server.emit("connect", http_req, socket, head);
            return promise;
          } else {
            // Node.js will close the socket and will NOT respond with 400 Bad Request
            socketHandle.close();
          }
          return;
        }
        const http_res = new ResponseClass(http_req, {
          [kHandle]: handle,
          [kRejectNonStandardBodyWrites]: server.rejectNonStandardBodyWrites,
          highWaterMark,
        });
        http_res._keepAliveTimeout = server.keepAliveTimeout;

        setIsNextIncomingMessageHTTPS(prevIsNextIncomingMessageHTTPS);

        return dispatchNodeHTTPRequest(
          server,
          socket,
          http_req,
          http_res,
          handle,
          isSocketNew,
          canUseInternalAssignSocket,
          connectHead,
        );
      },

      // Be very careful not to access (web) Request object
      // properties:
      // - request.url
      // - request.headers
      //
      // We want to avoid triggering the getter for these properties because
      // that will cause the data to be cloned twice, which costs memory & performance.
      // fetch(req, _server) {
      //   var pendingResponse;
      //   var pendingError;
      //   var reject = err => {
      //     if (pendingError) return;
      //     pendingError = err;
      //     if (rejectFunction) rejectFunction(err);
      //   };
      //   var reply = function (resp) {
      //     if (pendingResponse) return;
      //     pendingResponse = resp;
      //     if (resolveFunction) resolveFunction(resp);
      //   };
      //   const prevIsNextIncomingMessageHTTPS = isNextIncomingMessageHTTPS;
      //   isNextIncomingMessageHTTPS = isHTTPS;
      //   const http_req = new RequestClass(req, {
      //     [typeSymbol]: NodeHTTPIncomingRequestType.FetchRequest,
      //   });
      //   assignEventCallback(req, onRequestEvent.bind(http_req));
      //   isNextIncomingMessageHTTPS = prevIsNextIncomingMessageHTTPS;

      //   const upgrade = http_req.headers.upgrade;
      //   const http_res = new ResponseClass(http_req, { [kDeprecatedReplySymbol]: reply });
      //   http_req.socket[kInternalSocketData] = [server, http_res, req];
      //   server.emit("connection", http_req.socket);
      //   const rejectFn = err => reject(err);
      //   http_req.once("error", rejectFn);
      //   http_res.once("error", rejectFn);
      //   if (upgrade) {
      //     server.emit("upgrade", http_req, http_req.socket, kEmptyBuffer);
      //   } else {
      //     server.emit("request", http_req, http_res);
      //   }

      //   if (pendingError) {
      //     throw pendingError;
      //   }

      //   if (pendingResponse) {
      //     return pendingResponse;
      //   }

      //   var { promise, resolve: resolveFunction, reject: rejectFunction } = $newPromiseCapability(GlobalPromise);
      //   return promise;
      // },
    });

    const bunServer = this[serverSymbol];
    const closeGeneration = (this[kCloseGeneration] = (this[kCloseGeneration] || 0) + 1);
    const previousOwner = activeBunServerOwners.get(bunServer)?.deref();
    const shouldAttachCloseHandler = !activeBunServerOwners.has(bunServer);
    activeBunServerOwners.set(bunServer, new WeakRef(this));
    activeBunServerCloseFrames.set(bunServer, $getInternalField($asyncContext, 0));
    if (previousOwner && previousOwner !== this) {
      const prevConnections = previousOwner[kConnections];
      if (!prevConnections || prevConnections.size === 0) {
        const prevInterval = previousOwner[kConnectionsCheckingInterval];
        if (prevInterval) {
          clearInterval(prevInterval);
        }
      }
    }
    if (shouldAttachCloseHandler) {
      queueCloseNTServer(
        getBunServerAllClosedPromise(bunServer),
        $getInternalField($asyncContext, 0),
        onBunServerAllClosed.bind(null, bunServer),
      );
    }
    isHTTPS = this[serverSymbol].protocol === "https";
    // always set strict method validation to true for node.js compatibility unless insecureHTTPParser/insecure is set
    const isInsecureTE = Boolean(this.insecureHTTPParser || this.httpValidation === "insecure");
    const isLenientHeaders = isInsecureTE || this.httpValidation === "relaxed";
    const isAllowHalfOpen = Boolean(this.httpAllowHalfOpen);
    const extraFlags = (isLenientHeaders ? 1 : 0) | (isInsecureTE ? 2 : 0) | (isAllowHalfOpen ? 4 : 0);
    setServerCustomOptions(
      this[serverSymbol],
      this.requireHostHeader,
      !isInsecureTE,
      typeof this.maxHeaderSize !== "undefined"
        ? this.maxHeaderSize === Infinity
          ? Number.MAX_SAFE_INTEGER
          : this.maxHeaderSize
        : getMaxHTTPHeaderSize(),
      onServerClientError.bind(this),
      onServerConnection.bind(this, isHTTPS),
      onServerTlsClientError.bind(this),
      extraFlags,
    );
    const maxHeadersCount = normalizeMaxHeadersCount(this[kMaxHeadersCount]);
    if (maxHeadersCount > 0) {
      setServerMaxHeadersCount(this[serverSymbol], maxHeadersCount);
    }

    if (this?._unref) {
      this[serverSymbol]?.unref?.();
    }

    if (this[kDeferredTimeouts]) {
      for (const { msecs, callback } of this[kDeferredTimeouts]) {
        this.setTimeout(msecs, callback);
      }
      delete this[kDeferredTimeouts];
    }

    process.nextTick(emitListeningNextTick, this, this[serverSymbol]?.hostname, this[serverSymbol]?.port);
  }
};

const activeBunServerOwners = new WeakMap<object, WeakRef<Server>>();

function onBunServerClosed(owner: Server, bunServer: object, ownerCloseGen: number) {
  owner[kClosingServers]?.delete(bunServer);
  if (owner.listening || owner[serverSymbol]) {
    return;
  }
  const connections = owner[kConnections];
  if (connections && connections.size > 0) {
    let pending = 0;
    const onSocketClose = () => {
      if (--pending === 0) {
        emitCloseNTServer.$call(owner, ownerCloseGen);
      }
    };
    for (const socket of connections) {
      if (Boolean(socket?.[kIsNodeHTTPServerSocket]) && socket[kBunServer] === bunServer && !socket.destroyed) {
        pending++;
        const waiters = (socket[kOnInternalClose] ??= []);
        waiters.push(onSocketClose);
      }
    }
    if (pending > 0) return;
  }
  emitCloseNTServer.$call(owner, ownerCloseGen);
}

function checkConnections(this: Server) {
  const connections = this[kConnections];
  const server = this[serverSymbol];
  if (!server || server.listening === false || activeBunServerOwners.get(server)?.deref() !== this) {
    if (!connections || connections.size === 0) {
      const interval = this[kConnectionsCheckingInterval];
      if (interval) {
        clearInterval(interval);
      }
      return;
    }
  }
  if (!connections || connections.size === 0) return;

  const headersTimeout = this.headersTimeout;
  const requestTimeout = this.requestTimeout;
  if (!(headersTimeout > 0) && !(requestTimeout > 0)) return;

  const now = Date.now();
  for (const socket of connections) {
    if (socket.destroyed || socket[kHandle]?.upgraded) {
      connections.delete(socket);
      continue;
    }

    const headersStart = socket[kHeadersStartTime];
    const requestStart = socket[kRequestStartTime];
    const headersTimedOut = headersTimeout > 0 && headersStart > 0 && now - headersStart >= headersTimeout;
    const requestTimedOut = requestTimeout > 0 && requestStart > 0 && now - requestStart >= requestTimeout;

    if (headersTimedOut || requestTimedOut) {
      socket[kHeadersStartTime] = 0;
      socket[kRequestStartTime] = 0;

      const err = new Error("Request timeout");
      (err as any).code = "ERR_HTTP_REQUEST_TIMEOUT";

      if (this.listenerCount("clientError") > 0) {
        this.emit("clientError", err, socket);
      } else {
        const handle = socket[kHandle];
        if (handle && !handle.closed && !socket.destroyed) {
          if (socket.writable && !socket._httpMessage?.headersSent) {
            socket.end("HTTP/1.1 408 Request Timeout\r\nConnection: close\r\n\r\n");
            socket.destroySoon();
          } else {
            socket.destroy();
          }
        }
      }
    }
  }
}

Server.prototype.setTimeout = function (msecs = 0, callback) {
  msecs = getTimerDuration(msecs, "msecs");
  this.timeout = msecs;
  if (callback !== undefined) {
    validateFunction(callback, "callback");
    this.on("timeout", callback);
  }
  return this;
};

function onServerRequestEvent(this: NodeHTTPServerSocket, event: NodeHTTPResponseAbortEvent) {
  const socket: NodeHTTPServerSocket = this;
  switch (event) {
    case NodeHTTPResponseAbortEvent.abort: {
      if (!socket.destroyed) {
        socket.destroy();
      }
      break;
    }
    case NodeHTTPResponseAbortEvent.timeout: {
      socket.emit("timeout");
      break;
    }
  }
}
// uWS::HttpParserError
enum HttpParserError {
  HTTP_PARSER_ERROR_NONE = 0,
  HTTP_PARSER_ERROR_INVALID_CHUNKED_ENCODING = 1,
  HTTP_PARSER_ERROR_INVALID_CONTENT_LENGTH = 2,
  HTTP_PARSER_ERROR_INVALID_TRANSFER_ENCODING = 3,
  HTTP_PARSER_ERROR_MISSING_HOST_HEADER = 4,
  HTTP_PARSER_ERROR_INVALID_REQUEST = 5,
  HTTP_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE = 6,
  HTTP_PARSER_ERROR_INVALID_HTTP_VERSION = 7,
  HTTP_PARSER_ERROR_INVALID_EOF = 8,
  HTTP_PARSER_ERROR_INVALID_METHOD = 9,
  HTTP_PARSER_ERROR_INVALID_HEADER_TOKEN = 10,
  HTTP_PARSER_ERROR_TRAILER_CONTENT_LENGTH = 11,
  HTTP_PARSER_ERROR_INVALID_URL = 12,
  HTTP_PARSER_ERROR_STRICT = 13,
  HTTP_PARSER_ERROR_LF_EXPECTED = 14,
  HTTP_PARSER_ERROR_EMPTY_CONTENT_LENGTH = 15,
  HTTP_PARSER_ERROR_CONTENT_LENGTH_INVALID_CHAR = 16,
  HTTP_PARSER_ERROR_CONTENT_LENGTH_OVERFLOW = 17,
  HTTP_PARSER_ERROR_DUPLICATE_CONTENT_LENGTH = 18,
}
function checkServerBlockList(server: Server, socketHandle): boolean {
  if (!server.blockList) return false;
  const addr = socketHandle.remoteAddress;
  if (addr && addr.address && addr.family) {
    const family = addr.family === "IPv4" ? "ipv4" : addr.family === "IPv6" ? "ipv6" : undefined;
    if (family) {
      let blocked = false;
      try {
        blocked = server.blockList.check(addr.address, family);
      } catch (err) {
        socketHandle.close();
        throw err;
      }
      if (blocked) {
        socketHandle.close();
        return true;
      }
    }
  }
  return false;
}
function onServerConnection(this: Server, isHTTPS: boolean, socketHandle, isPreHandshake?: boolean) {
  if (socketHandle.duplex) return;
  if (checkServerBlockList(this, socketHandle)) return;
  if (isPreHandshake) return;
  const socket = createNodeHTTPServerSocket(this, socketHandle, isHTTPS || !!this[tlsSymbol]);
  this.emit("connection", socket);
  if (isHTTPS) {
    this.emit("secureConnection", socket);
  }
}
function onServerClientError(ssl: boolean, socket: unknown, errorCode: number, rawPacket: ArrayBuffer) {
  const self = this as Server;
  let err;
  switch (errorCode) {
    case HttpParserError.HTTP_PARSER_ERROR_INVALID_CONTENT_LENGTH:
      err = $HPE_INVALID_CONTENT_LENGTH("Parse Error");
      break;
    case HttpParserError.HTTP_PARSER_ERROR_EMPTY_CONTENT_LENGTH:
      err = $HPE_INVALID_CONTENT_LENGTH("Parse Error: Empty Content-Length");
      err.reason = "Empty Content-Length";
      break;
    case HttpParserError.HTTP_PARSER_ERROR_CONTENT_LENGTH_INVALID_CHAR:
      err = $HPE_INVALID_CONTENT_LENGTH("Parse Error: Invalid character in Content-Length");
      err.reason = "Invalid character in Content-Length";
      break;
    case HttpParserError.HTTP_PARSER_ERROR_CONTENT_LENGTH_OVERFLOW:
      err = $HPE_INVALID_CONTENT_LENGTH("Parse Error: Content-Length overflow");
      err.reason = "Content-Length overflow";
      break;
    case HttpParserError.HTTP_PARSER_ERROR_DUPLICATE_CONTENT_LENGTH:
      err = $HPE_UNEXPECTED_CONTENT_LENGTH("Parse Error: Duplicate Content-Length");
      err.reason = "Duplicate Content-Length";
      break;
    case HttpParserError.HTTP_PARSER_ERROR_TRAILER_CONTENT_LENGTH:
      err = $HPE_INVALID_CONTENT_LENGTH("Parse Error");
      break;
    case HttpParserError.HTTP_PARSER_ERROR_STRICT:
      err = new Error("Parse Error: Strict mode");
      err.code = "HPE_STRICT";
      break;
    case HttpParserError.HTTP_PARSER_ERROR_LF_EXPECTED:
      err = new Error("Parse Error: Missing expected LF after header value");
      err.code = "HPE_LF_EXPECTED";
      break;
    case HttpParserError.HTTP_PARSER_ERROR_INVALID_TRANSFER_ENCODING:
      err = $HPE_INVALID_TRANSFER_ENCODING("Parse Error");
      break;
    case HttpParserError.HTTP_PARSER_ERROR_INVALID_EOF:
      err = $HPE_INVALID_EOF_STATE("Parse Error");
      break;
    case HttpParserError.HTTP_PARSER_ERROR_INVALID_METHOD:
      err = $HPE_INVALID_METHOD("Parse Error: Invalid method encountered");
      err.bytesParsed = 1; // always 1 for now because is the first byte of the request line
      break;
    case HttpParserError.HTTP_PARSER_ERROR_INVALID_HEADER_TOKEN:
      err = $HPE_INVALID_HEADER_TOKEN("Parse Error: Invalid header token encountered");
      break;
    case HttpParserError.HTTP_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE:
      err = $HPE_HEADER_OVERFLOW("Parse Error: Header overflow");
      err.bytesParsed = rawPacket.byteLength;
      break;
    case HttpParserError.HTTP_PARSER_ERROR_INVALID_URL:
      err = $HPE_INVALID_URL("Parse Error: Invalid URL");
      break;
    default:
      err = $HPE_INTERNAL("Parse Error");
      break;
  }
  err.rawPacket = rawPacket;
  let nodeSocket = (socket as any)?.duplex;
  if (!nodeSocket) {
    nodeSocket = createNodeHTTPServerSocket(self, socket, ssl);
    self.emit("connection", nodeSocket);
  }
  const handled = self.emit("clientError", err, nodeSocket);
  if (!handled && !nodeSocket.destroyed && !nodeSocket.writableEnded) {
    const res = nodeSocket._httpMessage;
    const resHandle = res?.[kHandle];
    if (resHandle && !resHandle.aborted && (!resHandle.finished || resHandle.bufferedAmount > 0)) {
      const msg =
        errorCode === HttpParserError.HTTP_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE
          ? "HTTP/1.1 431 Request Header Fields Too Large\r\nConnection: close\r\n\r\n"
          : "HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n";
      nodeSocket.end(msg);
    }
  }
  if (nodeSocket.listenerCount("error") > 0) {
    nodeSocket.emit("error", err);
  }
}
function onServerTlsClientError(this: Server, socketHandle: any, code: string, message: string) {
  const err = new Error(message) as any;
  err.code = code;
  const nodeSocket = socketHandle.duplex ?? createNodeHTTPServerSocket(this, socketHandle, true);
  this.emit("tlsClientError", err, nodeSocket);
}

const kBytesWritten = Symbol("kBytesWritten");
const kEnableStreaming = Symbol("kEnableStreaming");
const kDestroySoon = Symbol("kDestroySoon");
const kHeadersAutoFlush = Symbol("kHeadersAutoFlush");
const kBunServer = Symbol("kBunServer");
const kOnInternalClose = Symbol("kOnInternalClose");
const kPendingCallback = Symbol("kPendingCallback");
const kCloseHandled = Symbol("kCloseHandled");
const kClosingHandle = Symbol("kClosingHandle");
const kNotifyInternalClose = Symbol("kNotifyInternalClose");
const kCloseHandle = Symbol("kCloseHandle");
const kOnClose = Symbol("kOnClose");
const kOnCloseForDestroy = Symbol("kOnCloseForDestroy");
let inServerResponseDestroy = false;
const NodeHTTPServerSocket = class Socket extends Duplex {
  bytesRead = 0;
  connecting = false;
  timeout = 0;
  [kBytesWritten] = 0;
  [kHandle];
  [kBunServer];
  [kOnInternalClose] = null;
  server: Server;
  _httpMessage;
  _secureEstablished = false;
  [kParser] = null;
  [kTimeout] = null;
  [kHeadersStartTime] = 0;
  [kRequestStartTime] = 0;
  [kKeepAliveTimerArmed] = false;
  [kPendingCallback] = null;
  [kCloseHandled] = false;
  [kClosingHandle];

  get _handle() {
    const socket = this;
    if (!socket[kHandle]) return null;
    return {
      get writeQueueSize() {
        return socket._httpMessage?.[kHandle]?.bufferedAmount ?? socket[kHandle]?.response?.bufferedAmount ?? 0;
      },
    };
  }

  get parser() {
    return (this[kParser] ??= { incoming: this[kRequest] ?? null });
  }
  set parser(value) {
    this[kParser] = value;
  }
  constructor(server: Server, handle, encrypted) {
    super();
    this.server = server;
    this[kBunServer] = server?.[serverSymbol];
    this[kHandle] = handle;
    this._secureEstablished = !!handle?.secureEstablished;
    handle.onclose = this[kOnClose].bind(this);
    handle.onactivity = () => {
      this._unrefTimer();
    };
    handle.onheadersstart = this.#onHeadersStart.bind(this);
    handle.onend = () => {
      if (!this.readableEnded && !this.destroyed) {
        this.push(null);
        this.read(0);
      }
      if (!this.server?.httpAllowHalfOpen && !this.destroyed && !this.writableEnded) {
        this.end();
      }
    };
    handle.duplex = this;

    this.encrypted = encrypted;
    this.on("timeout", onNodeHTTPServerSocketTimeout);

    const now = Date.now();
    this[kHeadersStartTime] = now;
    this[kRequestStartTime] = now;
    server?.[kConnections]?.add(this);
    if (server?.timeout) {
      this.setTimeout(server.timeout);
    }
  }

  get bytesWritten() {
    const handle = this[kHandle];
    if (!handle) return this[kBytesWritten] ?? 0;
    if (this[kUpgraded] || handle.upgraded) {
      return (handle.bytesWritten ?? 0) + (handle.response?.getBytesWritten?.() ?? 0);
    }
    return handle.response?.getBytesWritten?.() ?? handle.bytesWritten ?? this[kBytesWritten] ?? 0;
  }
  set bytesWritten(value) {
    this[kBytesWritten] = value;
  }

  [kEnableStreaming](enable: boolean) {
    const handle = this[kHandle];
    if (handle) {
      if (enable) {
        handle.ondata = this.#onData.bind(this);
        handle.ondrain = this.#onDrain.bind(this);
      } else {
        handle.ondata = undefined;
        handle.ondrain = undefined;
      }
    }
  }
  #onDrain() {
    const handle = this[kHandle];
    this[kBytesWritten] = handle
      ? this[kUpgraded] || handle.upgraded
        ? (handle.bytesWritten ?? 0) + (handle.response?.getBytesWritten?.() ?? 0)
        : (handle.response?.getBytesWritten?.() ?? handle.bytesWritten ?? 0)
      : 0;
    const callback = this[kPendingCallback];
    if (callback) {
      this[kPendingCallback] = null;
      (callback as Function)();
    } else if (!this.destroyed && this._writableState?.needDrain) {
      this._writableState.needDrain = false;
      this.emit("drain");
    }
  }
  #onData(chunk, last) {
    this._unrefTimer();
    if (chunk) {
      if (!this.push(chunk)) {
        this[kHandle]?.pause?.();
      }
    }
    if (last) {
      const handle = this[kHandle];
      if (handle) {
        handle.ondata = undefined;
      }

      this.push(null);
      this.read(0);
      if (this.writableFinished && !this.destroyed && !this._httpMessage?.[kPendingEndFinish] && !(this._httpMessage?.[kHandle]?.bufferedAmount > 0)) {
        process.nextTick(() => {
          if (this.writableFinished && !this.destroyed && !this._httpMessage?.[kPendingEndFinish] && !(this._httpMessage?.[kHandle]?.bufferedAmount > 0) && this[kHandle] && !this[kHandle].closed) {
            this.destroy();
          }
        });
      }
    }
  }
  [kCloseHandle](handle, callback, err = undefined) {
    this[kHandle] = undefined;
    this[kClosingHandle] = handle;
    handle.onclose = this[kOnCloseForDestroy].bind(this, callback, err, handle);
    handle.close();
  }
  #onHeadersStart() {
    this[kHeadersStartTime] ||= Date.now();
  }

  [kOnClose](closeReason = 0) {
    if (closeReason === 4) {
      if (this[kCloseHandled]) return;
      const pending = this[kPendingCallback];
      if (!pending) return;
      this[kCloseHandled] = true;
      this[kPendingCallback] = null;
      clearTimeout(this[kTimeout]);
      this[kTimeout] = null;
      this.server?.[kConnections]?.delete(this);
      this[kHandle] = null;
      this[kBunServer] = undefined;
      this[kNotifyInternalClose]();
      const err = new ErrnoException(UV_ECANCELED, "write");
      (pending as Function)(err);
      if (!this.destroyed) {
        this.destroy(err);
      }
      return;
    }
    if (this[kCloseHandled]) return;
    this[kCloseHandled] = true;
    const pending = this[kPendingCallback];
    this[kPendingCallback] = null;
    clearTimeout(this[kTimeout]);
    this[kTimeout] = null;
    this.server?.[kConnections]?.delete(this);
    this[kHandle] = null;
    this[kBunServer] = undefined;
    this[kNotifyInternalClose]();
    if (pending) {
      (pending as Function)(closeReason === 3 && !this[kUpgraded] ? new ConnResetException("read ECONNRESET") : undefined);
    }

    const message = this._httpMessage;
    const req = message?.req;

    message?.[kHandle]?.setClosed?.();
    if (message && !message._closed && !message[kPendingEndFinish]) {
      this.prependOnceListener("close", emitCloseNT.bind(undefined, message));
    }

    if (closeReason === 1 || closeReason === 2) {
      if (!this.readableEnded && !this.destroyed) {
        this.push(null);
        this.read(0);
      }
      if (closeReason === 2) {
        this.server?.emit("clientError", $HPE_INVALID_EOF_STATE("Parse Error"), this);
      }
    } else if (closeReason === 3) {
      if (this[kUpgraded]) {
        if (!this.readableEnded && !this.destroyed) {
          this.push(null);
          this.read(0);
        }
      } else {
        const socketErr = new ConnResetException("read ECONNRESET");
        socketErr.syscall = "read";
        if (!this.destroyed) {
          this.listenerCount("error") > 0 ? this.destroy(socketErr) : this.destroy();
        }
        this.server?.emit("clientError", socketErr, this);
      }
    }

    if (this[kDestroySoon]) {
      if (!this.readableEnded) {
        this.push(null);
        this.read(0);
      }
    }
    const reqIncomplete = req && !req.complete && !req[eofInProgress];
    const resIncomplete = !req?.upgrade && !message?.writableFinished && !message?.[kPendingEndFinish];
    const shouldSkipAbortForPendingEOF = () =>
      Boolean(
        req &&
          req[eofInProgress] &&
          !req[noBodySymbol] &&
          (req._readableState?.flowing === true || Boolean(message?.destroyed)),
      );
    const shouldAbortReq =
      req && !req.destroyed && !shouldSkipAbortForPendingEOF() && (reqIncomplete || resIncomplete) && !req[kHandle]?.upgraded;
    if (shouldAbortReq) {
      // At this point the socket is already destroyed; let's avoid UAF
      req[kHandle] = undefined;
      const destroyReq = () => {
        if (req.destroyed || shouldSkipAbortForPendingEOF()) return;
        if (req.listenerCount("error") > 0) {
          req.destroy(new ConnResetException("aborted"));
        } else {
          req.destroy();
        }
      };
      if (inServerResponseDestroy) {
        process.nextTick(destroyReq);
      } else {
        destroyReq();
      }
    }

    if (!this.destroyed) {
      if (
        (inServerResponseDestroy && req && !req.destroyed && (req._readableState?.resumeScheduled || req[eofInProgress])) ||
        (req?.destroyed && !req.closed)
      ) {
        const destroyAfterReq = () => {
          if (this.destroyed) return;
          if (
            req &&
            !req.closed &&
            (req._readableState?.resumeScheduled ||
              (req[eofInProgress] && req._readableState?.flowing === true))
          ) {
            process.nextTick(destroyAfterReq);
            return;
          }
          this.destroy();
        };
        process.nextTick(destroyAfterReq);
      } else {
        this.destroy();
      }
    }

    const wasSocketUpgraded = Boolean(this[kUpgraded] || this[kHandle]?.upgraded);
    const queue = this[kPipelineQueue];
    if (queue) {
      this[kPipelineQueue] = undefined;
      const err = $ERR_STREAM_DESTROYED("write");
      for (let i = 0; i < queue.length; i++) {
        const entry = queue[i];
        const { http_req, http_res } = entry;
        entry.handle?.setClosed?.();
        http_res[kHandle]?.setClosed?.();
        http_res[kQueued] = false;
        if (http_req && !http_req.destroyed && !wasSocketUpgraded) {
          const reqIncomplete = !http_req.complete;
          http_req[kHandle] = undefined;
          if (reqIncomplete && http_req.listenerCount("error") > 0) {
            http_req.destroy(new ConnResetException("aborted"));
          } else {
            http_req.destroy();
          }
        }
        const pending = http_res[kPipelinePending];
        if (pending) {
          http_res[kPipelinePending] = undefined;
          for (let j = 0; j < pending.length; j++) {
            const cb = pending[j].callback;
            if ($isCallable(cb)) {
              cb(err);
            }
          }
        }
        emitCloseNT(http_res);
      }
    }
  }
  [kOnCloseForDestroy](closeCallback, err, handle) {
    this[kClosingHandle] = undefined;
    this[kBunServer] = undefined;
    this[kOnClose](0);
    if ($isCallable(closeCallback)) {
      if (err && this.listenerCount("error") === 0) {
        if (this.server?.listenerCount("clientError") > 0) {
          this.server.emit("clientError", err, this);
        }
        closeCallback();
      } else {
        closeCallback(err);
      }
    }
  }

  _onTimeout() {
    const handle = this[kHandle];
    const response = handle?.response;
    // If there is a response, and it has pending data,
    // we suppress the timeout because a write is in progress.
    if (response && (response.bufferedAmount > 0 || this._httpMessage?.writableLength > 0)) {
      this._unrefTimer();
      return;
    }
    this.emit("timeout");
  }
  _unrefTimer() {
    if (this[kTimeout]) {
      this[kTimeout].refresh();
    }
  }

  address() {
    return this[kHandle]?.remoteAddress || null;
  }

  get bufferSize() {
    return this.writableLength;
  }

  connect(_port, _host, _connectListener) {
    return this;
  }

  [kNotifyInternalClose]() {
    const waiters = this[kOnInternalClose];
    if (!waiters) return;
    this[kOnInternalClose] = null;
    for (let i = 0; i < waiters.length; i++) {
      waiters[i]();
    }
  }

  _destroy(err, callback) {
    clearTimeout(this[kTimeout]);
    this[kTimeout] = null;
    this.server?.[kConnections]?.delete(this);
    this[kNotifyInternalClose]();
    const handle = this[kHandle];
    if (!handle) {
      if ($isCallable(callback)) {
        if (err && this.listenerCount("error") === 0) {
          if (this.server?.listenerCount("clientError") > 0) {
            this.server.emit("clientError", err, this);
          }
          callback();
        } else {
          callback(err);
        }
      }
      return;
    }
    handle.ondata = undefined;
    if (handle.closed) {
      const onclose = handle.onclose;
      handle.onclose = undefined;
      if ($isCallable(onclose)) {
        onclose.$call(handle);
      }
      if ($isCallable(callback)) {
        if (err && this.listenerCount("error") === 0) {
          if (this.server?.listenerCount("clientError") > 0) {
            this.server.emit("clientError", err, this);
          }
          callback();
        } else {
          callback(err);
        }
      }
      return;
    }

    this[kCloseHandle](handle, callback, err);
  }

  destroySoon() {
    if (this[kDestroySoon]) return;
    this[kDestroySoon] = true;
    if (this.writable) {
      this.end();
    }
    const destroyAfterRead = () => {
      if (!this.destroyed) {
        this.destroy();
      }
    };
    if (this.writableFinished) {
      setImmediate(destroyAfterRead);
    } else {
      this.once("finish", () => setImmediate(destroyAfterRead));
    }
  }

  #waitForResponseDrain(resHandle, done) {
    const currentHandle = this[kHandle];
    if (
      this.destroyed ||
      !currentHandle ||
      currentHandle.closed ||
      resHandle.aborted ||
      resHandle.bufferedAmount === 0
    ) {
      done();
      return;
    }
    const prevOnWritable = resHandle.onwritable;
    resHandle.onwritable = offset => {
      resHandle.onwritable = prevOnWritable;
      if ($isCallable(prevOnWritable)) {
        prevOnWritable(offset);
      }
      this.#waitForResponseDrain(resHandle, done);
    };
  }

  _final(callback) {
    const handle = this[kHandle];
    if (!handle) {
      callback();
      return;
    }

    const finishEnd = () => {
      const currentHandle = this[kHandle];
      if (!currentHandle || this.destroyed || currentHandle.closed) {
        callback();
        return;
      }
      currentHandle.end();
      callback();
      const req = this._httpMessage?.req ?? this[kRequest];
      if (
        req &&
        !req.complete &&
        (req.upgrade ||
          req.destroyed ||
          ((!req._consuming || req._readableState?.flowing === false) &&
            (req._readableState?.flowing === null || req._readableState?.flowing === false) &&
            req.readableLength >= req.readableHighWaterMark))
      ) {
        if (req.upgrade) {
          const reqHandle = req[kHandle];
          if (reqHandle) {
            reqHandle.ondata = undefined;
            reqHandle.dumpRequestBody?.();
          }
          req.push(null);
          req.complete = true;
        } else if (req.destroyed && currentHandle.response && !currentHandle.response.ondata) {
          currentHandle.response.ondata = () => {
            this._unrefTimer();
          };
        }
        currentHandle.resume?.();
      }
      if (this.readableEnded && !this.destroyed) {
        process.nextTick(() => {
          if (this.readableEnded && !this.destroyed && this[kHandle] && !this[kHandle].closed) {
            this.destroy();
          }
        });
      }
    };

    const res = this._httpMessage;
    const resHandle = res?.[kHandle];
    if (resHandle && !resHandle.aborted && (!resHandle.finished || resHandle.bufferedAmount > 0)) {
      if (res[kHeadersAutoFlush]) {
        res[kHeadersAutoFlush] = false;
        setImmediate(() => this.#waitForResponseDrain(resHandle, finishEnd));
        return;
      }
      resHandle.uncork?.();
      if (resHandle.bufferedAmount > 0) {
        this.#waitForResponseDrain(resHandle, finishEnd);
        return;
      }
    }

    finishEnd();
  }

  get localAddress() {
    return this[kHandle]?.localAddress?.address;
  }

  get localFamily() {
    return this[kHandle]?.localAddress?.family;
  }

  get localPort() {
    return this[kHandle]?.localAddress?.port;
  }

  get pending() {
    return this.connecting;
  }

  #resumeSocket() {
    const handle = this[kHandle];
    const response = handle?.response;
    const req = this[kRequest];
    if (response && !handle?.ondata) {
      if (this[kPausedAfterListener]) {
        this[kPausedAfterListener] = false;
        response.resumeReads?.();
      }
      if (req?.upgrade && !req.complete && !req[eofInProgress]) {
        return;
      }
      const resumed = response.resume();
      if (this[kPipelineQueue]?.length > 0 && (!req || req.complete || req[eofInProgress])) {
        const queued = this[kPipelineQueue].find(e => e.http_req && !e.http_req.complete && !e.http_req.destroyed);
        if (queued?.handle) {
          queued.handle.resume?.();
        }
      }
      if (resumed && resumed !== true) {
        const bodyReadState = handle.hasBody;

        const message = this._httpMessage;
        const req = message?.req;

        if ((bodyReadState & NodeHTTPBodyReadState.done) !== 0) {
          emitServerSocketEOFNT(this, req);
        }
        if (req) {
          req.push(resumed);
        } else {
          this.push(resumed);
        }
      }
    } else {
      handle?.resume?.();
      const req = this._httpMessage?.req ?? this[kRequest];
      if (req && req.upgrade && req._readableState?.flowing === null) {
        req.resume();
      }
    }
  }

  _read(_size) {
    // https://github.com/nodejs/node/blob/13e3aef053776be9be262f210dc438ecec4a3c8d/lib/net.js#L725-L737
    this.#resumeSocket();
  }

  get readyState() {
    if (this.connecting) return "opening";
    if (this.readable) {
      return this.writable ? "open" : "readOnly";
    } else {
      return this.writable ? "writeOnly" : "closed";
    }
  }

  ref() {
    return this;
  }

  get remoteAddress() {
    return this.address()?.address;
  }

  set remoteAddress(val) {
    // initialize the object so that other properties wouldn't be lost
    this.address().address = val;
  }

  get remotePort() {
    return this.address()?.port;
  }

  set remotePort(val) {
    // initialize the object so that other properties wouldn't be lost
    this.address().port = val;
  }

  get remoteFamily() {
    return this.address()?.family;
  }

  set remoteFamily(val) {
    // initialize the object so that other properties wouldn't be lost
    this.address().family = val;
  }

  resetAndDestroy() {
    if (this[kHandle]) {
      this.destroy();
    } else {
      this.destroy($ERR_SOCKET_CLOSED());
    }
    return this;
  }

  setKeepAlive(_enable = false, _initialDelay = 0) {
    return this;
  }

  setNoDelay(_noDelay = true) {
    return this;
  }

  setTimeout(msecs, callback) {
    if (this.destroyed) return this;

    msecs = getTimerDuration(msecs, "msecs");
    this.timeout = msecs;
    this[kKeepAliveTimerArmed] = false;

    clearTimeout(this[kTimeout]);
    this[kTimeout] = null;

    if (msecs === 0) {
      if (callback !== undefined) {
        validateFunction(callback, "callback");
        this.removeListener("timeout", callback);
      }
    } else {
      this[kTimeout] = setRealTimeout(this._onTimeout.bind(this), msecs).unref();
      if (callback !== undefined) {
        validateFunction(callback, "callback");
        this.once("timeout", callback);
      }
    }
    return this;
  }

  setEncoding(_encoding) {
    const err = new Error("Changing the socket encoding is not allowed per RFC7230 Section 3.");
    err.code = "ERR_HTTP_SOCKET_ENCODING";
    throw err;
  }

  unref() {
    return this;
  }

  _writev(data, callback) {
    let only;
    let count = 0;
    for (let i = 0; i < data.length; i++) {
      if (data[i].chunk.length !== 0 && ++count === 1) only = data[i];
    }
    if (count === 1 && typeof only.chunk === "string") {
      return this._write(only.chunk, only.encoding, callback);
    }
    for (let i = 0; i < data.length; i++) {
      const { chunk, encoding } = data[i];
      data[i] = typeof chunk === "string" ? Buffer.from(chunk, encoding) : chunk;
    }
    return this._write(Buffer.concat(data), "buffer", callback);
  }

  _write(_chunk, _encoding, _callback) {
    this._unrefTimer();
    const doWrite = () => {
      const handle = this[kHandle];
      if (!handle) {
        _callback($ERR_SOCKET_CLOSED());
        return;
      }
      if (this.destroyed || handle.closed) {
        _callback();
        return;
      }
      // only enable writting if we can drain
      let err;
      try {
        handle.ondrain ??= this.#onDrain.bind(this);
        if (!handle.write(_chunk, _encoding)) {
          this[kPendingCallback] = _callback;
          return;
        }
      } catch (e) {
        err = e;
      }
      if (err) _callback(err);
      else _callback();
    };
    const res = this._httpMessage;
    const resHandle = res?.[kHandle];
    if (resHandle && !resHandle.aborted && (!resHandle.finished || resHandle.bufferedAmount > 0)) {
      if (res[kHeadersAutoFlush]) {
        res[kHeadersAutoFlush] = false;
        setImmediate(() => this.#waitForResponseDrain(resHandle, doWrite));
        return;
      }
      resHandle.uncork?.();
      if (resHandle.bufferedAmount > 0) {
        this.#waitForResponseDrain(resHandle, doWrite);
        return;
      }
    }
    doWrite();
  }

  pause() {
    this[kPausedByReadStop] = false;
    const handle = this[kHandle];
    const response = handle?.response;
    if (response && !handle?.ondata) {
      if (!response.pause()) {
        const queued = this[kPipelineQueue]?.find(e => e.http_req && !e.http_req.complete && !e.http_req.destroyed);
        if (queued?.handle) {
          queued.handle.pause();
        } else if (!this[kInRequestListener] && !this[kInReadStop] && !this[kUpgraded]) {
          this[kPausedAfterListener] = true;
          response.pauseReads?.();
        }
      }
    } else if (handle?.ondata || (this[kUpgraded] && !this._readableState?.flowing)) {
      if (this.readableLength >= this.readableHighWaterMark) {
        handle?.pause?.();
      }
    }

    return super.pause();
  }

  resume() {
    this[kPausedByReadStop] = false;
    const handle = this[kHandle];
    if (!handle?.ondata && handle?.response) {
      this.#resumeSocket();
    }
    return super.resume();
  }

  get [kInternalSocketData]() {
    return this[kHandle]?.response;
  }

  get servername() {
    if (!this.encrypted) return undefined;
    return this[kHandle]?.servername;
  }

  isSessionReused() {
    if (!this.encrypted) return false;
    return this[kHandle]?.isSessionReused?.() ?? false;
  }

  get authorized() {
    if (!this.encrypted) return false;
    return this[kHandle]?.authorized ?? false;
  }

  get authorizationError() {
    if (!this.encrypted) return null;
    return this[kHandle]?.authorizationError ?? null;
  }

  getCipher() {
    if (!this.encrypted) return undefined;
    return this[kHandle]?.getCipher?.();
  }

  getProtocol() {
    if (!this.encrypted) return null;
    return this[kHandle]?.getProtocol?.() ?? null;
  }

  getPeerCertificate(detailed?: boolean) {
    if (!this.encrypted) return undefined;
    const handle = this[kHandle];
    if (!handle) return null;
    const cert = arguments.length < 1 ? handle.getPeerCertificate?.() : handle.getPeerCertificate?.(detailed);
    return cert ?? {};
  }
} as unknown as typeof import("node:net").Socket;

function isChunkedResponse(response, statusCode) {
  if (
    statusCode === 204 ||
    statusCode === 304 ||
    (statusCode >= 100 && statusCode <= 199) ||
    response.req?.method === "HEAD"
  ) {
    return false;
  }
  if (response.hasHeader("content-length")) {
    return false;
  }
  const te = response.getHeader("transfer-encoding");
  if (te !== undefined) {
    return /(?:^|,)\s*chunked\s*$/i.test($isArray(te) ? te.join(",") : String(te));
  }
  return Boolean(response.useChunkedEncodingByDefault || response.chunkedEncoding === true);
}

function _writeHead(statusCode, reason, obj, response) {
  const originalStatusCode = statusCode;
  let hasContentLength = response.hasHeader("content-length");
  const hadTrailer = Boolean(response._trailer || response.hasHeader("trailer"));
  statusCode |= 0;
  if (statusCode < 100 || statusCode > 999) {
    throw $ERR_HTTP_INVALID_STATUS_CODE(format("%s", originalStatusCode));
  }

  if (typeof reason === "string") {
    // writeHead(statusCode, reasonPhrase[, headers])
    response.statusMessage = reason;
  } else {
    // writeHead(statusCode[, headers])
    if (!response.statusMessage) response.statusMessage = STATUS_CODES[statusCode] || "unknown";
    obj ??= reason;
  }
  if (checkInvalidHeaderChar(response.statusMessage)) throw $ERR_INVALID_CHAR("statusMessage");

  response.statusCode = statusCode;

  {
    // Slow-case: when progressive API and header fields are passed.
    let k;

    if ($isArray(obj)) {
      const length = obj.length;
      // Append all the headers provided in the array:
      if (length && $isArray(obj[0])) {
        for (let i = 0; i < length; i++) {
          const k = obj[i];
          if (k) response.appendHeader(k[0], k[1]);
        }
      } else {
        if (length % 2 !== 0) {
          throw $ERR_INVALID_ARG_VALUE("headers", obj);
        }
        // Headers in obj should override previous headers but still
        // allow explicit duplicates. To do so, we first remove any
        // existing conflicts, then use appendHeader.

        for (let n = 0; n < length; n += 2) {
          k = obj[n + 0];
          response.removeHeader(k);
        }

        for (let n = 0; n < length; n += 2) {
          k = obj[n];
          if (k) response.appendHeader(k, obj[n + 1]);
        }
      }
    } else if (obj) {
      const keys = Object.keys(obj);
      const length = keys.length;
      // Retain for(;;) loop for performance reasons
      // Refs: https://github.com/nodejs/node/pull/30958
      for (let i = 0; i < length; i++) {
        k = keys[i];
        if (k) response.setHeader(k, obj[k]);
      }
    }
    if (!isChunkedResponse(response, statusCode)) {
      if (response._trailer) {
        response._trailer = "";
      }
      if (response.hasHeader("trailer")) {
        response.removeHeader("trailer");
        throw $ERR_HTTP_TRAILER_INVALID("Trailers are invalid with this transfer encoding");
      }
    }
  }

  if (response.req?.method !== "HEAD") {
    updateHasBody(response, statusCode);
  }
  applyKeepAliveHeader(response, statusCode);
}

function applyKeepAliveHeader(response, statusCode) {
  const hasContentLength = response.hasHeader("content-length");
  const te = response.getHeader("transfer-encoding");
  const hasNonChunkedTE =
    !hasContentLength &&
    te !== undefined &&
    !/(?:^|,)\s*chunked\s*$/i.test($isArray(te) ? te.join(",") : String(te));
  const shouldSendKeepAlive =
    response.shouldKeepAlive && !hasNonChunkedTE && (hasContentLength || response.useChunkedEncodingByDefault);
  if (
    statusCode !== 101 &&
    !response._removedConnection &&
    !response.hasHeader("connection") &&
    shouldSendKeepAlive &&
    !response.hasHeader("keep-alive") &&
    response._keepAliveTimeout
  ) {
    const timeoutSecs = Math.floor(response._keepAliveTimeout / 1000);
    response._autoKeepAlive = true;
    OutgoingMessagePrototype.setHeader.$call(response, "Connection", "keep-alive");
    OutgoingMessagePrototype.setHeader.$call(response, "Keep-Alive", `timeout=${timeoutSecs}`);
  } else if (statusCode !== 101 && !shouldSendKeepAlive) {
    response[kHandle]?.setCloseDelimited?.(
      hasNonChunkedTE ||
        (!response.useChunkedEncodingByDefault && !hasContentLength && !response.hasHeader("transfer-encoding")),
      true,
      Boolean(response._removedConnection || response.hasHeader("connection")),
    );
  }
}

function materializeDeferredHeaders(response) {
  const rawNames = response[rawHeaderNamesSymbol];
  if (rawNames) {
    for (const k in rawNames) {
      rawNames[k] = `${rawNames[k]}`;
    }
  }
  const deferred = response[kDeferredHeaders];
  if (!deferred) return;
  response[kDeferredHeaders] = undefined;
  response[kHandle]?.setDeferredHeaders?.(deferred);
  const headers = (response[headersSymbol] ??= new Headers());
  for (const lower in deferred) {
    const entry = deferred[lower];
    const val = entry.value;
    if (lower === "cookie" && $isArray(val)) {
      setHeader(headers, entry.name, `${val.join("; ")}`);
    } else if ($isArray(val) && val.length === 0) {
      continue;
    } else {
      setHeader(headers, entry.name, val);
    }
  }
}

Object.defineProperty(NodeHTTPServerSocket, "name", { value: "Socket" });
Object.setPrototypeOf(NodeHTTPServerSocket.prototype, OriginalNetSocket.prototype);
NodeHTTPServerSocket.prototype[kIsNodeHTTPServerSocket] = true;

function createNodeHTTPServerSocket(server: Server, handle, encrypted) {
  const socket = new NodeHTTPServerSocket(server, handle, encrypted);
  const SocketCtor = server?.[kSocketCtor];
  if (
    SocketCtor &&
    SocketCtor !== OriginalNetSocket &&
    typeof SocketCtor.prototype === "object" &&
    SocketCtor.prototype !== null
  ) {
    let customProto = customSocketProtoCache.get(SocketCtor.prototype);
    if (!customProto) {
      customProto = Object.create(
        SocketCtor.prototype,
        Object.getOwnPropertyDescriptors(NodeHTTPServerSocket.prototype),
      );
      customSocketProtoCache.set(SocketCtor.prototype, customProto);
    }
    Object.setPrototypeOf(socket, customProto);
  }
  return socket;
}

function ServerResponse(req, options): void {
  if (!(this instanceof ServerResponse)) return new ServerResponse(req, options);
  OutgoingMessage.$call(this, options);

  this.useChunkedEncodingByDefault = req.httpVersion !== "1.0";

  if ((this[kDeprecatedReplySymbol] = options?.[kDeprecatedReplySymbol])) {
    this[controllerSymbol] = undefined;
    this[firstWriteSymbol] = undefined;
    this[deferredSymbol] = undefined;
    this.write = ServerResponse_writeDeprecated;
    this.end = ServerResponse_finalDeprecated;
  }

  this.req = req;
  this.sendDate = true;
  this._sent100 = false;
  this[headerStateSymbol] = NodeHTTPHeaderState.none;
  this[kPendingCallbacks] = [];
  this[kNeedDrain] = false;
  this[kHighWaterMark] = options?.highWaterMark ?? (process.platform === "win32" ? 16 * 1024 : 64 * 1024);
  this.finished = false;
  this.errored = null;

  // this is matching node's behaviour
  // https://github.com/nodejs/node/blob/cf8c6994e0f764af02da4fa70bc5962142181bf3/lib/_http_server.js#L192
  if (req.method === "HEAD") this._hasBody = false;

  if (options) {
    const handle = options[kHandle];

    if (handle) {
      this[kHandle] = handle;
    } else {
      this[kHandle] = req[kHandle];
    }
    this[kRejectNonStandardBodyWrites] = options[kRejectNonStandardBodyWrites] ?? false;
  } else {
    this[kHandle] = req[kHandle];
  }

  if (this[kHandle]?.shouldKeepAlive !== undefined) {
    this.shouldKeepAlive = this[kHandle].shouldKeepAlive;
  }

  this.statusCode = 200;
  this.statusMessage = undefined;
  this.chunkedEncoding = false;
}
$toClass(ServerResponse, "ServerResponse", OutgoingMessage);

ServerResponse.prototype.statusCode = 200;

ServerResponse.prototype._removedConnection = false;

ServerResponse.prototype._removedContLen = false;

ServerResponse.prototype._hasBody = true;

ServerResponse.prototype._ended = false;

ServerResponse.prototype[kRejectNonStandardBodyWrites] = undefined;

Object.defineProperty(ServerResponse.prototype, "headersSent", {
  get() {
    return (
      this[headerStateSymbol] === NodeHTTPHeaderState.sent || this[headerStateSymbol] === NodeHTTPHeaderState.assigned
    );
  },
  set(value) {
    this[headerStateSymbol] = value ? NodeHTTPHeaderState.sent : NodeHTTPHeaderState.none;
  },
});

ServerResponse.prototype._writeRaw = function (chunk, encoding, callback) {
  if (!this.socket) return false;
  return this.socket.write(chunk, encoding, callback);
};

ServerResponse.prototype.writeEarlyHints = function (hints, cb) {
  let head = "HTTP/1.1 103 Early Hints\r\n";

  validateObject(hints, "hints");

  if (hints.link === null || hints.link === undefined) {
    return;
  }

  const link = validateLinkHeaderValue(hints.link);

  if (link.length === 0) {
    return;
  }

  head += "Link: " + link + "\r\n";

  for (const key of ObjectKeys(hints)) {
    if (key !== "link") {
      const value = hints[key];
      validateHeaderName(key);
      validateHeaderValue(key, value);
      head += key + ": " + value + "\r\n";
    }
  }

  head += "\r\n";

  this._writeRaw(head, "ascii", cb);
};

ServerResponse.prototype.writeProcessing = function (cb) {
  this._writeRaw("HTTP/1.1 102 Processing\r\n\r\n", "ascii", cb);
};

ServerResponse.prototype.writeContinue = function (cb) {
  if (this[kQueued]) {
    const handle = this[kHandle];
    if (
      this.destroyed ||
      this.finished ||
      handle?.aborted ||
      !!(handle?.flags & NodeHTTPResponseFlags.closed_or_completed)
    ) {
      if (handle?.aborted || !!(handle?.flags & NodeHTTPResponseFlags.closed_or_completed)) {
        this[kQueued] = false;
        this[kPipelinePending] = undefined;
      }
      if ($isCallable(cb)) {
        process.nextTick(cb, $ERR_STREAM_DESTROYED("writeContinue"));
      }
      return;
    }
    (this[kPipelinePending] ??= []).push({ type: "writeContinue", callback: cb });
    return;
  }
  if (this.socket?.destroyed || this.socket?.writableEnded) {
    if ($isCallable(cb)) process.nextTick(cb);
    return;
  }
  this.socket?.[kHandle]?.response?.writeContinue();
  if ($isCallable(cb)) process.nextTick(cb);
};

// This end method is actually on the OutgoingMessage prototype in Node.js
// But we don't want it for the fetch() response version.
ServerResponse.prototype.end = function (chunk, encoding, callback) {
  const handle = this[kHandle];

  if ($isCallable(chunk)) {
    callback = chunk;
    chunk = undefined;
    encoding = undefined;
  } else if ($isCallable(encoding)) {
    callback = encoding;
    encoding = undefined;
  } else if (!$isCallable(callback)) {
    callback = undefined;
  }

  if (chunk === null) {
    chunk = undefined;
  } else if (chunk !== undefined && typeof chunk !== "string" && !isUint8Array(chunk)) {
    throw $ERR_INVALID_ARG_TYPE("chunk", ["string", "Buffer", "Uint8Array"], chunk);
  }

  if (this.destroyed && (!this.finished || (chunk !== undefined && chunk !== ""))) {
    if (!this.finished) {
      if (chunk === undefined && !this.headersSent) {
        this._implicitHeader();
      }
      this.finished = true;
      this._ended = true;
      this.emit("prefinish");
      this._callPendingCallbacks();
    }
    return this;
  }

  if (hasServerResponseFinished(this, chunk === "" ? undefined : chunk, callback)) {
    return this;
  }

  let socketDestroyed = false;
  if (!handle?.aborted && this.socket) {
    try {
      const socket = this.socket;
      socketDestroyed = Boolean(
        socket.writableEnded ||
          (socket[kIsNodeHTTPServerSocket]
            ? !socket[kHandle] || socket[kHandle].closed
            : socket.destroyed),
      );
    } catch {}
  }
  if (handle?.aborted || socketDestroyed) {
    if (chunk === undefined && !this.headersSent) {
      this._implicitHeader();
    }
    this.finished = true;
    this._ended = true;
    this.emit("prefinish");
    this._callPendingCallbacks();
    return this;
  }

  const headerState = this[headerStateSymbol];
  if (headerState === NodeHTTPHeaderState.none && this.req?.method !== "HEAD") {
    const code = this.statusCode | 0;
    updateHasBody(this, code);
  }

  if (chunk && !this._hasBody) {
    if (this[kRejectNonStandardBodyWrites]) {
      throw $ERR_HTTP_BODY_NOT_ALLOWED();
    } else {
      // node.js just ignores the write in this case
      chunk = undefined;
    }
  }

  if (this[kQueued]) {
    if (!handle?.aborted && !(handle?.flags & NodeHTTPResponseFlags.closed_or_completed)) {
      const bytes = recordPipelineQueuedBytes(this, chunk, encoding);
      (this[kPipelinePending] ??= []).push({ type: "end", chunk: clonePipelineChunk(chunk), encoding, callback, bytes });
      return this;
    }
    this[kQueued] = false;
    this[kPipelinePending] = undefined;
  }

  if (!handle) {
    if ($isCallable(callback)) {
      process.nextTick(callback);
    }
    return this;
  }

  callWriteHeadIfObservable(this, headerState);

  const flags = handle.flags;
  if (!!(flags & NodeHTTPResponseFlags.closed_or_completed)) {
    if (chunk === undefined && !this.headersSent) {
      this._implicitHeader();
    }
    this.finished = true;
    this._ended = true;
    this.emit("prefinish");
    this._callPendingCallbacks();
    return this;
  }
  let draining = false;
  if (headerState !== NodeHTTPHeaderState.sent) {
    handle.cork(() => {
      materializeDeferredHeaders(this);
      applyKeepAliveHeader(this, this.statusCode);
      handle.writeHead(this.statusCode, this.statusMessage, this._autoKeepAlive ? [this[headersSymbol], this[rawHeaderNamesSymbol], true] : this[rawHeaderNamesSymbol] ? [this[headersSymbol], this[rawHeaderNamesSymbol]] : this[headersSymbol], this.sendDate !== false);

      // If handle.writeHead throws, we don't want headersSent to be set to true.
      // So we set it here.
      this[headerStateSymbol] = NodeHTTPHeaderState.sent;

      if (
        headerState === NodeHTTPHeaderState.assigned &&
        this._hasBody &&
        this.req?.method !== "HEAD" &&
        this.useChunkedEncodingByDefault &&
        !this.hasHeader("content-length") &&
        !this.hasHeader("transfer-encoding") &&
        !this._removedTE
      ) {
        handle.flushHeaders?.();
      }

      // https://github.com/nodejs/node/blob/2eff28fb7a93d3f672f80b582f664a7c701569fb/lib/_http_outgoing.js#L987
      draining = handle.end(chunk, encoding, undefined, strictContentLength(this), this._trailer || undefined) < 0;
    });
  } else {
    // If there's no data but you already called end, then you're done.
    // We can ignore it in that case.
    if (!(!chunk && handle.ended) && !handle.aborted) {
      draining = handle.end(chunk, encoding, undefined, strictContentLength(this), this._trailer || undefined) < 0;
    }
  }
  this._header = " ";
  const req = this.req;
  const socket = this.socket ?? req?.socket;
  socket?._unrefTimer?.();
  const emitFinishAndClose = (self, cb, syncFinish = false) => {
    if (syncFinish) {
      self._ended = true;
      self.emit("prefinish");
      self._callPendingCallbacks();
      process.nextTick(emitCloseNT, self);
      try {
        self.emit("finish");
      } finally {
        if (cb) {
          try {
            cb();
          } catch (err) {
            self.emit("error", err);
          }
        }
      }
      const r = self.req;
      if (
        r &&
        !r._consuming &&
        !r._readableState?.resumeScheduled &&
        r._readableState?.flowing == null &&
        !r.socket?.[kUpgraded] &&
        !r.socket?.[kHandle]?.upgraded
      ) {
        if (typeof r._dump === "function") r._dump();
      }
      return;
    }
    process.nextTick(self => {
      self._ended = true;
    }, self);
    self.emit("prefinish");
    self._callPendingCallbacks();
    if (cb) {
      process.nextTick(
        function (cb, self) {
          process.nextTick(emitCloseNT, self);
          try {
            self.emit("finish");
          } finally {
            try {
              cb();
            } catch (err) {
              self.emit("error", err);
            }
          }
          const req = self.req;
          if (
            req &&
            !req._consuming &&
            !req._readableState?.resumeScheduled &&
            req._readableState?.flowing == null &&
            !req.socket?.[kUpgraded] &&
            !req.socket?.[kHandle]?.upgraded
          ) {
            if (typeof req._dump === "function") req._dump();
          }
        },
        cb,
        self,
      );
    } else {
      process.nextTick(function (self) {
        process.nextTick(emitCloseNT, self);
        self.emit("finish");
        const req = self.req;
        if (
          req &&
          !req._consuming &&
          !req._readableState?.resumeScheduled &&
          req._readableState?.flowing == null &&
          !req.socket?.[kUpgraded] &&
          !req.socket?.[kHandle]?.upgraded
        ) {
          if (typeof req._dump === "function") req._dump();
        }
      }, self);
    }
  };

  this.finished = true;
  if (draining) {
    this[kPendingEndFinish] = true;
    let settled = false;
    const finishEnd = () => {
      if (settled) return;
      settled = true;
      this[kPendingEndFinish] = false;
      if (socket) {
        socket.removeListener("close", finishEnd);
      }
      emitFinishAndClose(this, callback, Boolean(handle.hasEndWriteCallback));
    };
    handle.onwritable = finishEnd;
    if (handle.hasEndWriteCallback) {
      handle.onclosependingend = () => {
        if (settled) return;
        settled = true;
        this[kPendingEndFinish] = false;
        process.nextTick(emitCloseNT, this);
      };
      handle.onendwriteerror = err => {
        if (callback) {
          try {
            callback(err);
          } catch (e) {
            this.emit("error", e);
          }
        }
      };
    } else if (socket) {
      socket.once("close", finishEnd);
    }
  } else {
    emitFinishAndClose(this, callback);
  }

  return this;
};

ServerResponse.prototype.write = function (chunk, encoding, callback) {
  const handle = this[kHandle];

  if ($isCallable(chunk)) {
    callback = chunk;
    chunk = undefined;
    encoding = undefined;
  } else if ($isCallable(encoding)) {
    callback = encoding;
    encoding = undefined;
  } else if (!$isCallable(callback)) {
    callback = undefined;
  }

  if (chunk === null) {
    throw $ERR_STREAM_NULL_VALUES();
  } else if (typeof chunk !== "string" && !isUint8Array(chunk)) {
    throw $ERR_INVALID_ARG_TYPE("chunk", ["string", "Buffer", "Uint8Array"], chunk);
  }

  if (hasServerResponseFinished(this, chunk, callback)) {
    return false;
  }
  if (this.socket?.destroyed || this.socket?.writableEnded) {
    if (callback) {
      process.nextTick(callback, $ERR_STREAM_DESTROYED("write"));
    }
    return false;
  }
  const headerState = this[headerStateSymbol];
  if (headerState === NodeHTTPHeaderState.none && this.req?.method !== "HEAD") {
    const code = this.statusCode | 0;
    updateHasBody(this, code);
  }

  if (chunk && !this._hasBody) {
    if (this[kRejectNonStandardBodyWrites]) {
      throw $ERR_HTTP_BODY_NOT_ALLOWED();
    } else {
      // node.js just ignores the write in this case
      chunk = undefined;
    }
  }
  if (!this._hasBody && this[kQueued]) {
    if (callback) {
      process.nextTick(callback);
    }
    return true;
  }
  if (this[kQueued]) {
    if (!handle?.aborted && !(handle?.flags & NodeHTTPResponseFlags.closed_or_completed)) {
      const bytes = recordPipelineQueuedBytes(this, chunk, encoding);
      (this[kPipelinePending] ??= []).push({ type: "write", chunk: clonePipelineChunk(chunk), encoding, callback, bytes });
      return true;
    }
    this[kQueued] = false;
    this[kPipelinePending] = undefined;
  }
  let result = 0;

  callWriteHeadIfObservable(this, headerState);

  if (!handle) {
    if (this.socket) {
      return this.socket.write(chunk, encoding, callback);
    } else {
      return OutgoingMessagePrototype.write.$call(this, chunk, encoding, callback);
    }
  }

  const flags = handle.flags;
  if (!!(flags & NodeHTTPResponseFlags.closed_or_completed)) {
    // node.js will return false if the handle is closed but the internal state is not
    // and will not throw or emit an error
    return false;
  }

  if (!this._hasBody) {
    if (this[headerStateSymbol] !== NodeHTTPHeaderState.sent) {
      handle.cork(() => {
        applyKeepAliveHeader(this, this.statusCode);
        handle.writeHead(this.statusCode, this.statusMessage, this._autoKeepAlive ? [this[headersSymbol], this[rawHeaderNamesSymbol], true] : this[rawHeaderNamesSymbol] ? [this[headersSymbol], this[rawHeaderNamesSymbol]] : this[headersSymbol], this.sendDate !== false);
        this[headerStateSymbol] = NodeHTTPHeaderState.sent;
        handle.flushHeaders?.();
      });
    }
    if (callback) {
      process.nextTick(callback);
    }
    return true;
  }

  const onDrain = AsyncLocalStorage.bind(allowWritesToContinue.bind(this));
  if (this[headerStateSymbol] !== NodeHTTPHeaderState.sent) {
    handle.cork(() => {
      materializeDeferredHeaders(this);
      applyKeepAliveHeader(this, this.statusCode);
      handle.writeHead(this.statusCode, this.statusMessage, this._autoKeepAlive ? [this[headersSymbol], this[rawHeaderNamesSymbol], true] : this[rawHeaderNamesSymbol] ? [this[headersSymbol], this[rawHeaderNamesSymbol]] : this[headersSymbol], this.sendDate !== false);

      // If handle.writeHead throws, we don't want headersSent to be set to true.
      // So we set it here.
      this[headerStateSymbol] = NodeHTTPHeaderState.sent;
      if (chunk !== undefined && (typeof chunk === "string" ? chunk.length === 0 : chunk.byteLength === 0)) {
        handle.flushHeaders?.();
      }
      result = handle.write(chunk, encoding, onDrain, strictContentLength(this));
    });
  } else {
    result = handle.write(chunk, encoding, onDrain, strictContentLength(this));
  }
  if (this._hasBody && chunk && result >= 0) {
    const writeBytes = typeof chunk === "string" ? Buffer.byteLength(chunk, encoding) : (chunk.byteLength ?? 0);
    this[kWritableLength] = (this[kWritableLength] || 0) + writeBytes;
  }
  this.socket?._unrefTimer?.();

  return finishServerResponseWrite(this, result, chunk?.length ?? 0, callback, handle.bufferedAmount ?? 0);
};

function finishServerResponseWrite(self, result, writeLength, callback, bufferedAmount) {
  const hwm = self[kHighWaterMark] ?? 64 * 1024;
  const reachedHighWaterMark = self._hasBody && result >= 0 && (result >= hwm || bufferedAmount >= hwm);
  if (
    result < 0 ||
    reachedHighWaterMark ||
    (self._hasBody && (bufferedAmount >= hwm || (self[kNeedDrain] && (bufferedAmount > 0 || writeLength === 0))))
  ) {
    self[kNeedDrain] = true;
    if (callback) {
      // The write was buffered due to backpressure.
      // We need to defer the callback until the write actually goes through.
      self[kPendingCallbacks].push(AsyncLocalStorage.bind(callback));
    }
    if (reachedHighWaterMark && bufferedAmount === 0) {
      self._callPendingCallbacks();
      process.nextTick(emitDrainNT, self);
    }
    return false;
  }

  self._callPendingCallbacks();
  if (callback) {
    process.nextTick(callback);
  }
  if (self[kNeedDrain]) {
    process.nextTick(emitDrainNT, self);
  }

  return true;
}

ServerResponse.prototype._callPendingCallbacks = function (err) {
  const originalLength = this[kPendingCallbacks].length;

  for (let i = 0; i < originalLength; ++i) {
    if (err !== undefined) {
      process.nextTick(this[kPendingCallbacks][i], err);
    } else {
      process.nextTick(this[kPendingCallbacks][i]);
    }
  }

  if (this[kPendingCallbacks].length == originalLength) {
    // If the array wasn't somehow appended to, just set it to an empty array
    this[kPendingCallbacks] = [];
  } else {
    // Otherwise, splice it.
    this[kPendingCallbacks].splice(0, originalLength);
  }
};

ServerResponse.prototype._finish = function () {
  this.emit("prefinish");
};

function keepAliveIdleTimeout(socket) {
  const { keepAliveTimeout } = socket.server;
  return keepAliveTimeout;
}

function onResponseFinishHandleSocket(socket) {
  const keepAliveTimeout = keepAliveIdleTimeout(socket);
  if (typeof keepAliveTimeout === "number" && keepAliveTimeout > 0) {
    socket.setTimeout(keepAliveTimeout);
    socket[kKeepAliveTimerArmed] = true;
  }
}

function detachSocketOnFinish() {
  if (this[kHandle]?.bufferedAmount > 0) return;
  const socket = this.socket;
  if (!socket || socket._httpMessage !== this) return;
  if (socket[kUpgraded] || socket[kHandle]?.upgraded) return;
  this.detachSocket(socket);
}

ServerResponse.prototype.detachSocket = function (socket) {
  if (!socket) return;
  if (socket._httpMessage === this) {
    if (socket[kCloseCallback]) socket[kCloseCallback] = undefined;
    socket.removeListener("close", onServerResponseClose);
    socket._httpMessage = null;
    if (socket[kRequest] === this.req) {
      socket[kRequest] = null;
    }
    if (socket[kParser] && socket[kParser].incoming === this.req) {
      socket[kParser].incoming = null;
    }
    const handle = this[kHandle];
    if (handle && !(handle.flags & NodeHTTPResponseFlags.closed_or_completed)) {
      socket[kNeedsPipelineReset] = true;
    }
    const closingConnection = !this.shouldKeepAlive || (!this.useChunkedEncodingByDefault && !this.hasHeader("content-length")) || socket.writableEnded;
    if (socket[kHandle]?.upgraded || closingConnection) {
      clearNodeHTTPPipelineQueue(socket);
    } else if (socket[kPipelineQueue]?.length > 0) {
      process.nextTick(drainNodeHTTPPipeline, socket);
    } else if (socket.readableEnded && socket.server?.httpAllowHalfOpen && !socket.destroyed && !socket.writableEnded) {
      socket.end();
    } else if (!socket.destroyed && !socket[kHandle]?.upgraded && !socket[kUpgraded]) {
      while (socket.writableCorked > 0) {
        socket.uncork();
      }
      socket[kHeadersStartTime] = 0;
      socket[kRequestStartTime] = 0;
      if (socket[kPausedByReadStop]) {
        socket[kPausedByReadStop] = false;
        socket.resume();
      }
      if (socket[kPausedAfterListener]) {
        socket[kPausedAfterListener] = false;
        handle?.response?.resumeReads?.();
        socket[kActiveResponseHandle]?.resumeReads?.();
      }
      if (socket[kPipelineBackpressurePaused] && (socket[kActiveResponseHandle]?.bufferedAmount ?? 0) === 0) {
        socket[kPipelineBackpressurePaused] = false;
        socket[kActiveResponseHandle]?.resumeReads?.();
        socket[kHandle]?.resume?.();
      }
      if (socket.server !== undefined) {
        onResponseFinishHandleSocket(socket);
      } else if (typeof this._keepAliveTimeout === "number" && this._keepAliveTimeout > 0) {
        socket.setTimeout(this._keepAliveTimeout);
        socket[kKeepAliveTimerArmed] = true;
      }
    }
  }

  this.socket = null;
};

function dispatchNodeHTTPRequest(server, socket, http_req, http_res, handle, isSocketNew, canUseInternalAssignSocket, connectHead?) {
  const prevMsg = socket._httpMessage;
  const prevHandle = socket[kActiveResponseHandle];
  const prevMsgFinished = Boolean(
    prevMsg &&
      (prevMsg._closed ||
        (prevHandle?.flags & NodeHTTPResponseFlags.socket_closed) ||
        ((prevHandle?.flags & NodeHTTPResponseFlags.request_has_completed) && !(prevHandle?.bufferedAmount > 0)) ||
        (prevMsg.finished && !prevMsg[kPendingEndFinish] && !(prevHandle?.bufferedAmount > 0))),
  );
  const isQueued = Boolean((prevMsg && !prevMsgFinished) || socket[kPipelineQueue]?.length > 0);
  if (!isQueued) {
    if (
      prevMsg &&
      prevMsgFinished &&
      prevMsg.listeners("finish").includes(detachSocketOnFinish) &&
      !(prevMsg[kHandle]?.bufferedAmount > 0)
    ) {
      prevMsg.detachSocket(socket);
    }
    if (
      socket[kNeedsPipelineReset] ||
      (prevHandle && prevHandle !== handle && !(prevHandle.flags & NodeHTTPResponseFlags.closed_or_completed))
    ) {
      if (prevHandle && prevHandle !== handle && !(prevHandle.flags & NodeHTTPResponseFlags.closed_or_completed)) {
        prevHandle.setClosed?.();
      }
      socket[kNeedsPipelineReset] = false;
      handle.activatePipeline();
    }
    socket[kActiveResponseHandle] = handle;
    socket[kEnableStreaming](false);
  }
  handle.onabort = onServerRequestEvent.bind(socket);
  drainMicrotasks();

  let resolveFunction;
  let didFinish = false;

  const isRequestsLimitSet = typeof server.maxRequestsPerSocket === "number" && server.maxRequestsPerSocket > 0;
  let reachedRequestsLimit = false;
  if (isRequestsLimitSet) {
    const requestCount = (socket._requestCount || 0) + 1;
    socket._requestCount = requestCount;
    if (server.maxRequestsPerSocket < requestCount) {
      reachedRequestsLimit = true;
    }
  }

  if (isSocketNew && !reachedRequestsLimit) {
    server.emit("connection", socket);
  }

  if (!isQueued) {
    socket[kRequest] = http_req;
    if (socket[kParser]) {
      socket[kParser].incoming = http_req;
    }
  }
  const connHeader = http_req.headers.connection ?? http_req.headers["proxy-connection"];
  const upgradeMatch =
    typeof connHeader === "string" ? /(?:^|,)[\t ]*upgrade[\t ]*(?:,|$)/i.exec(connHeader) : null;
  const hasUpgradeToken =
    upgradeMatch !== null && !/[\x00-\x08\x0a-\x1f\x7f]/.test(connHeader.slice(0, upgradeMatch.index));
  const hasUpgradeRequest = Boolean(http_req.headers.upgrade) && hasUpgradeToken;
  const is_upgrade = hasUpgradeRequest && server.listenerCount("upgrade") > 0;
  if (http_req.headers.upgrade) http_req.upgrade = true;
  if (hasUpgradeRequest && !is_upgrade) {
    http_res.shouldKeepAlive = false;
  }
  if (isQueued) {
    http_res[kQueued] = true;
    http_res.socket = null;
    (socket[kPipelineQueue] ??= []).push({
      http_req,
      http_res,
      handle,
      canUseInternalAssignSocket,
    });
    if (
      !socket[kPipelineBackpressurePaused] &&
      (socket._writableState?.needDrain ||
        (socket[kActiveResponseHandle]?.bufferedAmount ?? 0) > 0 ||
        socket._httpMessage?.[kNeedDrain] ||
        (socket[kPipelineQueuedBytes] || 0) >= (socket.writableHighWaterMark || 16384))
    ) {
      socket[kPipelineBackpressurePaused] = true;
      socket[kActiveResponseHandle]?.pauseReads?.();
    }
  } else if (!is_upgrade) {
    if (canUseInternalAssignSocket) {
      // ~10% performance improvement in JavaScriptCore due to avoiding .once("close", ...) and removing a listener
      assignSocketInternal(http_res, socket);
    } else {
      http_res.assignSocket(socket);
    }
    if (http_res.socket) {
      ServerResponse.prototype.on.call(http_res, "finish", detachSocketOnFinish);
    }
  }
  function onClose() {
    didFinish = true;
    if (resolveFunction) resolveFunction();
  }

  setCloseCallback(http_res, onClose);
  if (reachedRequestsLimit) {
    if (http_req[noBodySymbol]) {
      emitEOFIncomingMessage(http_req);
    }
    server.emit("dropRequest", http_req, socket);
    http_res.writeHead(503);
    http_res.end();
    if (!isQueued) {
      socket.destroy();
    }
  } else if (socket._readableState === null) {
    if (http_req[noBodySymbol]) {
      emitEOFIncomingMessage(http_req);
    }
    http_res.shouldKeepAlive = false;
    http_res.writeHead(200);
    http_res.flushHeaders();
    http_res.end();
    if (!isQueued) {
      socket.destroySoon();
    }
  } else if (is_upgrade) {
    if (isQueued) {
      return;
    }
    clearNodeHTTPPipelineQueue(socket);
    http_res[kCloseCallback] = undefined;
    const onUpgradeClose = () => {
      http_res[kHandle]?.setClosed?.();
      onClose();
    };
    if (socket.destroyed) onUpgradeClose();
    else socket.once("close", onUpgradeClose);
    const upgradeHasHttpBody = Boolean(
      http_req.headers["content-length"] !== undefined ||
        (typeof http_req.headers["transfer-encoding"] === "string" &&
          /(?:^|,)\s*chunked\s*$/i.test(http_req.headers["transfer-encoding"])),
    );
    if (!upgradeHasHttpBody) {
      http_req[noBodySymbol] = true;
    }
    if (http_req[noBodySymbol]) {
      if (http_req._readableState) http_req._readableState.autoDestroy = false;
      http_req.push(null);
      http_req.complete = true;
    }
    socket[kUpgraded] = true;
    socket[kRawUpgraded] = true;
    socket[kEnableStreaming](true);
    if ((http_req[noBodySymbol] || http_req.complete) && socket.readableLength < socket.readableHighWaterMark) {
      socket[kHandle]?.resume?.();
    }
    let upgradeTarget = socket;
    if (upgradeHasHttpBody && !http_req.complete) {
      const upgradeStream = new UpgradeStream(socket, http_req);
      socket[kUpgradeStream] = upgradeStream;
      http_req.once("end", () => {
        if (socket[kUpgradeStream] === upgradeStream) {
          upgradeStream.requestBodyCompleted(connectHead || kEmptyBuffer);
        }
      });
      upgradeTarget = upgradeStream;
    }
    server.emit("upgrade", http_req, upgradeTarget, !upgradeHasHttpBody && connectHead ? connectHead : kEmptyBuffer);
    if (
      socket.writableFinished &&
      !http_req.complete &&
      http_req[kHandle]
    ) {
      http_req[kHandle].ondata = undefined;
      http_req[kHandle].dumpRequestBody?.();
      if (http_req._readableState) http_req._readableState.autoDestroy = false;
      http_req.push(null);
      http_req.complete = true;
      socket[kHandle]?.resume?.();
    }
  } else if (http_req.httpVersionMajor === 1 && http_req.httpVersionMinor === 1 && http_req.headers.expect !== undefined) {
    if (http_req[noBodySymbol]) {
      emitEOFIncomingMessage(http_req);
    }
    if (typeof http_req.headers.expect === "string" && /(?:^|\W)100-continue(?:$|\W)/i.test(http_req.headers.expect)) {
      socket[kInRequestListener] = true;
      try {
        if (server.listenerCount("checkContinue") > 0) {
          server.emit("checkContinue", http_req, http_res);
        } else {
          http_res.writeContinue();
          server.emit("request", http_req, http_res);
        }
      } finally {
        socket[kInRequestListener] = false;
      }
    } else if (server.listenerCount("checkExpectation") > 0) {
      socket[kInRequestListener] = true;
      try {
        server.emit("checkExpectation", http_req, http_res);
      } finally {
        socket[kInRequestListener] = false;
      }
    } else {
      http_res.writeHead(417);
      http_res.end();
    }
  } else {
    if (http_req[noBodySymbol] && isQueued && socket._httpMessage?.req?.[eofInProgress]) {
      http_req[eofInProgress] = true;
      setImmediate(emitEOFIncomingMessage, http_req);
    }
    socket[kInRequestListener] = true;
    try {
      server.emit("request", http_req, http_res);
    } finally {
      socket[kInRequestListener] = false;
    }
  }

  if (!isQueued) {
    socket.cork();
    try {
      if ((handle.finished || didFinish) && handle.bufferedAmount === 0) {
        const shouldDetach =
          !http_res.destroyed && !handle.aborted && !socket[kUpgraded] && !socket[kHandle]?.upgraded;
        handle = undefined;
        http_res[kCloseCallback] = undefined;
        if (shouldDetach) {
          http_res.detachSocket(socket);
        }
        return;
      }
    } finally {
      socket.uncork();
    }
  }

  const promise = $newPromise();
  resolveFunction = () => $resolvePromiseWithFirstResolvingFunctionCallCheck(promise, undefined);

  return promise;
}

function getChunkByteLength(chunk, encoding) {
  if (!chunk) return 0;
  if (typeof chunk === "string") return Buffer.byteLength(chunk, encoding);
  return chunk.byteLength ?? chunk.length ?? 0;
}

function clonePipelineChunk(chunk) {
  if (chunk != null && typeof chunk !== "string" && ArrayBuffer.isView(chunk)) {
    if (chunk instanceof Uint8Array) return Buffer.from(chunk);
    const copy = Buffer.allocUnsafe(chunk.byteLength);
    copy.set(new Uint8Array(chunk.buffer, chunk.byteOffset, chunk.byteLength));
    return copy;
  }
  return chunk;
}

function recordPipelineQueuedBytes(res, chunk, encoding) {
  const bytes = getChunkByteLength(chunk, encoding);
  if (bytes <= 0) return 0;
  const socket = res.req?.socket;
  if (socket) {
    const total = (socket[kPipelineQueuedBytes] || 0) + bytes;
    socket[kPipelineQueuedBytes] = total;
    if (total >= (socket.writableHighWaterMark || 16384) && !socket[kPipelineBackpressurePaused]) {
      socket[kPipelineBackpressurePaused] = true;
      socket[kActiveResponseHandle]?.pauseReads?.();
    }
  }
  return bytes;
}

function decrementPipelineQueuedBytes(socket, bytes) {
  if (bytes > 0) {
    socket[kPipelineQueuedBytes] = Math.max(0, (socket[kPipelineQueuedBytes] || 0) - bytes);
  }
}

function destroyQueuedRequest(http_req) {
  if (http_req && !http_req.destroyed && !http_req[kHandle]?.upgraded) {
    const reqIncomplete = !http_req.complete;
    http_req[kHandle] = undefined;
    if (reqIncomplete && http_req.listenerCount("error") > 0) {
      http_req.destroy(new ConnResetException("aborted"));
    } else {
      http_req.destroy();
    }
  }
}

function clearNodeHTTPPipelineQueue(socket) {
  socket[kPipelineQueuedBytes] = 0;
  socket[kPipelineBackpressurePaused] = false;
  const queue = socket[kPipelineQueue];
  if (!queue || queue.length === 0) return;
  socket[kPipelineQueue] = undefined;
  const err = $ERR_STREAM_DESTROYED("write");
  for (let i = 0; i < queue.length; i++) {
    const entry = queue[i];
    const { http_req, http_res, handle } = entry;
    http_res[kQueued] = false;
    handle?.setClosed?.();
    http_res[kHandle]?.setClosed?.();
    destroyQueuedRequest(http_req);
    const pending = http_res[kPipelinePending];
    if (pending) {
      http_res[kPipelinePending] = undefined;
      for (let j = 0; j < pending.length; j++) {
        const cb = pending[j].callback;
        if ($isCallable(cb)) {
          cb(err);
        }
      }
    }
    if (!http_res._closed) {
      emitCloseNT(http_res);
    }
  }
}

function replayPipelinePending(http_res, socket) {
  const pending = http_res[kPipelinePending];
  if (!pending) return;
  http_res[kPipelinePending] = undefined;
  for (let i = 0; i < pending.length; i++) {
    const op = pending[i];
    decrementPipelineQueuedBytes(socket, op.bytes || 0);
    if (http_res.destroyed || !http_res.socket) {
      break;
    }
    switch (op.type) {
      case "writeContinue":
        ServerResponse.prototype.writeContinue.bind(http_res)(op.callback);
        break;
      case "write":
        ServerResponse.prototype.write.bind(http_res)(op.chunk, op.encoding, op.callback);
        break;
      case "end":
        ServerResponse.prototype.end.bind(http_res)(op.chunk, op.encoding, op.callback);
        break;
    }
  }
}

function drainNodeHTTPPipeline(socket) {
  while (socket[kPipelineQueue]?.length > 0 && !socket._httpMessage) {
    const entry = socket[kPipelineQueue].shift();
    const { http_req, http_res, handle, canUseInternalAssignSocket } = entry;
    http_res[kQueued] = false;
    if (
      socket.destroyed ||
      socket.writableEnded ||
      !socket[kHandle] ||
      socket[kHandle].upgraded ||
      http_res.destroyed ||
      http_res._closed ||
      (handle.flags & NodeHTTPResponseFlags.closed_or_completed)
    ) {
      handle?.setClosed?.();
      destroyQueuedRequest(http_req);
      const pending = http_res[kPipelinePending];
      if (pending) {
        http_res[kPipelinePending] = undefined;
        const err = $ERR_STREAM_DESTROYED("write");
        for (let j = 0; j < pending.length; j++) {
          decrementPipelineQueuedBytes(socket, pending[j].bytes || 0);
          const cb = pending[j].callback;
          if ($isCallable(cb)) {
            cb(err);
          }
        }
      }
      if (!http_res._closed) {
        emitCloseNT(http_res);
      }
      continue;
    }

    const prevHandle = socket[kActiveResponseHandle];
    if (socket[kHandle].startPipelinedResponse) {
      if (!socket[kHandle].startPipelinedResponse(handle, false, false)) {
        handle?.setClosed?.();
        destroyQueuedRequest(http_req);
        if (!http_res._closed) {
          emitCloseNT(http_res);
        }
        continue;
      }
    } else {
      if (prevHandle && prevHandle !== handle && !(prevHandle.flags & NodeHTTPResponseFlags.closed_or_completed)) {
        prevHandle.setClosed?.();
      }
      handle.activatePipeline();
    }
    socket[kActiveResponseHandle] = handle;
    socket[kNeedsPipelineReset] = false;
    socket[kEnableStreaming](false);
    socket[kRequest] = http_req;
    if (socket[kParser]) {
      socket[kParser].incoming = http_req;
    }
    const is_upgrade = Boolean(http_req.headers.upgrade) && socket.server?.listenerCount("upgrade") > 0;
    if (http_req.headers.upgrade) http_req.upgrade = true;
    if (is_upgrade) {
      clearNodeHTTPPipelineQueue(socket);
    }
    if (!is_upgrade) {
      if (canUseInternalAssignSocket) {
        assignSocketInternal(http_res, socket);
      } else {
        http_res.assignSocket(socket);
      }
    }
    if (http_res.socket) {
      ServerResponse.prototype.on.call(http_res, "finish", detachSocketOnFinish);
    }

    replayPipelinePending(http_res, socket);
  }
  if (
    socket[kPipelineBackpressurePaused] &&
    !socket.destroyed &&
    !socket[kHandle]?.upgraded &&
    !socket[kUpgraded] &&
    (socket[kActiveResponseHandle]?.bufferedAmount ?? 0) === 0 &&
    !socket._writableState?.needDrain &&
    !socket._httpMessage?.[kNeedDrain] &&
    (socket[kPipelineQueuedBytes] || 0) < (socket.writableHighWaterMark || 16384)
  ) {
    socket[kPipelineBackpressurePaused] = false;
    socket[kActiveResponseHandle]?.resumeReads?.();
    socket[kHandle]?.resume?.();
  }
}

ServerResponse.prototype._implicitHeader = function () {
  if (this.headersSent) return;
  // @ts-ignore
  this.writeHead(this.statusCode);
};

Object.defineProperty(ServerResponse.prototype, "writableNeedDrain", {
  get() {
    return !this.destroyed && !this.finished && !!this[kNeedDrain];
  },
});

Object.defineProperty(ServerResponse.prototype, "writableFinished", {
  get() {
    return !!(
      this.finished &&
      (!this[kHandle] ||
        this.destroyed ||
        (this[kHandle].finished && !this[kPendingEndFinish] && !(this[kHandle].bufferedAmount > 0)))
    );
  },
});

Object.defineProperty(ServerResponse.prototype, "writableLength", {
  get() {
    if (this.writableFinished) return 0;
    const bodyLen = this[kWritableLength];
    return bodyLen !== undefined ? bodyLen : (this[kHandle]?.bufferedAmount ?? 0);
  },
});

Object.defineProperty(ServerResponse.prototype, "writableHighWaterMark", {
  get() {
    return this[kHighWaterMark] ?? 64 * 1024;
  },
});

Object.defineProperty(ServerResponse.prototype, "closed", {
  get() {
    return this._closed;
  },
});

ServerResponse.prototype._send = function (data, encoding, callback, _byteLength) {
  const handle = this[kHandle];
  if (!handle) {
    return OutgoingMessagePrototype._send.$apply(this, arguments);
  }

  let result = 0;
  if (!this._hasBody) {
    if (this[headerStateSymbol] !== NodeHTTPHeaderState.sent) {
      handle.cork(() => {
        applyKeepAliveHeader(this, this.statusCode);
        handle.writeHead(this.statusCode, this.statusMessage, this._autoKeepAlive ? [this[headersSymbol], this[rawHeaderNamesSymbol], true] : this[rawHeaderNamesSymbol] ? [this[headersSymbol], this[rawHeaderNamesSymbol]] : this[headersSymbol], this.sendDate !== false);
        this[headerStateSymbol] = NodeHTTPHeaderState.sent;
        handle.flushHeaders?.();
      });
    }
    if (callback) {
      process.nextTick(callback);
    }
    return true;
  }

  if (this[headerStateSymbol] !== NodeHTTPHeaderState.sent) {
    handle.cork(() => {
      materializeDeferredHeaders(this);
      applyKeepAliveHeader(this, this.statusCode);
      handle.writeHead(this.statusCode, this.statusMessage, this._autoKeepAlive ? [this[headersSymbol], this[rawHeaderNamesSymbol], true] : this[rawHeaderNamesSymbol] ? [this[headersSymbol], this[rawHeaderNamesSymbol]] : this[headersSymbol], this.sendDate !== false);
      this[headerStateSymbol] = NodeHTTPHeaderState.sent;
      result = handle.write(data, encoding, allowWritesToContinue.bind(this), strictContentLength(this));
    });
  } else {
    result = handle.write(data, encoding, allowWritesToContinue.bind(this), strictContentLength(this));
  }

  return finishServerResponseWrite(this, result, data?.length ?? 0, callback, handle.bufferedAmount ?? 0);
};

ServerResponse.prototype.writeHead = function (statusCode, statusMessage, headers) {
  const headerState = this[headerStateSymbol];
  if (this._header || headerState === NodeHTTPHeaderState.sent || headerState === NodeHTTPHeaderState.assigned) {
    throw $ERR_HTTP_HEADERS_SENT("writeHead");
  }
  _writeHead(statusCode, statusMessage, headers, this);

  this[headerStateSymbol] = NodeHTTPHeaderState.assigned;

  return this;
};

ServerResponse.prototype.assignSocket = function (socket) {
  if (socket._httpMessage) {
    throw $ERR_HTTP_SOCKET_ASSIGNED("Socket already assigned");
  }
  socket._httpMessage = this;
  socket.once("close", onServerResponseClose);
  this.socket = socket;
  if (!this[kHandle]) {
    this[kHandle] = createExternalResponseHandle(socket, this.shouldKeepAlive, 0);
  }
  this.emit("socket", socket);
};

ServerResponse.prototype.destroy = function (err?: Error) {
  if (this.destroyed) return this;
  const handle = this[kHandle];
  this.destroyed = true;
  this.errored = err ?? null;
  const socket = this.socket;
  const hadSocketHandle = Boolean(socket?.[kHandle]);
  inServerResponseDestroy = true;
  try {
    if (handle) {
      handle.abort();
    }
    if (socket && !socket.destroyed) {
      if (!(hadSocketHandle && !socket[kHandle])) {
        const req = this.req;
        if (
          req &&
          !req.destroyed &&
          !req.closed &&
          req[eofInProgress] &&
          !req[noBodySymbol] &&
          (req._readableState?.resumeScheduled || req._readableState?.flowing === true)
        ) {
          req.once("close", () => {
            if (!socket.destroyed) {
              socket.destroy(err);
            }
          });
        } else {
          socket.destroy(err);
        }
      }
      const hasAssignedCloseHandler =
        socket._httpMessage === this &&
        (socket[kCloseCallback] === onServerResponseClose ||
          hadSocketHandle ||
          socket.rawListeners("close").includes(onServerResponseClose));
      if (!hasAssignedCloseHandler && !this._closed) {
        process.nextTick(emitCloseNT, this);
      }
    } else if (!this._closed) {
      process.nextTick(emitCloseNT, this);
    }
  } finally {
    inServerResponseDestroy = false;
  }
  return this;
};

ServerResponse.prototype.emit = function (event) {
  if (event === "close") {
    callCloseCallback(this);
  }
  return Stream.prototype.emit.$apply(this, arguments);
};

ServerResponse.prototype.flushHeaders = function () {
  if (this[headerStateSymbol] === NodeHTTPHeaderState.sent) return; // Should be idempotent.
  if (this[headerStateSymbol] !== NodeHTTPHeaderState.assigned) this._implicitHeader();

  const handle = this[kHandle];
  if (this.socket?.destroyed || this.socket?.writableEnded) return;
  if (handle) {
    if (this[headerStateSymbol] === NodeHTTPHeaderState.assigned) {
      materializeDeferredHeaders(this);
      applyKeepAliveHeader(this, this.statusCode);
      this[headerStateSymbol] = NodeHTTPHeaderState.sent;

      handle.writeHead(this.statusCode, this.statusMessage, this._autoKeepAlive ? [this[headersSymbol], this[rawHeaderNamesSymbol], true] : this[rawHeaderNamesSymbol] ? [this[headersSymbol], this[rawHeaderNamesSymbol]] : this[headersSymbol], this.sendDate !== false);
    }
    handle.flushHeaders();
    this[kHeadersAutoFlush] = true;
  }
};

function updateHasBody(response, statusCode) {
  // RFC 2616, 10.2.5:
  // The 204 response MUST NOT include a message-body, and thus is always
  // terminated by the first empty line after the header fields.
  // RFC 2616, 10.3.5:
  // The 304 response MUST NOT contain a message-body, and thus is always
  // terminated by the first empty line after the header fields.
  // RFC 2616, 10.1 Informational 1xx:
  // This class of status code indicates a provisional response,
  // consisting only of the Status-Line and optional headers, and is
  // terminated by an empty line.
  if (statusCode === 204 || statusCode === 304 || (statusCode >= 100 && statusCode <= 199)) {
    response._hasBody = false;
  } else {
    response._hasBody = true;
  }
}

function emitServerSocketEOF(self, req) {
  self.push(null);
  if (req) {
    req.push(null);
    req.complete = true;
  }
}

function emitServerSocketEOFNT(self, req) {
  if (req) {
    req[eofInProgress] = true;
  }
  process.nextTick(emitServerSocketEOF, self);
}

let OriginalWriteHeadFn, OriginalImplicitHeadFn;

function callWriteHeadIfObservable(self, headerState) {
  if (
    headerState === NodeHTTPHeaderState.none &&
    !(self.writeHead === OriginalWriteHeadFn && self._implicitHeader === OriginalImplicitHeadFn)
  ) {
    self.writeHead(self.statusCode, self.statusMessage, self[headersSymbol]);
  }
}

function emitDrainNT(self) {
  if (!self.destroyed && !self.finished && self[kNeedDrain] && !(self[kHandle]?.bufferedAmount > 0)) {
    self[kNeedDrain] = false;
    self.emit("drain");
  }
}

function allowWritesToContinue(err, skipDrain) {
  this[kWritableLength] = 0;
  this._callPendingCallbacks(err);
  if (err || skipDrain) return;
  if (!this.destroyed && !this.finished && this[kNeedDrain]) {
    this[kNeedDrain] = false;
    this.emit("drain");
  }
}

function drainHeadersIfObservable() {
  if (this._implicitHeader === OriginalImplicitHeadFn && this.writeHead === OriginalWriteHeadFn) {
    return;
  }

  this._implicitHeader();
}

function ServerResponse_finalDeprecated(chunk, encoding, callback) {
  if ($isCallable(encoding)) {
    callback = encoding;
    encoding = undefined;
  }
  if (!$isCallable(callback)) {
    callback = undefined;
  }

  if (this.destroyed || this.finished) {
    if (chunk) {
      emitErrorNextTickIfErrorListenerNT(this, $ERR_STREAM_WRITE_AFTER_END(), callback);
    }
    return false;
  }
  if (encoding && encoding !== "buffer") {
    chunk = Buffer.from(chunk, encoding);
  }
  const req = this.req;

  const shouldEmitClose = req && req.emit && !this.finished;
  if (!this.headersSent) {
    let data = this[firstWriteSymbol];
    if (chunk) {
      if (data) {
        if (encoding) {
          data = Buffer.from(data, encoding);
        }

        data = new Blob([data, chunk]);
      } else {
        data = chunk;
      }
    } else if (!data) {
      data = undefined;
    } else {
      data = new Blob([data]);
    }

    this[firstWriteSymbol] = undefined;
    this.finished = true;
    this.headersSent = true; // https://github.com/oven-sh/bun/issues/3458
    drainHeadersIfObservable.$call(this);
    this[kDeprecatedReplySymbol](
      new Response(data, {
        headers: this[headersSymbol],
        status: this.statusCode,
        statusText: this.statusMessage ?? STATUS_CODES[this.statusCode],
      }),
    );
    if (shouldEmitClose) {
      req.complete = true;
      process.nextTick(emitRequestCloseNT, req);
    }
    callback?.();
    return;
  }

  this.finished = true;
  ensureReadableStreamController.$call(this, controller => {
    if (chunk && encoding) {
      chunk = Buffer.from(chunk, encoding);
    }

    let prom;
    if (chunk) {
      controller.write(chunk);
      prom = controller.end();
    } else {
      prom = controller.end();
    }

    const handler = () => {
      callback();
      const deferred = this[deferredSymbol];
      if (deferred) {
        this[deferredSymbol] = undefined;
        deferred();
      }
    };
    if ($isPromise(prom)) prom.then(handler, handler);
    else handler();
  });
}

// ServerResponse.prototype._final = ServerResponse_finalDeprecated;

ServerResponse.prototype.writeHeader = ServerResponse.prototype.writeHead;

OriginalWriteHeadFn = ServerResponse.prototype.writeHead;
OriginalImplicitHeadFn = ServerResponse.prototype._implicitHeader;

function storeHTTPOptions(options) {
  this[kIncomingMessage] = options.IncomingMessage || IncomingMessage;
  this[kServerResponse] = options.ServerResponse || ServerResponse;

  const maxHeaderSize = options.maxHeaderSize;
  if (maxHeaderSize !== undefined) validateInteger(maxHeaderSize, "maxHeaderSize", 0);
  this.maxHeaderSize = maxHeaderSize;

  const insecureHTTPParser = options.insecureHTTPParser;
  if (insecureHTTPParser !== undefined) validateBoolean(insecureHTTPParser, "options.insecureHTTPParser");
  this.insecureHTTPParser = insecureHTTPParser;
  this.httpValidation = options.httpValidation;

  const requestTimeout = options.requestTimeout;
  if (requestTimeout !== undefined) {
    validateInteger(requestTimeout, "requestTimeout", 0);
    this.requestTimeout = requestTimeout;
  } else {
    this.requestTimeout = 300_000; // 5 minutes
  }

  const headersTimeout = options.headersTimeout;
  if (headersTimeout !== undefined) {
    validateInteger(headersTimeout, "headersTimeout", 0);
    this.headersTimeout = headersTimeout;
  } else {
    this.headersTimeout = MathMin(60_000, this.requestTimeout); // Minimum between 60 seconds or requestTimeout
  }

  if (this.requestTimeout > 0 && this.headersTimeout > 0 && this.headersTimeout > this.requestTimeout) {
    throw $ERR_OUT_OF_RANGE("headersTimeout", "<= requestTimeout", headersTimeout);
  }

  const keepAliveTimeout = options.keepAliveTimeout;
  if (keepAliveTimeout !== undefined) {
    validateInteger(keepAliveTimeout, "keepAliveTimeout", 0);
    this.keepAliveTimeout = keepAliveTimeout;
  } else {
    this.keepAliveTimeout = 5_000; // 5 seconds;
  }

  const connectionsCheckingInterval = options.connectionsCheckingInterval;
  if (connectionsCheckingInterval !== undefined) {
    validateInteger(connectionsCheckingInterval, "connectionsCheckingInterval", 0);
    this.connectionsCheckingInterval = connectionsCheckingInterval;
  } else {
    this.connectionsCheckingInterval = 30_000; // 30 seconds
  }

  const requireHostHeader = options.requireHostHeader;
  if (requireHostHeader !== undefined) {
    validateBoolean(requireHostHeader, "options.requireHostHeader");
    this.requireHostHeader = requireHostHeader;
  } else {
    this.requireHostHeader = true;
  }

  const joinDuplicateHeaders = options.joinDuplicateHeaders;
  if (joinDuplicateHeaders !== undefined) {
    validateBoolean(joinDuplicateHeaders, "options.joinDuplicateHeaders");
  }
  this.joinDuplicateHeaders = joinDuplicateHeaders;

  const rejectNonStandardBodyWrites = options.rejectNonStandardBodyWrites;
  if (rejectNonStandardBodyWrites !== undefined) {
    validateBoolean(rejectNonStandardBodyWrites, "options.rejectNonStandardBodyWrites");
    this.rejectNonStandardBodyWrites = rejectNonStandardBodyWrites;
  } else {
    this.rejectNonStandardBodyWrites = false;
  }

  const highWaterMark = options.highWaterMark;
  if (highWaterMark !== undefined) {
    validateInteger(highWaterMark, "options.highWaterMark", 0);
    this.highWaterMark = highWaterMark;
  } else {
    this.highWaterMark = process.platform === "win32" ? 16 * 1024 : 64 * 1024;
  }
}

function ensureReadableStreamController(run) {
  const thisController = this[controllerSymbol];
  if (thisController) return run(thisController);
  this.headersSent = true;
  let firstWrite = this[firstWriteSymbol];
  const old_run = this[runSymbol];
  if (old_run) {
    old_run.push(run);
    return;
  }
  this[runSymbol] = [run];
  this[kDeprecatedReplySymbol](
    new Response(
      new ReadableStream({
        type: "direct",
        pull: controller => {
          this[controllerSymbol] = controller;
          if (firstWrite) controller.write(firstWrite);
          firstWrite = undefined;
          for (let run of this[runSymbol]) {
            run(controller);
          }
          if (!this.finished) {
            const promise = $newPromise();
            this[deferredSymbol] = () => $resolvePromiseWithFirstResolvingFunctionCallCheck(promise, undefined);
            return promise;
          }
        },
      }),
      {
        headers: this[headersSymbol],
        status: this.statusCode,
        statusText: this.statusMessage ?? STATUS_CODES[this.statusCode],
      },
    ),
  );
}

export default {
  Server,
  ServerResponse,
  kConnectionsCheckingInterval,
  attachExternalSocketParser,
};
