const Readable = require("internal/streams/readable");

const {
  abortedSymbol,
  eofInProgress,
  kHandle,
  noBodySymbol,
  typeSymbol,
  NodeHTTPIncomingRequestType,
  fakeSocketSymbol,
  isAbortError,
  emitErrorNextTickIfErrorListenerNT,
  kEmptyObject,
  getIsNextIncomingMessageHTTPS,
  setIsNextIncomingMessageHTTPS,
  NodeHTTPBodyReadState,
  emitEOFIncomingMessage,
  bodyStreamSymbol,
  statusMessageSymbol,
  statusCodeSymbol,
  webRequestOrResponse,
  NodeHTTPResponseAbortEvent,
  STATUS_CODES,
  assignHeadersFast,
  setRequestTimeout,
  headersTuple,
  webRequestOrResponseHasBodyValue,
  getCompleteWebRequestOrResponseBodyValueAsArrayBuffer,
  kAbortController,
  kPausedByReadStop,
  kRawTrailers,
  NodeHTTPResponseFlags,
} = require("internal/http");

const { FakeSocket } = require("internal/http/FakeSocket");

const kHeaders = Symbol("kHeaders");
const kReqShouldKeepAlive = Symbol("kReqShouldKeepAlive");
const kHeadersDistinct = Symbol("kHeadersDistinct");
const kRawHeaders = Symbol("kRawHeaders");
const kHeaderSource = Symbol("kHeaderSource");
const kHeadersCount = Symbol("kHeadersCount");
const kTrailers = Symbol("kTrailers");
const kTrailersCount = Symbol("kTrailersCount");
const webRequestOrResponseMap = new WeakMap<any, any>();
const bodyStreamMap = new WeakMap<any, any>();
const resTimeoutTimerMap = new WeakMap<any, any>();

function onClientResponseTimeout(res) {
  resTimeoutTimerMap.delete(res);
  if (res.complete) {
    return;
  }
  res.emit("timeout");
}

function getRawTrailers(this: any) {
  if (this[kRawTrailers] === undefined) {
    if (!this.complete) return [];
    this[kRawTrailers] = this[kHandle]?.rawTrailers ?? [];
  }
  return this[kRawTrailers];
}

function setRawTrailers(this: any, value: any) {
  this[kRawTrailers] = value;
}

var defaultIncomingOpts = { type: "request" };
const nop = () => {};

function assignHeadersSlow(object, req) {
  const headers = req.headers;
  var outHeaders = Object.create(null);
  const rawHeaders: string[] = [];
  var i = 0;
  for (let key in headers) {
    var originalKey = key;
    var value = headers[originalKey];

    key = key.toLowerCase();

    if (key !== "set-cookie") {
      value = String(value);
      $putByValDirect(rawHeaders, i++, originalKey);
      $putByValDirect(rawHeaders, i++, value);
      outHeaders[key] = value;
    } else {
      if ($isJSArray(value)) {
        outHeaders[key] = value.slice();

        for (let entry of value) {
          $putByValDirect(rawHeaders, i++, originalKey);
          $putByValDirect(rawHeaders, i++, entry);
        }
      } else {
        value = String(value);
        outHeaders[key] = [value];
        $putByValDirect(rawHeaders, i++, originalKey);
        $putByValDirect(rawHeaders, i++, value);
      }
    }
  }
  object.rawHeaders = rawHeaders;
  object.headers = outHeaders;
}

function assignHeaders(object, req) {
  // This fast path is an 8% speedup for a "hello world" node:http server, and a 7% speedup for a "hello world" express server
  if (assignHeadersFast(req, object, headersTuple)) {
    const headers = $getInternalField(headersTuple, 0);
    const rawHeaders = $getInternalField(headersTuple, 1);
    $putInternalField(headersTuple, 0, undefined);
    $putInternalField(headersTuple, 1, undefined);
    object.rawHeaders = rawHeaders;
    object.headers = headers;
    return true;
  } else {
    assignHeadersSlow(object, req);
    return false;
  }
}

function onIncomingMessagePauseNodeHTTPResponse(this: IncomingMessage) {
  const handle = this[kHandle];
  if (handle && !this.destroyed) {
    if (this.readableLength >= this.readableHighWaterMark || this._readableState?.needDrain) {
      handle.pause();
    }
  }
}

function onIncomingMessageResumeNodeHTTPResponse(this: IncomingMessage) {
  const handle = this[kHandle];
  if (handle && !this.destroyed) {
    const resumed = handle.resume();
    if (resumed && resumed !== true) {
      const bodyReadState = handle.hasBody;
      if ((bodyReadState & NodeHTTPBodyReadState.done) !== 0) {
        emitEOFIncomingMessage(this);
      }
      this.push(resumed);
    }
    this.socket?.resume?.();
  }
}

function IncomingMessage(req, options = defaultIncomingOpts) {
  this[abortedSymbol] = false;
  this[eofInProgress] = false;
  this._consuming = false;
  this._dumped = false;
  this.complete = false;
  this._closed = false;
  this[kHeaders] = null;
  this[kReqShouldKeepAlive] = undefined;
  this[kRawHeaders] = null;
  this[kHeaderSource] = undefined;
  this[kHeadersCount] = 0;
  this[kTrailers] = null;
  this[kTrailersCount] = 0;
  if (req !== kHandle) {
    Object.defineProperty(this, "rawTrailers", {
      value: [],
      writable: true,
      enumerable: true,
      configurable: true,
    });
  } else {
    Object.defineProperty(this, "rawTrailers", {
      get: getRawTrailers,
      set: setRawTrailers,
      enumerable: true,
      configurable: true,
    });
  }
  this[kAbortController] = null;

  // (url, method, headers, rawHeaders, handle, hasBody)
  if (req === kHandle) {
    this.url = arguments[1];
    this.method = arguments[2];
    if (Array.isArray(arguments[4])) {
      this[kHeaders] = null;
      this[kRawHeaders] = arguments[4];
    } else {
      this[kHeaders] = arguments[3];
      this[kRawHeaders] = arguments[4];
    }
    this[kHandle] = arguments[5];
    this[noBodySymbol] = !arguments[6];
    this.socket = arguments[7];
    this.client = arguments[7];
    this.upgrade = null;
    Readable.$call(this, arguments[8]);

    if (!this[noBodySymbol]) {
      const handle = this[kHandle];
      if (handle) {
        handle.ondata = onDataIncomingMessage.bind(this);
        handle.hasCustomOnData = false;
      }
      // If there's a body, pay attention to pause/resume events
      this.on("pause", onIncomingMessagePauseNodeHTTPResponse);
      this.on("resume", onIncomingMessageResumeNodeHTTPResponse);
    }
  } else {
    Readable.$call(this);
    var { [typeSymbol]: type } = options || {};
    const isFetch =
      type === NodeHTTPIncomingRequestType.FetchRequest || type === NodeHTTPIncomingRequestType.FetchResponse;
    const statusText = (req as Response)?.statusText;
    const statusMessage = statusText !== "" ? statusText || null : "";
    const statusCode = (req as Response)?.status || 200;

    if (isFetch) {
      webRequestOrResponseMap.set(this, req);
      const sock = new FakeSocket(this);
      this.socket = sock;
      Object.defineProperty(this, "httpVersionMajor", {
        value: 1,
        writable: true,
        enumerable: true,
        configurable: true,
      });
      Object.defineProperty(this, "httpVersionMinor", {
        value: 1,
        writable: true,
        enumerable: true,
        configurable: true,
      });
      this.httpVersion = "1.1";
      this.joinDuplicateHeaders = options?.joinDuplicateHeaders;
      this.upgrade = null;
      this.url = "";
      this.method = null;
      Object.defineProperty(this, "statusCode", {
        value: statusCode,
        writable: true,
        enumerable: true,
        configurable: true,
      });
      Object.defineProperty(this, "statusMessage", {
        value: statusMessage,
        writable: true,
        enumerable: true,
        configurable: true,
      });
      this.client = sock;
      assignHeaders(this, req);
    } else {
      this.socket = req;
      Object.defineProperty(this, "httpVersionMajor", {
        value: null,
        writable: true,
        enumerable: true,
        configurable: true,
      });
      Object.defineProperty(this, "httpVersionMinor", {
        value: null,
        writable: true,
        enumerable: true,
        configurable: true,
      });
      this.httpVersion = null;
      this.joinDuplicateHeaders = options?.joinDuplicateHeaders;
      this.upgrade = null;
      // Node defaults url and method to null.
      this.url = "";
      this.method = null;
      Object.defineProperty(this, "statusCode", {
        value: statusCode,
        writable: true,
        enumerable: true,
        configurable: true,
      });
      Object.defineProperty(this, "statusMessage", {
        value: statusMessage,
        writable: true,
        enumerable: true,
        configurable: true,
      });
      this.client = req;
      this.rawHeaders = [];
    }

    this[noBodySymbol] =
      type === NodeHTTPIncomingRequestType.FetchRequest // TODO: Add logic for checking for body on response
        ? requestHasNoBody(this.method, this)
        : false;

    if (type === NodeHTTPIncomingRequestType.FetchResponse && !webRequestOrResponseHasBodyValue(req)) {
      process.nextTick(completeEmptyFetchResponse, this);
    }

    if (getIsNextIncomingMessageHTTPS()) {
      this.socket.encrypted = true;
      setIsNextIncomingMessageHTTPS(false);
    }
  }

  this._readableState.readingMore = true;
}

function onDataIncomingMessage(
  this: import("node:http").IncomingMessage,
  chunk,
  isLast,
  aborted: NodeHTTPResponseAbortEvent,
) {
  if (aborted === NodeHTTPResponseAbortEvent.abort) {
    if (!this[eofInProgress] && !this.complete) {
      this.destroy();
    }
    return;
  }

  this.socket?._unrefTimer?.();

  if (isLast) {
    this[eofInProgress] = true;
  }

  if (chunk && !this._dumped) {
    if (!this.push(chunk) && !this.destroyed) {
      if (this.socket?.writableFinished && !this._consuming && this._readableState?.flowing === null) {
        if (this[kHandle]) {
          this[kHandle].ondata = undefined;
        }
      } else {
        const wasFlowing = this.socket?._readableState?.flowing;
        const isUpgrade = Boolean(this.upgrade || this.socket?.[kHandle]?.upgraded);
        if (!(wasFlowing === true && isUpgrade)) {
          readStop(this.socket);
          if (this.socket) {
            this.socket[kPausedByReadStop] = true;
          }
          if (!isLast) {
            this[kHandle]?.pause();
          } else if (wasFlowing === true && !isUpgrade) {
            readStart(this.socket);
          }
        }
      }
    }
  }

  if (isLast) {
    this.complete = true;
    if (
      chunk &&
      !this._dumped &&
      this[kHandle]?.shouldKeepAlive !== false &&
      !this.socket?.writableFinished &&
      !this.socket?.destroyed
    ) {
      this[eofInProgress] = true;
      setImmediate(emitEOFIncomingMessage, this);
    } else {
      emitEOFIncomingMessage(this);
    }
  }
}

function completeEmptyFetchResponse(msg) {
  msg.complete = true;
  msg.push(null);
}

const IncomingMessagePrototype = {
  constructor: IncomingMessage,
  __proto__: Readable.prototype,
  httpVersion: "1.1",
  // Call this instead of resume() if we want to just
  // dump all the data to /dev/null
  _dump() {
    if (!this._dumped) {
      this._dumped = true;
      // If there is buffered data, it may trigger 'data' events.
      // Remove 'data' event listeners explicitly.
      this.removeAllListeners("data");
      if (!this._readableState.flowing) {
        this.resume();
      }
    }
  },
  _read(_size) {
    if (!this._consuming) {
      this._readableState.readingMore = false;
      this._consuming = true;
    }

    const socket = this.socket;
    if (socket && socket.readable) {
      //https://github.com/nodejs/node/blob/13e3aef053776be9be262f210dc438ecec4a3c8d/lib/_http_incoming.js#L211-L213
      socket.resume();
    }

    if (this[eofInProgress]) {
      // There is a nextTick pending that will emit EOF
      if (this[kHandle]?.response) {
        this[kHandle].response.resume();
      }
      return;
    }

    let internalRequest;
    if (this[noBodySymbol]) {
      emitEOFIncomingMessage(this);
      return;
    } else if ((internalRequest = this[kHandle])) {
      let bodyReadState = internalRequest.hasBody;

      if ((bodyReadState & NodeHTTPBodyReadState.hasBufferedDataDuringPause) !== 0) {
        const drained = internalRequest.drainRequestBody();
        if (drained && !this._dumped) {
          this.push(drained);
        }
        bodyReadState = internalRequest.hasBody;
      }

      if (
        (bodyReadState & NodeHTTPBodyReadState.done) !== 0 ||
        bodyReadState === NodeHTTPBodyReadState.none ||
        (this._dumped && (bodyReadState & NodeHTTPBodyReadState.pending) === 0)
      ) {
        emitEOFIncomingMessage(this);
        return;
      }

      if (!internalRequest.ondata) {
        internalRequest.ondata = onDataIncomingMessage.bind(this);
        internalRequest.hasCustomOnData = false;
      }

      const resumed = internalRequest.resume();
      if (resumed && resumed !== true) {
        const afterState = internalRequest.hasBody;
        const pushed = this._dumped ? true : this.push(resumed);
        if ((afterState & NodeHTTPBodyReadState.done) !== 0) {
          emitEOFIncomingMessage(this);
        } else if (!pushed && !this.destroyed) {
          internalRequest.pause();
        }
      }

      return true;
    } else if (bodyStreamMap.get(this) == null) {
      // If it's all available right now, we skip going through ReadableStream.
      const fetchObj = webRequestOrResponseMap.get(this);
      let completeBody = getCompleteWebRequestOrResponseBodyValueAsArrayBuffer(fetchObj);
      if (completeBody) {
        $assert(completeBody instanceof ArrayBuffer, "completeBody is not an ArrayBuffer");
        $assert(completeBody.byteLength > 0, "completeBody should not be empty");

        // They're ignoring the data. Let's not do anything with it.
        if (!this._dumped) {
          this.push(new Buffer(completeBody));
        }
        emitEOFIncomingMessage(this);
        return;
      }

      const reader = fetchObj.body?.getReader?.() as ReadableStreamDefaultReader;
      if (!reader) {
        emitEOFIncomingMessage(this);
        return;
      }

      bodyStreamMap.set(this, reader);
      consumeStream(this, reader);
    }

    return;
  },
  _finish() {
    this.emit("prefinish");
  },
  _destroy: function IncomingMessage_destroy(err, cb) {
    const shouldEmitAborted = !this[abortedSymbol] && (!this.readableEnded || !this.complete);

    if (shouldEmitAborted) {
      this[abortedSymbol] = true;
      // IncomingMessage emits 'aborted'.
      // Client emits 'abort'.
      this.emit("aborted");
    }

    // Suppress "AbortError" from fetch() because we emit this in the 'aborted' event
    if (isAbortError(err)) {
      err = undefined;
    }
    var nodeHTTPResponse = this[kHandle];
    let calledCb = false;
    if (nodeHTTPResponse) {
      this[kHandle] = undefined;
      nodeHTTPResponse.onabort = nodeHTTPResponse.ondata = undefined;
      const socket = this.socket;
      const isPipelined = Boolean(socket && socket._httpMessage && socket._httpMessage.req !== this);
      const isUpgraded = Boolean(socket?.[kHandle]?.upgraded);
      if ($isCallable(cb)) {
        calledCb = true;
        if (err) {
          emitErrorNextTickIfErrorListenerNT(this, err, cb);
        } else {
          cb();
        }
      }
      if (!isUpgraded && !isPipelined && socket && !nodeHTTPResponse.finished && shouldEmitAborted) {
        nodeHTTPResponse.abort();
      }
      if (socket && !socket.destroyed && socket[kHandle] && shouldEmitAborted) {
        socket.destroy(err);
      }
    } else {
      const stream = bodyStreamMap.get(this);
      bodyStreamMap.delete(this);
      const streamState = stream?.$state;

      if (streamState === $streamReadable || streamState === $streamWaiting || streamState === $streamWritable) {
        stream?.cancel?.().catch(nop);
      }

      const socket = this.socket;
      if (socket && !socket.destroyed && socket[kHandle] && shouldEmitAborted) {
        socket.destroy(err);
      }
    }
    const req = this.req;
    if (req && !this.complete) {
      req[kAbortController]?.abort?.();
    }
    this[kAbortController]?.abort?.();

    if (!calledCb && $isCallable(cb)) {
      emitErrorNextTickIfErrorListenerNT(this, err, cb);
    }
  },
  get headers() {
    if (this[kHeaders] == null) {
      const headers: Record<string, any> = {};
      const rawHeaders = this[kRawHeaders];
      if (Array.isArray(rawHeaders)) {
        for (let i = 0; i + 1 < rawHeaders.length; i += 2) {
          const key = String(rawHeaders[i]).toLowerCase();
          const value = String(rawHeaders[i + 1]);
          switch (key) {
            case "set-cookie": {
              const existing = headers[key];
              if (Array.isArray(existing)) {
                existing.push(value);
              } else {
                headers[key] = [value];
              }
              break;
            }
            case "cookie": {
              const existing = headers[key];
              if (typeof existing === "string") {
                headers[key] = existing + "; " + value;
              } else {
                headers[key] = value;
              }
              break;
            }
            case "age":
            case "authorization":
            case "content-length":
            case "content-type":
            case "etag":
            case "expires":
            case "from":
            case "host":
            case "if-modified-since":
            case "if-unmodified-since":
            case "last-modified":
            case "location":
            case "max-forwards":
            case "proxy-authorization":
            case "referer":
            case "retry-after":
            case "server":
            case "user-agent": {
              if (headers[key] === undefined) {
                headers[key] = value;
              }
              break;
            }
            default: {
              const existing = headers[key];
              if (typeof existing === "string") {
                headers[key] = existing + ", " + value;
              } else {
                headers[key] = value;
              }
              break;
            }
          }
        }
      }
      this[kHeaders] = headers;
    }
    return this[kHeaders];
  },
  set headers(value) {
    this[kHeaders] = value;
  },
  get headersDistinct() {
    if (this[kHeadersDistinct] === undefined) {
      const distinct: Record<string, string[]> = Object.create(null);
      const rawHeaders = this[kRawHeaders];
      if (Array.isArray(rawHeaders)) {
        for (let i = 0; i + 1 < rawHeaders.length; i += 2) {
          const key = String(rawHeaders[i]).toLowerCase();
          const value = String(rawHeaders[i + 1]);
          const existing = distinct[key];
          if (existing !== undefined) {
            existing.push(value);
          } else {
            distinct[key] = [value];
          }
        }
      }
      this[kHeadersDistinct] = distinct;
    }
    return this[kHeadersDistinct];
  },
  set headersDistinct(value) {
    this[kHeadersDistinct] = value;
  },
  get rawHeaders() {
    return this[kRawHeaders];
  },
  set rawHeaders(value) {
    this[kRawHeaders] = value;
    this[kHeaders] = null;
    if (this[kHeadersDistinct] !== undefined) {
      this[kHeadersDistinct] = undefined;
    }
  },
  get aborted() {
    return this[abortedSymbol];
  },
  set aborted(value) {
    this[abortedSymbol] = value;
  },
  get connection() {
    return this.socket;
  },
  get signal() {
    let controller = this[kAbortController];
    if (!controller) {
      controller = new AbortController();
      this[kAbortController] = controller;
      if (this.destroyed) {
        controller.abort();
      } else {
        this.once("close", () => {
          controller.abort();
        });
      }
    }
    return controller.signal;
  },
  get statusCode() {
    return this[statusCodeSymbol];
  },
  set statusCode(value) {
    if (!(value in STATUS_CODES)) return;
    this[statusCodeSymbol] = value;
  },
  get statusMessage() {
    return this[statusMessageSymbol];
  },
  set statusMessage(value) {
    this[statusMessageSymbol] = value;
  },
  get httpVersionMajor() {
    const version = this.httpVersion;
    if (version.startsWith("1.")) {
      return 1;
    }
    return 0;
  },
  set httpVersionMajor(value) {
    // noop
  },
  get httpVersionMinor() {
    const version = this.httpVersion;
    if (version.endsWith(".1")) {
      return 1;
    }
    return 0;
  },
  set httpVersionMinor(value) {
    // noop
  },
  get rawTrailers() {
    if (this[kRawTrailers] === undefined) {
      if (!this.complete) {
        return [];
      }
      this[kRawTrailers] = this[kHandle]?.rawTrailers ?? [];
    }
    return this[kRawTrailers];
  },
  set rawTrailers(value) {
    this[kRawTrailers] = value;
  },
  get trailers() {
    const raw = this.rawTrailers;
    if (!raw || raw.length === 0) {
      return Object.create(null);
    }
    const out = Object.create(null);
    for (let i = 0; i + 1 < raw.length; i += 2) {
      const key = String(raw[i]).toLowerCase();
      const value = String(raw[i + 1]);
      if (out[key] === undefined) {
        out[key] = value;
      } else {
        out[key] += ", " + value;
      }
    }
    return out;
  },
  set trailers(value) {
    // noop
  },
  setTimeout(msecs, callback) {
    if (callback !== undefined && typeof callback !== "function") {
      throw $ERR_INVALID_ARG_TYPE("callback", "function", callback);
    }

    const socket = this.socket;
    if (socket && !(socket instanceof FakeSocket)) {
      if (callback !== undefined) {
        this.on("timeout", callback);
      }
      socket.setTimeout(msecs);
      return this;
    }

    void this.take;
    const req = this[kHandle] || webRequestOrResponseMap.get(this);

    if (req) {
      if (callback !== undefined) {
        this.on("timeout", callback);
      }
      if (!this[kHandle] && this.req) {
        const existing = resTimeoutTimerMap.get(this);
        if (existing) {
          clearTimeout(existing);
          resTimeoutTimerMap.delete(this);
        }
        if (msecs > 0) {
          resTimeoutTimerMap.set(this, setTimeout(onClientResponseTimeout, msecs, this).unref());
        }
        return this;
      }
      setRequestTimeout(req, Math.ceil(msecs / 1000));
    }
    return this;
  },
} satisfies typeof import("node:http").IncomingMessage.prototype;
IncomingMessage.prototype = IncomingMessagePrototype;
$setPrototypeDirect.$call(IncomingMessage, Readable);

function requestHasNoBody(method, req) {
  if ("GET" === method || "HEAD" === method || "TRACE" === method || "CONNECT" === method || "OPTIONS" === method)
    return true;
  const headers = req?.headers;
  const contentLength = headers?.["content-length"];
  if (!parseInt(contentLength, 10)) return true;

  return false;
}

async function consumeStream(self, reader: ReadableStreamDefaultReader) {
  var done = false,
    value,
    aborted = false;
  try {
    while (true) {
      const result = reader.readMany();
      if ($isPromise(result)) {
        ({ done, value } = await result);
      } else {
        ({ done, value } = result);
      }

      if (self.destroyed || (aborted = self[abortedSymbol])) {
        break;
      }
      if (!self._dumped) {
        for (var v of value) {
          self.push(v);
        }
      }

      if (self.destroyed || (aborted = self[abortedSymbol]) || done) {
        break;
      }
    }
  } catch (err) {
    if (aborted || self.destroyed) return;
    self.destroy(err);
  } finally {
    reader?.cancel?.().catch?.(nop);
  }

  if (!self.complete) {
    emitEOFIncomingMessage(self);
  }
}

function readStart(socket) {
  if (socket && !socket._paused && socket.readable) {
    socket.resume();
  }
}

const kInReadStop = Symbol.for("bun.http.inReadStop");

function readStop(socket) {
  if (socket) {
    socket[kInReadStop] = true;
    try {
      socket.pause();
    } finally {
      socket[kInReadStop] = false;
    }
  }
}

export { IncomingMessage, readStart, readStop };
