// Hardcoded module "node:https"
const http = require("node:http");
const { isIP } = require("internal/net/isIP");
const { isURLInstance, urlToHttpOptions } = require("internal/url");
const { once } = require("internal/shared");
const {
  isTlsSymbol,
  filterEnvForProxies,
  kProxyConfig,
  checkShouldUseProxy,
  kWaitForProxyTunnel,
  kBuiltInHttpsCreateConnection,
} = require("internal/http");
const { validateHeaderValue } = require("node:_http_common");
const { convertALPNProtocols, checkServerIdentity: defaultCheckServerIdentity } = require("node:tls");

const kHasCustomCheckServerIdentity = Symbol("kHasCustomCheckServerIdentity");
let nextCheckServerIdentityId = 1;

function hasCustomCheckServerIdentity(agent, options) {
  if (typeof agent?.options?.checkServerIdentity === "function") {
    return false;
  }
  const fn = options?.checkServerIdentity;
  return typeof fn === "function" && fn !== defaultCheckServerIdentity;
}

interface ProxyTunnelError extends Error {
  code: "ERR_PROXY_TUNNEL";
  statusCode?: number;
  proxyTunnelTimeout?: number;
}

function createProxyTunnelError(message: string): ProxyTunnelError {
  const err = new Error(message) as ProxyTunnelError;
  err.name = "Error";
  err.code = "ERR_PROXY_TUNNEL";
  return err;
}

const ArrayPrototypeShift = Array.prototype.shift;
const ObjectAssign = Object.assign;
const ArrayPrototypeUnshift = Array.prototype.unshift;

function request(...args) {
  let options = {};

  if (typeof args[0] === "string") {
    const urlStr = ArrayPrototypeShift.$call(args);
    options = urlToHttpOptions(new URL(urlStr));
  } else if (isURLInstance(args[0])) {
    options = urlToHttpOptions(ArrayPrototypeShift.$call(args));
  }

  if (args[0] && typeof args[0] !== "function") {
    ObjectAssign.$call(null, options, ArrayPrototypeShift.$call(args));
  }

  options._defaultAgent = https.globalAgent;
  ArrayPrototypeUnshift.$call(args, options);

  return new http.ClientRequest(...args);
}

function get(input, options, cb) {
  const req = request(input, options, cb);
  req.end();
  return req;
}

function Agent(options) {
  if (!(this instanceof Agent)) return new Agent(options);

  this.defaultPort = 443;
  this.protocol = "https:";
  options = { defaultPort: 443, protocol: "https:", ...options };
  http.Agent.$apply(this, [options]);
  this.defaultPort = 443;
  this.protocol = "https:";
  this.maxCachedSessions = this.options.maxCachedSessions;
  if (this.maxCachedSessions === undefined) this.maxCachedSessions = 100;
  this._sessionCache = {
    map: Object.create(null),
    list: [],
  };
}
$toClass(Agent, "Agent", http.Agent);

Agent.prototype._getSession = function _getSession(key) {
  return this._sessionCache.map[key];
};

Agent.prototype._cacheSession = function _cacheSession(key, session) {
  // Fast case - nothing to evict
  if (!(this.maxCachedSessions > 0)) return;

  // Cache is already populated - update existing entry
  if (this._sessionCache.map[key]) {
    this._sessionCache.map[key] = session;
    return;
  }

  // Need to evict oldest entry
  if (this._sessionCache.list.length >= this.maxCachedSessions) {
    const oldestKey = this._sessionCache.list.shift();
    delete this._sessionCache.map[oldestKey];
  }

  this._sessionCache.list.push(key);
  this._sessionCache.map[key] = session;
};

Agent.prototype._evictSession = function _evictSession(key) {
  const index = this._sessionCache.list.indexOf(key);
  if (index === -1) return;

  this._sessionCache.list.splice(index, 1);
  delete this._sessionCache.map[key];
};

Agent.prototype.keepSocketAlive = function keepSocketAlive(socket) {
  if (socket[kHasCustomCheckServerIdentity]) {
    return false;
  }
  return http.Agent.prototype.keepSocketAlive.$call(this, socket);
};

const objectIds = new WeakMap();
let nextObjectId = 1;
function getObjectId(obj) {
  let id = objectIds.get(obj);
  if (id === undefined) {
    id = nextObjectId++;
    objectIds.set(obj, id);
  }
  return id;
}

function normalizeTlsValue(val) {
  if (val === null || val === undefined) return "";
  if (typeof val === "string") return val;
  if (Buffer.isBuffer(val)) return val.toString();
  if (val instanceof ArrayBuffer) return Buffer.from(val).toString();
  if (val instanceof DataView) return Buffer.from(val.buffer, val.byteOffset, val.byteLength).toString();
  if (typeof Blob !== "undefined" && val instanceof Blob) {
    return typeof (val as any).name === "string" ? (val as any).name : `blob:${getObjectId(val)}`;
  }
  if (typeof val === "object" && "pem" in val) {
    return normalizeTlsValue(val.pem);
  }
  return String(val);
}

function normalizeTlsOption(val) {
  if (Array.isArray(val)) {
    let res = "";
    for (let i = 0; i < val.length; i++) {
      if (i > 0) res += ",";
      res += normalizeTlsValue(val[i]);
    }
    return res;
  }
  return normalizeTlsValue(val);
}

function getPfxAgentKey(pfx, defaultPassphrase) {
  if (!Array.isArray(pfx)) {
    if (pfx && typeof pfx === "object" && "buf" in pfx) {
      return `${normalizeTlsValue(pfx.buf)}:${pfx.passphrase ?? defaultPassphrase}`;
    }
    return normalizeTlsValue(pfx);
  }
  let key = "";
  for (let i = 0; i < pfx.length; i++) {
    const entry = pfx[i];
    if (entry && typeof entry === "object" && "buf" in entry) {
      key += `:${normalizeTlsValue(entry.buf)}:${entry.passphrase ?? defaultPassphrase}`;
    } else {
      key += `:${normalizeTlsValue(entry)}:${defaultPassphrase}`;
    }
  }
  return key;
}

Agent.prototype.getName = function getName(options = {}) {
  let name = http.Agent.prototype.getName.$call(this, options);

  name += ":";
  if (options.ca) {
    const ca = normalizeTlsOption(options.ca);
    name += ca.length > 0 ? ca : "\x00empty";
  }

  name += ":";
  if (options.cert) name += normalizeTlsOption(options.cert);

  name += ":";
  if (options.clientCertEngine) name += options.clientCertEngine;

  name += ":";
  if (options.ciphers) name += options.ciphers;

  name += ":";
  if (options.key) name += normalizeTlsOption(options.key);

  name += ":";
  if (options.pfx) name += getPfxAgentKey(options.pfx, options.passphrase);

  name += ":";
  if (options.rejectUnauthorized !== undefined) name += options.rejectUnauthorized;

  name += ":";
  if (options.servername) name += options.servername;

  name += ":";
  if (options.minVersion) name += options.minVersion;

  name += ":";
  if (options.maxVersion) name += options.maxVersion;

  name += ":";
  if (options.secureProtocol) name += options.secureProtocol;

  name += ":";
  if (options.crl) name += normalizeTlsOption(options.crl);

  name += ":";
  if (options.honorCipherOrder !== undefined) name += options.honorCipherOrder;

  name += ":";
  if (options.ecdhCurve) name += options.ecdhCurve;

  name += ":";
  if (options.dhparam) name += normalizeTlsValue(options.dhparam);

  name += ":";
  if (options.secureOptions !== undefined) name += options.secureOptions;

  name += ":";
  if (options.sessionIdContext) name += options.sessionIdContext;

  name += ":";
  if (options.sigalgs) name += options.sigalgs;

  name += ":";
  if (options.privateKeyIdentifier) name += options.privateKeyIdentifier;

  name += ":";
  if (options.privateKeyEngine) name += options.privateKeyEngine;

  if (options.certFile) name += `:certFile=${JSON.stringify(String(options.certFile))}`;
  if (options.keyFile) name += `:keyFile=${JSON.stringify(String(options.keyFile))}`;
  if (options.caFile) name += `:caFile=${JSON.stringify(String(options.caFile))}`;
  if (options.allowPartialTrustChain) name += ":allowPartialTrustChain";
  if (options.secureContext && typeof options.secureContext === "object") {
    name += `:secureContext=${getObjectId(options.secureContext)}`;
  }
  if (hasCustomCheckServerIdentity(this, options)) {
    name += `:checkServerIdentity=${typeof options === "object" && options !== null ? getObjectId(options) : nextCheckServerIdentityId++}`;
  }

  return name;
};

// HTTPS agents.
// See ProxyConfig in internal/http.ts for how the connection should be handled
// when the agent is configured to use a proxy server. Port of Node.js's
// getTunnelConfigForProxiedHttps() and establishTunnel():
// https://github.com/nodejs/node/blob/v26.3.0/lib/https.js
function getTunnelConfigForProxiedHttps(agent, reqOptions) {
  if (agent[kProxyConfig] === undefined || agent[kProxyConfig] === null) {
    return null;
  }
  if ((reqOptions.protocol || agent.protocol) !== "https:") {
    return null;
  }
  const shouldUseProxy = checkShouldUseProxy(agent[kProxyConfig], reqOptions);
  $debug(`getTunnelConfigForProxiedHttps should use proxy for ${reqOptions.host}:${reqOptions.port}:`, shouldUseProxy);
  if (shouldUseProxy === false || shouldUseProxy === null || shouldUseProxy === undefined) {
    return null;
  }
  const { auth } = agent[kProxyConfig];
  // The request is a HTTPS request, assemble the payload for establishing the tunnel.
  const ipType = isIP(reqOptions.host);
  // The request target must put IPv6 address in square brackets.
  // Here reqOptions is already processed by urlToHttpOptions so we'll add them back if necessary.
  // See https://www.rfc-editor.org/rfc/rfc3986#section-3.2.2
  const requestHost = ipType === 6 ? `[${reqOptions.host}]` : reqOptions.host;
  const requestPort = reqOptions.port || agent.defaultPort;
  const endpoint = `${requestHost}:${requestPort}`;
  validateHeaderValue("host", endpoint);

  let payload = `CONNECT ${endpoint} HTTP/1.1\r\n`;
  if (auth) {
    payload += `proxy-authorization: ${auth}\r\n`;
  }
  if (agent.keepAlive || agent.maxSockets !== Infinity) {
    payload += "proxy-connection: keep-alive\r\n";
  }
  payload += `host: ${endpoint}`;
  payload += "\r\n\r\n";

  const result = {
    __proto__: null,
    proxyTunnelPayload: payload,
    requestOptions: {
      __proto__: null,
      servername: reqOptions.servername || (ipType ? undefined : reqOptions.host),
      ...reqOptions,
    },
  };
  return result;
}

function establishTunnel(agent, socket, options, tunnelConfig, afterSocket) {
  const { proxyTunnelPayload } = tunnelConfig;
  let tunnelDone = false;

  function read() {
    let chunk;
    while (tunnelDone === false && (chunk = socket.read()) !== null) {
      if (onProxyData(chunk) !== -1) {
        break;
      }
    }
    if (tunnelDone === false) {
      socket.once("readable", read);
    }
  }

  function cleanup() {
    tunnelDone = true;
    socket.removeListener("end", onProxyEnd);
    socket.removeListener("error", onProxyError);
    socket.removeListener("readable", read);
    socket.setTimeout(0);
  }

  function onProxyError(err) {
    $debug("onProxyError", err);
    cleanup();
    afterSocket(err, socket);
  }

  const chunks: Buffer[] = [];
  let totalLength = 0;
  function onProxyData(chunk) {
    const buf = typeof chunk === "string" ? Buffer.from(chunk) : chunk;
    $debug("onProxyData", buf.toString());
    chunks.push(buf);
    totalLength += buf.length;
    const buffer = chunks.length === 1 ? chunks[0] : Buffer.concat(chunks, totalLength);
    const headerEndIndex = buffer.indexOf("\r\n\r\n");
    if (headerEndIndex === -1) return headerEndIndex;
    const headerStr = buffer.subarray(0, headerEndIndex).toString();
    const firstLineEnd = headerStr.indexOf("\r\n");
    const statusLine = firstLineEnd === -1 ? headerStr : headerStr.substring(0, firstLineEnd);
    const statusCode = statusLine.split(" ")[1];
    if (statusCode !== "200") {
      $debug(`onProxyData receives ${statusCode}, cleaning up`);
      cleanup();
      const targetHost = proxyTunnelPayload.split("\r")[0].split(" ")[1];
      const message = `Failed to establish tunnel to ${targetHost} via ${agent[kProxyConfig].href}: ${statusLine}`;
      const err = createProxyTunnelError(message);
      err.statusCode = parseInt(statusCode);
      afterSocket(err, socket);
    } else {
      $debug("onProxyData receives 200, establishing tunnel");
      cleanup();
      const restStart = headerEndIndex + 4;
      if (restStart < buffer.length) {
        socket.unshift(buffer.subarray(restStart));
      }

      const { requestOptions } = tunnelConfig;
      tunnelConfig.requestOptions = null;
      requestOptions.socket = socket;
      const customCheckServerIdentity = hasCustomCheckServerIdentity(agent, requestOptions);
      if (
        !customCheckServerIdentity &&
        requestOptions.session === undefined &&
        requestOptions._agentKey &&
        typeof agent?._getSession === "function"
      ) {
        const session = agent._getSession(requestOptions._agentKey);
        if (session) {
          requestOptions.session = session;
        }
      }
      let tunneledSocket;
      function onTLSHandshakeError(err) {
        $debug("Propagate error event from tunneled socket to tunnel socket");
        afterSocket(err, tunneledSocket);
      }
      function onTLSHandshakeSuccess() {
        $debug("TLS handshake over tunnel succeeded");
        tunneledSocket.removeListener("error", onTLSHandshakeError);
        afterSocket(null, tunneledSocket);
      }
      function onTunneledSocketFree() {
        $debug("Propagate free event from tunneled socket to tunnel socket");
        socket.emit("free");
      }
      try {
        tunneledSocket = require("node:tls").connect(requestOptions, onTLSHandshakeSuccess);
      } catch (err) {
        $debug("tls.connect() over tunnel threw", err);
        socket.destroy();
        afterSocket(err, socket);
        return headerEndIndex;
      }
      if (customCheckServerIdentity) {
        tunneledSocket[kHasCustomCheckServerIdentity] = true;
      } else if (requestOptions._agentKey && typeof agent?._cacheSession === "function") {
        const agentKey = requestOptions._agentKey;
        tunneledSocket.on("session", function (session) {
          agent._cacheSession(agentKey, session);
        });
      }
      tunneledSocket.on("free", onTunneledSocketFree);
      tunneledSocket.on("error", onTLSHandshakeError);
    }
    return headerEndIndex;
  }

  function onProxyEnd() {
    cleanup();
    const err = createProxyTunnelError("Connection to establish proxy tunnel ended unexpectedly");
    afterSocket(err, socket);
  }

  const proxyTunnelTimeout = tunnelConfig.requestOptions.timeout;
  function onProxyTimeout() {
    $debug("onProxyTimeout", proxyTunnelTimeout);
    cleanup();
    const err = createProxyTunnelError(`Connection to establish proxy tunnel timed out after ${proxyTunnelTimeout}ms`);
    err.proxyTunnelTimeout = proxyTunnelTimeout;
    afterSocket(err, socket);
  }

  if (proxyTunnelTimeout && proxyTunnelTimeout > 0) {
    $debug("proxy tunnel setTimeout", proxyTunnelTimeout);
    socket.setTimeout(proxyTunnelTimeout, onProxyTimeout);
  }

  socket.on("error", onProxyError);
  socket.on("end", onProxyEnd);
  socket.write(proxyTunnelPayload);

  read();
}

function createConnection(...args) {
  let options;
  if (args[0] !== null && typeof args[0] === "object") {
    options = { ...args[0] };
  } else if (args[1] !== null && typeof args[1] === "object") {
    options = { ...args[1] };
  } else if (args[2] === null || typeof args[2] !== "object") {
    options = {};
  } else {
    options = { ...args[2] };
  }
  if (typeof args[0] === "number") {
    options.port = args[0];
  }
  if (typeof args[1] === "string") {
    options.host = args[1];
  }
  if (options.socketPath) {
    options.path = options.socketPath;
  } else if (options.path !== undefined && (options.host !== undefined || options.port !== undefined)) {
    options.path = undefined;
  }
  let cb;
  const lastArg = args[args.length - 1];
  if (typeof lastArg === "function") {
    cb = lastArg;
  }

  $debug("https createConnection", options);

  const customCheckServerIdentity = hasCustomCheckServerIdentity(this, options);
  if (
    !customCheckServerIdentity &&
    options.session === undefined &&
    options._agentKey &&
    typeof this?._getSession === "function"
  ) {
    const session = this._getSession(options._agentKey);
    if (session) {
      options.session = session;
    }
  }

  let socket;
  const tunnelConfig = getTunnelConfigForProxiedHttps(this, options);

  if (tunnelConfig === null) {
    socket = cb ? require("node:tls").connect(options, () => cb(null, socket)) : require("node:tls").connect(options);
    if (customCheckServerIdentity) {
      socket[kHasCustomCheckServerIdentity] = true;
    } else if (options._agentKey && typeof this?._cacheSession === "function") {
      const agent = this;
      const agentKey = options._agentKey;
      socket.on("session", function (session) {
        agent._cacheSession(agentKey, session);
      });
    }
  } else {
    const connectOptions = {
      ...this[kProxyConfig].proxyConnectionOptions,
    };
    $debug("Create proxy socket", connectOptions);
    const agent = this;
    function onError(err) {
      cleanupAndPropagate(err, socket);
    }
    const proxyTunnelTimeout = tunnelConfig.requestOptions.timeout;
    function onTimeout() {
      const err = createProxyTunnelError(
        `Connection to establish proxy tunnel timed out after ${proxyTunnelTimeout}ms`,
      );
      err.proxyTunnelTimeout = proxyTunnelTimeout;
      cleanupAndPropagate(err, socket);
    }
    const cleanupAndPropagate = once(function cleanupAndPropagateImpl(err, currentSocket) {
      $debug("cleanupAndPropagate", err);
      socket.removeListener("error", onError);
      socket.removeListener("timeout", onTimeout);
      if (err && err.code === "ERR_PROXY_TUNNEL") {
        socket.destroy();
      }
      if (cb) {
        cb(err, currentSocket);
      }
    });
    function onProxyConnection() {
      socket.removeListener("error", onError);
      establishTunnel(agent, socket, options, tunnelConfig, cleanupAndPropagate);
    }
    if (this[kProxyConfig].protocol === "http:") {
      socket = require("node:net").connect(connectOptions, onProxyConnection);
    } else {
      const tls = require("node:tls");
      if (connectOptions.ca === undefined) {
        connectOptions.ca = tls.getCACertificates("default");
      }
      socket = tls.connect(connectOptions, onProxyConnection);
    }

    socket.on("error", onError);
    if (proxyTunnelTimeout) {
      socket.setTimeout(proxyTunnelTimeout, onTimeout);
    }
    socket[kWaitForProxyTunnel] = true;
  }

  return socket;
}

createConnection[kBuiltInHttpsCreateConnection] = true;
Agent.prototype.createConnection = createConnection;

function Server(opts, requestListener) {
  if (!(this instanceof Server)) return new Server(opts, requestListener);
  if (typeof opts === "function") {
    requestListener = opts;
    opts = undefined;
  }
  opts = opts != null ? { ...opts } : {};
  if (opts.ALPNCallback) {
    this.ALPNCallback = opts.ALPNCallback;
  } else if (!opts.ALPNProtocols) {
    opts.ALPNProtocols = ["http/1.1"];
  }
  if (opts.ALPNProtocols) {
    convertALPNProtocols(opts.ALPNProtocols, this);
    opts.ALPNProtocols = this.ALPNProtocols;
  }
  this[isTlsSymbol] = true;
  http.Server.$call(this, opts, requestListener);
  return this;
}
$toClass(Server, "Server", http.Server);

function createServer(opts, requestListener) {
  return new Server(opts, requestListener);
}

var https = {
  Agent,
  globalAgent: new Agent({
    keepAlive: true,
    scheduling: "lifo",
    timeout: 5000,
    proxyEnv: process.env.NODE_USE_ENV_PROXY === "1" ? filterEnvForProxies(process.env) : undefined,
  }),
  Server,
  createServer,
  get,
  request,
};
export default https;
