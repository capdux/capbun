const { isIP, isIPv6 } = require("internal/net/isIP");

const {
  checkIsHttpToken,
  validateFunction,
  validateInteger,
  validateBoolean,
  validateString,
} = require("internal/validators");

// Internal fetch that allows body on GET/HEAD/OPTIONS for Node.js compatibility
const nodeHttpClient = $newZigFunction("fetch.zig", "nodeHttpClient", 2);
const { isURLInstance, urlToHttpOptions } = require("internal/url");
const { throwOnInvalidTLSArray } = require("internal/tls");
const { validateHeaderName, _checkInvalidHeaderChar: checkInvalidHeaderChar } = require("node:_http_common");
const { getTimerDuration } = require("internal/timers");
const { ConnResetException, getLazy, once } = require("internal/shared");
const tlsModule = getLazy(() => require("node:tls"));
const httpsModule = getLazy(() => require("node:https"));
const onClientRequestErrorChannel = getLazy(() =>
  require("node:diagnostics_channel").channel("http.client.request.error"),
);
function publishRequestError(req, err) {
  const ch = onClientRequestErrorChannel();
  if (ch.hasSubscribers) {
    ch.publish({ request: req, error: err });
  }
}
const {
  kBodyChunks,
  abortedSymbol,
  kClearTimeout,
  emitErrorNextTickIfErrorListenerNT,
  isAbortError,
  kTls,
  kAbortController,
  kMethod,
  kAgent,
  kProtocol,
  kPath,
  kUseDefaultPort,
  kHost,
  kPort,
  kSocketPath,
  kFetchRequest,
  kRes,
  kUpgradeOrConnect,
  kParser,
  kMaxHeaderSize,
  kMaxHeadersCount,
  kReusedSocket,
  kOptions,
  kTimeoutTimer,
  kEmitState,
  ClientRequestEmitState,
  kSignal,
  kEmptyObject,
  getIsNextIncomingMessageHTTPS,
  setIsNextIncomingMessageHTTPS,
  typeSymbol,
  NodeHTTPIncomingRequestType,
  reqSymbol,
  callCloseCallback,
  emitCloseNTAndComplete,
  fakeSocketSymbol,
  kProxyConfig,
  checkShouldUseProxy,
  kBuiltInHttpsCreateConnection,
  kWaitForProxyTunnel,
} = require("internal/http");

const { Agent, globalAgent, kRequestOptions, kFetchSession, installListeners } = require("node:_http_agent");
const { IncomingMessage } = require("node:_http_incoming");
const { OutgoingMessage, FakeSocket } = require("node:_http_outgoing");

const globalReportError = globalThis.reportError;
const INVALID_PATH_REGEX = /[^\u0021-\u00ff]/;
const kPendingSocket = Symbol("kPendingSocket");
const kConnectionFailed = Symbol("kConnectionFailed");
const kDeferredSocketEmit = Symbol("kDeferredSocketEmit");

// Primordials
const ObjectAssign = Object.assign;
const RegExpPrototypeExec = RegExp.prototype.exec;
const StringPrototypeToUpperCase = String.prototype.toUpperCase;

const kClientFakeSockets = new WeakMap<any, any>();

function emitClientCloseNTAndComplete(self, deferFakeSocketClose = false) {
  const wasClosed = self._closed;
  emitCloseNTAndComplete(self);
  if (!wasClosed && !deferFakeSocketClose) {
    const socket = kClientFakeSockets.get(self);
    if (socket instanceof FakeSocket) {
      socket.emit("close");
    }
  }
}

function emitErrorEventNT(self, err) {
  if (self.destroyed) return;
  publishRequestError(self, err);
  if (self.listenerCount("error") > 0) {
    self.emit("error", err);
  }
}

function ClientRequest(input, options, cb) {
  if (!(this instanceof ClientRequest)) {
    return new (ClientRequest as any)(input, options, cb);
  }

  this.write = (chunk, encoding, callback) => {
    if (this.destroyed) return false;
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

    if (this.finished) {
      emitErrorNextTickIfErrorListenerNT(this, $ERR_STREAM_WRITE_AFTER_END(), callback);
      return false;
    }

    return write_(chunk, encoding, callback);
  };

  let writeCount = 0;
  let bytesWritten = 0;
  let corked = 0;
  let needDrain = false;
  let pendingCallbacks: Array<() => void> = [];
  let resolveNextChunk: ((end: boolean) => void) | undefined = _end => {};

  const flushPendingCallbacks = () => {
    if (pendingCallbacks.length === 0) return;
    const cbs = pendingCallbacks;
    pendingCallbacks = [];
    for (let i = 0; i < cbs.length; i++) cbs[i]();
  };

  Object.defineProperty(this, "writableCorked", {
    get: () => corked,
    configurable: true,
  });

  this.cork = function () {
    corked++;
  };

  this.uncork = function () {
    if (corked > 0) corked--;
    if (corked === 0 && !this.destroyed) {
      if (this[kBodyChunks]?.length > 0) {
        if (!fetching) {
          startFetch();
        }
        resolveNextChunk?.(false);
      } else if (needDrain) {
        needDrain = false;
        this.emit("drain");
        flushPendingCallbacks();
      }
    }
  };

  const getStrictContentLength = (): number | undefined => {
    if (
      !this.strictContentLength ||
      this._removedContLen ||
      this.chunkedEncoding ||
      this.hasHeader("transfer-encoding")
    ) {
      return undefined;
    }
    let contentLength = this._contentLength ?? this.getHeader("content-length");
    if (contentLength == null) return undefined;
    if (typeof contentLength === "string") {
      contentLength = parseInt(contentLength, 10);
    }
    if (typeof contentLength !== "number" || Number.isNaN(contentLength)) {
      return undefined;
    }
    return contentLength;
  };

  // Node sends headers + first chunk immediately on the first write(). We
  // defer by a tick so that `write(chunk); end();` in the same tick still
  // takes the non-duplex fast path via send(). If end() hasn't been called by
  // then, start the request in duplex mode so the server can respond while
  // the body stream stays open (docker-modem relies on this for
  // `container.exec` with stdin: true).
  function startFetchAfterFirstWriteNT(self) {
    if (!fetching && !self.destroyed && !self.finished) {
      startFetch();
    }
  }

  const pushChunk = chunk => {
    this[kBodyChunks].push(chunk);
    if (corked === 0) {
      if (writeCount > 1) {
        startFetch();
      } else if (writeCount === 1) {
        process.nextTick(startFetchAfterFirstWriteNT, this);
      }
      resolveNextChunk?.(false);
    }
  };

  const write_ = (chunk, encoding, callback, fromEnd = false) => {
    const hwm = this.writableHighWaterMark ?? (process.platform === "win32" ? 16 * 1024 : 64 * 1024);
    const canSkipReEncodingData =
      // UTF-8 string:
      (typeof chunk === "string" && (encoding === "utf-8" || encoding === "utf8" || !encoding)) ||
      // Buffer
      ($isTypedArrayView(chunk) && (!encoding || encoding === "buffer" || encoding === "utf-8"));
    let bodySize = 0;
    if (!canSkipReEncodingData) {
      chunk = Buffer.from(chunk, encoding);
      bodySize = chunk.length;
    } else {
      bodySize = typeof chunk === "string" ? Buffer.byteLength(chunk, encoding) : chunk.byteLength;
    }
    const expectedLength = getStrictContentLength();
    if (expectedLength !== undefined) {
      const total = bytesWritten + bodySize;
      if (fromEnd ? total !== expectedLength : total > expectedLength) {
        throw $ERR_HTTP_CONTENT_LENGTH_MISMATCH(
          `Response body's content-length of ${total} byte(s) does not match the content-length of ${expectedLength} byte(s) set in header`,
        );
      }
    }
    bytesWritten += bodySize;
    writeCount++;

    if (!this[kBodyChunks]) {
      this[kBodyChunks] = [];
    } else {
      for (let existing of this[kBodyChunks]) {
        bodySize += existing.length;
        if (bodySize >= hwm) {
          break;
        }
      }
    }
    pushChunk(chunk);

    const ok = bodySize < hwm;
    if (!ok) {
      needDrain = true;
      if (callback) pendingCallbacks.push(callback);
    } else if (callback) {
      callback();
    }
    return ok;
  };

  const oldEnd = this.end;

  this.end = function (chunk, encoding, callback) {
    oldEnd?.$call(this, chunk, encoding, callback);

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

    if (
      !this.finished &&
      (this._trailer || this.hasHeader("trailer")) &&
      (this.chunkedEncoding !== true || this.hasHeader("content-length"))
    ) {
      throw $ERR_HTTP_TRAILER_INVALID("Trailers are invalid with this transfer encoding");
    }

    if (chunk === null) {
      chunk = undefined;
    }

    if (chunk !== undefined) {
      if (this.finished) {
        emitErrorNextTickIfErrorListenerNT(this, $ERR_STREAM_WRITE_AFTER_END(), callback);
        return this;
      }

      write_(chunk, encoding, null, true);
    } else if (this.finished) {
      if (callback) {
        if (!this.writableFinished) {
          this.on("finish", callback);
        } else {
          callback($ERR_STREAM_ALREADY_FINISHED("end"));
        }
      }
    } else {
      const expectedLength = getStrictContentLength();
      if (expectedLength !== undefined && bytesWritten !== expectedLength) {
        throw $ERR_HTTP_CONTENT_LENGTH_MISMATCH(
          `Response body's content-length of ${bytesWritten} byte(s) does not match the content-length of ${expectedLength} byte(s) set in header`,
        );
      }
    }

    if (callback) {
      this.once("finish", callback);
    }

    if (!this.finished) {
      send();
      resolveNextChunk?.(true);
    }

    return this;
  };

  this.flushHeaders = function () {
    if (!fetching) {
      startFetch();
    }
  };

  this.destroy = function (err?: Error) {
    if (this.destroyed) return this;
    this.destroyed = true;

    const res = this.res;
    const wasAborted = this[abortedSymbol];

    // If we're aborting, we don't care about any more response data.
    if (res) {
      res._dump();
    }

    this.finished = true;

    if (this.res && !this.res.complete) {
      this.res.emit("end");
    }

    // If request is destroyed we abort the current response
    if (!pendingSocket && !pendingProxyTunnel) {
      this[kAbortController]?.abort?.();
    }
    this.socket.destroy(err);

    if (!err && !res && !wasAborted && fetching) {
      const hangUpErr = new ConnResetException("socket hang up");
      process.nextTick(() => {
        publishRequestError(this, hangUpErr);
        if (this.listenerCount("error") > 0) {
          this.emit("error", hangUpErr);
        }
      });
    }

    return this;
  };

  this._ensureTls = () => {
    if (this[kTls] === null) this[kTls] = {};
    return this[kTls];
  };

  const socketCloseListener = () => {
    this.destroyed = true;

    const res = this.res;
    if (res) {
      // Socket closed before we emitted 'end' below.
      if (!res.complete) {
        res.destroy(new ConnResetException("aborted"));
      }
      if (!this._closed) {
        this._closed = true;
        callCloseCallback(this);
        this.emit("close");
        kClientFakeSockets.get(this)?.emit?.("close");
        cleanupAgentSocket();
      }
      if (!res.aborted && res.readable) {
        res.push(null);
      }
    } else if (!this._closed) {
      this._closed = true;
      callCloseCallback(this);
      this.emit("close");
      this.socket?.emit?.("close");
      cleanupAgentSocket();
    }
  };

  const onAbort = (_err?: Error) => {
    this[kClearTimeout]?.();
    socketCloseListener();
    if (!this[abortedSymbol] && !this?.res?.complete) {
      process.nextTick(emitAbortNextTick, this);
      this[abortedSymbol] = true;
    }
  };

  let fetching = false;
  let pendingSocket = false;
  let connectionFailed = false;
  let deferredFinishEmit = false;
  let pendingProxyTunnel = false;
  let agentSocket: any = undefined;
  let agentSocketSawSession = false;
  let agentSocketSessionReused = false;

  const flushDeferredSocketEvents = () => {
    if (this[kDeferredSocketEmit]) {
      this[kDeferredSocketEmit] = false;
      process.nextTick(emitContinueAndSocketNT, this);
    }
    if (deferredFinishEmit) {
      deferredFinishEmit = false;
      process.nextTick(emitFinishAndDeferredCloseNT);
    }
  };

  const cleanupAgentSocket = (emitFakeSocketClose = false) => {
    if (!agentSocket) return;
    const s = agentSocket;
    agentSocket = undefined;
    const fakeSocket = kClientFakeSockets.get(this);
    const emitFakeClose = () => {
      if (emitFakeSocketClose && fakeSocket instanceof FakeSocket) {
        fakeSocket.emit("close");
      }
    };
    if (s.destroyed) {
      emitFakeClose();
      return;
    }
    const connectionHeader = this.res?.headers?.connection;
    const serverClose = typeof connectionHeader === "string" && connectionHeader.toLowerCase() === "close";
    if (this[kAgent]?.keepAlive && this.shouldKeepAlive && !serverClose && !this.destroyed) {
      s.emit("free");
      if (s.destroyed) {
        s.once("close", emitFakeClose);
      } else {
        if (fakeSocket instanceof FakeSocket) {
          fakeSocket.emit("free");
        }
        emitFakeClose();
      }
    } else if (typeof s.destroy === "function") {
      if (emitFakeSocketClose && fakeSocket instanceof FakeSocket) {
        s.once("close", emitFakeClose);
      }
      if (
        !agentSocketSawSession &&
        !this.destroyed &&
        s.encrypted &&
        !s.isSessionReused?.() &&
        typeof s.listenerCount === "function" &&
        s.listenerCount("session") > 0
      ) {
        let settled = false;
        const finishDestroy = () => {
          if (settled) return;
          settled = true;
          clearTimeout(timer);
          s.removeListener("session", finishDestroy);
          if (!s.destroyed) s.destroy();
        };
        const timer = setTimeout(finishDestroy, 10);
        timer.unref?.();
        s.once("session", finishDestroy);
      } else {
        s.destroy();
      }
    } else {
      emitFakeClose();
    }
  };

  const startFetch = (customBody?) => {
    if (fetching) {
      return false;
    }

    fetching = true;

    // Every entry point that dispatches the request (send(), flushHeaders(),
    // and the write() → pushChunk paths) must have an AbortController wired
    // up before the fetch starts so that req.abort()/req.destroy()/timeouts
    // and options.signal can cancel the in-flight request. Centralise that
    // here so new callers cannot forget it.
    if (!this[kAbortController]) {
      this[kAbortController] = new AbortController();
      this[kAbortController].signal.addEventListener("abort", onAbort, { once: true });
    }

    if (this[kSignal]?.aborted) {
      fetching = false;
      this[kPendingSocket] = false;
      this[kAbortController].abort(this[kSignal].reason);
      this[kClearTimeout]?.();
      this.destroy(this[kSignal].reason);
      maybeEmitClose();
      return false;
    }

    const method = this[kMethod];

    let keepalive = true;
    const agentKeepalive = this[kAgent]?.keepAlive;
    if (agentKeepalive !== undefined) {
      keepalive = agentKeepalive;
    }

    const protocol = this[kProtocol];
    const path = this[kPath];
    let host = this[kHost];

    const connHeader = this.getHeader("connection");
    const upgradeHeader = this.getHeader("upgrade");
    const isUpgrade =
      method !== "CONNECT" &&
      (typeof connHeader === "string"
        ? /\bupgrade\b/i.test(connHeader)
        : Array.isArray(connHeader) && connHeader.some(v => typeof v === "string" && /\bupgrade\b/i.test(v))) &&
      (Array.isArray(upgradeHeader) ? upgradeHeader.length > 0 : Boolean(upgradeHeader)) &&
      this.listenerCount("upgrade") > 0;
    const hasInfoListener = this.listenerCount("information") > 0;

    if (method === "CONNECT" || isUpgrade || hasInfoListener) {
      this[kUpgradeOrConnect] = true;
      const net = require("node:net");
      const port = Number(this[kPort]) || (protocol === "https:" ? 443 : 80);
      const connectOpts = this[kSocketPath] ? { path: this[kSocketPath] } : { host, port };
      const upgradeAgent = method !== "CONNECT" ? this[kAgent] : undefined;
      const agentReqOpts = upgradeAgent
        ? {
            __proto__: null,
            ...upgradeAgent.options,
            ...connectOpts,
            ...(this[kSocketPath] ? { socketPath: this[kSocketPath] } : undefined),
          }
        : undefined;
      const agentName =
        upgradeAgent && typeof upgradeAgent.getName === "function" ? upgradeAgent.getName(agentReqOpts) : undefined;
      let socket;
      if (upgradeAgent && agentName !== undefined) {
        const freeList = upgradeAgent.freeSockets?.[agentName];
        if (Array.isArray(freeList) && freeList.length > 0) {
          while (freeList.length > 0) {
            const candidate = upgradeAgent.scheduling === "fifo" ? freeList.shift() : freeList.pop();
            if (candidate && (candidate.destroyed || candidate.readableLength > 0 || candidate.readableEnded)) {
              if (!candidate.destroyed) candidate.destroy();
              continue;
            }
            socket = candidate;
            break;
          }
          if (freeList.length === 0) {
            delete upgradeAgent.freeSockets[agentName];
          }
          if (socket) {
            upgradeAgent.reuseSocket?.(socket, this);
            this.reusedSocket = true;
            if (upgradeAgent.sockets) {
              upgradeAgent.sockets[agentName] ||= [];
              upgradeAgent.sockets[agentName].push(socket);
            }
            socket._httpMessage = this;
          }
        }
      }
      if (!socket) {
        socket =
          protocol === "https:"
            ? tlsModule().connect({ ...this[kTls], ...connectOpts })
            : net.connect(connectOpts);
        if (upgradeAgent && agentName !== undefined && socket && typeof socket === "object") {
          socket._httpMessage = this;
          if (upgradeAgent.sockets) {
            upgradeAgent.sockets[agentName] ||= [];
            upgradeAgent.sockets[agentName].push(socket);
          }
          if (typeof upgradeAgent.totalSocketCount === "number") {
            upgradeAgent.totalSocketCount++;
          }
          if (typeof upgradeAgent.removeSocket === "function") {
            installListeners(upgradeAgent, socket, agentReqOpts);
          }
        }
      }
      this.socket = socket;
      if (this[kPendingSocket]) {
        this[kPendingSocket] = false;
        flushDeferredSocketEvents();
      }
      const rawHeaders = this.getHeaders();
      let headStr = `${method} ${path} HTTP/1.1\r\n`;
      if (!this.hasHeader("host")) {
        const hostHeader =
          method === "CONNECT"
            ? path
            : `${isIPv6(host) ? `[${host}]` : host}${this[kUseDefaultPort] ? "" : `:${port}`}`;
        headStr += `Host: ${hostHeader}\r\n`;
      }
      for (const k in rawHeaders) {
        const v = rawHeaders[k];
        if (v === undefined) continue;
        if (Array.isArray(v)) {
          for (let i = 0; i < v.length; i++) headStr += `${k}: ${v[i]}\r\n`;
        } else {
          headStr += `${k}: ${v}\r\n`;
        }
      }
      headStr += "\r\n";

      let buf = Buffer.alloc(0);
      const onError = (err: Error) => {
        if (!this.destroyed) {
          this.destroyed = true;
          publishRequestError(this, err);
          this.emit("error", err);
          maybeEmitClose();
        }
      };
      const onData = (chunk: Buffer) => {
        buf = buf.length === 0 ? chunk : Buffer.concat([buf, chunk]);
        while (true) {
          const idx = buf.indexOf("\r\n\r\n");
          if (idx === -1) return;
          const headerPart = buf.subarray(0, idx).toString("latin1");
          const head = buf.subarray(idx + 4);
          const lines = headerPart.split("\r\n");
          const statusMatch = /^HTTP\/(\d+\.\d+)\s+(\d+)(?:\s+(.*))?$/.exec(lines[0] || "");
          const httpVersion = statusMatch ? statusMatch[1] : "1.1";
          const statusCode = statusMatch ? Number(statusMatch[2]) : 200;
          const statusMessage = statusMatch?.[3] || "";
          const headersObj = Object.create(null);
          const rawHeadersArr: string[] = [];
          for (let i = 1; i < lines.length; i++) {
            const colon = lines[i].indexOf(":");
            if (colon > 0) {
              const name = lines[i].slice(0, colon).trim();
              const val = lines[i].slice(colon + 1).trim();
              rawHeadersArr.push(name, val);
              const lower = name.toLowerCase();
              if (lower === "set-cookie") {
                const prev = headersObj[lower];
                if (prev !== undefined) prev.push(val);
                else headersObj[lower] = [val];
              } else {
                const prev = headersObj[lower];
                headersObj[lower] = prev !== undefined ? prev + ", " + val : val;
              }
            }
          }
          if (statusCode >= 100 && statusCode < 200 && statusCode !== 101 && method !== "CONNECT") {
            const verParts = httpVersion.split(".");
            this.emit("information", {
              httpVersion,
              httpVersionMajor: Number(verParts[0]),
              httpVersionMinor: Number(verParts[1]),
              statusCode,
              statusMessage,
              headers: headersObj,
              rawHeaders: rawHeadersArr,
            });
            buf = head;
            if (buf.length === 0) return;
            continue;
          }
          socket.removeListener("data", onData);
          socket.removeListener("error", onError);
          const res = new IncomingMessage(socket, {
            [reqSymbol]: this,
          });
          res.httpVersion = httpVersion;
          res.statusCode = statusCode;
          res.statusMessage = statusMessage;
          Object.defineProperty(res, "headers", {
            value: headersObj,
            writable: true,
            configurable: true,
            enumerable: true,
          });
          Object.defineProperty(res, "rawHeaders", {
            value: rawHeadersArr,
            writable: true,
            configurable: true,
            enumerable: true,
          });
          this.res = res;
          this[kClearTimeout]();
          if (method === "CONNECT") {
            if (this.listenerCount("connect") > 0) {
              this.emit("connect", res, socket, head);
            } else {
              socket.destroy();
            }
          } else if (res.statusCode === 101) {
            if (upgradeAgent) {
              socket.emit("agentRemove");
            }
            if (this.listenerCount("upgrade") > 0) {
              this.emit("upgrade", res, socket, head);
            } else {
              socket.destroy();
            }
          } else {
            if (head.length > 0) res.push(head);
            socket.on("data", c => res.push(c));
            socket.once("end", () => res.push(null));
            socket.once("error", err => res.emit("error", err));
            if (this.aborted || !this.emit("response", res)) {
              res._dump();
            }
            maybeEmitClose();
          }
          return;
        }
      };
      socket.on("error", onError);
      socket.on("data", onData);
      socket.write(headStr);
      return true;
    }

    const getURL = host => {
      if (isIPv6(host)) {
        host = `[${host}]`;
      }

      if (path.startsWith("http://") || path.startsWith("https://")) {
        return [path, `${protocol}//${host}${this[kUseDefaultPort] ? "" : ":" + this[kPort]}`];
      } else {
        let proxy: string | undefined;
        const url = `${protocol}//${host}${this[kUseDefaultPort] ? "" : ":" + this[kPort]}${path}`;
        // support agent proxy url/string for http/https
        try {
          // getters can throw
          const agentProxy = this[kAgent]?.proxy;
          // this should work for URL like objects and strings
          proxy = agentProxy?.href || agentProxy;
        } catch {}
        if (!proxy) {
          const proxyConfig = this[kAgent]?.[kProxyConfig];
          if (
            proxyConfig &&
            checkShouldUseProxy(proxyConfig, { host, port: this[kPort], socketPath: this[kSocketPath] })
          ) {
            proxy = proxyConfig.href;
          }
        }
        return [url, proxy];
      }
    };

    const go = (url, proxy, softFail = false, disableKeepalive = false, skipCheckServerIdentity = false) => {
      const tls =
        protocol === "https:"
          ? {
              ...this[kTls],
              serverName: this[kTls]?.servername,
              ...(skipCheckServerIdentity && typeof this[kTls]?.checkServerIdentity === "function"
                ? { checkServerIdentity: () => undefined }
                : undefined),
            }
          : undefined;

      const hasOwnCheckServerIdentity =
        typeof this[kAgent]?.options?.checkServerIdentity !== "function" &&
        typeof this[kTls]?.checkServerIdentity === "function";

      const fetchOptions: any = {
        method,
        headers: this.getHeaders(),
        redirect: "manual",
        signal: this[kAbortController]?.signal,
        // Timeouts are handled via this.setTimeout.
        timeout: false,
        // Disable auto gzip/deflate
        decompress: false,
        keepalive: disableKeepalive || hasOwnCheckServerIdentity ? false : keepalive,
      };
      let keepOpen = false;
      // no body and not finished
      const isDuplex = customBody === undefined && !this.finished;

      if (isDuplex) {
        fetchOptions.duplex = "half";
        keepOpen = true;
      }

      // Allow body for all methods when explicitly provided via req.write()/req.end()
      // This is needed for Node.js compatibility - Node allows GET requests with bodies
      if (customBody !== undefined) {
        fetchOptions.body = customBody;
      } else if (
        isDuplex &&
        // Normal case: non-GET/HEAD/OPTIONS can use streaming
        ((method !== "GET" && method !== "HEAD" && method !== "OPTIONS") ||
          // Special case: GET/HEAD/OPTIONS with already-queued chunks should also stream
          this[kBodyChunks]?.length > 0)
      ) {
        const self = this;
        fetchOptions.body = async function* () {
          while (self[kBodyChunks]?.length > 0) {
            yield self[kBodyChunks].shift();
          }

          if (needDrain && self[kBodyChunks]?.length === 0) {
            needDrain = false;
            self.emit("drain");
            flushPendingCallbacks();
          }

          while (!self.finished) {
            yield await new Promise(resolve => {
              resolveNextChunk = end => {
                resolveNextChunk = undefined;
                if (end) {
                  resolve(undefined);
                } else {
                  resolve(self[kBodyChunks].shift());
                }
              };
            });

            if (needDrain && self[kBodyChunks]?.length === 0) {
              needDrain = false;
              self.emit("drain");
              flushPendingCallbacks();
            }
          }

          while (self[kBodyChunks]?.length > 0) {
            yield self[kBodyChunks].shift();
          }

          handleResponse?.();
        };
      }

      if (tls) {
        fetchOptions.tls = tls;
      }

      if (!!$debug) {
        fetchOptions.verbose = true;
      }

      if (proxy) {
        fetchOptions.proxy = proxy;
      }

      const socketPath = this[kSocketPath];

      if (socketPath) {
        fetchOptions.unix = socketPath;
      }

      const agent = this[kAgent];
      if (
        !hasOwnCheckServerIdentity &&
        agent &&
        agent !== globalAgent &&
        !(agent.createConnection?.[kBuiltInHttpsCreateConnection] && agent === httpsModule().globalAgent)
      ) {
        fetchOptions.session = agent[kFetchSession] ??= new Bun.FetchSession();
      }

      if (proxy && protocol === "https:") {
        pendingProxyTunnel = true;
      }

      //@ts-ignore
      this[kFetchRequest] = nodeHttpClient(url, fetchOptions).then(response => {
        pendingProxyTunnel = false;
        if (this.aborted || this.destroyed) {
          maybeEmitClose();
          return;
        }

        handleResponse = () => {
          this[kFetchRequest] = null;
          this[kClearTimeout]();
          handleResponse = undefined;

          const isHTTPS = response.url.startsWith("https:");
          const prevIsHTTPS = getIsNextIncomingMessageHTTPS();
          setIsNextIncomingMessageHTTPS(isHTTPS);
          var res = (this.res = new IncomingMessage(response, {
            [typeSymbol]: NodeHTTPIncomingRequestType.FetchResponse,
            [reqSymbol]: this,
          }));
          setIsNextIncomingMessageHTTPS(prevIsHTTPS);
          if (
            typeof this.maxHeadersCount === "number" &&
            Number.isFinite(this.maxHeadersCount) &&
            this.maxHeadersCount > 0
          ) {
            const maxPairs = this.maxHeadersCount << 1;
            if (Array.isArray(res.rawHeaders) && res.rawHeaders.length > maxPairs) {
              const truncated = res.rawHeaders.slice(0, maxPairs);
              res.rawHeaders = truncated;
              const headers = Object.create(null);
              for (let i = 0; i + 1 < truncated.length; i += 2) {
                const key = String(truncated[i]).toLowerCase();
                const value = String(truncated[i + 1]);
                if (key === "set-cookie") {
                  const existing = headers[key];
                  if (existing !== undefined) {
                    existing.push(value);
                  } else {
                    headers[key] = [value];
                  }
                } else {
                  const existing = headers[key];
                  if (existing !== undefined) {
                    headers[key] = existing + ", " + value;
                  } else {
                    headers[key] = value;
                  }
                }
              }
              res.headers = headers;
            }
          }
          if (isHTTPS && res.socket) {
            res.socket.authorized = this[kTls]?.rejectUnauthorized !== false;
            if (typeof agentSocket?.isSessionReused === "function") {
              const sock = agentSocket;
              res.socket.isSessionReused = () => agentSocketSessionReused || sock.isSessionReused();
            } else if (typeof res.socket.isSessionReused !== "function") {
              res.socket.isSessionReused = () => false;
            }
          }
          res.req = this;
          res._eventsCount = 0;
          process.nextTick(
            (self, res) => {
              // If the user did not listen for the 'response' event, then they
              // can't possibly read the data, so we ._dump() it into the void
              // so that the socket doesn't hang there in a paused state.
              const contentLength = res.headers["content-length"];
              if (contentLength && isNaN(Number(contentLength))) {
                emitErrorEventNT(self, $HPE_UNEXPECTED_CONTENT_LENGTH("Parse Error"));

                res.complete = true;
                maybeEmitClose();
                return;
              }
              try {
                if (self.aborted || !self.emit("response", res)) {
                  res._dump();
                }
              } finally {
                if (self.finished) {
                  maybeEmitClose();
                } else {
                  // Request body is still streaming (duplex); emitting
                  // 'prefinish'/'close' now would fire before 'finish' (or
                  // with no 'finish' at all). Defer until req.end() runs
                  // and send() schedules maybeEmitFinish().
                  deferredRequestClose = true;
                }
                if (res.statusCode === 304) {
                  res.complete = true;
                  // maybeEmitClose() already ran above (finished) or is
                  // deferred via deferredRequestClose (duplex) — no need to
                  // call it again and bypass the self.finished gate.
                  return;
                }
              }
            },
            this,
            res,
          );
        };

        // Emit the response as soon as headers arrive, even when the request
        // body is still being streamed (duplex mode). Node.js emits 'response'
        // independently of whether req.end() has been called.
        handleResponse();

        onEnd();
      });

      if (!softFail) {
        // Don't emit an error if we're iterating over multiple possible addresses and we haven't reached the end yet.
        // This is for the happy eyeballs implementation.
        this[kFetchRequest]
          .catch(err => {
            pendingProxyTunnel = false;
            if (err.code === "ConnectionRefused") {
              err = new Error("ECONNREFUSED");
              err.code = "ECONNREFUSED";
            } else if ((err.code === "ConnectionClosed" || err.code === "ECONNRESET") && protocol === "https:") {
              err = new ConnResetException(
                "Client network socket disconnected before secure TLS connection was established",
              );
            } else if (err.code === "ConnectionClosed" || err.code === "ECONNRESET") {
              err = new ConnResetException("socket hang up");
            } else if (err.code === "InvalidContentLength") {
              err = $HPE_UNEXPECTED_CONTENT_LENGTH("Parse Error");
            } else if (err.code === "InvalidHTTPResponse") {
              err = $HPE_INVALID_HEADER_TOKEN("Parse Error: Invalid header token encountered");
            } else if (
              err.code === "EPROTO" &&
              typeof err.message === "string" &&
              err.message.includes("NO_RENEGOTIATION")
            ) {
              err.code = "ERR_SSL_NO_RENEGOTIATION";
            }
            // Node treats AbortError separately.
            // The "abort" listener on the abort controller should have called this
            if (isAbortError(err)) {
              return;
            }

            if (!!$debug) globalReportError(err);

            publishRequestError(this, err);
            try {
              this.emit("error", err);
            } catch (_err) {
              void _err;
            }
            maybeEmitClose();
          })
          .finally(() => {
            if (!keepOpen) {
              fetching = false;
              this[kFetchRequest] = null;
              this[kClearTimeout]();
            }
          });
      }

      return this[kFetchRequest];
    };

    const reqOptions = {
      ...this[kAgent]?.connectOpts,
      ...options,
      ...this[kAgent]?.options,
      protocol: this[kProtocol],
      host,
      port: this[kPort],
      path: this[kSocketPath] || undefined,
    };

    const emitConnectionError = err => {
      connectionFailed = true;
      this[kConnectionFailed] = true;
      if (!!$debug) globalReportError(err);
      if (err?.code === "ERR_PROXY_TUNNEL") {
        if (err.proxyTunnelTimeout) {
          this.emit("timeout");
        } else {
          publishRequestError(this, err);
          try {
            this.emit("error", err);
          } catch (_err) {
            void _err;
          }
        }
        if (!this._closed) {
          process.nextTick(emitClientCloseNTAndComplete, this);
          if (agentSocket) {
            process.nextTick(cleanupAgentSocket);
          }
        }
      } else {
        process.nextTick(
          (self, err) => {
            publishRequestError(self, err);
            try {
              self.emit("error", err);
            } catch (_err) {
              void _err;
            }
            if (!self._closed) {
              emitClientCloseNTAndComplete(self);
            }
          },
          this,
          err,
        );
      }
    };

    const sendOverSocket = (resolvedSocket: any) => {
      this.socket = resolvedSocket;
      const port = Number(this[kPort]) || (protocol === "https:" ? 443 : 80);
      const rawHeaders = this.getHeaders();
      let headStr = `${method} ${path} HTTP/1.1\r\n`;
      if (!this.hasHeader("host")) {
        const hostHeader = `${isIPv6(host) ? `[${host}]` : host}${this[kUseDefaultPort] ? "" : `:${port}`}`;
        headStr += `Host: ${hostHeader}\r\n`;
      }
      if (!this.hasHeader("connection")) {
        headStr += `Connection: ${this[kAgent]?.keepAlive && this.shouldKeepAlive ? "keep-alive" : "close"}\r\n`;
      }
      const bodyChunks = this[kBodyChunks];
      if (
        bodyChunks?.length > 0 &&
        this.finished &&
        !this.hasHeader("content-length") &&
        !this.hasHeader("transfer-encoding")
      ) {
        let totalLen = 0;
        for (let i = 0; i < bodyChunks.length; i++) {
          const c = bodyChunks[i];
          totalLen += typeof c === "string" ? Buffer.byteLength(c) : c.byteLength;
        }
        headStr += `Content-Length: ${totalLen}\r\n`;
      }
      for (const k in rawHeaders) {
        const v = rawHeaders[k];
        if (v === undefined) continue;
        if (Array.isArray(v)) {
          for (let i = 0; i < v.length; i++) headStr += `${k}: ${v[i]}\r\n`;
        } else {
          headStr += `${k}: ${v}\r\n`;
        }
      }
      headStr += "\r\n";

      let buf = Buffer.alloc(0);
      let gotResponse = false;
      let errored = false;
      const onError = (err: Error) => {
        if (errored) return;
        errored = true;
        resolvedSocket.removeListener("data", onData);
        resolvedSocket.removeListener("close", onClose);
        if (!this.destroyed) {
          this.destroyed = true;
          publishRequestError(this, err);
          this.emit("error", err);
          maybeEmitClose();
        }
      };
      const onClose = () => {
        if (!gotResponse && !errored && !resolvedSocket._hadError) {
          onError(new ConnResetException("socket hang up"));
        }
      };
      const onData = (chunk: Buffer) => {
        buf = buf.length === 0 ? chunk : Buffer.concat([buf, chunk]);
        while (true) {
          const idx = buf.indexOf("\r\n\r\n");
          if (idx === -1) return;
          const headerPart = buf.subarray(0, idx).toString("latin1");
          const head = buf.subarray(idx + 4);
          const lines = headerPart.split("\r\n");
          const statusMatch = /^HTTP\/(\d+\.\d+)\s+(\d+)(?:\s+(.*))?$/.exec(lines[0] || "");
          const httpVersion = statusMatch ? statusMatch[1] : "1.1";
          const statusCode = statusMatch ? Number(statusMatch[2]) : 200;
          const statusMessage = statusMatch?.[3] || "";
          const headersObj = Object.create(null);
          const rawHeadersArr: string[] = [];
          for (let i = 1; i < lines.length; i++) {
            const colon = lines[i].indexOf(":");
            if (colon > 0) {
              const headerName = lines[i].slice(0, colon).trim();
              const val = lines[i].slice(colon + 1).trim();
              rawHeadersArr.push(headerName, val);
              const lower = headerName.toLowerCase();
              if (lower === "set-cookie") {
                const prev = headersObj[lower];
                if (prev !== undefined) prev.push(val);
                else headersObj[lower] = [val];
              } else {
                const prev = headersObj[lower];
                headersObj[lower] = prev !== undefined ? prev + ", " + val : val;
              }
            }
          }
          if (statusCode >= 100 && statusCode < 200 && statusCode !== 101) {
            const verParts = httpVersion.split(".");
            this.emit("information", {
              httpVersion,
              httpVersionMajor: Number(verParts[0]),
              httpVersionMinor: Number(verParts[1]),
              statusCode,
              statusMessage,
              headers: headersObj,
              rawHeaders: rawHeadersArr,
            });
            buf = head;
            if (buf.length === 0) return;
            continue;
          }
          gotResponse = true;
          resolvedSocket.removeListener("data", onData);
          resolvedSocket.removeListener("error", onError);
          resolvedSocket.removeListener("close", onClose);
          const res = new IncomingMessage(resolvedSocket, {
            [reqSymbol]: this,
          });
          res.httpVersion = httpVersion;
          res.statusCode = statusCode;
          res.statusMessage = statusMessage;
          Object.defineProperty(res, "headers", {
            value: headersObj,
            writable: true,
            configurable: true,
            enumerable: true,
          });
          Object.defineProperty(res, "rawHeaders", {
            value: rawHeadersArr,
            writable: true,
            configurable: true,
            enumerable: true,
          });
          this.res = res;
          this[kClearTimeout]();

          const noBody =
            method === "HEAD" || statusCode === 204 || statusCode === 304 || (statusCode >= 100 && statusCode < 200);
          const teHeader = headersObj["transfer-encoding"];
          const isChunked = !noBody && typeof teHeader === "string" && /\bchunked\b/i.test(teHeader);
          const clHeader = headersObj["content-length"];
          const parsedCL = !noBody && !isChunked && clHeader !== undefined ? Number(clHeader) : NaN;
          const hasContentLength = Number.isInteger(parsedCL) && parsedCL >= 0;

          if (
            (!noBody && !isChunked && !hasContentLength) ||
            (httpVersion === "1.0" && headersObj["connection"]?.toLowerCase() !== "keep-alive")
          ) {
            this.shouldKeepAlive = false;
          }

          let bodyDone = false;
          let remaining = hasContentLength ? parsedCL : 0;
          let chunkBuf = Buffer.alloc(0);
          let chunkState = 0; // 0: size line, 1: data, 2: trailing \r\n after data, 3: trailers
          let chunkRemaining = 0;

          const detachBodyListeners = () => {
            resolvedSocket.removeListener("data", onBodyData);
            resolvedSocket.removeListener("end", onBodyEnd);
            resolvedSocket.removeListener("error", onBodyError);
            resolvedSocket.removeListener("close", onBodyClose);
          };

          const finishBody = (leftover?: Buffer) => {
            if (bodyDone) return;
            bodyDone = true;
            detachBodyListeners();
            if (leftover && leftover.length > 0) {
              resolvedSocket.unshift(leftover);
            }
            res.push(null);
          };

          const processChunked = (data: Buffer) => {
            if (data.length > 0) {
              chunkBuf = chunkBuf.length === 0 ? data : Buffer.concat([chunkBuf, data]);
            }
            while (chunkBuf.length > 0 && !bodyDone) {
              if (chunkState === 0) {
                const crlf = chunkBuf.indexOf("\r\n");
                if (crlf === -1) return;
                const sizeLine = chunkBuf.subarray(0, crlf).toString("latin1");
                const semi = sizeLine.indexOf(";");
                const sizeStr = (semi === -1 ? sizeLine : sizeLine.slice(0, semi)).trim();
                const size = parseInt(sizeStr, 16);
                chunkBuf = chunkBuf.subarray(crlf + 2);
                if (Number.isNaN(size) || size < 0) {
                  finishBody();
                  return;
                }
                if (size === 0) {
                  chunkState = 3;
                } else {
                  chunkRemaining = size;
                  chunkState = 1;
                }
              } else if (chunkState === 1) {
                if (chunkBuf.length <= chunkRemaining) {
                  res.push(chunkBuf);
                  chunkRemaining -= chunkBuf.length;
                  chunkBuf = Buffer.alloc(0);
                  if (chunkRemaining === 0) chunkState = 2;
                } else {
                  res.push(chunkBuf.subarray(0, chunkRemaining));
                  chunkBuf = chunkBuf.subarray(chunkRemaining);
                  chunkRemaining = 0;
                  chunkState = 2;
                }
              } else if (chunkState === 2) {
                if (chunkBuf.length < 2) return;
                chunkBuf = chunkBuf.subarray(2);
                chunkState = 0;
              } else if (chunkState === 3) {
                if (chunkBuf.length >= 2 && chunkBuf[0] === 0x0d && chunkBuf[1] === 0x0a) {
                  const leftover = chunkBuf.subarray(2);
                  chunkBuf = Buffer.alloc(0);
                  finishBody(leftover);
                  return;
                }
                const trailerEnd = chunkBuf.indexOf("\r\n\r\n");
                if (trailerEnd === -1) return;
                const leftover = chunkBuf.subarray(trailerEnd + 4);
                chunkBuf = Buffer.alloc(0);
                finishBody(leftover);
                return;
              }
            }
          };

          const onBodyData = (c: Buffer) => {
            if (bodyDone) return;
            if (hasContentLength) {
              if (c.length <= remaining) {
                if (c.length > 0) res.push(c);
                remaining -= c.length;
                if (remaining === 0) finishBody();
              } else {
                if (remaining > 0) res.push(c.subarray(0, remaining));
                const leftover = c.subarray(remaining);
                remaining = 0;
                finishBody(leftover);
              }
            } else if (isChunked) {
              processChunked(c);
            } else {
              res.push(c);
            }
          };

          const onBodyEnd = () => {
            finishBody();
          };

          const onBodyError = (err: Error) => {
            detachBodyListeners();
            res.emit("error", err);
            maybeEmitClose();
          };

          const onBodyClose = () => {
            if (!bodyDone) {
              finishBody();
            }
          };

          res.once("end", () => {
            res.complete = true;
            maybeEmitClose();
          });

          if (noBody) {
            finishBody(head);
          } else if (hasContentLength) {
            if (remaining === 0) {
              finishBody(head);
            } else if (head.length >= remaining) {
              res.push(head.subarray(0, remaining));
              const leftover = head.subarray(remaining);
              remaining = 0;
              finishBody(leftover);
            } else {
              if (head.length > 0) {
                res.push(head);
                remaining -= head.length;
              }
              resolvedSocket.on("data", onBodyData);
              resolvedSocket.once("end", onBodyEnd);
              resolvedSocket.once("error", onBodyError);
              resolvedSocket.once("close", onBodyClose);
            }
          } else if (isChunked) {
            if (head.length > 0) {
              processChunked(head);
            }
            if (!bodyDone) {
              resolvedSocket.on("data", onBodyData);
              resolvedSocket.once("end", onBodyEnd);
              resolvedSocket.once("error", onBodyError);
              resolvedSocket.once("close", onBodyClose);
            }
          } else {
            if (head.length > 0) res.push(head);
            resolvedSocket.on("data", onBodyData);
            resolvedSocket.once("end", onBodyEnd);
            resolvedSocket.once("error", onBodyError);
            resolvedSocket.once("close", onBodyClose);
          }

          if (this.aborted || !this.emit("response", res)) {
            res._dump();
          }
          return;
        }
      };
      resolvedSocket.on("error", onError);
      resolvedSocket.once("close", onClose);
      resolvedSocket.on("data", onData);
      resolvedSocket.write(headStr);
      if (this[kBodyChunks]?.length > 0) {
        for (let i = 0; i < this[kBodyChunks].length; i++) {
          resolvedSocket.write(this[kBodyChunks][i]);
        }
        this[kBodyChunks] = undefined;
      }
      flushDeferredSocketEvents();
    };

    const enqueueAgentRequest = (name, useDirectSocket = false) => {
      pendingSocket = true;
      this[kPendingSocket] = true;
      this[kRequestOptions] = reqOptions;
      const [url, proxy] = getURL(host);
      this.onSocket = once((socket, err) => {
        pendingSocket = false;
        this[kPendingSocket] = false;
        if (err || !socket) {
          emitConnectionError(err || new Error("No socket"));
          return;
        }
        if (this.destroyed || this.aborted) {
          if (typeof socket.destroy === "function") {
            socket.destroy();
          }
          maybeEmitClose();
          return;
        }
        if (socket._httpMessage && socket._httpMessage !== this) {
          this.reusedSocket = true;
        }
        socket._httpMessage = this;
        agentSocket = socket;
        if (useDirectSocket && !this[kAgent]?.[kProxyConfig] && typeof socket.write === "function") {
          sendOverSocket(socket);
          return;
        }
        go(url, this[kAgent]?.[kProxyConfig] ? undefined : proxy, false, false, !!agentSocket?.encrypted);
        flushDeferredSocketEvents();
      });
      this[kAgent].requests[name] ||= [];
      this[kAgent].requests[name].push(this);
    };

    const customAddRequest =
      typeof this[kAgent]?.addRequest === "function" && this[kAgent].addRequest !== Agent.prototype.addRequest;

    if (customAddRequest) {
      const [url, proxy] = getURL(host);
      pendingSocket = true;
      this[kPendingSocket] = true;
      this.onSocket = once((socket, err) => {
        pendingSocket = false;
        this[kPendingSocket] = false;
        if (err || !socket) {
          emitConnectionError(err || new Error("No socket"));
          return;
        }
        if (this.destroyed || this.aborted) {
          if (typeof socket.destroy === "function") {
            socket.destroy();
          }
          maybeEmitClose();
          return;
        }
        agentSocket = socket;
        if (protocol === "https:" && socket._rejectUnauthorized === false && this[kTls]?.rejectUnauthorized === undefined) {
          this._ensureTls().rejectUnauthorized = false;
        }
        go(url, proxy, false);
        flushDeferredSocketEvents();
      });
      try {
        this[kAgent].addRequest(this, reqOptions);
      } catch (err) {
        pendingSocket = false;
        this[kPendingSocket] = false;
        connectionFailed = true;
        this[kConnectionFailed] = true;
        if (!!$debug) globalReportError(err);
        process.nextTick(
          (self, err) => {
            publishRequestError(self, err);
            try {
              self.emit("error", err);
            } catch (_err) {
              void _err;
            }
            if (!self._closed) {
              emitClientCloseNTAndComplete(self);
            }
          },
          this,
          err,
        );
      }
      return true;
    }

    const customCreateSocket =
      typeof this[kAgent]?.createSocket === "function" && this[kAgent].createSocket !== Agent.prototype.createSocket;

    if (customCreateSocket) {
      const agent = this[kAgent];
      const name = typeof agent.getName === "function" ? agent.getName(reqOptions) : undefined;
      const maxSockets = agent.maxSockets ?? Infinity;
      if (name !== undefined && (agent.sockets?.[name]?.length || 0) >= maxSockets) {
        enqueueAgentRequest(name);
        return true;
      }
      const [url, proxy] = getURL(host);
      pendingSocket = true;
      this[kPendingSocket] = true;
      try {
        agent.createSocket(
          this,
          reqOptions,
          once((err, _socket) => {
            pendingSocket = false;
            this[kPendingSocket] = false;
            if (err) {
              emitConnectionError(err);
              return;
            }
            if (this.destroyed || this.aborted) {
              if (_socket && typeof _socket.destroy === "function") {
                _socket.destroy();
              }
              maybeEmitClose();
              return;
            }
            agentSocket = _socket;
            if (protocol === "https:" && _socket?._rejectUnauthorized === false && this[kTls]?.rejectUnauthorized === undefined) {
              this._ensureTls().rejectUnauthorized = false;
            }
            go(url, this[kAgent]?.[kProxyConfig] || _socket?.encrypted ? undefined : proxy, false);
            flushDeferredSocketEvents();
          }),
        );
      } catch (err) {
        pendingSocket = false;
        this[kPendingSocket] = false;
        connectionFailed = true;
        this[kConnectionFailed] = true;
        if (!!$debug) globalReportError(err);
        process.nextTick(
          (self, err) => {
            publishRequestError(self, err);
            try {
              self.emit("error", err);
            } catch (_err) {
              void _err;
            }
            if (!self._closed) {
              emitClientCloseNTAndComplete(self);
            }
          },
          this,
          err,
        );
      }
      return true;
    }

    const ownCreateConnection = typeof options.createConnection === "function" ? options.createConnection : undefined;
    const agentForCustom = this[kAgent];
    const isBuiltInHttps = !!agentForCustom?.createConnection?.[kBuiltInHttpsCreateConnection];
    const hasCustomCheckServerIdentity = typeof this[kTls]?.checkServerIdentity === "function";
    const isNonGlobalAgent =
      !!agentForCustom &&
      agentForCustom !== globalAgent &&
      !(isBuiltInHttps && agentForCustom === httpsModule().globalAgent);
    const hasExternalFreeListener =
      isNonGlobalAgent &&
      typeof agentForCustom.listenerCount === "function" &&
      agentForCustom.listenerCount("free") > 1;
    const hasAgentFreeSocket =
      isNonGlobalAgent &&
      !!agentForCustom.freeSockets &&
      typeof agentForCustom.getName === "function" &&
      Array.isArray(agentForCustom.freeSockets[agentForCustom.getName(reqOptions)]) &&
      agentForCustom.freeSockets[agentForCustom.getName(reqOptions)].length > 0;
    const customCreateConnection =
      !!ownCreateConnection ||
      (typeof agentForCustom?.createConnection === "function" &&
        agentForCustom.createConnection !== Agent.prototype.createConnection &&
        (!isBuiltInHttps || !!agentForCustom?.[kProxyConfig] || hasCustomCheckServerIdentity)) ||
      hasExternalFreeListener ||
      hasAgentFreeSocket ||
      (isNonGlobalAgent && !!agentForCustom.keepAlive);

    if (customCreateConnection) {
      const agent = this[kAgent];
      const name = typeof agent.getName === "function" ? agent.getName(reqOptions) : undefined;
      reqOptions._agentKey = name;
      const [url, proxy] = getURL(host);
      const freeList = name !== undefined ? agent.freeSockets?.[name] : undefined;
      if (Array.isArray(freeList) && freeList.length > 0) {
        let socket;
        while (freeList.length > 0) {
          const candidate = agent.scheduling === "fifo" ? freeList.shift() : freeList.pop();
          if (candidate && (candidate.destroyed || candidate.readableLength > 0 || candidate.readableEnded)) {
            if (!candidate.destroyed) candidate.destroy();
            continue;
          }
          socket = candidate;
          break;
        }
        if (freeList.length === 0) {
          delete agent.freeSockets[name];
        }
        if (socket) {
          agent.reuseSocket?.(socket, this);
          this.reusedSocket = true;
          if (agent.sockets) {
            agent.sockets[name] ||= [];
            agent.sockets[name].push(socket);
          }
          socket._httpMessage = this;
          agentSocket = socket;
          this[kPendingSocket] = false;
          if (!agent?.[kProxyConfig] && typeof socket.write === "function") {
            sendOverSocket(socket);
            return true;
          }
          go(url, undefined, false, !this.reusedSocket, true);
          flushDeferredSocketEvents();
          return true;
        }
      }
      const maxSockets = agent.maxSockets ?? Infinity;
      const maxTotalSockets = agent.maxTotalSockets ?? Infinity;
      const atPerHostLimit = name !== undefined && (agent.sockets?.[name]?.length || 0) >= maxSockets;
      const atTotalLimit = typeof agent.totalSocketCount === "number" && agent.totalSocketCount >= maxTotalSockets;
      if (atPerHostLimit || atTotalLimit) {
        if (!atPerHostLimit && atTotalLimit && agent.freeSockets) {
          const keys = Object.keys(agent.freeSockets);
          for (let i = 0; i < keys.length; i++) {
            const key = keys[i];
            const list = agent.freeSockets[key];
            if (Array.isArray(list) && list.length > 0) {
              const s = list.shift();
              if (list.length === 0) {
                delete agent.freeSockets[key];
              }
              if (s && typeof s.destroy === "function") {
                s.destroy();
              }
              if (agent[kFetchSession]) {
                agent[kFetchSession].close();
                agent[kFetchSession] = undefined;
              }
              break;
            }
          }
        }
        if (
          (name !== undefined && (agent.sockets?.[name]?.length || 0) >= maxSockets) ||
          (typeof agent.totalSocketCount === "number" && agent.totalSocketCount >= maxTotalSockets)
        ) {
          if (name !== undefined) {
            enqueueAgentRequest(name, true);
            return true;
          }
        }
      }
      pendingSocket = true;
      this[kPendingSocket] = true;
      let reservedTotalSocketCount = false;
      try {
        let socket;
        let settled = false;
        const onSocketError = err => {
          cleanupSocket();
          onCreateConnection(err);
        };
        const onSecureConnect = () => {
          cleanupSocket();
          onCreateConnection(null, socket);
        };
        const cleanupSocket = () => {
          if (socket && typeof socket.removeListener === "function") {
            socket.removeListener("error", onSocketError);
            socket.removeListener("secureConnect", onSecureConnect);
          }
        };
        const onCreateConnection = once((err, _socket) => {
          pendingSocket = false;
          this[kPendingSocket] = false;
          settled = true;
          cleanupSocket();
          const resolvedSocket = _socket || socket;
          if (err) {
            if (reservedTotalSocketCount && typeof agent.totalSocketCount === "number") {
              agent.totalSocketCount--;
              reservedTotalSocketCount = false;
            }
            if (name !== undefined && agent.sockets?.[name]?.length === 0) {
              delete agent.sockets[name];
            }
            emitConnectionError(err);
            return;
          }
          if (this.destroyed || this.aborted) {
            if (reservedTotalSocketCount && typeof agent.totalSocketCount === "number") {
              agent.totalSocketCount--;
              reservedTotalSocketCount = false;
            }
            if (name !== undefined && agent.sockets?.[name]?.length === 0) {
              delete agent.sockets[name];
            }
            if (resolvedSocket && typeof resolvedSocket.destroy === "function") {
              resolvedSocket.destroy();
            }
            maybeEmitClose();
            return;
          }
          if (resolvedSocket && typeof resolvedSocket === "object") {
            resolvedSocket._httpMessage = this;
            if (name !== undefined && agent.sockets) {
              agent.sockets[name] ||= [];
              agent.sockets[name].push(resolvedSocket);
              if (!reservedTotalSocketCount && typeof agent.totalSocketCount === "number") {
                agent.totalSocketCount++;
              }
              reservedTotalSocketCount = false;
              if (typeof agent.removeSocket === "function") {
                installListeners(agent, resolvedSocket, reqOptions);
              }
            }
          }
          if (reservedTotalSocketCount && typeof agent.totalSocketCount === "number") {
            agent.totalSocketCount--;
            reservedTotalSocketCount = false;
          }
          agentSocket = resolvedSocket;
          agentSocketSawSession = false;
          agentSocketSessionReused = !!resolvedSocket?.isSessionReused?.();
          if (resolvedSocket && typeof resolvedSocket.once === "function") {
            resolvedSocket.once("session", () => {
              agentSocketSawSession = true;
            });
          }
          if ((ownCreateConnection || !agent?.[kProxyConfig]) && typeof resolvedSocket?.write === "function") {
            sendOverSocket(resolvedSocket);
            return;
          }
          go(url, undefined, false, false, !!agentSocket?.encrypted);
          flushDeferredSocketEvents();
        });
        if (name !== undefined && agent.sockets) {
          agent.sockets[name] ||= [];
        }
        if (typeof agent.totalSocketCount === "number") {
          agent.totalSocketCount++;
          reservedTotalSocketCount = true;
        }
        socket = ownCreateConnection
          ? ownCreateConnection(reqOptions, onCreateConnection)
          : agent.createConnection(reqOptions, onCreateConnection);
        const isConnectingTls = !!(socket && socket.encrypted && socket.secureConnecting);
        if (socket && !socket[kWaitForProxyTunnel] && !isConnectingTls) {
          onCreateConnection(null, socket);
        }
        const onSocketClose = () => {
          if (!settled && !socket._hadError) {
            onSocketError(new ConnResetException("socket hang up"));
          }
        };
        if (!settled && socket && typeof socket.on === "function") {
          socket.on("error", onSocketError);
          if (isConnectingTls && !socket[kWaitForProxyTunnel]) {
            socket.once("secureConnect", onSecureConnect);
            socket.once("close", onSocketClose);
          }
        }
      } catch (err) {
        if (reservedTotalSocketCount && typeof agent.totalSocketCount === "number") {
          agent.totalSocketCount--;
          reservedTotalSocketCount = false;
        }
        if (name !== undefined && agent.sockets?.[name]?.length === 0) {
          delete agent.sockets[name];
        }
        pendingSocket = false;
        this[kPendingSocket] = false;
        connectionFailed = true;
        this[kConnectionFailed] = true;
        if (!!$debug) globalReportError(err);
        process.nextTick(
          (self, err) => {
            publishRequestError(self, err);
            try {
              self.emit("error", err);
            } catch (_err) {
              void _err;
            }
            if (!self._closed) {
              emitClientCloseNTAndComplete(self);
            }
          },
          this,
          err,
        );
      }
      return true;
    }

    if (this[kPendingSocket]) {
      this[kPendingSocket] = false;
      flushDeferredSocketEvents();
    }

    if (isIP(host) || !options.lookup) {
      // Don't need to bother with lookup if it's already an IP address or no lookup function is provided.
      const [url, proxy] = getURL(host);
      go(url, proxy, false);
      return true;
    }

    const failLookup = err => {
      if (!!$debug) globalReportError(err);
      fetching = false;
      this[kFetchRequest] = null;
      this[kClearTimeout]?.();
      if (this.socket instanceof FakeSocket) {
        this.socket.connecting = false;
      }
      process.nextTick(
        (self, err) => {
          publishRequestError(self, err);
          try {
            self.emit("error", err);
          } catch (_err) {
            void _err;
          }
          maybeEmitClose();
        },
        this,
        err,
      );
    };

    const lookupSocket = this.socket;
    if (lookupSocket instanceof FakeSocket) {
      lookupSocket.connecting = true;
    }

    try {
      options.lookup(host, { all: true }, (err, results) => {
        if (err) {
          failLookup(err);
          return;
        }

        let candidates = results.sort((a, b) => b.family - a.family); // prefer IPv6

        const fail = (message, name, code, syscall) => {
          const error = new Error(message);
          error.name = name;
          error.code = code;
          error.syscall = syscall;
          failLookup(error);
        };

        if (candidates.length === 0) {
          fail("No records found", "DNSException", "ENOTFOUND", "getaddrinfo");
          return;
        }

        if (!this.hasHeader("Host")) {
          this.setHeader("Host", `${host}${this[kUseDefaultPort] ? "" : ":" + this[kPort]}`);
        }

        // When custom lookup resolves hostname to IP, preserve the original
        // hostname for TLS SNI and certificate verification.
        if (protocol === "https:" && !this[kTls]?.servername) {
          this._ensureTls().servername = host;
        }

        // We want to try all possible addresses, beginning with the IPv6 ones, until one succeeds.
        // All addresses except for the last are allowed to "soft fail" -- instead of reporting
        // an error to the user, we'll just skip to the next address.
        // The last address is required to work, and if it fails we'll throw an error.

        const iterate = () => {
          if (candidates.length === 0) {
            // If we get to this point, it means that none of the addresses could be connected to.
            fail(`connect ECONNREFUSED ${host}:${port}`, "Error", "ECONNREFUSED", "connect");
            return;
          }

          if (this.socket instanceof FakeSocket) {
            this.socket.connecting = false;
          }
          const [url, proxy] = getURL(candidates.shift().address);
          go(url, proxy, candidates.length > 0).catch(iterate);
        };

        iterate();
      });

      return true;
    } catch (err) {
      failLookup(err);
      return false;
    }
  };

  let onEnd = () => {};
  let handleResponse: (() => void) | undefined = () => {};
  // Set once handleResponse()'s nextTick has run and found the writable side
  // still open; send() uses this to emit 'close' in the correct order after
  // 'finish' once req.end() is eventually called.
  let deferredRequestClose = false;

  function emitFinishAndDeferredCloseNT() {
    if (connectionFailed) return;
    if (pendingSocket) {
      deferredFinishEmit = true;
      return;
    }
    maybeEmitFinish();
    if (deferredRequestClose) {
      deferredRequestClose = false;
      maybeEmitClose();
    }
  }

  const send = () => {
    this.finished = true;

    var body = this[kBodyChunks] && this[kBodyChunks].length > 1 ? new Blob(this[kBodyChunks]) : this[kBodyChunks]?.[0];

    try {
      if (!fetching && !body && (this.method === "GET" || this.method === "HEAD")) {
        const agent = this[kAgent];
        const isBuiltInHttps = !!agent?.createConnection?.[kBuiltInHttpsCreateConnection];
        const isNonGlobalAgent =
          !!agent && agent !== globalAgent && !(isBuiltInHttps && agent === httpsModule().globalAgent);
        if (
          typeof options.createConnection === "function" ||
          (typeof agent?.addRequest === "function" && agent.addRequest !== Agent.prototype.addRequest) ||
          (typeof agent?.createSocket === "function" && agent.createSocket !== Agent.prototype.createSocket) ||
          (typeof agent?.createConnection === "function" &&
            agent.createConnection !== Agent.prototype.createConnection &&
            !isBuiltInHttps) ||
          (isNonGlobalAgent && !!agent.keepAlive)
        ) {
          this[kPendingSocket] = true;
        }
        process.nextTick(() => {
          if (!fetching && !this.destroyed) {
            try {
              startFetch(body);
            } catch (err) {
              if (!!$debug) globalReportError(err);
              publishRequestError(this, err);
              this.emit("error", err);
            }
          }
        });
      } else {
        startFetch(body);
      }
      onEnd = () => {
        handleResponse?.();
      };
    } catch (err) {
      if (!!$debug) globalReportError(err);
      publishRequestError(this, err);
      this.emit("error", err);
    } finally {
      process.nextTick(emitFinishAndDeferredCloseNT);
    }
  };

  // --- For faking the events in the right order ---
  const maybeEmitSocket = () => {
    if (this.destroyed || this[kPendingSocket] || this[kConnectionFailed]) return;
    if (!(this[kEmitState] & (1 << ClientRequestEmitState.socket))) {
      this[kEmitState] |= 1 << ClientRequestEmitState.socket;
      this.emit("socket", this.socket);
    }
  };

  const maybeEmitPrefinish = () => {
    maybeEmitSocket();

    if (!(this[kEmitState] & (1 << ClientRequestEmitState.prefinish))) {
      this[kEmitState] |= 1 << ClientRequestEmitState.prefinish;
      this.emit("prefinish");
    }
  };

  const maybeEmitFinish = () => {
    maybeEmitPrefinish();

    if (!(this[kEmitState] & (1 << ClientRequestEmitState.finish))) {
      this[kEmitState] |= 1 << ClientRequestEmitState.finish;
      this.emit("finish");
    }
  };

  const maybeEmitClose = () => {
    maybeEmitPrefinish();

    if (!this._closed) {
      const hasAgentSocket = !!agentSocket;
      process.nextTick(emitClientCloseNTAndComplete, this, hasAgentSocket);
      if (hasAgentSocket) {
        process.nextTick(cleanupAgentSocket, true);
      }
    }
  };

  this.abort = () => {
    if (this.aborted) return;
    this[abortedSymbol] = true;
    process.nextTick(emitAbortNextTick, this);
    if (!pendingSocket && !pendingProxyTunnel) {
      this[kAbortController]?.abort?.();
    }
    this.destroy();
  };

  if (typeof input === "string") {
    const urlStr = input;
    try {
      var urlObject = new URL(urlStr);
    } catch (_err) {
      void _err;
      throw $ERR_INVALID_URL(`Invalid URL: ${urlStr}`);
    }
    input = urlToHttpOptions(urlObject);
  } else if (input && typeof input === "object" && isURLInstance(input)) {
    // url.URL instance or URL-like object
    input = urlToHttpOptions(input);
  } else {
    cb = options;
    options = input;
    input = null;
  }

  if (typeof options === "function") {
    cb = options;
    options = input || kEmptyObject;
  } else {
    options = ObjectAssign(input || {}, options);
  }

  this[kTls] = null;
  this[kAbortController] = null;

  let agent = options.agent;
  const defaultAgent = options._defaultAgent || globalAgent;
  if (agent === false) {
    agent = new defaultAgent.constructor();
  } else if (agent == null) {
    agent = defaultAgent;
  } else if (typeof agent.addRequest !== "function") {
    throw $ERR_INVALID_ARG_TYPE("options.agent", "Agent-like Object, undefined, or false", agent);
  }
  this[kAgent] = agent;
  this.destroyed = false;
  this.maxHeadersCount = null;
  this.shouldKeepAlive = true;

  const protocol = options.protocol || defaultAgent.protocol;
  let expectedProtocol = defaultAgent.protocol;
  if (this.agent.protocol) {
    expectedProtocol = this.agent.protocol;
  }
  if (protocol !== expectedProtocol) {
    throw $ERR_INVALID_PROTOCOL(protocol, expectedProtocol);
  }
  this[kProtocol] = protocol;

  if (options.path) {
    const path = String(options.path);
    if (RegExpPrototypeExec.$call(INVALID_PATH_REGEX, path) !== null) {
      throw $ERR_UNESCAPED_CHARACTERS("Request path");
    }
  }

  const defaultPort = options.defaultPort || this[kAgent].defaultPort;
  const port = (this[kPort] = options.port || defaultPort || 80);
  this[kUseDefaultPort] = this[kPort] === defaultPort;
  const host =
    (this[kHost] =
    options.host =
      validateHost(options.hostname, "hostname") || validateHost(options.host, "host") || "localhost");

  this[kSocketPath] = options.socketPath;

  const signal = options.signal;
  if (signal) {
    this[kSignal] = signal;
    if (signal.aborted) {
      this[kAbortController] = new AbortController();
      this[kAbortController].signal.addEventListener("abort", onAbort, { once: true });
      this[kAbortController].abort(signal.reason);
      this[kClearTimeout]?.();
      this.destroy(signal.reason);
      maybeEmitClose();
    } else {
      //We still want to control abort function and timeout so signal call our AbortController
      signal.addEventListener(
        "abort",
        () => {
          this[kAbortController]?.abort(signal.reason);
        },
        { once: true },
      );
    }
  }
  let method = options.method;
  const methodIsString = typeof method === "string";
  if (method !== null && method !== undefined && !methodIsString) {
    throw $ERR_INVALID_ARG_TYPE("options.method", "string", method);
  }

  if (methodIsString && method) {
    if (!checkIsHttpToken(method)) {
      throw $ERR_INVALID_HTTP_TOKEN("Method", method);
    }
    method = this[kMethod] = StringPrototypeToUpperCase.$call(method);
  } else {
    method = this[kMethod] = "GET";
  }

  const _maxHeaderSize = options.maxHeaderSize;
  const maxHeaderSize = options.maxHeaderSize;
  if (maxHeaderSize !== undefined) validateInteger(maxHeaderSize, "maxHeaderSize", 0);
  this.maxHeaderSize = maxHeaderSize;

  this[kMaxHeaderSize] = _maxHeaderSize;

  const insecureHTTPParser = options.insecureHTTPParser;
  if (insecureHTTPParser !== undefined) {
    validateBoolean(insecureHTTPParser, "options.insecureHTTPParser");
  }

  this.insecureHTTPParser = insecureHTTPParser;
  const joinDuplicateHeaders = options.joinDuplicateHeaders;

  if (joinDuplicateHeaders !== undefined) {
    validateBoolean(joinDuplicateHeaders, "options.joinDuplicateHeaders");
  }
  this.joinDuplicateHeaders = joinDuplicateHeaders;

  // Merge TLS options using spread operator, matching Node.js behavior in createSocket:
  //   options = { __proto__: null, ...options, ...this.options };
  // https://github.com/nodejs/node/blob/v23.6.0/lib/_http_agent.js#L242
  // With spread, the last one wins, so agent.options overwrites request options.
  //
  // agent.options: Stored by Node.js Agent constructor
  // https://github.com/nodejs/node/blob/v23.6.0/lib/_http_agent.js#L96
  //
  // agent.connectOpts: Used by https-proxy-agent for TLS connection options (lowest priority)
  // https://github.com/TooTallNate/proxy-agents/blob/main/packages/https-proxy-agent/src/index.ts#L110-L117
  const mergedTlsOptions = { __proto__: null, ...agent?.connectOpts, ...options, ...agent?.options };

  if (mergedTlsOptions.rejectUnauthorized !== undefined) {
    this._ensureTls().rejectUnauthorized = mergedTlsOptions.rejectUnauthorized;
  }
  if (mergedTlsOptions.ca) {
    throwOnInvalidTLSArray("options.ca", mergedTlsOptions.ca);
    this._ensureTls().ca = mergedTlsOptions.ca;
  }
  if (mergedTlsOptions.cert) {
    throwOnInvalidTLSArray("options.cert", mergedTlsOptions.cert);
    this._ensureTls().cert = mergedTlsOptions.cert;
  }
  if (mergedTlsOptions.key) {
    throwOnInvalidTLSArray("options.key", mergedTlsOptions.key);
    this._ensureTls().key = mergedTlsOptions.key;
  }
  if (mergedTlsOptions.pfx) {
    this._ensureTls().pfx = mergedTlsOptions.pfx;
  }
  if (mergedTlsOptions.passphrase) {
    validateString(mergedTlsOptions.passphrase, "options.passphrase");
    this._ensureTls().passphrase = mergedTlsOptions.passphrase;
  }
  if (mergedTlsOptions.ciphers) {
    validateString(mergedTlsOptions.ciphers, "options.ciphers");
    this._ensureTls().ciphers = mergedTlsOptions.ciphers;
  }
  if (mergedTlsOptions.servername) {
    validateString(mergedTlsOptions.servername, "options.servername");
    this._ensureTls().servername = mergedTlsOptions.servername;
  }
  if (mergedTlsOptions.secureOptions) {
    validateInteger(mergedTlsOptions.secureOptions, "options.secureOptions");
    this._ensureTls().secureOptions = mergedTlsOptions.secureOptions;
  }
  if (mergedTlsOptions.checkServerIdentity !== undefined) {
    validateFunction(mergedTlsOptions.checkServerIdentity, "options.checkServerIdentity");
    const checkServerIdentity = mergedTlsOptions.checkServerIdentity;
    if (checkServerIdentity !== tlsModule().checkServerIdentity) {
      this._ensureTls().checkServerIdentity = (hostname, cert) =>
        checkServerIdentity.$call(mergedTlsOptions, hostname, cert);
    }
  }
  if (mergedTlsOptions.certFile) {
    validateString(mergedTlsOptions.certFile, "options.certFile");
    this._ensureTls().certFile = mergedTlsOptions.certFile;
  }
  if (mergedTlsOptions.keyFile) {
    validateString(mergedTlsOptions.keyFile, "options.keyFile");
    this._ensureTls().keyFile = mergedTlsOptions.keyFile;
  }
  if (mergedTlsOptions.caFile) {
    validateString(mergedTlsOptions.caFile, "options.caFile");
    this._ensureTls().caFile = mergedTlsOptions.caFile;
  }
  if (mergedTlsOptions.allowPartialTrustChain !== undefined) {
    validateBoolean(mergedTlsOptions.allowPartialTrustChain, "options.allowPartialTrustChain");
    this._ensureTls().allowPartialTrustChain = mergedTlsOptions.allowPartialTrustChain;
  }
  if (mergedTlsOptions.secureContext) {
    this._ensureTls().secureContext = mergedTlsOptions.secureContext;
  }
  if (mergedTlsOptions.minVersion) {
    validateString(mergedTlsOptions.minVersion, "options.minVersion");
    this._ensureTls().minVersion = mergedTlsOptions.minVersion;
  }
  if (mergedTlsOptions.maxVersion) {
    validateString(mergedTlsOptions.maxVersion, "options.maxVersion");
    this._ensureTls().maxVersion = mergedTlsOptions.maxVersion;
  }
  if (mergedTlsOptions.secureProtocol) {
    validateString(mergedTlsOptions.secureProtocol, "options.secureProtocol");
    this._ensureTls().secureProtocol = mergedTlsOptions.secureProtocol;
  }
  if (mergedTlsOptions.crl) {
    throwOnInvalidTLSArray("options.crl", mergedTlsOptions.crl);
    this._ensureTls().crl = mergedTlsOptions.crl;
  }
  if (mergedTlsOptions.ecdhCurve) {
    validateString(mergedTlsOptions.ecdhCurve, "options.ecdhCurve");
    this._ensureTls().ecdhCurve = mergedTlsOptions.ecdhCurve;
  }
  if (mergedTlsOptions.sigalgs) {
    validateString(mergedTlsOptions.sigalgs, "options.sigalgs");
    this._ensureTls().sigalgs = mergedTlsOptions.sigalgs;
  }
  this[kPath] = options.path || "/";
  if (cb) {
    this.once("response", cb);
  }

  $debug(`new ClientRequest: ${this[kMethod]} ${this[kProtocol]}//${this[kHost]}:${this[kPort]}${this[kPath]}`);

  // if (
  //   method === "GET" ||
  //   method === "HEAD" ||
  //   method === "DELETE" ||
  //   method === "OPTIONS" ||
  //   method === "TRACE" ||
  //   method === "CONNECT"
  // ) {
  //   this.useChunkedEncodingByDefault = false;
  // } else {
  //   this.useChunkedEncodingByDefault = true;
  // }

  this.finished = false;
  this[kRes] = null;
  this[kUpgradeOrConnect] = false;
  this[kParser] = null;
  this[kMaxHeadersCount] = null;
  this[kReusedSocket] = false;
  this.reusedSocket = false;
  this[kHost] = host;
  this[kProtocol] = protocol;

  if (options.timeout !== undefined) {
    const timeout = getTimerDuration(options.timeout, "timeout");
    this.timeout = timeout;
    this.setTimeout(timeout, undefined);
  }

  const { headers } = options;
  const headersArray = $isJSArray(headers);
  if (headersArray) {
    const length = headers.length;
    if ($isJSArray(headers[0])) {
      // [[key, value], [key, value], ...]
      for (let i = 0; i < length; i++) {
        const actualHeader = headers[i];
        if (actualHeader.length !== 2) {
          throw $ERR_INVALID_ARG_VALUE("options.headers", "expected array of [key, value]");
        }
        const key = actualHeader[0];
        validateHeaderName(key);
        const lowerKey = key?.toLowerCase();
        if (lowerKey === "host") {
          if (!this.getHeader(key)) {
            this.setHeader(key, actualHeader[1]);
          }
        } else {
          this.appendHeader(key, actualHeader[1]);
        }
      }
    } else {
      // [key, value, key, value, ...]
      if (length % 2 !== 0) {
        throw $ERR_INVALID_ARG_VALUE("options.headers", "expected [key, value, key, value, ...]");
      }
      for (let i = 0; i < length;) {
        this.appendHeader(headers[i++], headers[i++]);
      }
    }
  } else {
    if (headers) {
      for (let key in headers) {
        const value = headers[key];
        if (key === "host" || key === "hostname") {
          if (value !== null && value !== undefined && typeof value !== "string") {
            throw $ERR_INVALID_ARG_TYPE(`options.${key}`, ["string", "undefined", "null"], value);
          }
        }
        this.setHeader(key, value);
      }
    }

    // if (host && !this.getHeader("host") && setHost) {
    //   let hostHeader = host;

    //   // For the Host header, ensure that IPv6 addresses are enclosed
    //   // in square brackets, as defined by URI formatting
    //   // https://tools.ietf.org/html/rfc3986#section-3.2.2
    //   const posColon = StringPrototypeIndexOf.$call(hostHeader, ":");
    //   if (
    //     posColon !== -1 &&
    //     StringPrototypeIncludes.$call(hostHeader, ":", posColon + 1) &&
    //     StringPrototypeCharCodeAt.$call(hostHeader, 0) !== 91 /* '[' */
    //   ) {
    //     hostHeader = `[${hostHeader}]`;
    //   }

    //   if (port && +port !== defaultPort) {
    //     hostHeader += ":" + port;
    //   }
    //   this.setHeader("Host", hostHeader);
    // }

    var auth = options.auth;
    if (auth && !this.getHeader("Authorization")) {
      this.setHeader("Authorization", "Basic " + Buffer.from(auth).toString("base64"));
    }

    //   if (this.getHeader("expect")) {
    //     if (this._header) {
    //       throw new ERR_HTTP_HEADERS_SENT("render");
    //     }

    //     this._storeHeader(
    //       this.method + " " + this.path + " HTTP/1.1\r\n",
    //       this[kOutHeaders],
    //     );
    //   }
    // } else {
    //   this._storeHeader(
    //     this.method + " " + this.path + " HTTP/1.1\r\n",
    //     options.headers,
    //   );
  }

  // this[kUniqueHeaders] = parseUniqueHeadersOption(options.uniqueHeaders);

  const { signal: _signal, ...optsWithoutSignal } = options;
  this[kOptions] = optsWithoutSignal;

  this._httpMessage = this;

  process.nextTick(emitContinueAndSocketNT, this);

  this[kEmitState] = 0;

  this.setSocketKeepAlive = (_enable = true, _initialDelay = 0) => {};

  this.setNoDelay = (_noDelay = true) => {};

  this[kClearTimeout] = () => {
    const timeoutTimer = this[kTimeoutTimer];
    if (timeoutTimer) {
      clearTimeout(timeoutTimer);
      this[kTimeoutTimer] = undefined;
      this.removeAllListeners("timeout");
    }
  };
}

const ClientRequestPrototype = {
  constructor: ClientRequest,
  __proto__: OutgoingMessage.prototype,

  setTimeout(msecs, callback) {
    if (this.destroyed) {
      return this;
    }

    this.timeout = msecs = getTimerDuration(msecs, "msecs");

    // Attempt to clear an existing timer in both cases -
    //  even if it will be rescheduled we don't want to leak an existing timer.
    clearTimeout(this[kTimeoutTimer]!);

    if (msecs === 0) {
      if (callback !== undefined) {
        validateFunction(callback, "callback");
        this.removeListener("timeout", callback);
      }

      this[kTimeoutTimer] = undefined;
    } else {
      this[kTimeoutTimer] = setTimeout(() => {
        this[kTimeoutTimer] = undefined;
        this.emit("timeout");
      }, msecs).unref();

      if (callback !== undefined) {
        validateFunction(callback, "callback");
        this.once("timeout", callback);
      }
    }

    return this;
  },

  clearTimeout(cb) {
    this.setTimeout(0, cb);
  },

  get path() {
    return this[kPath];
  },

  get port() {
    return this[kPort];
  },

  get method() {
    return this[kMethod];
  },

  get host() {
    return this[kHost];
  },

  get protocol() {
    return this[kProtocol];
  },

  get agent() {
    return this[kAgent];
  },

  set agent(value) {
    this[kAgent] = value;
  },

  get aborted() {
    return this[abortedSymbol] || this[kSignal]?.aborted || !!this[kAbortController]?.signal.aborted;
  },

  set aborted(value) {
    this[abortedSymbol] = value;
  },

  get writable() {
    return true;
  },
};

ClientRequest.prototype = ClientRequestPrototype;
Object.defineProperty(ClientRequestPrototype, "socket", {
  get() {
    let fake = kClientFakeSockets.get(this);
    if (fake === undefined) {
      fake = new FakeSocket(this);
      kClientFakeSockets.set(this, fake);
    }
    return fake;
  },
  set(value) {
    kClientFakeSockets.set(this, value);
  },
  configurable: true,
});
$setPrototypeDirect.$call(ClientRequest, OutgoingMessage);

function validateHost(host, name) {
  if (host !== null && host !== undefined && typeof host !== "string") {
    throw $ERR_INVALID_ARG_TYPE(`options.${name}`, ["string", "undefined", "null"], host);
  }
  if (typeof host === "string" && checkInvalidHeaderChar(host)) {
    throw $ERR_INVALID_CHAR("host", name);
  }
  return host;
}

function emitContinueAndSocketNT(self) {
  if (self.destroyed || self._closed || self[kConnectionFailed]) return;
  if (self[kPendingSocket]) {
    self[kDeferredSocketEmit] = true;
    return;
  }
  // Ref: https://github.com/nodejs/node/blob/f63e8b7fa7a4b5e041ddec67307609ec8837154f/lib/_http_client.js#L803-L839
  if (!(self[kEmitState] & (1 << ClientRequestEmitState.socket))) {
    self[kEmitState] |= 1 << ClientRequestEmitState.socket;
    const socket = self.socket;
    self.emit("socket", socket);
    if (socket instanceof FakeSocket && !self.destroyed && !self._closed) {
      setImmediate(() => {
        if (!self.destroyed && !self._closed && !self[kConnectionFailed]) {
          socket.connecting = false;
          socket.emit("connect");
        }
      });
    }
  }

  // Emit continue event for the client (internally we auto handle it)
  if (!self._closed && self.getHeader("expect") === "100-continue") {
    self.emit("continue");
  }
}

function emitAbortNextTick(self) {
  self.emit("abort");
}

const kResTimeoutTimer = Symbol("kResTimeoutTimer");

function onClientResponseTimeout(res) {
  res[kResTimeoutTimer] = undefined;
  if (res.complete) {
    return;
  }
  res.emit("timeout");
}

// Assigned as res.setTimeout on client-side IncomingMessage instances. Kept at
// module scope so it doesn't close over ClientRequest locals and keep them
// alive for the lifetime of the response.
function clientResponseSetTimeout(msecs, callback) {
  if (callback) {
    this.on("timeout", callback);
  }
  const existing = this[kResTimeoutTimer];
  if (existing) {
    clearTimeout(existing);
    this[kResTimeoutTimer] = undefined;
  }
  if (msecs > 0) {
    // Use an unref'd timer so an idle response timeout does not keep the
    // event loop alive (matches Node's socket.setTimeout semantics).
    this[kResTimeoutTimer] = setTimeout(onClientResponseTimeout, msecs, this).unref();
  }
  return this;
}

export default {
  ClientRequest,
  kBodyChunks,
  abortedSymbol,
};
