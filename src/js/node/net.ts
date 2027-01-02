// Hardcoded module "node:net"
// Copyright Joyent, Inc. and other Node contributors.
//
// Permission is hereby granted, free of charge, to any person obtaining a
// copy of this software and associated documentation files (the
// "Software"), to deal in the Software without restriction, including
// without limitation the rights to use, copy, modify, merge, publish,
// distribute, sublicense, and/or sell copies of the Software, and to permit
// persons to whom the Software is furnished to do so, subject to the
// following conditions:
//
// The above copyright notice and this permission notice shall be included
// in all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
// OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
// MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN
// NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
// DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
// OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE

// USE OR OTHER DEALINGS IN THE SOFTWARE.
const Duplex = require("internal/streams/duplex");
const { getDefaultHighWaterMark } = require("internal/streams/state");
const { addAbortSignal } = require("internal/streams/add-abort-signal");
const EventEmitter = require("node:events");
const setImmediate = $newCppFunction("node/NodeTimers.cpp", "functionSetImmediate", 1);
function noop() {}
function keepAliveDelayOf(server) {
  const delay = server.keepAliveInitialDelay * 1000;
  return delay > 0 && delay <= 2147483647 ? delay : 0;
}
function uvExceptionWithHostPort(err: number, syscall: string, address: string | null, port?: number) {
  const { getSystemErrorMessage, getSystemErrorName } = require("node:util");
  const code = getSystemErrorName(err);
  let details = "";
  if (port && port > 0) details = ` ${address}:${port}`;
  else if (address) details = ` ${address}`;
  const error: any = new Error(`${syscall} ${code}: ${getSystemErrorMessage(err)}${details}`);
  error.code = code;
  error.errno = err;
  error.syscall = syscall;
  error.address = address;
  if (port) error.port = port;
  return error;
}
function listenException(err, address: string | null, port?: number) {
  if (err?.syscall === "getaddrinfo") return err;
  let code = err?.code;
  if (address === null) {
    if (code === "EBADF" || code === "ENOTSOCK" || code === "EOPNOTSUPP") code = "EINVAL";
  } else if (port === -1) {
    if (code === "ENAMETOOLONG") code = "EINVAL";
    else if (code === "ENOENT") code = "EACCES";
  }
  const errno = process.binding("uv")[`UV_${code}`];
  return errno === undefined ? err : uvExceptionWithHostPort(errno, "listen", address, port);
}

function emitNetConnectPerfEntry(sock: any) {
  const notifyNet = (globalThis as any)[Symbol.for("bun.perf_hooks.notifyNet")];
  if (typeof notifyNet === "function") {
    notifyNet("connect", performance.now(), 0, {
      host: sock.remoteAddress,
      port: sock.remotePort,
    });
  }
}
let dns: typeof import("node:dns");

const normalizedArgsSymbol = Symbol("normalizedArgs");
const { ExceptionWithHostPort, ConnResetException, NodeAggregateError, ErrnoException } = require("internal/shared");
import type { Socket, SocketHandler, SocketListener } from "bun";
import type { Server as NetServer, Socket as NetSocket, ServerOpts } from "node:net";
import type { TLSSocket } from "node:tls";
const { kTimeout, getTimerDuration, setRealTimeout } = require("internal/timers");
const { validateFunction, validateNumber, validateAbortSignal, validatePort, validateBoolean, validateInt32, validateString } = require("internal/validators"); // prettier-ignore
const { isIPv4, isIPv6, isIP } = require("internal/net/isIP");

const ArrayPrototypeIncludes = Array.prototype.includes;
const ArrayPrototypePush = Array.prototype.push;
const MathMax = Math.max;

const { UV_ECANCELED, UV_ETIMEDOUT, UV_ENOBUFS, UV_EISCONN, UV_ECONNRESET, UV_EINVAL, UV_EBADF } = process.binding("uv");
const isWindows = process.platform === "win32";
const DEFAULT_IPV4_ADDR = "0.0.0.0";
const DEFAULT_IPV6_ADDR = "::";

const getDefaultAutoSelectFamily = $zig("node_net_binding.zig", "getDefaultAutoSelectFamily");
const setDefaultAutoSelectFamily = $zig("node_net_binding.zig", "setDefaultAutoSelectFamily");
const getDefaultAutoSelectFamilyAttemptTimeout = $zig("node_net_binding.zig", "getDefaultAutoSelectFamilyAttemptTimeout"); // prettier-ignore
const setDefaultAutoSelectFamilyAttemptTimeout = $zig("node_net_binding.zig", "setDefaultAutoSelectFamilyAttemptTimeout"); // prettier-ignore
const SocketAddress = $zig("node_net_binding.zig", "SocketAddress");
const BlockList = $zig("node_net_binding.zig", "BlockList");
const newDetachedSocket = $newZigFunction("node_net_binding.zig", "newDetachedSocket", 1);
const doConnect = $newZigFunction("node_net_binding.zig", "doConnect", 2);
const guessHandleType = $newZigFunction("node_net_binding.zig", "guessHandleType", 1);

const addServerName = $newZigFunction("Listener.zig", "jsAddServerName", 3);
const resolveSNI = $newZigFunction("Listener.zig", "jsResolveSNI", 3);
const upgradeDuplexToTLS = $newZigFunction("runtime/socket/socket.zig", "jsUpgradeDuplexToTLS", 2);
// tls.connect({ socket }) upgrade: hostname policy stays with this JS layer.
const upgradeTLSDeferred = $newZigFunction("runtime/socket/socket.zig", "jsUpgradeTLSDeferred", 2);
const isNamedPipeSocket = $newZigFunction("runtime/socket/socket.zig", "jsIsNamedPipeSocket", 1);
const getBufferedAmount = $newZigFunction("runtime/socket/socket.zig", "jsGetBufferedAmount", 1);
const usePsk = $newZigFunction("runtime/socket/socket.zig", "jsUsePsk", 2);

const bunTlsSymbol = Symbol.for("::buntls::");
const kPsk = Symbol.for("::bunPsk::");
const kerrorEmitted = Symbol.for("::buntlsErrorEmitted::");
const khandshakeTimer = Symbol.for("::buntlsHandshakeTimer::");
const bunSocketServerOptions = Symbol.for("::bunnetserveroptions::");
const owner_symbol = Symbol("owner_symbol");

const kServerSocket = Symbol("kServerSocket");
const kBytesRead = Symbol.for("::bunnetBytesRead::");
const kBytesWritten = Symbol("kBytesWritten");
const kAdoptedFd = Symbol("kAdoptedFd");
const kUnref = Symbol("kUnref");
const globalReportError = globalThis.reportError;
const bunTLSConnectOptions = Symbol.for("::buntlsconnectoptions::");
const kReinitializeHandle = Symbol("kReinitializeHandle");

const kRealListen = Symbol("kRealListen");
const kSetTOS = Symbol("kSetTOS");
const kSetNoDelay = Symbol("kSetNoDelay");
const kSetKeepAlive = Symbol("kSetKeepAlive");
const kSetKeepAliveInitialDelay = Symbol("kSetKeepAliveInitialDelay");
const kSkipTLS = Symbol("kSkipTLS");
const kConnectOptions = Symbol("connect-options");
const kAttach = Symbol("kAttach");
const kCloseRawConnection = Symbol("kCloseRawConnection");
const kDeferredRawClose = Symbol("kDeferredRawClose");
const kTLSDataSink = Symbol("kTLSDataSink");
const kTLSEofSink = Symbol("kTLSEofSink");
const kPendingError = Symbol("kPendingError");
const kpendingRead = Symbol("kpendingRead");
const kupgraded = Symbol("kupgraded");
const ksocket = Symbol("ksocket");
const khandlers = Symbol("khandlers");
const kclosed = Symbol("closed");
const kended = Symbol("ended");
const kwriteCallback = Symbol("writeCallback");
const kSocketClass = Symbol("kSocketClass");
const kConnectReq = Symbol("kConnectReq");
const kOnUpgradedClose = Symbol("kOnUpgradedClose");
const kOnreadState = Symbol("kOnreadState");

type OnreadState = {
  bufferOpt: Uint8Array | (() => any);
  lastValidBuffer: Uint8Array | null;
  callback: (nread: number, buf: Uint8Array | boolean) => boolean | void;
  tail: Uint8Array[];
  tailOffset: number;
  paused: boolean;
  ended: boolean;
  drainScheduled: boolean;
};

function scheduleOnreadDrain(self: any, state: OnreadState) {
  if (state.drainScheduled || state.paused || self.destroyed) return;
  state.drainScheduled = true;
  queueMicrotask(() => {
    state.drainScheduled = false;
    if (state.paused || self.destroyed) return;
    deliverOnread(self);
  });
}

function finishOnreadEOF(self: any, state: OnreadState) {
  if (!state.ended || self[kended] || self.destroyed) return;
  self[kended] = true;
  if (!self.allowHalfOpen) self.write = writeAfterFIN;
  self.push(null);
  Duplex.prototype.read.$call(self, 0);
}

function deliverOnread(self: any) {
  const state: OnreadState | undefined = self[kOnreadState];
  if (!state) return;

  while (state.tail.length > 0 && !state.paused && !self.destroyed) {
    if (typeof state.bufferOpt === "function") {
      const produced = state.bufferOpt();
      if (produced instanceof Uint8Array) {
        state.lastValidBuffer = produced;
      }
    }
    const userBuf: Uint8Array | true = state.lastValidBuffer ?? true;

    if (userBuf !== true && userBuf.length === 0) {
      state.tail.length = 0;
      state.tailOffset = 0;
      self.destroy(new ErrnoException(UV_ENOBUFS, "read"));
      return;
    }

    const chunk = state.tail[0];
    let nread: number;
    if (userBuf === true) {
      state.tail.shift();
      state.tailOffset = 0;
      nread = chunk.length;
    } else {
      const avail = chunk.length - state.tailOffset;
      const toCopy = avail < userBuf.length ? avail : userBuf.length;
      userBuf.set(chunk.subarray(state.tailOffset, state.tailOffset + toCopy), 0);
      state.tailOffset += toCopy;
      if (state.tailOffset >= chunk.length) {
        state.tail.shift();
        state.tailOffset = 0;
      }
      nread = toCopy;
    }

    self[kBytesRead] += nread;
    let ret: any;
    let threw = true;
    try {
      ret = state.callback(nread, userBuf);
      threw = false;
    } catch (e) {
      globalReportError(e);
    } finally {
      if (threw && state.tail.length > 0 && !state.paused && !self.destroyed) {
        scheduleOnreadDrain(self, state);
      }
    }

    if (ret === false) {
      self.pause();
      break;
    }
  }

  if (state.tail.length === 0 && state.ended && !state.paused && !self.destroyed) {
    finishOnreadEOF(self, state);
  }
}
const kUpgradeServerTLS = Symbol.for("::bunUpgradeServerTLS::");
const kUpgradeClientTLS = Symbol.for("::bunUpgradeClientTLS::");
const kStandaloneWrap = Symbol.for("::bunStandaloneWrap::");
const kVerifyError = Symbol.for("::bunTLSVerifyError::");
let netClientSocketChannel;
let listenStartChannel;
let listenEndChannel;
let listenErrorChannel;
function ensureListenChannels() {
  if (!listenStartChannel) {
    const dc = require("node:diagnostics_channel");
    listenStartChannel = dc.channel("tracing:net.server.listen:asyncStart");
    listenEndChannel = dc.channel("tracing:net.server.listen:asyncEnd");
    listenErrorChannel = dc.channel("tracing:net.server.listen:error");
  }
}
function publishListenError(server, error) {
  if (listenErrorChannel?.hasSubscribers) listenErrorChannel.publish({ server, error });
}
function announceListening(server) {
  if (listenEndChannel?.hasSubscribers) listenEndChannel.publish({ server });
  process.nextTick(emitListeningNextTick, server);
}
const kHasHTTP2 = Symbol.for("::bunhttp2socketbound::");
const kIsNodeHTTPServerSocket = Symbol.for("bun.kIsNodeHTTPServerSocket");

function endNT(self, callback, err) {
  self._handle?.shutdown?.();
  callback(err);
  if (self[kclosed] && !self.destroyed) {
    process.nextTick(destroyNT, self);
  }
}
function emitCloseNT(self, hasError) {
  self.emit("close", hasError);
}
function detachSocket(self) {
  if (!self) self = this;
  const handle = self._handle;
  if (!handle) return;
  if (typeof handle.bytesRead === "number") {
    const state = self[kOnreadState];
    let declined = 0;
    if (state) {
      for (let i = 0; i < state.tail.length; i++) declined += state.tail[i].length;
      declined -= state.tailOffset;
    }
    self[kBytesRead] = handle.bytesRead - declined;
  }
  if (typeof handle.bytesWritten === "number") {
    self[kBytesWritten] = handle.bytesWritten;
  }
  self._handle = null;
  self._sockname = null;
}
function deepestPendingUpgradedWrite(sock) {
  let pending = null;
  let cur = sock;
  while (cur instanceof Socket) {
    if (cur.writableLength > 0) pending = cur;
    cur = cur[kupgraded];
  }
  return pending;
}

function destroyNT(self, err) {
  self.destroy(err);
}
function destroyWhenAborted(err) {
  if (!this.destroyed) {
    this.destroy($makeAbortError(undefined, { cause: err.target.reason }));
  }
}
// in node's code this callback is called 'onReadableStreamEnd' but that seemed confusing when `ReadableStream`s now exist
function onSocketEnd() {
  if (!this.allowHalfOpen) {
    this.write = writeAfterFIN;
  }
}
// Provide a better error message when we call end() as a result
// of the other side sending a FIN.  The standard 'write after end'
// is overly vague, and makes it seem like the user's code is to blame.
function writeAfterFIN(chunk, encoding, cb) {
  if (!this.writableEnded) {
    return Duplex.prototype.write.$call(this, chunk, encoding, cb);
  }

  if (typeof encoding === "function") {
    cb = encoding;
    encoding = null;
  }

  const err = new Error("This socket has been ended by the other party");
  err.code = "EPIPE";
  if (typeof cb === "function") {
    process.nextTick(cb, err);
  }
  this.destroy(err);

  return false;
}
function onConnectEnd() {
  if (!this._hadError && this.secureConnecting && !this[kupgraded]?.destroyed) {
    const options = this[kConnectOptions];
    this._hadError = true;
    const error = new ConnResetException(
      "Client network socket disconnected before secure TLS connection was established",
    );
    if (options) {
      error.path = options.path;
      error.host = options.host;
      error.port = options.port;
      error.localAddress = options.localAddress;
    }
    this.destroy(error);
  }
}

function isFatalTlsAlert(verifyError: any): boolean {
  const code = verifyError?.code;
  if (typeof code !== "string") return false;
  return (
    code === "ERR_SSL_PEER_DID_NOT_RETURN_A_CERTIFICATE" ||
    code.startsWith("ERR_SSL_TLSV1_ALERT_") ||
    code.startsWith("ERR_SSL_SSLV3_ALERT_")
  );
}

const SocketHandlers: SocketHandler = {
  close(socket, err) {
    const self = socket.data;
    if (!self || self[kclosed]) return;
    self[kclosed] = true;
    //socket cannot be used after close
    detachSocket(self);
    SocketEmitEndNT(self, err);
    self.data = null;
  },
  data(socket, buffer) {
    const { data: self } = socket;
    if (!self) return;

    self._unrefTimer();
    self[kBytesRead] += buffer.length;
    const tlsSink = self[kTLSDataSink];
    if (tlsSink) {
      try {
        tlsSink(buffer);
      } catch (e) {
        globalReportError(e);
      }
      return;
    }
    let pushed = true;
    try {
      pushed = self.push(buffer);
    } catch (e) {
      globalReportError(e);
    }
    if (!pushed) {
      socket.pause();
    }
  },
  drain(socket) {
    const self = socket.data;
    if (!self) return;
    const callback = self[kwriteCallback];
    self.connecting = false;
    if (callback) {
      const writeChunk = self._pendingData;
      if (writeChunk == null) {
        self[kBytesWritten] = socket.bytesWritten;
        self[kwriteCallback] = null;
        callback(null);
      } else if (socket.$write(writeChunk, self._pendingEncoding || "utf8")) {
        self._pendingData = self[kwriteCallback] = null;
        callback(null);
      } else {
        self._pendingData = null;
      }

      self[kBytesWritten] = socket.bytesWritten;
    }
    if (self[kended] && !self[kwriteCallback] && self._pendingData == null) {
      socket.unref();
    }
  },
  end(socket) {
    const self = socket.data;
    if (!self) return;

    // we just reuse the same code but we can push null or enqueue right away
    SocketEmitEndNT(self);
  },
  error(socket, error) {
    const self = socket.data;
    if (!self) return;
    if (self._hadError) return;
    if (error?.code === "EPROTO" && error?.syscall === "ssl" && typeof error?.message === "string") {
      const colonIdx = error.message.lastIndexOf(":");
      const reason = colonIdx !== -1 ? error.message.slice(colonIdx + 1) : "";
      if (reason === "NO_RENEGOTIATION") {
        error.code = "ERR_SSL_NO_RENEGOTIATION";
        self.emit("error", error);
        if (!self.destroyed) process.nextTick(destroyNT, self);
        return;
      }
      if (reason.length > 0 && !reason.includes(" ")) {
        error.code = `ERR_SSL_${reason}`;
      }
    }
    if (typeof error?.code === "string" && error.code.startsWith("ERR_SSL_") && !self.secureConnecting) {
      self._hadError = true;
      self.emit("error", error);
      if (!self.destroyed) process.nextTick(destroyNT, self);
      return;
    }
    self._hadError = true;
    self[kPendingError] = error;

    if (self.encrypted && error?.code === "EPROTO" && error?.message?.includes("NO_RENEGOTIATION")) {
      error.code = "ERR_SSL_NO_RENEGOTIATION";
    }

    const callback = self[kwriteCallback];
    if (callback) {
      self[kwriteCallback] = null;
      callback(error);
    }

    self.emit("error", error);
  },
  pskCallback: handlePskCallback,
  open(socket) {
    const self = socket.data;
    if (!self) return;
    // make sure to disable timeout on usocket and handle on TS side
    socket.timeout(0);
    if (self.timeout) {
      self.setTimeout(self.timeout);
    }
    self._handle = socket;
    self.connecting = false;
    const options = self[bunTLSConnectOptions];

    if (options) {
      const { session } = options;
      if (session) {
        self.setSession(session);
      }
    }
    startPsk(self, socket);

    if (self[kSetTOS] !== undefined && socket.setTypeOfService) {
      socket.setTypeOfService(self[kSetTOS]);
    }

    if (self[kSetNoDelay]) {
      socket.setNoDelay(true);
    }

    if (self[kSetKeepAlive]) {
      socket.setKeepAlive(true, self[kSetKeepAliveInitialDelay]);
    }

    if (!self[kupgraded]) {
      self[kBytesWritten] = socket.bytesWritten;
      // this is not actually emitted on nodejs when socket used on the connection
      // this is already emmited on non-TLS socket and on TLS socket is emmited secureConnect after handshake
      try {
        self.emit("connect", self);
        self.emit("ready");
        emitNetConnectPerfEntry(self);
      } catch (e) {
        globalReportError(e);
      }
    }

    SocketHandlers.drain(socket);
  },
  handshake(socket, success, verifyError) {
    const { data: self } = socket;
    if (!self || self.destroyed || self._hadError) return;
    if (!success && verifyError?.code === "ECONNRESET") {
      // will be handled in onConnectEnd
      return;
    }

    self._securePending = false;
    self.secureConnecting = false;
    self._secureEstablished = !!success;

    if (!success && (socket.getCipher()?.name == null || isFatalTlsAlert(verifyError))) {
      self.authorized = false;
      if (verifyError) {
        self.authorizationError = verifyError.code || verifyError.message;
        self._hadError = true;
        self._closeAfterHandlingError = true;
        self.destroy(verifyError);
      } else {
        self.destroy();
      }
      return;
    }

    self.alpnProtocol = socket.alpnProtocol;
    const { checkServerIdentity, checkServerIdentityThis } = self[bunTLSConnectOptions];
    if (!verifyError && !self[kStandaloneWrap] && typeof checkServerIdentity === "function") {
      const hostname = self.servername || self._host || "localhost";
      const cert = self.getPeerCertificate(true);
      if (cert) {
        verifyError = checkServerIdentity.$call(checkServerIdentityThis, hostname, cert);
      }
    } else if (verifyError?.code === "ERR_TLS_CERT_ALTNAME_INVALID" && !verifyError.cert) {
      const cert = self.getPeerCertificate(true);
      if (cert) {
        verifyError.cert = cert;
      }
    }
    if (verifyError) {
      if (self[kVerifyError] !== undefined) self[kVerifyError] = verifyError;
      self.authorized = false;
      if (!self[kStandaloneWrap]) {
        self.authorizationError = verifyError.code || verifyError.message;
      }
      if (self._rejectUnauthorized) {
        socket.terminate?.();
        self.destroy(verifyError);
        return;
      }
    } else {
      if (self[kVerifyError] !== undefined) self[kVerifyError] = null;
      if (!self[kStandaloneWrap]) self.authorized = true;
    }
    try {
      if (!self[kStandaloneWrap]) self.emit("secureConnect");
      self.emit("secure", self);
    } catch (e) {
      globalReportError(e);
    }
    self.removeListener("end", onConnectEnd);
  },
  timeout(socket) {
    const self = socket.data;
    if (!self) return;

    self.emit("timeout", self);
  },
  session(socket, session) {
    const { data: self } = socket;
    if (!self) return;
    self.emit("session", session);
  },
  binaryType: "buffer",
} as const;

function forwardTransportCloseError(raw, err) {
  const parentWrap = raw._parentWrap;
  if (!parentWrap || (raw[kTLSDataSink] === undefined && !raw.encrypted)) return false;
  if (!parentWrap.destroyed && !parentWrap._hadError) {
    if (parentWrap.listenerCount("error") > 0) {
      parentWrap._hadError = true;
      parentWrap.destroy(err);
    } else {
      parentWrap.destroy();
    }
  }
  if (!raw.destroyed) raw.destroy();
  return true;
}

function SocketEmitEndNT(self, _err?) {
  if (!self[kended]) {
    if (!self.allowHalfOpen) {
      self.write = writeAfterFIN;
    }
    self[kended] = true;
    if (!self._parentWrap) {
      self.push(null);
      if (self.readableLength === 0) {
        self.read(0);
      }
    } else {
      const parentWrap = self._parentWrap;
      const tlsEofSink = self[kTLSEofSink];
      if (tlsEofSink) {
        if (!self.destroyed) {
          try {
            tlsEofSink();
          } catch (e) {
            globalReportError(e);
          }
        }
      } else {
        self.push(null);
        if (self.readableLength === 0) {
          self.read(0);
        }
      }
      if (!_err && parentWrap.writableEnded && !parentWrap._readableState?.ended && !parentWrap.destroyed) {
        parentWrap.push(null);
        parentWrap.read(0);
      }
      if (!self.destroyed) {
        if (_err && forwardTransportCloseError(self, _err)) {
          return;
        }
        if (_err || parentWrap.destroyed || (parentWrap.writableEnded && !self.writableLength && (parentWrap.readableEnded || parentWrap.readableLength === 0))) {
          self.destroy(_err);
        }
      }
    }
  }
  if (
    !self.destroyed &&
    (_err ||
      (self[kclosed] &&
        (self._hadError ||
          self.secureConnecting ||
          self[kwriteCallback] ||
          (!self.allowHalfOpen && !self.writableFinished))))
  ) {
    if (!_err && !self._hadError && !self.secureConnecting && !self[kwriteCallback] && self.readableLength > 0) {
      self.once("end", () => {
        if (!self.destroyed && !self.allowHalfOpen && !self.writableFinished) {
          setImmediate(() => {
            if (!self.destroyed) self.destroy();
          });
        }
      });
    } else if (
      !_err &&
      !self._hadError &&
      !self.secureConnecting &&
      !self[kwriteCallback] &&
      self[kTLSEofSink] &&
      self._parentWrap &&
      !self._parentWrap.readableEnded &&
      self._parentWrap.readableLength > 0
    ) {
      self._parentWrap.once("end", () => {
        if (!self.destroyed && !self.allowHalfOpen && !self.writableFinished) {
          self.destroy();
        }
      });
    } else {
      self.destroy(self._hadError ? undefined : _err);
    }
  } else if (!self.destroyed && !self[kwriteCallback] && self._pendingData == null && !self.writableLength) {
    self._handle?.unref?.();
  }
}

function startPsk(self, socket) {
  const psk = self?.[kPsk];
  if (!psk) return;
  const identityHint = psk.identityHint ?? "";
  if (!require("internal/tls").isValidPskIdentityHint(identityHint) || !usePsk(socket, identityHint)) {
    throw $ERR_TLS_PSK_SET_IDENTITY_HINT_FAILED();
  }
}

function handlePskCallback(socket, peerName) {
  const data = socket.data;
  const self = data?.self ?? data;
  if (!self) return;
  const psk = self[kPsk];
  if (self.destroyed || !psk) return;
  if (self.isServer) self.servername = socket.getServername();
  const answer = require("internal/tls").askPskCallback(self, psk.callback, peerName);
  return self.destroyed || (self.isServer && self[kupgraded]?.destroyed) ? undefined : answer;
}

const ServerHandlers: SocketHandler<NetSocket> = {
  pskCallback: handlePskCallback,
  serverName(server, servername, socket) {
    const cb = (server as any)?._SNICallback;
    if (typeof cb !== "function" || !servername) {
      resolveSNI(socket, null, undefined);
      return;
    }
    let settled = false;
    cb.$call(socket?.data ?? server, servername, (err, context) => {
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
  },
  data(socket, buffer) {
    const { data: self } = socket;
    if (!self) return;

    self._unrefTimer();
    self[kBytesRead] += buffer.length;
    const tlsSink = self[kTLSDataSink];
    if (tlsSink) {
      try {
        tlsSink(buffer);
      } catch (e) {
        globalReportError(e);
      }
      return;
    }
    let pushed = true;
    try {
      pushed = self.push(buffer);
    } catch (e) {
      globalReportError(e);
    }
    if (!pushed) {
      socket.pause();
    }
  },
  close(socket, err) {
    $debug("Bun.Server close");
    const data = socket.data;
    if (!data) return;

    {
      if (!data[kclosed]) {
        data[kclosed] = true;
        //socket cannot be used after close
        detachSocket(data);
        SocketEmitEndNT(data, err);
        socket.data = null;
        socket[owner_symbol] = null;
      }
    }
  },
  end(socket) {
    SocketHandlers.end(socket);
  },
  open(socket) {
    $debug("Bun.Server open");
    const self = socket.data as any as NetServer;
    socket[kServerSocket] = self._handle;
    const options = self[bunSocketServerOptions];
    const pauseOnConnect = Boolean(self.pauseOnConnect);
    const { connectionListener, [kSocketClass]: SClass, requestCert, rejectUnauthorized } = options;
    const socketOpts = self._secureContext
      ? { allowHalfOpen: self.allowHalfOpen, secureContext: self._secureContext, pskCallback: undefined }
      : { allowHalfOpen: self.allowHalfOpen, pskCallback: undefined };
    const _socket = new SClass(socketOpts) as NetSocket | TLSSocket;
    _socket.isServer = true;
    if (typeof _socket[bunTlsSymbol] === "function") {
      _socket._requestCert = requestCert;
      _socket._rejectUnauthorized = rejectUnauthorized;
    }

    _socket[kAttach](this.localPort, socket);
    if (self[kPsk]) {
      _socket[kPsk] = self[kPsk];
      startPsk(_socket, socket);
    }

    if (self.blockList) {
      const addressType = isIP(socket.remoteAddress);
      if (addressType && self.blockList.check(socket.remoteAddress, `ipv${addressType}`)) {
        socket.end();
        return;
      }
    }
    if (self.maxConnections != null && self._connections >= self.maxConnections) {
      const data = {
        localAddress: _socket.localAddress,
        localPort: _socket.localPort || this.localPort,
        localFamily: _socket.localFamily,
        remoteAddress: _socket.remoteAddress,
        remotePort: _socket.remotePort,
        remoteFamily: _socket.remoteFamily || "IPv4",
      };

      socket.end();
      self.emit("drop", data);
      return;
    }

    const bunTLS = _socket[bunTlsSymbol];
    const isTLS = typeof bunTLS === "function";

    self._connections++;
    _socket.server = self;

    if (self.noDelay && socket.setNoDelay) {
      _socket[kSetNoDelay] = true;
      socket.setNoDelay(true);
    }
    if (self.keepAlive && socket.setKeepAlive) {
      _socket[kSetKeepAlive] = true;
      _socket[kSetKeepAliveInitialDelay] = keepAliveDelayOf(self);
      socket.setKeepAlive(true, _socket[kSetKeepAliveInitialDelay]);
    }

    if (pauseOnConnect) {
      _socket.pause();
      socket.pause();
    }

    if (typeof connectionListener === "function") {
      if (!isTLS) {
        self.prependOnceListener("connection", connectionListener);
      }
    }
    try {
      self.emit("connection", _socket);
    } catch (e) {
      globalReportError(e);
    }
    // the duplex implementation start paused, so we resume when pauseOnConnect is falsy
    if (!pauseOnConnect && !isTLS && !_socket.isPaused()) {
      if (_socket.listenerCount("data") > 0) {
        _socket.resume();
      } else {
        socket.resume();
      }
    }
  },
  handshake(socket, success, verifyError) {
    const self = socket.data;
    if (self[khandshakeTimer]) {
      clearTimeout(self[khandshakeTimer]);
      self[khandshakeTimer] = undefined;
    }
    if (!success && verifyError?.code === "ECONNRESET") {
      const err = new ConnResetException("socket hang up");
      self.emit("_tlsError", err);
      if (!self[kerrorEmitted]) {
        self[kerrorEmitted] = true;
        self.server.emit("tlsClientError", err, self);
      }
      self._hadError = true;
      // error before handshake on the server side will only be emitted using tlsClientError
      self.destroy(err);
      return;
    }
    self._securePending = false;
    self.secureConnecting = false;
    self._secureEstablished = !!success;
    self.servername = socket.getServername() || false;
    const server = self.server!;
    self.alpnProtocol = socket.alpnProtocol;
    if (!success && (socket.getCipher()?.name == null || isFatalTlsAlert(verifyError))) {
      self.authorized = false;
      if (verifyError) {
        self.authorizationError = verifyError.code || verifyError.message;
      }
      let err = verifyError;
      if (!err) {
        err = new Error("TLS handshake failed");
        err.code = "ERR_SSL_SSLV3_ALERT_HANDSHAKE_FAILURE";
      }
      if (!self[kerrorEmitted]) {
        self[kerrorEmitted] = true;
        server.emit("tlsClientError", err, self);
      }
      self._hadError = true;
      self.destroy();
      return;
    }
    if (self._requestCert || self._rejectUnauthorized) {
      if (verifyError) {
        self.authorized = false;
        self.authorizationError = verifyError.code || verifyError.message;
        if (self._rejectUnauthorized) {
          if (!self[kerrorEmitted]) {
            self[kerrorEmitted] = true;
            server.emit("tlsClientError", verifyError, self);
          }
          // if we reject we still need to emit secure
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
    self._releaseControl?.();
    const connectionListener = server[bunSocketServerOptions]?.connectionListener;
    if (typeof connectionListener === "function") {
      server.prependOnceListener("secureConnection", connectionListener);
    }
    try {
      server.emit("secureConnection", self);
      // after secureConnection event we emmit secure and secureConnect
      self.emit("secure", self);
      self.emit("secureConnect");
    } catch (e) {
      globalReportError(e);
    }
    if (server.pauseOnConnect) {
      self.pause();
    } else {
      self.resume();
    }
  },
  error(socket, error) {
    const data = socket.data;
    if (!data) return;

    if (data._hadError) return;
    if (error?.code === "EPROTO" && error?.syscall === "ssl" && typeof error?.message === "string") {
      const colonIdx = error.message.lastIndexOf(":");
      const reason = colonIdx !== -1 ? error.message.slice(colonIdx + 1) : "";
      if (reason.length > 0 && !reason.includes(" ")) {
        error.code = `ERR_SSL_${reason}`;
      }
    }
    const bunTLS = data[bunTlsSymbol];

    if (typeof bunTLS === "function") {
      if (data[khandshakeTimer]) {
        clearTimeout(data[khandshakeTimer]);
        data[khandshakeTimer] = undefined;
      }
      // Destroy socket if error happened before handshake's finish
      if (!data._secureEstablished) {
        data._hadError = true;
        if (data.isServer) {
          if (!data[kerrorEmitted]) {
            data[kerrorEmitted] = true;
            data.server?.emit("tlsClientError", error, data);
          }
          data.destroy();
          return;
        }
        data.destroy(error);
      } else if (
        data.isServer &&
        data._rejectUnauthorized &&
        /peer did not return a certificate/.test(error?.message)
      ) {
        data._hadError = true;
        // Ignore server's authorization errors
        data.destroy();
      } else {
        // Emit error
        data._emitTLSError(error);
        if (!data[kerrorEmitted]) {
          data[kerrorEmitted] = true;
          data.server?.emit("tlsClientError", error, data);
        }
        SocketHandlers.error(socket, error, true);
        return;
      }
    }
    SocketHandlers.error(socket, error, true);
    data.server?.emit("clientError", error, data);
  },
  timeout(socket) {
    SocketHandlers.timeout(socket);
  },
  drain(socket) {
    SocketHandlers.drain(socket);
  },
  binaryType: "buffer",
} as const;

// TODO: SocketHandlers2 is a bad name but its temporary. reworking the Server in a followup PR
const SocketHandlers2: SocketHandler<NonNullable<import("node:net").Socket["_handle"]>["data"]> = {
  pskCallback: handlePskCallback,
  open(socket) {
    $debug("Bun.Socket open");
    if (!socket.data) return;
    let { self, req } = socket.data;
    if (!self) return;
    socket[owner_symbol] = self;
    $debug("self[kupgraded]", String(self[kupgraded]));
    socket.data.req = undefined;
    self[kConnectReq] = undefined;
    if (!self[kupgraded] && req) req.oncomplete(0, self._handle, req, true, true);
    if (self.pauseOnConnect) {
      self.pause();
      socket.pause();
    }
    const options = self[bunTLSConnectOptions];
    if (options) {
      const { session } = options;
      if (session) {
        if (!self._handle) self._handle = socket;
        self.setSession(session);
      }
    }
    startPsk(self, socket);
    if (self[kupgraded]) {
      self.connecting = false;
      if (self._pendingData != null) {
        SocketHandlers2.drain!(socket);
      }
    }
  },
  data(socket, buffer) {
    $debug("Bun.Socket data");
    if (!socket.data) return;
    const { self } = socket.data;
    if (!self) return;
    self._unrefTimer();
    self[kBytesRead] += buffer.length;
    const tlsSink = self[kTLSDataSink];
    if (tlsSink) {
      try {
        tlsSink(buffer);
      } catch (e) {
        globalReportError(e);
      }
      return;
    }
    if (!self.readable || self._readableState?.ended) {
      socket.pause();
      return;
    }
    let pushed = true;
    try {
      pushed = self.push(buffer);
    } catch (e) {
      globalReportError(e);
    }
    if (!pushed) socket.pause();
  },
  drain(socket) {
    $debug("Bun.Socket drain");
    if (!socket.data) return;
    const { self } = socket.data;
    if (!self) return;
    const callback = self[kwriteCallback];
    self.connecting = false;
    if (callback) {
      const writeChunk = self._pendingData;
      if (writeChunk == null) {
        self[kBytesWritten] = socket.bytesWritten;
        self[kwriteCallback] = null;
        callback(null);
      } else {
        const writeRes = socket.$write(writeChunk, self._pendingEncoding || "utf8");
        self[kBytesWritten] = socket.bytesWritten;
        if (writeRes === true) {
          self._pendingData = self[kwriteCallback] = null;
          callback(null);
        } else if (writeRes !== false) {
          self._pendingData = self[kwriteCallback] = null;
          callback(writeRes);
        } else {
          self._pendingData = null;
        }
      }
    }
    if (self[kended] && !self[kwriteCallback] && self._pendingData == null) {
      socket.unref();
    }
  },
  end(socket) {
    $debug("Bun.Socket end");
    if (!socket.data) return;
    const { self } = socket.data;
    if (!self || self[kended]) return;
    const onreadState: OnreadState | undefined = self[kOnreadState];
    if (onreadState && (onreadState.paused || onreadState.tail.length > 0)) {
      onreadState.ended = true;
      return;
    }
    self[kended] = true;
    if (!self.allowHalfOpen) self.write = writeAfterFIN;
    const tlsEofSink = self[kTLSEofSink];
    if (tlsEofSink) {
      if (!self.destroyed) {
        try {
          tlsEofSink();
        } catch (e) {
          globalReportError(e);
        }
      }
    } else {
      self.push(null);
      self.read(0);
    }
    if (!self.destroyed && !self[kwriteCallback] && self._pendingData == null && !self.writableLength) {
      socket.unref();
    }
  },
  close(socket, err) {
    $debug("Bun.Socket close");
    if (!socket.data) return;
    let { self, req } = socket.data;
    if (!self) return;
    if (req) {
      socket.data.req = undefined;
      self[kConnectReq] = undefined;
      if (typeof req.oncomplete === "function") {
        req.oncomplete(UV_ECANCELED, socket, req, false, false);
      }
    }
    if (err) $debug(err);
    if (self[kclosed]) return;
    self[kclosed] = true;
    // TODO: should we be doing something with err?
    const wasEnded = self[kended];
    self[kended] = true;
    if (!self.allowHalfOpen) self.write = writeAfterFIN;
    if (!self.destroyed) {
      const tlsEofSink = self[kTLSEofSink];
      if (tlsEofSink) {
        if (!wasEnded) {
          try {
            tlsEofSink();
          } catch (e) {
            globalReportError(e);
          }
        }
      } else {
        self.push(null);
        self.read(0);
      }
      if (self.secureConnecting && !self._hadError && (!err || err.code === "EPIPE")) {
        if (self[kStandaloneWrap] || self._readableState?.endEmitted) {
          onConnectEnd.$call(self);
        } else if (!self.isServer && self[kupgraded]?.writableEnded) {
          process.nextTick(() => onConnectEnd.$call(self));
        }
      } else if (!err && self.writableEnded && !self._hadError && !self.secureConnecting && !self[kwriteCallback]) {
        const onEnd = () => {
          if (!self.destroyed) self.destroy();
        };
        if (tlsEofSink && self._parentWrap && !self._parentWrap.readableEnded && self._parentWrap.readableLength > 0) {
          self._parentWrap.once("end", onEnd);
        } else if (self.readableEnded || tlsEofSink) {
          onEnd();
        } else {
          self.once("end", onEnd);
        }
      } else if (wasEnded && !self._hadError && !self.secureConnecting && err) {
        // Peer already sent FIN: a reset arriving behind it belongs to an
        // in-flight write or the next write, not to the finished read side.
        const callback = self[kwriteCallback];
        if (callback) {
          self[kwriteCallback] = null;
          const pendingErr = self[kPendingError];
          self[kPendingError] = undefined;
          const rawErr = pendingErr ?? err;
          const writeErr = new ErrnoException(typeof rawErr?.errno === "number" ? rawErr.errno : UV_ECONNRESET, "write");
          self._hadError = true;
          callback(writeErr);
          if (!self.destroyed) process.nextTick(destroyNT, self, writeErr);
        } else if (self[kHasHTTP2]) {
          const pendingErr = self[kPendingError];
          self[kPendingError] = undefined;
          self.destroy(pendingErr ?? err);
        }
      } else if (err && self._parentWrap && (self[kTLSDataSink] !== undefined || self.encrypted) && !self._hadError) {
        forwardTransportCloseError(self, err);
      } else if (err || self._hadError || self.secureConnecting) {
        const pendingErr = self[kPendingError];
        self[kPendingError] = undefined;
        self.destroy(pendingErr ?? (self._hadError ? undefined : err));
      }
    }
  },
  handshake(socket, success, verifyError) {
    $debug("Bun.Socket handshake");
    const { self } = socket.data;
    if (!self || self.destroyed || self._hadError) return;
    if (!success && verifyError?.code === "ECONNRESET") {
      // will be handled in onConnectEnd
      return;
    }

    self._securePending = false;
    self.secureConnecting = false;
    self._secureEstablished = !!success;

    if (!success && (socket.getCipher()?.name == null || isFatalTlsAlert(verifyError))) {
      self.authorized = false;
      if (verifyError) {
        self.authorizationError = verifyError.code || verifyError.message;
        self._hadError = true;
        self._closeAfterHandlingError = true;
        self.destroy(verifyError);
      } else {
        self.destroy();
      }
      return;
    }

    self.alpnProtocol = socket.alpnProtocol;
    const { checkServerIdentity, checkServerIdentityThis } = self[bunTLSConnectOptions];
    if (!verifyError && !self[kStandaloneWrap] && typeof checkServerIdentity === "function") {
      const hostname = self.servername || self._host || "localhost";
      const cert = self.getPeerCertificate(true);
      if (cert) {
        verifyError = checkServerIdentity.$call(checkServerIdentityThis, hostname, cert);
      }
    } else if (verifyError?.code === "ERR_TLS_CERT_ALTNAME_INVALID" && !verifyError.cert) {
      const cert = self.getPeerCertificate(true);
      if (cert) {
        verifyError.cert = cert;
      }
    }
    if (verifyError) {
      if (self[kVerifyError] !== undefined) self[kVerifyError] = verifyError;
      self.authorized = false;
      if (!self[kStandaloneWrap]) {
        self.authorizationError = verifyError.code || verifyError.message;
      }
      if (self._rejectUnauthorized) {
        socket.terminate?.();
        self.destroy(verifyError);
        return;
      }
    } else {
      if (self[kVerifyError] !== undefined) self[kVerifyError] = null;
      if (!self[kStandaloneWrap]) self.authorized = true;
    }
    try {
      if (!self[kStandaloneWrap]) self.emit("secureConnect");
      self.emit("secure", self);
    } catch (e) {
      globalReportError(e);
    }
    self.removeListener("end", onConnectEnd);
  },
  session(socket, session) {
    const { self } = socket.data;
    if (!self) return;
    self.emit("session", session);
  },
  error(socket, error) {
    $debug("Bun.Socket error");
    if (socket.data === undefined) return;
    const { self } = socket.data;
    if (self._hadError) return;
    if (error?.code === "EPROTO" && error?.syscall === "ssl" && typeof error?.message === "string") {
      const colonIdx = error.message.lastIndexOf(":");
      const reason = colonIdx !== -1 ? error.message.slice(colonIdx + 1) : "";
      if (reason === "NO_RENEGOTIATION") {
        error.code = "ERR_SSL_NO_RENEGOTIATION";
        self.emit("error", error);
        if (!self.destroyed) process.nextTick(destroyNT, self);
        return;
      }
      if (reason.length > 0 && !reason.includes(" ")) {
        error.code = `ERR_SSL_${reason}`;
      }
    }
    if (typeof error?.code === "string" && error.code.startsWith("ERR_SSL_") && !self.secureConnecting) {
      self._hadError = true;
      self.emit("error", error);
      if (!self.destroyed) process.nextTick(destroyNT, self);
      return;
    }
    self._hadError = true;
    const prevConnectReq = self[kConnectReq];
    const callback = self[kwriteCallback];
    const outError =
      callback && error?.syscall === "write" && typeof error?.errno === "number"
        ? new ErrnoException(error.errno, "write")
        : error;
    self[kPendingError] = outError;

    if (callback) {
      self[kwriteCallback] = null;
      callback(outError);
    }

    if (!self.destroyed && self[kConnectReq] === prevConnectReq) {
      if (self.secureConnecting) {
        self._closeAfterHandlingError = true;
      }
      process.nextTick(destroyNT, self, outError);
    }
  },
  timeout(socket) {
    $debug("Bun.Socket timeout");
    const { self } = socket.data;
    self.emit("timeout", self);
  },
  connectError(socket, error) {
    $debug("Bun.Socket connectError");
    const data = socket?.data;
    if (!data) return;
    const { self, req } = data;
    if (!req) return;
    socket[owner_symbol] = self;
    data.req = undefined;
    self[kConnectReq] = undefined;
    // doConnect dispatches this synchronously when connect()/bind() fails at
    // the syscall; surface it as kConnectTcp/Pipe's return value (callers'
    // Node-derived `if (err)` expects that) instead of re-entering oncomplete.
    if (req!.dispatching) {
      req.errno = error.errno || UV_ECANCELED;
      return;
    }
    req!.oncomplete(error.errno, self._handle, req, true, true);
  },
};

function kConnectTcp(self, addressType, req, address, port) {
  $debug("SocketHandle.kConnectTcp", addressType, address, port);
  // Node dials through the handle, and @mswjs/interceptors replaces these methods to take over the connection.
  const handle = self._handle;
  const replaced = addressType === 6 ? handle?.connect6 : handle?.connect;
  if (typeof replaced === "function") return replaced.$call(handle, req, address, port);
  return kConnectDispatch(self, req, {
    hostname: address,
    port,
    ipv6Only: addressType === 6,
    allowHalfOpen: true,
    tls: req.tls,
    data: { self, req },
    socket: self[khandlers],
  });
}

function kConnectPipe(self, req, address) {
  $debug("SocketHandle.kConnectPipe");
  const handle = self._handle;
  const replaced = handle?.connect;
  if (typeof replaced === "function") return replaced.$call(handle, req, address);
  return kConnectDispatch(self, req, {
    hostname: address,
    unix: address,
    allowHalfOpen: true,
    tls: req.tls,
    data: { self, req },
    socket: self[khandlers],
  });
}

function kConnectDispatch(self, req, opts, handleOverride?) {
  // Node's TCPWrap returns errno for sync uv_*_connect failure and defers
  // oncomplete; doConnect instead fires connectError inside this call. Bracket
  // it so connectError hands the errno back here instead of re-entering.
  const targetHandle = handleOverride ?? self._handle;
  req.dispatching = true;
  self[kConnectReq] = req;
  const promise = doConnect(targetHandle, opts);
  req.dispatching = false;
  promise.catch(reason => {
    // eat this so there's no unhandledRejection
    // we already catch this in connectError and error
    if (self[kConnectReq] === req) {
      self[kConnectReq] = undefined;
      req.oncomplete(reason?.errno || UV_ECANCELED, targetHandle, req, true, true);
    }
  });
  const errno = req.errno;
  if (errno !== undefined) {
    req.errno = undefined;
    self[kConnectReq] = undefined;
    return errno;
  }
  return 0;
}

function Socket(options?) {
  if (!(this instanceof Socket)) return new Socket(options);

  let {
    socket,
    signal,
    allowHalfOpen = false,
    onread = null,
    noDelay = false,
    keepAlive = false,
    keepAliveInitialDelay,
    ...opts
  } = options || {};

  if (options?.objectMode) throw $ERR_INVALID_ARG_VALUE("options.objectMode", options.objectMode, "is not supported");
  if (options?.readableObjectMode)
    throw $ERR_INVALID_ARG_VALUE("options.readableObjectMode", options.readableObjectMode, "is not supported");
  if (options?.writableObjectMode)
    throw $ERR_INVALID_ARG_VALUE("options.writableObjectMode", options.writableObjectMode, "is not supported");

  if (keepAliveInitialDelay !== undefined) {
    validateNumber(keepAliveInitialDelay, "options.keepAliveInitialDelay");
    if (keepAliveInitialDelay < 0) keepAliveInitialDelay = 0;
  }

  let adoptedFdType: string | undefined;
  if (opts?.fd !== undefined) {
    validateInt32(opts.fd, "options.fd", 0);
    adoptedFdType = guessHandleType(opts.fd);
    if (opts.writable || opts.readable) {
      if (adoptedFdType !== "TCP" && adoptedFdType !== "PIPE") {
        throw $ERR_INVALID_FD_TYPE(adoptedFdType);
      }
    }
  }
  let typeOfService: number | undefined;
  if (opts?.typeOfService !== undefined) {
    validateInt32(opts.typeOfService, "options.typeOfService", 0, 255);
    typeOfService = opts.typeOfService;
  }

  const readable = opts.readable !== undefined ? Boolean(opts.readable) : true;
  const writable = opts.writable !== undefined ? Boolean(opts.writable) : true;

  Duplex.$call(this, {
    ...opts,
    allowHalfOpen,
    readable,
    writable,
    //For node.js compat do not emit close on destroy.
    emitClose: false,
    autoDestroy: true,
    // Handle strings directly.
    decodeStrings: false,
  });
  if (!readable) {
    this.readable = false;
    this._readableState.ended = true;
  }
  this._parent = null;
  this._parentWrap = null;
  this[kpendingRead] = undefined;
  this[kupgraded] = null;

  if (typeOfService !== undefined) {
    this[kSetTOS] = typeOfService;
  }
  this[kSetNoDelay] = Boolean(noDelay);
  this[kSetKeepAlive] = Boolean(keepAlive);
  // Bun's native _handle.setKeepAlive takes milliseconds (it is the public
  // Bun.Socket), so store ms here. Node stores seconds because libuv does.
  this[kSetKeepAliveInitialDelay] = MathMax(0, ~~keepAliveInitialDelay);

  this[khandlers] = SocketHandlers2;
  this[kBytesRead] = 0;
  this[kBytesWritten] = undefined;
  this[kclosed] = false;
  this[kended] = false;
  this.connecting = false;
  this._host = undefined;
  this._port = undefined;
  this[bunTLSConnectOptions] = null;
  this.timeout = 0;
  this[kwriteCallback] = undefined;
  this._pendingData = undefined;
  this._pendingEncoding = undefined; // for compatibility
  this._hadError = false;
  this.isServer = false;
  this._handle = null;
  this[ksocket] = undefined;
  this.server = undefined;
  this.pauseOnConnect = false;
  this._peername = null;
  this._sockname = null;
  this._closeAfterHandlingError = false;

  // Shut down the socket when we're finished with it.
  this.on("end", onSocketEnd);

  this[kAdoptedFd] = undefined;
  if (opts?.fd !== undefined && (adoptedFdType === "TCP" || adoptedFdType === "PIPE") && (readable || writable)) {
    const { fd } = opts;
    validateInt32(fd, "fd", 0);
    if (adoptedFdType === "PIPE" || (!readable && writable)) {
      this[kAdoptedFd] = fd;
      this[kBytesWritten] = 0;
    } else {
      this._handle = newDetachedSocket(typeof this[bunTlsSymbol] === "function");
      initSocketHandle(this);
      doConnect(this._handle, {
        data: { self: this, req: undefined },
        fd,
        socket: SocketHandlers2,
        allowHalfOpen: true,
      }).catch(error => {
        if (!this.destroyed) {
          this.emit("error", error);
          this.emit("close", true);
        }
      });
    }
  }

  if (socket instanceof Socket) {
    this[ksocket] = socket;
  }
  if (onread) {
    if (typeof onread !== "object") {
      throw new TypeError("onread must be an object");
    }
    if (typeof onread.callback !== "function") {
      throw new TypeError("onread.callback must be a function");
    }
    const onreadState: OnreadState = {
      bufferOpt: onread.buffer,
      lastValidBuffer: onread.buffer instanceof Uint8Array ? onread.buffer : null,
      callback: onread.callback,
      tail: [],
      tailOffset: 0,
      paused: false,
      ended: false,
      drainScheduled: false,
    };
    this[kOnreadState] = onreadState;
    // when the onread option is specified we use a different handlers object
    this[khandlers] = {
      ...SocketHandlers2,
      data(socket, buffer) {
        const { self } = socket.data;
        if (!self) return;
        self._unrefTimer();
        const state: OnreadState | undefined = self[kOnreadState];
        if (!state) return SocketHandlers2.data!(socket, buffer);
        if (buffer.length > 0) {
          state.tail.push(buffer);
        }
        if (!state.paused) {
          deliverOnread(self);
        }
      },
    };
  }
  if (signal) {
    if (signal.aborted) {
      process.nextTick(destroyNT, this, $makeAbortError(undefined, { cause: signal.reason }));
    } else {
      addAbortSignal(signal, this);
    }
  }
  if (opts.blockList) {
    if (!BlockList.isBlockList(opts.blockList)) {
      throw $ERR_INVALID_ARG_TYPE("options.blockList", "net.BlockList", opts.blockList);
    }
    this.blockList = opts.blockList;
  }
}
$toClass(Socket, "Socket", Duplex);

Socket.prototype.address = function address() {
  return {
    address: this.localAddress,
    family: this.localFamily,
    port: this.localPort,
  };
};

Socket.prototype._onTimeout = function () {
  this.emit("timeout");
};

Object.defineProperty(Socket.prototype, "bufferSize", {
  get: function () {
    return this.writableLength;
  },
});

// https://github.com/nodejs/node/blob/v26.3.0/lib/net.js#L939-L950
Object.defineProperty(Socket.prototype, "bytesRead", {
  configurable: false,
  enumerable: true,
  get: function () {
    const handle = this._handle;
    if (handle && typeof handle.bytesRead === "number") {
      const state = this[kOnreadState];
      let declined = 0;
      if (state) {
        for (let i = 0; i < state.tail.length; i++) declined += state.tail[i].length;
        declined -= state.tailOffset;
      }
      return handle.bytesRead - declined;
    }
    return this[kBytesRead] || 0;
  },
});

// https://github.com/nodejs/node/blob/v26.3.0/lib/net.js#L1043-L1045
Object.defineProperty(Socket.prototype, "_bytesDispatched", {
  get: function () {
    const handle = this._handle;
    return (handle && typeof handle.bytesWritten === "number" ? handle.bytesWritten : this[kBytesWritten]) || 0;
  },
});

Object.defineProperty(Socket.prototype, "bytesWritten", {
  get: function () {
    let bytes = this._bytesDispatched;
    const data = this._pendingData;
    const writableBuffer = this.writableBuffer;
    if (!writableBuffer) return undefined;
    for (const el of writableBuffer) {
      bytes += el.chunk instanceof Buffer ? el.chunk.length : Buffer.byteLength(el.chunk, el.encoding);
    }
    if ($isArray(data)) {
      // Was a writev, iterate over chunks to get total length
      for (let i = 0; i < data.length; i++) {
        const chunk = data[i];
        if (data.allBuffers || chunk instanceof Buffer) bytes += chunk.length;
        else bytes += Buffer.byteLength(chunk.chunk, chunk.encoding);
      }
    } else if (data) {
      // Writes are either a string or a Buffer.
      if (typeof data !== "string") bytes += data.length;
      else bytes += Buffer.byteLength(data, this._pendingEncoding || "utf8");
    }
    return bytes;
  },
});

Socket.prototype[kAttach] = function (port, socket) {
  socket.data = this;
  socket[owner_symbol] = this;
  if (this.timeout) {
    this.setTimeout(this.timeout);
  }
  // make sure to disable timeout on usocket and handle on TS side
  socket.timeout(0);
  this._handle = socket;
  this.connecting = false;

  if (this[kSetTOS] !== undefined && socket.setTypeOfService) {
    socket.setTypeOfService(this[kSetTOS]);
  }

  if (this[kSetNoDelay]) {
    socket.setNoDelay(true);
  }

  if (this[kSetKeepAlive]) {
    socket.setKeepAlive(true, this[kSetKeepAliveInitialDelay]);
  }

  if (!this[kupgraded]) {
    this[kBytesWritten] = socket.bytesWritten;
    if (!this.isServer) {
      // this is not actually emitted on nodejs when socket used on the connection
      // this is already emmited on non-TLS socket and on TLS socket is emmited secureConnect after handshake
      try {
        this.emit("connect", this);
        this.emit("ready");
        emitNetConnectPerfEntry(this);
      } catch (e) {
        globalReportError(e);
      }
    }
  }
  SocketHandlers.drain(socket);
};

function onUpgradedClose(self, connection) {
  if (self[kupgraded] !== connection) return;
  if (!self._hadError && !self.isServer && self.secureConnecting && !self.writableEnded && !self.destroyed && !connection.connecting && (connection._handle != null || connection.writableEnded)) {
    const options = self[kConnectOptions];
    self._hadError = true;
    const error = new ConnResetException(
      "Client network socket disconnected before secure TLS connection was established",
    );
    if (options) {
      error.path = options.path;
      error.host = options.host;
      error.port = options.port;
      error.localAddress = options.localAddress;
    }
    self.destroy(error);
    return;
  }
  if ((self[kended] || self._readableState?.ended) && !self.readableEnded) {
    self.once("end", self[kOnUpgradedClose]);
  } else if (!self.allowHalfOpen && !self.writableFinished && !self._hadError && !self.destroyed) {
    if (self.writableEnding) {
      self.once("finish", self[kOnUpgradedClose]);
    } else if (self.writable) {
      process.nextTick(() => {
        if (self.writableEnding && !self.writableFinished && !self._hadError && !self.destroyed) {
          self.once("finish", self[kOnUpgradedClose]);
        } else {
          self.destroy();
        }
      });
    } else {
      self.destroy();
    }
  } else {
    self.destroy();
  }
}

function destroyWhenUpgradedCloses(self, connection) {
  connection.once("close", (self[kOnUpgradedClose] = onUpgradedClose.bind(null, self, connection)));
}

function onUpgradedError(self, err) {
  if (self.destroyed || self._hadError) return;
  self._hadError = true;
  self._emitTLSError(err);
  if (!self._controlReleased && self.server) {
    self.destroy();
  }
}

function isStreamLike(socket) {
  return (
    socket != null &&
    typeof socket === "object" &&
    (socket instanceof Duplex ||
      (typeof socket.on === "function" &&
        typeof socket.write === "function" &&
        typeof socket.end === "function" &&
        typeof socket.pause === "function" &&
        typeof socket.resume === "function"))
  );
}

function linkUpgraded(self, connection) {
  const isSocket = connection instanceof Socket;
  const isHTTPServerSocket =
    isSocket && !connection.connecting && (Boolean(connection[kIsNodeHTTPServerSocket]) || connection._handle === undefined);
  self[kupgraded] = connection;
  self._parent = isSocket ? connection : null;
  destroyWhenUpgradedCloses(self, connection);
  connection.on("error", onUpgradedError.bind(null, self));
  self.connecting = isSocket && !isHTTPServerSocket && (connection.connecting || !connection._handle);
}

function onUpgradedConnect(self, connection) {
  if (self.destroyed || self[kupgraded] !== connection) return;
  self.connecting = false;
  self.emit("connect");
}

function onUpgradedEnd(connection, eof) {
  if (!connection.destroyed) eof();
}

function attachTLSEngine(self, connection, options) {
  if (connection[kOnreadState]) {
    connection[kOnreadState].tail.length = 0;
    connection[kOnreadState].paused = false;
    connection[kOnreadState].ended = false;
    connection[kOnreadState] = undefined;
  }
  const [handle, events] = upgradeDuplexToTLS(connection, options);
  if (connection instanceof Socket) {
    connection._parentWrap = self;
    if (!connection.encrypted) {
      connection[kTLSDataSink] = events[0];
      connection[kTLSEofSink] = events[1];
    }
  }
  connection.on("data", events[0]);
  connection.on("end", onUpgradedEnd.bind(null, connection, events[1]));
  connection.on("drain", events[2]);
  connection.on("close", events[3]);
  // Ensure engine's close handler runs before onUpgradedClose so peer EOF/raw.end()
  // can push(null) and drain 'end' before destroyWhenUpgradedCloses tears down self.
  if (self[kOnUpgradedClose]) {
    connection.removeListener("close", self[kOnUpgradedClose]);
    connection.once("close", self[kOnUpgradedClose]);
  }
  connection.resume();
  handle._parentWrap = self;
  self._handle = handle;
}

function attachClientTLS(self, connection, tls, upgradeDuplex) {
  const handle = connection._handle;
  if (self.destroyed) return;
  if (connection[kOnreadState]) {
    connection[kOnreadState].tail.length = 0;
    connection[kOnreadState].paused = false;
    connection[kOnreadState].ended = false;
    connection[kOnreadState] = undefined;
  }
  if (!upgradeDuplex && (!handle || connection.destroyed)) {
    if (!self._hadError && self.secureConnecting) {
      const options = self[kConnectOptions];
      self._hadError = true;
      const error = new ConnResetException(
        "Client network socket disconnected before secure TLS connection was established",
      );
      if (options) {
        error.path = options.path;
        error.host = options.host;
        error.port = options.port;
        error.localAddress = options.localAddress;
      }
      process.nextTick(emitErrorAndCloseNextTick, self, error);
    }
    return;
  }
  if (!upgradeDuplex && (connection.encrypted || connection.isServer || connection.writableLength > 0 || (handle && isNamedPipeSocket(handle)))) {
    upgradeDuplex = true;
  }
  const options = { data: { self, req: { oncomplete: afterConnect } }, tls, socket: self[khandlers], isServer: false };
  try {
    if (upgradeDuplex) {
      attachTLSEngine(self, connection, options);
    } else {
      const result = upgradeTLSDeferred(handle, options);
      if (result) {
        const [raw, tlsHandle] = result;
        connection._handle = raw;
        connection._parentWrap = self;
        connection[kTLSDataSink] = () => {};
        connection[kTLSEofSink] = () => {};
        self[kDeferredRawClose] = true;
        self.once("close", self[kCloseRawConnection]);
        raw.connecting = false;
        tlsHandle._parentWrap = self;
        self._handle = tlsHandle;
      } else {
        self._handle = null;
        throw new Error("Invalid socket");
      }
    }
  } catch (error) {
    process.nextTick(emitErrorAndCloseNextTick, self, error);
  }
}

Socket.prototype[kCloseRawConnection] = function () {
  const connection = this[kupgraded];
  if (this[kOnUpgradedClose]) {
    connection.removeListener("close", this[kOnUpgradedClose]);
  }
  connection.connecting = false;
  connection._handle = null;
  connection.unref();
  connection.destroy();
};

Socket.prototype.connect = function connect(...args) {
  $debug("Socket.prototype.connect");
  const wasConnecting = this.connecting;
  {
    const [options, connectListener] =
      $isArray(args[0]) && args[0][normalizedArgsSymbol] ? args[0] : normalizeArgs(args);
    let connection = this[ksocket];
    let upgradeDuplex = false;
    let { port, host, path, socket, rejectUnauthorized, checkServerIdentity, session, fd, pauseOnConnect } = options;
    if (
      (this[kAdoptedFd] !== undefined && this[kAdoptedFd] !== null) ||
      (!this.destroyed && !this.connecting && this._handle && (this.isServer || this[kConnectOptions] === undefined))
    ) {
      const err = new ErrnoException(UV_EISCONN, "connect");
      process.nextTick(() => {
        if (!this.destroyed) {
          this.destroy(err);
        }
      });
      return this;
    }
    if (typeof this[bunTlsSymbol] === "function") {
      this.servername = options.servername;
    }
    if (host !== undefined) {
      this._host = host;
    }
    if (this._readableState) {
      this._readableState.reading = false;
    }
    if (socket) {
      connection = socket;
    }
    if (fd !== undefined && fd !== null) {
      if (!this._handle) {
        this._handle = newDetachedSocket(typeof this[bunTlsSymbol] === "function");
        initSocketHandle(this);
      }
      doConnect(this._handle, {
        data: { self: this, req: undefined },
        fd: fd,
        socket: SocketHandlers2,
        allowHalfOpen: true,
      }).catch(error => {
        if (!this.destroyed) {
          this.emit("error", error);
          this.emit("close", true);
        }
      });
    }
    this.pauseOnConnect = pauseOnConnect;
    if (pauseOnConnect) {
      this.pause();
    } else {
      process.nextTick(() => {
        if (!this.connecting && !this.isPaused()) this.read(0);
      });
      if (fd === undefined || fd === null) {
        this.connecting = true;
      }
    }
    if (fd !== undefined && fd !== null) {
      return this;
    }
    if (
      // TLSSocket already created a socket and is forwarding it here. This is a private API.
      !(socket && $isObject(socket) && isStreamLike(socket)) &&
      // public api for net.Socket.connect
      port === undefined &&
      path == null
    ) {
      throw $ERR_MISSING_ARGS(["options", "port", "path"]);
    }
    if (this[kConnectOptions] !== undefined && !wasConnecting) {
      this[kSkipTLS] = true;
    }
    const bunTLS = this[kSkipTLS] ? undefined : this[bunTlsSymbol];
    var tls: any | undefined = undefined;
    if (typeof bunTLS === "function") {
      tls = bunTLS.$call(this, port, host, true);
      // Client always request Cert
      this._requestCert = true;
      if (tls) {
        if (options && Object.hasOwn(options, "rejectUnauthorized")) {
          const normalizedReject = rejectUnauthorized !== false;
          this._rejectUnauthorized = normalizedReject;
          tls.rejectUnauthorized = normalizedReject;
        } else {
          this._rejectUnauthorized = tls.rejectUnauthorized;
        }
        tls.requestCert = true;
        tls.session = session || tls.session;
        this.servername = tls.servername || false;
        if (checkServerIdentity) {
          tls.checkServerIdentity = checkServerIdentity;
          tls.checkServerIdentityThis = options;
        }
        this[bunTLSConnectOptions] = tls;
        if (!connection && tls.socket) {
          connection = tls.socket;
        }
      }
      if (connection) {
        const isHTTPServerSocket =
          connection instanceof Socket &&
          !connection.connecting &&
          (Boolean(connection[kIsNodeHTTPServerSocket]) || connection._handle === undefined);
        if (
          typeof connection !== "object" ||
          !(connection instanceof Socket) ||
          isHTTPServerSocket ||
          typeof connection[bunTlsSymbol] === "function"
        ) {
          if (isStreamLike(connection)) {
            upgradeDuplex = true;
          } else {
            throw new TypeError("socket must be an instance of net.Socket or Duplex");
          }
        }
      }
      this.authorized = false;
      this.secureConnecting = true;
      this._secureEstablished = false;
      this._securePending = true;
      this[kConnectOptions] = options;
      this.removeListener("end", onConnectEnd);
      if (!this[kStandaloneWrap]) this.prependListener("end", onConnectEnd);
    }
    // start using existing connection
    if (connection) {
      if (connectListener != null) this.once("secureConnect", connectListener);
      // reset the underlying writable object when establishing a new connection
      // this is a function on `Duplex`, originally defined on `Writable`
      // https://github.com/nodejs/node/blob/c5cfdd48497fe9bd8dbd55fd1fca84b321f48ec1/lib/net.js#L311
      // https://github.com/nodejs/node/blob/c5cfdd48497fe9bd8dbd55fd1fca84b321f48ec1/lib/net.js#L1126
      this._undestroy();
      linkUpgraded(this, connection);
      if (upgradeDuplex || !this.connecting) attachClientTLS(this, connection, tls, upgradeDuplex);
      else connection.once("connect", attachClientTLS.bind(null, this, connection, tls, false));
      if (this.connecting) connection.once("connect", onUpgradedConnect.bind(null, this, connection));
      return this;
    }
  }

  const [options, cb] = $isArray(args[0]) && args[0][normalizedArgsSymbol] ? args[0] : normalizeArgs(args);

  if (typeof this[bunTlsSymbol] === "function" && cb !== null) {
    this.once("secureConnect", cb);
  } else if (cb !== null) {
    this.once("connect", cb);
  }
  if (this._parent?.connecting) {
    return this;
  }
  if (this.write !== Socket.prototype.write) {
    this.write = Socket.prototype.write;
  }
  if (this.destroyed) {
    this._handle = null;
    this._peername = null;
    this._sockname = null;
  } else if (!wasConnecting && this._handle && this[kwriteCallback]) {
    const prevWriteCallback = this[kwriteCallback];
    this[kwriteCallback] = null;
    this._pendingData = null;
    this._pendingEncoding = "";
    prevWriteCallback(new ErrnoException(UV_ECANCELED, "write"));
  }

  this.connecting = true;

  const { path } = options;
  const pipe = !!path;
  $debug("pipe", pipe, path);

  if (!this._handle) {
    this._handle = newDetachedSocket(typeof this[bunTlsSymbol] === "function" && !this[kSkipTLS]);
    initSocketHandle(this);
  }

  if (!pipe) {
    lookupAndConnect(this, options);
  } else {
    validateString(path, "options.path");
    internalConnect(this, options, path);
  }
  return this;
};

Socket.prototype[kReinitializeHandle] = function reinitializeHandle(handle) {
  this._handle?.close();

  this._handle = handle;
  this._handle[owner_symbol] = this;

  initSocketHandle(this);
};

Socket.prototype.end = function end(data, encoding, callback) {
  $debug("Socket.prototype.end");
  return Duplex.prototype.end.$call(this, data, encoding, callback);
};

Socket.prototype._destroy = function _destroy(err, callback) {
  $debug("Socket.prototype._destroy");

  this.connecting = false;

  const onreadState = this[kOnreadState];
  if (onreadState) {
    onreadState.tail.length = 0;
    onreadState.tailOffset = 0;
    onreadState.paused = false;
    onreadState.ended = false;
    onreadState.drainScheduled = false;
  }

  const upgraded = this[kupgraded];
  if (upgraded) {
    if (this._handle === upgraded) {
      this._handle = null;
    }
    if (this[kOnUpgradedClose]) {
      upgraded.removeListener("close", this[kOnUpgradedClose]);
    }
    if (this[kDeferredRawClose]) {
      this[kDeferredRawClose] = false;
      this.removeListener("close", this[kCloseRawConnection]);
      upgraded.connecting = false;
      upgraded._handle = null;
      upgraded.unref?.();
    }
  }

  for (let s = this; s != null; s = s._parent) {
    clearTimeout(s[kTimeout]);
  }

  $debug("close");
  if (this._handle) {
    $debug("close handle");
    const isException = err ? true : false;
    // `bytesRead` and `kBytesWritten` should be accessible after `.destroy()`
    // this[kBytesRead] = this._handle.bytesRead;
    this[kBytesWritten] = this._handle.bytesWritten;

    let deferredUpgradedDestroy = false;
    if (this.resetAndClosing) {
      this.resetAndClosing = false;
      const err = this._handle.terminate ? this._handle.terminate() : this._handle.close();
      setImmediate(() => {
        $debug("emit close");
        this.emit("close", isException);
      });
      if (err) this.emit("error", new ErrnoException(err, "reset"));
    } else if (this._closeAfterHandlingError) {
      // Enqueue closing the socket as a microtask, so that the socket can be
      // accessible when an `error` event is handled in the `next tick queue`.
      if (upgraded && !upgraded.destroyed) {
        deferredUpgradedDestroy = true;
        queueMicrotask(() => {
          closeSocketHandle(this, isException, true);
          if (!upgraded.destroyed) upgraded.destroy();
        });
      } else {
        queueMicrotask(() => closeSocketHandle(this, isException, true));
      }
    } else if (upgraded && !upgraded.destroyed) {
      this._handle.close();
      if (!err && upgraded instanceof Socket && upgraded.encrypted && deepestPendingUpgradedWrite(upgraded)) {
        process.nextTick(emitCloseNT, this, isException);
      } else {
        upgraded.once("close", () => {
          process.nextTick(emitCloseNT, this, isException);
        });
      }
    } else {
      closeSocketHandle(this, isException);
    }

    const handle = this._handle;
    if (!this._closeAfterHandlingError) {
      if (this._handle) this._handle.onread = () => {};
      this._handle = null;
      this._sockname = null;
    }

    const connectReq = this[kConnectReq];
    if (connectReq) {
      this[kConnectReq] = undefined;
      if (typeof connectReq.oncomplete === "function") {
        connectReq.oncomplete(UV_ECANCELED, handle, connectReq, false, false);
      }
    }
    const writeCallback = this[kwriteCallback];
    if (writeCallback) {
      this[kwriteCallback] = null;
      this._pendingData = null;
      this._pendingEncoding = "";
      writeCallback(err || new ErrnoException(UV_ECANCELED, "write"));
    }
    callback(err);
    if (upgraded && !upgraded.destroyed && !deferredUpgradedDestroy) {
      const pending = !err && upgraded instanceof Socket && upgraded.encrypted
        ? deepestPendingUpgradedWrite(upgraded)
        : null;
      if (pending) {
        pending.once("finish", () => {
          if (!upgraded.destroyed) upgraded.destroy();
        });
        if (!upgraded.writableEnded) upgraded.end();
      } else {
        upgraded.destroy();
      }
    }
  } else {
    const adoptedFd = this[kAdoptedFd];
    if (adoptedFd !== undefined) {
      this[kAdoptedFd] = undefined;
      if (adoptedFd > 2) {
        try {
          require("node:fs").closeSync(adoptedFd);
        } catch {}
      }
    }
    const writeCallback = this[kwriteCallback];
    if (writeCallback) {
      this[kwriteCallback] = null;
      this._pendingData = null;
      this._pendingEncoding = "";
      writeCallback(err || new ErrnoException(UV_ECANCELED, "write"));
    }
    callback(err);
    if (upgraded && !upgraded.destroyed) {
      const hasError = Boolean(err);
      upgraded.once("close", () => {
        process.nextTick(emitCloseNT, this, hasError);
      });
      upgraded.destroy();
    } else {
      process.nextTick(emitCloseNT, this, Boolean(err));
    }
  }

  if (this.server) {
    $debug("has server");
    this.server._connections--;
    if (this.server._emitCloseIfDrained) {
      this.server._emitCloseIfDrained();
    }
  }
};

Socket.prototype._final = function _final(callback) {
  $debug("Socket.prototype._final");
  if (this.connecting) {
    return this.once("connect", () => this._final(callback));
  }
  if (this.secureConnecting) {
    process.nextTick(() => {
      this._handle?.shutdown?.();
      callback();
    });
    return;
  }

  // already closed call destroy
  if (!this._handle) return callback();

  // emit FIN allowHalfOpen only allow the readable side to close first
  process.nextTick(endNT, this, callback);
};

Object.defineProperty(Socket.prototype, "localAddress", {
  get: function () {
    return this._getsockname().address;
  },
});

Object.defineProperty(Socket.prototype, "localFamily", {
  get: function () {
    return this._getsockname().family;
  },
});

Object.defineProperty(Socket.prototype, "localPort", {
  get: function () {
    return this._getsockname().port;
  },
});

Object.defineProperty(Socket.prototype, "_connecting", {
  get: function () {
    return this.connecting;
  },
});

Object.defineProperty(Socket.prototype, "pending", {
  get: function () {
    return (!this._handle && this[kAdoptedFd] == null) || this.connecting;
  },
});

Socket.prototype.resume = function resume() {
  const onreadState: OnreadState | undefined = this[kOnreadState];
  if (onreadState) {
    onreadState.paused = false;
    if (onreadState.tail.length > 0) {
      scheduleOnreadDrain(this, onreadState);
    } else if (onreadState.ended && !this[kended] && !onreadState.drainScheduled) {
      onreadState.drainScheduled = true;
      queueMicrotask(() => {
        onreadState.drainScheduled = false;
        if (onreadState.paused || this.destroyed) return;
        finishOnreadEOF(this, onreadState);
      });
    }
    if (!this.connecting) {
      this._handle?.resume();
    }
  }
  return Duplex.prototype.resume.$call(this);
};

Socket.prototype.pause = function pause() {
  const onreadState: OnreadState | undefined = this[kOnreadState];
  if (onreadState) {
    onreadState.paused = true;
    if (!this.connecting && !this.secureConnecting && !this.destroyed) {
      this._handle?.pause();
    }
  }
  return Duplex.prototype.pause.$call(this);
};

Socket.prototype[kUpgradeServerTLS] = function (connection, tls, socketHandlers) {
  linkUpgraded(this, connection);
  if (this.connecting) {
    connection.once("connect", onUpgradedConnect.bind(null, this, connection));
  }
  const origDrain = socketHandlers.drain;
  const origOpen = socketHandlers.open;
  const handlers = {
    ...socketHandlers,
    open(s) {
      origOpen?.(s);
      startPsk(s.data?.self, s);
    },
    drain: origDrain
      ? s => {
          SocketHandlers2.drain!(s);
          origDrain(s);
        }
      : SocketHandlers2.drain,
    pskCallback: handlePskCallback,
  };
  const options = {
    isServer: true,
    tls,
    socket: handlers,
    data: { self: this },
  };
  try {
    attachTLSEngine(this, connection, options);
  } catch (error) {
    process.nextTick(emitErrorAndCloseNextTick, this, error);
  }
};

Socket.prototype[kUpgradeClientTLS] = function (connection, servername, checkServerIdentity) {
  Socket.prototype.connect.$call(this, {
    socket: connection,
    servername,
    rejectUnauthorized: this._rejectUnauthorized,
    checkServerIdentity,
  });
};

Socket.prototype.read = function read(size) {
  const onreadState: OnreadState | undefined = this[kOnreadState];
  if (onreadState) {
    onreadState.paused = false;
    if (onreadState.tail.length > 0) {
      scheduleOnreadDrain(this, onreadState);
    } else if (onreadState.ended && !this[kended] && !onreadState.drainScheduled) {
      onreadState.drainScheduled = true;
      queueMicrotask(() => {
        onreadState.drainScheduled = false;
        if (onreadState.paused || this.destroyed) return;
        finishOnreadEOF(this, onreadState);
      });
    }
    if (!this.connecting) {
      this._handle?.resume();
    }
  }
  return Duplex.prototype.read.$call(this, size);
};

Socket.prototype._read = function _read(size) {
  const socket = this._handle;
  if (this.connecting || !socket) {
    this.once("connect", () => this._read(size));
  } else {
    socket?.resume();
  }
};

Socket.prototype._reset = function _reset() {
  $debug("Socket.prototype._reset");
  this.resetAndClosing = true;
  return this.destroy();
};

Socket.prototype._getpeername = function () {
  if (!this._handle || this.connecting) {
    return this._peername || {};
  } else if (!this._peername) {
    const family = this._handle.remoteFamily;
    if (!family) return this._parent?._getpeername() || {};
    this._peername = {
      family,
      address: this._handle.remoteAddress,
      port: this._handle.remotePort,
    };
  }
  return this._peername;
};

Socket.prototype._getsockname = function () {
  if (!this._handle || this.connecting) {
    return this._sockname || {};
  } else if (!this._sockname) {
    const family = this._handle.localFamily;
    if (!family) return this._parent?._getsockname() || {};
    this._sockname = {
      family,
      address: this._handle.localAddress,
      port: this._handle.localPort,
    };
  }
  return this._sockname;
};

Object.defineProperty(Socket.prototype, "readyState", {
  get: function () {
    if (this.connecting) return "opening";
    if (this.readable && this.writable) return "open";
    if (this.readable && !this.writable) return "readOnly";
    if (!this.readable && this.writable) return "writeOnly";
    return "closed";
  },
});

Socket.prototype.ref = function ref() {
  this[kUnref] = false;
  const socket = this._handle;
  if (!socket) {
    this.once("connect", this.ref);
    return this;
  }
  socket.ref();
  return this;
};

Object.defineProperty(Socket.prototype, "remotePort", {
  get: function () {
    return this._getpeername().port;
  },
});

Object.defineProperty(Socket.prototype, "remoteAddress", {
  get: function () {
    return this._getpeername().address;
  },
});

Object.defineProperty(Socket.prototype, "remoteFamily", {
  get: function () {
    return this._getpeername().family;
  },
});

Socket.prototype.resetAndDestroy = function resetAndDestroy() {
  if (this._handle) {
    if (this.connecting) {
      this.once("connect", () => this._reset());
    } else {
      this._reset();
    }
  } else {
    this.destroy($ERR_SOCKET_CLOSED());
  }
  return this;
};

Socket.prototype.setKeepAlive = function setKeepAlive(enable = false, initialDelayMsecs = 0) {
  enable = Boolean(enable);
  // Bun's native _handle.setKeepAlive takes milliseconds; the ms→seconds
  // conversion for TCP_KEEPIDLE lives in the native binding. Clamp to 0 so
  // negatives and ~~ overflow match Node's no-validate behavior.
  const initialDelay = MathMax(0, ~~initialDelayMsecs);

  if (!this._handle) {
    this[kSetKeepAlive] = enable;
    this[kSetKeepAliveInitialDelay] = initialDelay;
    return this;
  }
  if (!this._handle.setKeepAlive) {
    return this;
  }
  if (enable !== this[kSetKeepAlive] || (enable && this[kSetKeepAliveInitialDelay] !== initialDelay)) {
    this[kSetKeepAlive] = enable;
    this[kSetKeepAliveInitialDelay] = initialDelay;
    this._handle.setKeepAlive(enable, initialDelay);
  }
  return this;
};

Socket.prototype.setNoDelay = function setNoDelay(enable = true) {
  // Backwards compatibility: assume true when `enable` is omitted
  enable = Boolean(enable === undefined ? true : enable);

  if (!this._handle) {
    this[kSetNoDelay] = enable;
    return this;
  }
  if (this._handle.setNoDelay && enable !== this[kSetNoDelay]) {
    this[kSetNoDelay] = enable;
    this._handle.setNoDelay(enable);
  }
  return this;
};

// EINVAL is a unix socket, EBADF is TLS over a stream. Node's Pipe and TLSWrap lack these methods, so it only caches the value.
function handleHasNoTypeOfService(socket, err) {
  return err === UV_EINVAL || (err === UV_EBADF && !socket.connecting);
}

// Matches Node's setTypeOfService/getTypeOfService (lib/net.js + TCPWrap).
// The native handle does the setsockopt (IP_TOS / IPV6_TCLASS); a socket
// without a handle yet caches the value and applies it on connect.
Socket.prototype.setTypeOfService = function setTypeOfService(tos) {
  if (Number.isNaN(tos)) {
    throw $ERR_INVALID_ARG_TYPE("tos", "number", tos);
  }
  validateInt32(tos, "tos", 0, 255);

  if (!this._handle || !this._handle.setTypeOfService) {
    this[kSetTOS] = tos;
    return this;
  }

  if (tos !== this[kSetTOS]) {
    this[kSetTOS] = tos;
    const err = this._handle.setTypeOfService(tos);
    // Windows often restricts TOS or reports errors even when partially
    // applied - best-effort there, the way Node treats it.
    if (err && !isWindows && !handleHasNoTypeOfService(this, err)) {
      throw new ErrnoException(err, "setTypeOfService");
    }
  }
  return this;
};

Socket.prototype.getTypeOfService = function getTypeOfService() {
  if (!this._handle || !this._handle.getTypeOfService) {
    return this[kSetTOS] !== undefined ? this[kSetTOS] : 0;
  }
  const res = this._handle.getTypeOfService();
  if (typeof res === "number" && res < 0) {
    // getsockopt(IP_TOS) commonly fails on Windows: fall back to the cached
    // value the way Node does.
    if (isWindows || handleHasNoTypeOfService(this, res)) {
      return this[kSetTOS] !== undefined ? this[kSetTOS] : 0;
    }
    throw new ErrnoException(res, "getTypeOfService");
  }
  return res;
};

Socket.prototype.setTimeout = {
  setTimeout(msecs, callback) {
    if (this.destroyed) return this;

    this.timeout = msecs;

    msecs = getTimerDuration(msecs, "msecs");

    clearTimeout(this[kTimeout]);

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
  },
}.setTimeout;

Socket.prototype._unrefTimer = function _unrefTimer() {
  for (let s = this; s != null; s = s._parent) {
    if (s[kTimeout]) s[kTimeout].refresh();
  }
};

Socket.prototype.unref = function unref() {
  this[kUnref] = true;
  const socket = this._handle;
  if (!socket) {
    this.once("connect", this.unref);
    return this;
  }
  socket.unref();
  return this;
};

// https://github.com/nodejs/node/blob/2eff28fb7a93d3f672f80b582f664a7c701569fb/lib/net.js#L785
Socket.prototype.destroySoon = function destroySoon() {
  if (this.writable) this.end();
  if (this.writableFinished) this.destroy();
  else this.once("finish", this.destroy);
};

//TODO: migrate to native
// Writable calls this with two chunks or more.
Socket.prototype._writev = function _writev(data, callback) {
  return this._writeGeneric(true, data, "", callback);
};

Socket.prototype._write = function _write(chunk, encoding, callback) {
  return this._writeGeneric(false, chunk, encoding, callback);
};

function joinChunks(data) {
  // An HTTP message ends with an empty write, whose callback is its 'finish'. A lone string needs no copy, and nobody can change it while part of it waits.
  let only;
  let count = 0;
  for (let i = 0; i < data.length; i++) {
    if (data[i].chunk.length !== 0 && ++count === 1) only = data[i];
  }
  if (count === 1 && typeof only.chunk === "string") return only;
  for (let i = 0; i < data.length; i++) {
    const { chunk, encoding } = data[i];
    data[i] = typeof chunk === "string" ? Buffer.from(chunk, encoding) : chunk;
  }
  return { chunk: Buffer.concat(data), encoding: "buffer" };
}

// Node writes through this, and @mswjs/interceptors replaces it to read what a connection that it takes over is sent.
Socket.prototype._writeGeneric = function _writeGeneric(writev, chunk, encoding, callback) {
  $debug("Socket.prototype._writeGeneric");
  if (writev) ({ chunk, encoding } = joinChunks(chunk));
  // If we are still connecting, then buffer this for later.
  // The Writable logic will buffer up any more writes while
  // waiting for this one to be done.
  if (this.connecting) {
    this[kwriteCallback] = callback;
    this._pendingData = chunk;
    this._pendingEncoding = encoding;
    function onClose() {
      callback($ERR_SOCKET_CLOSED_BEFORE_CONNECTION());
    }
    this.once("connect", function connect() {
      this.off("close", onClose);
      if (this._pendingData !== chunk || this[kwriteCallback] !== callback) return;
      this._writeGeneric(false, chunk, encoding, callback);
    });
    this.once("close", onClose);
    return;
  }
  this._pendingData = null;
  this._pendingEncoding = "";
  this[kwriteCallback] = null;
  const socket = this._handle;
  if (!socket) {
    const adoptedFd = this[kAdoptedFd];
    if (adoptedFd !== undefined) {
      this._unrefTimer();
      try {
        const buf = typeof chunk === "string" ? Buffer.from(chunk, encoding) : chunk;
        const written = require("node:fs").writeSync(adoptedFd, buf);
        this[kBytesWritten] = (this[kBytesWritten] || 0) + written;
        callback();
      } catch (e) {
        callback(e);
      }
      return;
    }
    callback($ERR_SOCKET_CLOSED());
    return false;
  }
  this._unrefTimer();
  const success = socket.$write(chunk, encoding);
  this[kBytesWritten] = socket.bytesWritten;
  if (success === true) {
    callback();
  } else if (success !== false) {
    callback(success);
  } else if (this[kwriteCallback]) {
    callback(new Error("overlapping _write()"));
  } else {
    this[kwriteCallback] = callback;
  }
};

function createConnection(...args) {
  const normalized = normalizeArgs(args);
  const options = normalized[0];
  const socket = new Socket(options);

  if (!netClientSocketChannel) {
    netClientSocketChannel = require("node:diagnostics_channel").channel("net.client.socket");
  }
  if (netClientSocketChannel.hasSubscribers) {
    netClientSocketChannel.publish({ socket });
  }

  if (options.timeout) {
    socket.setTimeout(options.timeout);
  }

  try {
    return socket.connect(normalized);
  } catch (err) {
    socket.destroy();
    throw err;
  }
}

function lookupAndConnect(self, options) {
  const { localAddress, localPort } = options;
  const host = options.host || "localhost";
  let { port, autoSelectFamilyAttemptTimeout, autoSelectFamily } = options;

  validateString(host, "options.host");
  if (host.includes("\0")) {
    throw $ERR_INVALID_ARG_VALUE("options.host", host, "must be a string without null bytes");
  }

  if (localAddress && !isIP(localAddress)) {
    throw $ERR_INVALID_IP_ADDRESS(localAddress);
  }
  if (localPort) {
    validateNumber(localPort, "options.localPort");
  }
  if (typeof port !== "undefined") {
    if (typeof port !== "number" && typeof port !== "string") {
      throw $ERR_INVALID_ARG_TYPE("options.port", ["number", "string"], port);
    }
    validatePort(port);
  }
  port |= 0;

  if (autoSelectFamily != null) {
    validateBoolean(autoSelectFamily, "options.autoSelectFamily");
  } else {
    autoSelectFamily = getDefaultAutoSelectFamily();
  }

  if (autoSelectFamilyAttemptTimeout != null) {
    validateInt32(autoSelectFamilyAttemptTimeout, "options.autoSelectFamilyAttemptTimeout", 1);

    if (autoSelectFamilyAttemptTimeout < 10) {
      autoSelectFamilyAttemptTimeout = 10;
    }
  } else {
    autoSelectFamilyAttemptTimeout = getDefaultAutoSelectFamilyAttemptTimeout();
  }

  self._host = host;
  self._port = port;

  // If host is an IP, skip performing a lookup
  const addressType = isIP(host);
  if (addressType) {
    process.nextTick(() => {
      if (self.connecting) {
        internalConnect(self, options, host, port, addressType, localAddress, localPort);
      }
    });
    return;
  }

  if (options.lookup != null) validateFunction(options.lookup, "options.lookup");

  if (dns === undefined) dns = require("node:dns");
  const dnsopts = {
    family: socketToDnsFamily(options.family),
    hints: options.hints || 0,
  };
  if (!isWindows && dnsopts.family !== 4 && dnsopts.family !== 6 && dnsopts.hints === 0) {
    dnsopts.hints = dns.ADDRCONFIG;
  }

  $debug("connect: find host", host, addressType);
  $debug("connect: dns options", dnsopts);
  const lookup = options.lookup || dns.lookup;

  if (dnsopts.family !== 4 && dnsopts.family !== 6 && !localAddress && autoSelectFamily) {
    $debug("connect: autodetecting", host, port);

    dnsopts.all = true;
    lookupAndConnectMultiple(
      self,
      lookup,
      host,
      options,
      dnsopts,
      port,
      localAddress,
      localPort,
      autoSelectFamilyAttemptTimeout,
    );
    return;
  }

  lookup(host, dnsopts, function emitLookup(err, ip, addressType) {
    self.emit("lookup", err, ip, addressType, host);
    if (!self.connecting) return;
    if (err) {
      process.nextTick(destroyNT, self, err);
    } else if (!isIP(ip)) {
      err = $ERR_INVALID_IP_ADDRESS(ip);
      process.nextTick(destroyNT, self, err);
    } else if (addressType !== 4 && addressType !== 6) {
      err = $ERR_INVALID_ADDRESS_FAMILY(addressType, options.host, options.port);
      process.nextTick(destroyNT, self, err);
    } else {
      self._unrefTimer();
      internalConnect(self, options, ip, port, addressType, localAddress, localPort);
    }
  });
}

function socketToDnsFamily(family) {
  switch (family) {
    case "IPv4": return 4; // prettier-ignore
    case "IPv6": return 6; // prettier-ignore
  }
  return family;
}

function lookupAndConnectMultiple(self, lookup, host, options, dnsopts, port, localAddress, localPort, timeout) {
  lookup(host, dnsopts, function emitLookup(err, addresses) {
    if (!self.connecting) {
      return;
    } else if (err) {
      self.emit("lookup", err, undefined, undefined, host);
      process.nextTick(destroyNT, self, err);
      return;
    }

    const validAddresses = [[], []];
    const validIps = [[], []];
    let destinations;
    for (let i = 0, l = addresses.length; i < l; i++) {
      const address = addresses[i];
      const { address: ip, family: addressType } = address;
      self.emit("lookup", err, ip, addressType, host);
      if (!self.connecting) {
        return;
      }
      if (isIP(ip) && (addressType === 4 || addressType === 6)) {
        destinations ||= addressType === 6 ? { 6: 0, 4: 1 } : { 4: 0, 6: 1 };

        const destination = destinations[addressType];

        // Only try an address once
        if (!ArrayPrototypeIncludes.$call(validIps[destination], ip)) {
          ArrayPrototypePush.$call(validAddresses[destination], address);
          ArrayPrototypePush.$call(validIps[destination], ip);
        }
      }
    }

    // When no AAAA or A records are available, fail on the first one
    if (!validAddresses[0].length && !validAddresses[1].length) {
      const { address: firstIp, family: firstAddressType } = addresses[0];

      if (!isIP(firstIp)) {
        err = $ERR_INVALID_IP_ADDRESS(firstIp);
        process.nextTick(destroyNT, self, err);
      } else if (firstAddressType !== 4 && firstAddressType !== 6) {
        err = $ERR_INVALID_ADDRESS_FAMILY(firstAddressType, options.host, options.port);
        process.nextTick(destroyNT, self, err);
      }

      return;
    }

    // Sort addresses alternating families
    const toAttempt = [];
    for (let i = 0, l = MathMax(validAddresses[0].length, validAddresses[1].length); i < l; i++) {
      if (i in validAddresses[0]) {
        ArrayPrototypePush.$call(toAttempt, validAddresses[0][i]);
      }
      if (i in validAddresses[1]) {
        ArrayPrototypePush.$call(toAttempt, validAddresses[1][i]);
      }
    }

    if (toAttempt.length === 1) {
      $debug("connect/multiple: only one address found, switching back to single connection");
      const { address: ip, family: addressType } = toAttempt[0];

      self._unrefTimer();
      internalConnect(self, options, ip, port, addressType, localAddress, localPort);

      return;
    }

    self.autoSelectFamilyAttemptedAddresses = [];
    $debug("connect/multiple: will try the following addresses", toAttempt);

    const context = {
      socket: self,
      addresses: toAttempt,
      current: 0,
      port,
      localPort,
      timeout,
      [kTimeout]: null,
      errors: [],
      options,
    };

    self._unrefTimer();
    internalConnectMultiple(context);
  });
}

function internalConnect(self, options, path);
function internalConnect(self, options, address, port, addressType, localAddress, localPort, _flags?) {
  $assert(self.connecting);

  let err;

  if (localAddress || localPort) {
    if (addressType === 4) {
      localAddress ||= "0.0.0.0";
      err = self._handle.bind(localAddress, localPort || 0);
    } else {
      // addressType === 6
      localAddress ||= "::";
      err = self._handle.bind6(localAddress, localPort || 0, _flags || 0);
    }
    $debug(
      "connect: binding to localAddress: %s and localPort: %d (addressType: %d)",
      localAddress,
      localPort,
      addressType,
    );

    err = checkBindError(err, localPort, self._handle);
    if (err) {
      const ex = new ExceptionWithHostPort(err, "bind", localAddress, localPort);
      self.destroy(ex);
      return;
    }
  }

  //TLS
  let connection = self[ksocket];
  if (options.socket) {
    connection = options.socket;
  }
  let tls = undefined;
  const bunTLS = self[kSkipTLS] ? undefined : self[bunTlsSymbol];
  if (typeof bunTLS === "function") {
    tls = bunTLS.$call(self, port, self._host, true);
    self._requestCert = true; // Client always request Cert
    if (tls) {
      const { rejectUnauthorized, session, checkServerIdentity } = options;
      if (Object.hasOwn(options, "rejectUnauthorized")) {
        const normalizedReject = rejectUnauthorized !== false;
        self._rejectUnauthorized = normalizedReject;
        tls.rejectUnauthorized = normalizedReject;
      } else {
        self._rejectUnauthorized = tls.rejectUnauthorized;
      }
      tls.requestCert = true;
      tls.session = session || tls.session;
      self.servername = tls.servername || false;
      if (checkServerIdentity) {
        tls.checkServerIdentity = checkServerIdentity;
        tls.checkServerIdentityThis = options;
      }
      self[bunTLSConnectOptions] = tls;
      if (!connection && tls.socket) {
        connection = tls.socket;
      }
    }
    self.authorized = false;
    self.secureConnecting = true;
    self._secureEstablished = false;
    self._securePending = true;
    self[kConnectOptions] = options;
    self.removeListener("end", onConnectEnd);
    if (!self[kStandaloneWrap]) self.prependListener("end", onConnectEnd);
  }
  //TLS

  $debug("connect: attempting to connect to %s:%d (addressType: %d)", address, port, addressType);
  const origHandle = self._handle;
  self.emit("connectionAttempt", address, port, addressType);
  if (self.destroyed || self._aborted || !self._handle) {
    return;
  }
  if (!self.connecting) {
    if (self[kupgraded] && origHandle && self._handle !== origHandle && (addressType === 6 || addressType === 4)) {
      const reparentReq: any = {
        address,
        port,
        localAddress,
        localPort,
        addressType,
        tls: undefined,
        oncomplete(status) {
          try {
            origHandle.close?.();
          } catch {}
          if (status !== 0 && !self.destroyed) {
            self.emit("connectionAttemptFailed", address, port, addressType);
            self.destroy(new ExceptionWithHostPort(status, "connect", address, port));
          }
        },
      };
      const syncErr = kConnectDispatch(
        self,
        reparentReq,
        {
          hostname: address,
          port,
          ipv6Only: addressType === 6,
          allowHalfOpen: true,
          data: { self, req: reparentReq },
          socket: self[khandlers],
        },
        origHandle,
      );
      if (syncErr) {
        try {
          origHandle.close?.();
        } catch {}
        self.emit("connectionAttemptFailed", address, port, addressType);
        self.destroy(new ExceptionWithHostPort(syncErr, "connect", address, port));
      }
    }
    return;
  }

  if (addressType === 6 || addressType === 4) {
    if (self.blockList?.check(address, `ipv${addressType}`)) {
      self.destroy($ERR_IP_BLOCKED(address));
      return;
    }
    const req: any = {};
    req.oncomplete = afterConnect;
    req.address = address;
    req.port = port;
    req.localAddress = localAddress;
    req.localPort = localPort;
    req.addressType = addressType;
    req.tls = tls;

    err = kConnectTcp(self, addressType, req, address, port);
  } else {
    const req: any = {};
    req.address = address;
    req.oncomplete = afterConnect;
    req.tls = tls;

    err = kConnectPipe(self, req, address);
  }

  if (err) {
    const ex = new ExceptionWithHostPort(err, "connect", address, port);
    self.destroy(ex);
  }
}

function internalConnectMultiple(context, canceled?) {
  clearTimeout(context[kTimeout]);
  const self = context.socket;

  // We were requested to abort. Stop all operations
  if (self._aborted) {
    return;
  }

  // All connections have been tried without success, destroy with error
  if (canceled || context.current === context.addresses.length) {
    if (context.errors.length === 0) {
      self.destroy($ERR_SOCKET_CONNECTION_TIMEOUT());
      return;
    }

    self.destroy(new NodeAggregateError(context.errors));
    return;
  }

  $assert(self.connecting);

  const current = context.current++;

  if (current > 0) {
    self[kReinitializeHandle](newDetachedSocket(typeof self[bunTlsSymbol] === "function"));
  }

  const { localPort, port, _flags } = context;
  const { address, family: addressType } = context.addresses[current];
  let localAddress;
  let err;

  if (localPort) {
    if (addressType === 4) {
      localAddress = DEFAULT_IPV4_ADDR;
      err = self._handle.bind(localAddress, localPort || 0);
    } else {
      // addressType === 6
      localAddress = DEFAULT_IPV6_ADDR;
      err = self._handle.bind6(localAddress, localPort || 0, _flags || 0);
    }

    $debug(
      "connect/multiple: binding to localAddress: %s and localPort: %d (addressType: %d)",
      localAddress,
      localPort,
      addressType,
    );

    err = checkBindError(err, localPort, self._handle);
    if (err) {
      ArrayPrototypePush.$call(context.errors, new ExceptionWithHostPort(err, "bind", localAddress, localPort));
      internalConnectMultiple(context);
      return;
    }
  }

  if (self.blockList?.check(address, `ipv${addressType}`)) {
    const ex = $ERR_IP_BLOCKED(address);
    ArrayPrototypePush.$call(context.errors, ex);
    self.emit("connectionAttemptFailed", address, port, addressType, ex);
    internalConnectMultiple(context);
    return;
  }

  //TLS
  let connection = self[ksocket];
  if (context.options.socket) {
    connection = context.options.socket;
  }
  let tls = undefined;
  const bunTLS = self[kSkipTLS] ? undefined : self[bunTlsSymbol];
  if (typeof bunTLS === "function") {
    tls = bunTLS.$call(self, port, self._host, true);
    self._requestCert = true; // Client always request Cert
    if (tls) {
      const { rejectUnauthorized, session, checkServerIdentity } = context.options;
      if (Object.hasOwn(context.options, "rejectUnauthorized")) {
        const normalizedReject = rejectUnauthorized !== false;
        self._rejectUnauthorized = normalizedReject;
        tls.rejectUnauthorized = normalizedReject;
      } else {
        self._rejectUnauthorized = tls.rejectUnauthorized;
      }
      tls.requestCert = true;
      tls.session = session || tls.session;
      self.servername = tls.servername || false;
      if (checkServerIdentity) {
        tls.checkServerIdentity = checkServerIdentity;
        tls.checkServerIdentityThis = context.options;
      }
      self[bunTLSConnectOptions] = tls;
      if (!connection && tls.socket) {
        connection = tls.socket;
      }
    }
    self.authorized = false;
    self.secureConnecting = true;
    self._secureEstablished = false;
    self._securePending = true;
    self[kConnectOptions] = context.options;
    self.removeListener("end", onConnectEnd);
    if (!self[kStandaloneWrap]) self.prependListener("end", onConnectEnd);
  }
  //TLS

  $debug("connect/multiple: attempting to connect to %s:%d (addressType: %d)", address, port, addressType);
  self.emit("connectionAttempt", address, port, addressType);
  if (!self.connecting || self.destroyed || self._aborted || !self._handle) {
    return;
  }

  // const req = new TCPConnectWrap();
  const req = {};
  req.oncomplete = afterConnectMultiple.bind(undefined, context, current);
  req.address = address;
  req.port = port;
  req.localAddress = localAddress;
  req.localPort = localPort;
  req.addressType = addressType;
  req.tls = tls;

  ArrayPrototypePush.$call(self.autoSelectFamilyAttemptedAddresses, `${address}:${port}`);

  err = kConnectTcp(self, addressType, req, address, port);

  if (err) {
    const ex = new ExceptionWithHostPort(err, "connect", address, port);
    ArrayPrototypePush.$call(context.errors, ex);

    self.emit("connectionAttemptFailed", address, port, addressType, ex);
    // A listener may destroy() on that event; same guard as afterConnectMultiple.
    if (self.connecting) internalConnectMultiple(context);
    return;
  }

  // The if(err) above covers sync failure; this catches a sync open or a
  // destroy() from a 'connectionAttempt' listener. Arming the timer now
  // would capture a stale handle and overwrite the next attempt's kTimeout.
  if (!self.connecting || context.current !== current + 1) {
    return;
  }

  if (current < context.addresses.length - 1) {
    $debug("connect/multiple: setting the attempt timeout to %d ms", context.timeout);

    // If the attempt has not returned an error, start the connection timer
    context[kTimeout] = setRealTimeout(() => internalConnectMultipleTimeout(context, req, self._handle), context.timeout).unref();
  }
}

function internalConnectMultipleTimeout(context, req, handle) {
  // Socket._destroy can't reach the per-context timer, so destroy() mid-attempt
  // leaves this armed; don't emit a spurious timeout or re-close the handle.
  if (!context.socket.connecting) return;

  $debug("connect/multiple: connection to %s:%s timed out", req.address, req.port);
  context.socket.emit("connectionAttemptTimeout", req.address, req.port, req.addressType);

  req.oncomplete = undefined;
  context.socket[kConnectReq] = undefined;
  ArrayPrototypePush.$call(context.errors, createConnectionError(req, UV_ETIMEDOUT));
  handle.close();

  // Try the next address, unless we were aborted
  if (context.socket.connecting) {
    internalConnectMultiple(context);
  }
}

function afterConnect(status, handle, req, readable, writable) {
  if (!handle) return;
  const self = handle[owner_symbol];
  if (!self) return;

  // Callback may come after call to destroy
  if (self.destroyed) {
    return;
  }

  $debug("afterConnect", status, readable, writable);

  $assert(self.connecting);
  self.connecting = false;
  self._sockname = null;

  if (status === 0) {
    if (self.readable && !readable) {
      self.push(null);
      self.read();
    }
    if (self.writable && !writable) {
      self.end();
    }
    self._unrefTimer();

    if (self[kSetTOS] !== undefined && self._handle.setTypeOfService) {
      self._handle.setTypeOfService(self[kSetTOS]);
    }

    if (self[kSetNoDelay] && self._handle.setNoDelay) {
      self._handle.setNoDelay(true);
    }

    if (self[kSetKeepAlive] && self._handle.setKeepAlive) {
      self._handle.setKeepAlive(true, self[kSetKeepAliveInitialDelay]);
    }

    try {
      self.emit("connect");
      self.emit("ready");
      emitNetConnectPerfEntry(self);
    } catch (e) {
      globalReportError(e);
    }

    // Start the first read, or get an immediate EOF.
    // this doesn't actually consume any bytes, because len=0.
    if (readable && !self.isPaused()) self.read(0);
    else if (self.isPaused() && !self._readableState.reading && !self.secureConnecting) self._handle?.pause();
  } else {
    let details;
    if (req.localAddress && req.localPort) {
      details = req.localAddress + ":" + req.localPort;
    }
    const ex = new ExceptionWithHostPort(status, "connect", req.address, req.port);
    if (details) {
      ex.localAddress = req.localAddress;
      ex.localPort = req.localPort;
    }

    self.emit("connectionAttemptFailed", req.address, req.port, req.addressType, ex);
    self.destroy(ex);
  }
}

function afterConnectMultiple(context, current, status, handle, req, readable, writable) {
  $debug("connect/multiple: connection attempt to %s:%s completed with status %s", req.address, req.port, status);

  // Make sure another connection is not spawned
  $debug("clearTimeout", context[kTimeout]);
  clearTimeout(context[kTimeout]);

  // One of the connection has completed and correctly dispatched but after timeout, ignore this one
  if (status === 0 && current !== context.current - 1) {
    $debug("connect/multiple: ignoring successful but timedout connection to %s:%s", req.address, req.port);
    handle.close();
    return;
  }

  const self = context.socket;

  // Some error occurred, add to the list of exceptions
  if (status !== 0) {
    const ex = createConnectionError(req, status);
    ArrayPrototypePush.$call(context.errors, ex);

    self.emit("connectionAttemptFailed", req.address, req.port, req.addressType, ex);

    // Try the next address, unless we were aborted
    if (context.socket.connecting) {
      internalConnectMultiple(context, status === UV_ECANCELED);
    }

    return;
  }

  afterConnect(status, self._handle, req, readable, writable);
}

function createConnectionError(req, status) {
  let details;

  if (req.localAddress && req.localPort) {
    details = req.localAddress + ":" + req.localPort;
  }

  const ex = new ExceptionWithHostPort(status, "connect", req.address, req.port);
  if (details) {
    ex.localAddress = req.localAddress;
    ex.localPort = req.localPort;
  }

  return ex;
}

type MaybeListener = SocketListener<unknown> | null;

function Server();
function Server(options?: null | undefined);
function Server(connectionListener: () => {});
function Server(options: ServerOpts, connectionListener?: () => {});
function Server(options?, connectionListener?) {
  if (!(this instanceof Server)) {
    return new Server(options, connectionListener);
  }

  EventEmitter.$apply(this, []);

  if (typeof options === "function") {
    connectionListener = options;
    options = {};
  } else if (options == null || typeof options === "object") {
    options = { ...options };
  } else {
    throw $ERR_INVALID_ARG_TYPE("options", ["Object", "Function"], options);
  }

  // https://nodejs.org/api/net.html#netcreateserveroptions-connectionlistener
  let {
    allowHalfOpen = false,
    keepAlive = false,
    keepAliveInitialDelay,
    highWaterMark = getDefaultHighWaterMark(),
    pauseOnConnect = false,
    noDelay = false,
  } = options;

  if (keepAliveInitialDelay !== undefined) {
    validateNumber(keepAliveInitialDelay, "options.keepAliveInitialDelay");
    if (keepAliveInitialDelay < 0) keepAliveInitialDelay = 0;
  } else {
    keepAliveInitialDelay = 0;
  }

  this._connections = 0;

  this._handle = null as MaybeListener;
  this._usingWorkers = false;
  this.workers = [];
  this._unref = false;
  this.listeningId = 1;

  this[bunSocketServerOptions] = undefined;
  this.allowHalfOpen = allowHalfOpen;
  this.keepAlive = Boolean(keepAlive);
  this.keepAliveInitialDelay = ~~(keepAliveInitialDelay / 1000);
  this.highWaterMark = highWaterMark;
  this.pauseOnConnect = Boolean(pauseOnConnect);
  this.noDelay = Boolean(noDelay);

  options.connectionListener = connectionListener;
  this[bunSocketServerOptions] = options;

  if (options.blockList) {
    if (!BlockList.isBlockList(options.blockList)) {
      throw $ERR_INVALID_ARG_TYPE("options.blockList", "net.BlockList", options.blockList);
    }
    this.blockList = options.blockList;
  }
}
$toClass(Server, "Server", EventEmitter);

Object.defineProperty(Server.prototype, "listening", {
  get() {
    return !!this._handle;
  },
});

Server.prototype.ref = function ref() {
  this._unref = false;
  this._handle?.ref();
  return this;
};

Server.prototype.unref = function unref() {
  this._unref = true;
  this._handle?.unref();
  return this;
};

Server.prototype.close = function close(callback) {
  if (typeof callback === "function") {
    if (!this._handle) {
      this.once("close", function close() {
        callback($ERR_SERVER_NOT_RUNNING());
      });
    } else {
      this.once("close", callback);
    }
  }

  if (this._handle) {
    this._handle.stop(false);
    setImmediate(noop);
    this._handle = null;
  }

  this._emitCloseIfDrained();

  return this;
};

Server.prototype[Symbol.asyncDispose] = function () {
  if (!this._handle) return Promise.$resolve();
  const { resolve, reject, promise } = Promise.withResolvers();
  this.close(function (err, ...args) {
    if (err) reject(err);
    else resolve(...args);
  });
  return promise;
};

Server.prototype._emitCloseIfDrained = function _emitCloseIfDrained() {
  if (this._handle || this._connections > 0) {
    return;
  }
  process.nextTick(() => {
    this.emit("close");
  });
};

Server.prototype.address = function address() {
  const server = this._handle;
  if (server) {
    const unix = server.unix;
    if (unix) {
      return unix;
    }

    const out = {};
    const err = this._handle.getsockname(out);
    if (err) throw new ErrnoException(err, "address");
    return out;
  }
  return null;
};

Server.prototype.getConnections = function getConnections(callback) {
  if (typeof callback === "function") {
    process.nextTick(callback, null, this._connections);
  }
  return this;
};

Server.prototype.listen = function listen(port, hostname, onListen) {
  if (this._handle) {
    throw $ERR_SERVER_ALREADY_LISTEN();
  }
  const argsLength = arguments.length;
  const lastArg = argsLength > 0 ? arguments[argsLength - 1] : undefined;
  onListen = typeof lastArg === "function" ? lastArg : undefined;

  let backlog;
  let path;
  let exclusive = false;
  let allowHalfOpen = false;
  let reusePort = false;
  let ipv6Only = false;
  let readableAll = false;
  let writableAll = false;
  let fd;
  let hostDefaulted = false;

  if (isPipeName(port)) {
    if (Number.isSafeInteger(hostname) && hostname > 0) {
      backlog = hostname;
    }
  } else if (typeof hostname === "number") {
    backlog = hostname;
  } else if (typeof hostname === "string" && typeof arguments[2] === "number") {
    backlog = arguments[2];
  }

  let listenOptions;
  const hasNoAddress = argsLength === 0 || typeof port === "function";
  if (hasNoAddress) {
    listenOptions = {};
  } else if (port !== null && typeof port === "object") {
    listenOptions = port;
  } else if (isPipeName(port)) {
    listenOptions = { path: port };
  } else {
    listenOptions = typeof hostname === "string" ? { port, host: hostname } : { port };
  }

  ensureListenChannels();
  // A subscriber can change the options.
  if (listenStartChannel.hasSubscribers) listenStartChannel.publish({ server: this, options: listenOptions });
  if (listenOptions !== port) listenOptions = { __proto__: null, ...listenOptions };
  if (hasNoAddress) listenOptions.port ??= 0;
  if (
    listenOptions !== port &&
    listenOptions.port === undefined &&
    !listenOptions.path &&
    listenOptions.fd === undefined &&
    (port === undefined || port === null)
  ) {
    listenOptions.port = 0;
  }

  try {
    if (listenOptions !== port) {
      port = listenOptions;
      hostname = undefined;
    }

    if (isPipeName(port)) {
      path = port;
      hostname = undefined;
      port = undefined;
    } else {
      if (typeof hostname === "number" || typeof hostname === "function") {
        hostname = undefined;
      }

      if (typeof port === "function" || port === undefined || port === null) {
        port = 0;
      } else if (typeof port === "object") {
        const options = port;
        addServerAbortSignalOption(this, options);

        hostname = options.host;
        exclusive = options.exclusive;
        path = options.path;
        port = options.port;
        ipv6Only = options.ipv6Only;
        allowHalfOpen = options.allowHalfOpen;
        reusePort = options.reusePort;
        backlog = options.backlog ?? backlog;
        readableAll = Boolean(options.readableAll);
        writableAll = Boolean(options.writableAll);

        if (typeof options.fd === "number" && options.fd >= 0) {
          fd = options.fd;
          port = 0;
        }

        const isLinux = process.platform === "linux" || process.platform === "android";

        if (port != null && (typeof port === "number" || typeof port === "string")) {
          validatePort(port, "options.port");
          port = +port | 0;
        }

        if (!Number.isSafeInteger(port) || port < 0) {
          if (path) {
            const isAbstractPath = path.startsWith("\0");
            if (isLinux && isAbstractPath && (options.writableAll || options.readableAll)) {
              const message = `The argument 'options' can not set readableAll or writableAll to true when path is abstract unix socket. Received ${JSON.stringify(options)}`;
              const error = new TypeError(message);
              error.code = "ERR_INVALID_ARG_VALUE";
              throw error;
            }
            hostname = path;
            port = undefined;
          } else {
            let message = 'The argument \'options\' must have the property "port" or "path"';
            try {
              message = `${message}. Received ${JSON.stringify(options)}`;
            } catch {}
            const error = new TypeError(message);
            error.code = "ERR_INVALID_ARG_VALUE";
            throw error;
          }
        } else if (port === undefined) {
          port = 0;
        }

        if (typeof options.callback === "function") onListen = options.callback;
      } else {
        validatePort(port, "options.port");
        port = +port | 0;
      }
      hostDefaulted = !hostname && fd === undefined && !path;
      hostname = hostname || "::";
    }

    if (typeof port === "number" && (port < 0 || port >= 65536)) {
      throw $ERR_SOCKET_BAD_PORT(`options.port should be >= 0 and < 65536. Received type number: (${port})`);
    }
  } catch (error) {
    publishListenError(this, error);
    throw error;
  }

  if (onListen != null) {
    this.once("listening", onListen);
  }

  try {
    var tls = undefined;
    var TLSSocketClass = undefined;
    const bunTLS = this[bunTlsSymbol];
    const options = this[bunSocketServerOptions];
    let contexts: Map<string, any> | null = null;
    if (typeof bunTLS === "function") {
      [tls, TLSSocketClass] = bunTLS.$call(this, port, hostname, false);
      options.servername = tls.serverName;
      options[kSocketClass] = TLSSocketClass;
      contexts = tls.contexts;
      if (!tls.requestCert) {
        tls.rejectUnauthorized = false;
      }
      options.requestCert = tls.requestCert;
      options.rejectUnauthorized = tls.rejectUnauthorized;
    } else {
      options[kSocketClass] = Socket;
    }

    for (;;) {
      try {
        listenInCluster(
          this,
          path ?? hostname ?? null,
          path ? -1 : port,
          path ? -1 : isIP(hostname) || 4,
          backlog,
          fd,
          exclusive,
          ipv6Only,
          allowHalfOpen,
          reusePort,
          undefined,
          { readableAll, writableAll },
          path,
          hostname,
          tls,
          contexts,
          onListen,
        );
        break;
      } catch (err: any) {
        if (!hostDefaulted || err?.code === "EADDRINUSE") throw err;
        hostDefaulted = false;
        hostname = "0.0.0.0";
      }
    }
  } catch (err) {
    const ex = listenException(err, path ?? (fd === undefined ? hostname : null), path != null ? -1 : port);
    publishListenError(this, ex);
    process.nextTick(emitErrorNextTick, this, ex);
  }
  return this;
};

Server.prototype[kRealListen] = function (
  path,
  port,
  hostname,
  exclusive,
  ipv6Only,
  allowHalfOpen,
  reusePort,
  tls,
  contexts,
  _onListen,
  fd,
  readableAll,
  writableAll,
) {
  if (path) {
    this._handle = Bun.listen({
      unix: path,
      tls,
      allowHalfOpen: true,
      reusePort: reusePort || this[bunSocketServerOptions]?.reusePort || false,
      ipv6Only: ipv6Only || this[bunSocketServerOptions]?.ipv6Only || false,
      exclusive: exclusive || this[bunSocketServerOptions]?.exclusive || false,
      socket: ServerHandlers,
      data: this,
    });
    if ((readableAll || writableAll) && !isWindows && !path.startsWith("\0")) {
      const fs = require("node:fs");
      let mode = fs.statSync(path).mode;
      if (readableAll) mode |= 0o444;
      if (writableAll) mode |= 0o222;
      fs.chmodSync(path, mode);
    }
  } else if (fd != null) {
    this._handle = Bun.listen({
      fd,
      hostname,
      tls,
      allowHalfOpen: true,
      reusePort: reusePort || this[bunSocketServerOptions]?.reusePort || false,
      ipv6Only: ipv6Only || this[bunSocketServerOptions]?.ipv6Only || false,
      exclusive: exclusive || this[bunSocketServerOptions]?.exclusive || false,
      socket: ServerHandlers,
      data: this,
    });
  } else {
    this._handle = Bun.listen({
      port,
      hostname,
      tls,
      allowHalfOpen: true,
      reusePort: reusePort || this[bunSocketServerOptions]?.reusePort || false,
      ipv6Only: ipv6Only || this[bunSocketServerOptions]?.ipv6Only || false,
      exclusive: exclusive || this[bunSocketServerOptions]?.exclusive || false,
      socket: ServerHandlers,
      data: this,
    });
  }

  const addr = this.address();
  if (addr && typeof addr === "object") {
    const familyLast = String(addr.family).slice(-1);
    this._connectionKey = `${familyLast}:${addr.address}:${port}`;
  }

  if (contexts) {
    for (const [name, context] of contexts) {
      // tls.ts stores the InternalSecureContext wrapper; the Zig side wants
      // the native SSL_CTX wrapper at `.context`.
      addServerName(this._handle, name, context.context ?? context);
    }
  }

  // Unref the handle if the server was unref'ed prior to listening
  if (this._unref) this.unref();

  // We must schedule the emitListeningNextTick() only after the next run of
  // the event loop's IO queue. Otherwise, the server may not actually be listening
  // when the 'listening' event is emitted.
  //
  // That leads to all sorts of confusion.
  //
  // process.nextTick() is not sufficient because it will run before the IO queue.
  announceListening(this);
};

Server.prototype[EventEmitter.captureRejectionSymbol] = function (err, event, sock) {
  switch (event) {
    case "connection":
      sock.destroy(err);
      break;
    default:
      this.emit("error", err);
  }
};

Server.prototype.getsockname = function getsockname(out) {
  out.port = this.address().port;
  return out;
};

function emitErrorNextTick(self, error) {
  self.emit("error", error);
}

function emitErrorAndCloseNextTick(self, error) {
  self.emit("error", error);
  self.emit("close", true);
}

function addServerAbortSignalOption(self, options) {
  if (options?.signal === undefined) {
    return;
  }
  validateAbortSignal(options.signal, "options.signal");
  const { signal } = options;
  const onAborted = () => self.close();
  if (signal.aborted) {
    process.nextTick(onAborted);
  } else {
    signal.addEventListener("abort", onAborted, { once: true });
    self.once("close", () => signal.removeEventListener("abort", onAborted));
  }
}

function emitListeningNextTick(self) {
  if (!self._handle) return;
  self.emit("listening");
}

let cluster;
function listenInCluster(
  server,
  address,
  port,
  addressType,
  backlog,
  fd,
  exclusive,
  ipv6Only,
  allowHalfOpen,
  reusePort,
  flags,
  options,
  path,
  hostname,
  tls,
  contexts,
  onListen,
) {
  exclusive = !!exclusive;

  if (cluster === undefined && (Bun.env.NODE_UNIQUE_ID != null || process.channel != null)) {
    cluster = require("node:cluster");
  }
  const isPrimary = cluster ? cluster.isPrimary : Bun.env.NODE_UNIQUE_ID == null;

  if (isPrimary || exclusive) {
    server[kRealListen](
      path,
      port,
      hostname,
      exclusive,
      ipv6Only,
      allowHalfOpen,
      reusePort,
      tls,
      contexts,
      onListen,
      fd,
      options?.readableAll,
      options?.writableAll,
    );
    return;
  }

  function queryServer(resolvedAddress, resolvedAddressType) {
    const serverQuery = {
      address: resolvedAddress,
      port: port,
      addressType: resolvedAddressType,
      fd: fd,
      flags,
      backlog,
      isTLS: Boolean(tls),
      ...options,
    };
    cluster._getServer(server, serverQuery, function listenOnPrimaryHandle(err, handle, errorMessage) {
      err = checkBindError(err, port, handle);
      if (err) {
        const ex = new ExceptionWithHostPort(err, "bind", resolvedAddress, port);
        if (errorMessage) {
          ex.message = `${ex.message}: ${errorMessage}`;
        }
        publishListenError(server, ex);
        return process.nextTick(emitErrorNextTick, server, ex);
      }
      if (handle) {
        if (path) handle.unix = path;
        handle.stop ??= handle.close;
        handle[owner_symbol] = server;
        handle.onconnection ??= function onconnection(err, clientHandle) {
          if (err) {
            server.emit("error", new ErrnoException(err, "accept"));
            return;
          }
          const options = server[bunSocketServerOptions];
          const pauseOnConnect = Boolean(server.pauseOnConnect);
          const { connectionListener, [kSocketClass]: SClass, requestCert, rejectUnauthorized } = options;
          const socketOpts = server._secureContext
            ? { allowHalfOpen: server.allowHalfOpen, secureContext: server._secureContext }
            : { allowHalfOpen: server.allowHalfOpen };
          const socket = new SClass(socketOpts) as NetSocket | TLSSocket;
          socket.isServer = true;
          if (typeof socket[bunTlsSymbol] === "function") {
            socket._requestCert = requestCert;
            socket._rejectUnauthorized = rejectUnauthorized;
          }
          socket[kAttach](0, clientHandle);
          server._connections++;
          socket.server = server;
          if (pauseOnConnect) {
            socket.pause();
          }
          if (typeof connectionListener === "function" && typeof socket[bunTlsSymbol] !== "function") {
            server.prependOnceListener("connection", connectionListener);
          }
          server.emit("connection", socket);
          if (!pauseOnConnect && typeof socket[bunTlsSymbol] !== "function" && !socket.isPaused()) {
            if (socket.listenerCount("data") > 0) {
              socket.resume();
            } else {
              clientHandle.resume();
            }
          }
        };
        server._handle = handle;
        if (server._unref) server.unref();
        announceListening(server);
        return;
      }
      server[kRealListen](
        path,
        port,
        hostname,
        exclusive,
        ipv6Only,
        allowHalfOpen,
        reusePort,
        tls,
        contexts,
        onListen,
        fd,
        options?.readableAll,
        options?.writableAll,
      );
    });
  }

  if (!path && !(fd >= 0) && address && !isIP(address)) {
    if (dns === undefined) dns = require("node:dns");
    dns.lookup(address, (err, ip, family) => {
      if (err) {
        publishListenError(server, err);
        return process.nextTick(emitErrorNextTick, server, err);
      }
      queryServer(ip, family || isIP(ip) || 4);
    });
    return;
  }

  queryServer(address, addressType);
}

function createServer(options, connectionListener) {
  return new Server(options, connectionListener);
}

function normalizeArgs(args: unknown[]): [options: Record<PropertyKey, any>, cb: Function | null] {
  // while (args.length && args[args.length - 1] == null) args.pop();
  let arr;

  if (args.length === 0) {
    arr = [{}, null];
    arr[normalizedArgsSymbol as symbol] = true;
    return arr;
  }

  const arg0 = args[0];
  let options: any = {};
  if (typeof arg0 === "object" && arg0 !== null) {
    options = arg0;
  } else if (isPipeName(arg0)) {
    options.path = arg0;
  } else {
    options.port = arg0;
    if (args.length > 1 && typeof args[1] === "string") {
      options.host = args[1];
    }
  }

  const cb = args[args.length - 1];
  if (typeof cb !== "function") arr = [options, null];
  else arr = [options, cb];
  arr[normalizedArgsSymbol as symbol] = true;

  return arr;
}

// Called when creating new Socket, or when re-using a closed Socket
function initSocketHandle(self) {
  self._undestroy();
  self._sockname = null;
  self[kclosed] = false;
  self[kended] = false;
  self[kBytesRead] = 0;
  self[kBytesWritten] = 0;

  // Handle creation may be deferred to bind() or connect() time.
  if (self._handle) {
    self._handle[owner_symbol] = self;
    if (self[kUnref]) {
      self._handle.unref();
    }
  }
}

function closeSocketHandle(self, isException, isCleanupPending = false) {
  $debug("closeSocketHandle", isException, isCleanupPending, !!self._handle);
  if (self._handle) {
    self._handle.close();
    const cleanup = () => {
      if (isCleanupPending && self._handle) {
        self._handle.onread = () => {};
        self._handle = null;
        self._sockname = null;
      }
    };
    setImmediate(() => {
      $debug("emit close", isCleanupPending);
      self.emit("close", isException);
      cleanup();
    });
  }
}

function checkBindError(err, port, handle) {
  // EADDRINUSE may not be reported until we call listen() or connect().
  // To complicate matters, a failed bind() followed by listen() or connect()
  // will implicitly bind to a random port. Ergo, check that the socket is
  // bound to the expected port before calling listen() or connect().
  if (err === 0 && port > 0 && handle.getsockname) {
    const out = {};
    err = handle.getsockname(out);
    if (err === 0 && port !== out.port) {
      $debug(`checkBindError, bound to ${out.port} instead of ${port}`);
      const UV_EADDRINUSE = -4091;
      err = UV_EADDRINUSE;
    }
  }
  return err;
}

function isPipeName(s) {
  return typeof s === "string" && toNumber(s) === false;
}

function toNumber(x) {
  return (x = Number(x)) >= 0 ? x : false;
}

let warnSimultaneousAccepts = true;
function _setSimultaneousAccepts() {
  if (warnSimultaneousAccepts) {
    process.emitWarning(
      "net._setSimultaneousAccepts() is deprecated and will be removed.",
      "DeprecationWarning",
      "DEP0121",
    );
    warnSimultaneousAccepts = false;
  }
}

export default {
  createServer,
  Server,
  createConnection,
  connect: createConnection,
  isIP,
  isIPv4,
  isIPv6,
  Socket,
  _normalizeArgs: normalizeArgs,
  _setSimultaneousAccepts,

  getDefaultAutoSelectFamily,
  setDefaultAutoSelectFamily,
  getDefaultAutoSelectFamilyAttemptTimeout,
  setDefaultAutoSelectFamilyAttemptTimeout,

  BlockList,
  SocketAddress,
  // https://github.com/nodejs/node/blob/2eff28fb7a93d3f672f80b582f664a7c701569fb/lib/net.js#L2456
  Stream: Socket,
} as any as typeof import("node:net");
