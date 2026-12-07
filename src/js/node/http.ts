const { validateInteger, validateObject } = require("internal/validators");
const { Agent, globalAgent } = require("node:_http_agent");
const { ClientRequest } = require("node:_http_client");
const { validateHeaderName, validateHeaderValue, parsers } = require("node:_http_common");
const { IncomingMessage } = require("node:_http_incoming");
const { OutgoingMessage } = require("node:_http_outgoing");
const { Server, ServerResponse } = require("node:_http_server");

const {
  METHODS,
  STATUS_CODES,
  setMaxHTTPHeaderSize,
  getMaxHTTPHeaderSize,
  kProxyConfig,
  parseProxyConfigFromEnv,
  stripProxyUrlUserinfo,
} = require("internal/http");

const { WebSocket, CloseEvent, MessageEvent } = globalThis;

function createServer(options, callback) {
  return new Server(options, callback);
}

/**
 * Makes an HTTP request.
 * @param {string | URL} url
 * @param {HTTPRequestOptions} [options]
 * @param {Function} [cb]
 * @returns {ClientRequest}
 */
function request(url, options, cb) {
  return new ClientRequest(url, options, cb);
}

/**
 * Makes a `GET` HTTP request.
 * @param {string | URL} url
 * @param {HTTPRequestOptions} [options]
 * @param {Function} [cb]
 * @returns {ClientRequest}
 */
function get(url, options, cb) {
  const req = request(url, options, cb);
  req.end();
  return req;
}

function validateProxyEnvUrl(proxyUrl) {
  if (!proxyUrl || typeof proxyUrl !== "string") return;
  if (proxyUrl.includes("\r") || proxyUrl.includes("\n")) return;
  try {
    new URL(proxyUrl);
  } catch {
    throw $ERR_PROXY_INVALID_CONFIG(stripProxyUrlUserinfo(proxyUrl));
  }
}

/**
 * Temporarily updates the global HTTP and HTTPS agents' proxy configuration
 * from the given environment object (defaulting to `process.env`) and returns
 * a `restore()` function that reverts the change.
 */
function setGlobalProxyFromEnv(proxyEnv = process.env) {
  validateObject(proxyEnv, "proxyEnv");
  const https = require("node:https");
  const httpAgent = http_exports.globalAgent;
  const httpsAgent = https.globalAgent;

  const prevHttpProxyConfig = httpAgent[kProxyConfig];
  const prevHttpsProxyConfig = httpsAgent[kProxyConfig];

  const httpProxyUrl = proxyEnv.http_proxy || proxyEnv.HTTP_PROXY;
  const httpsProxyUrl = proxyEnv.https_proxy || proxyEnv.HTTPS_PROXY;

  validateProxyEnvUrl(httpProxyUrl);
  const nextHttpProxyConfig = parseProxyConfigFromEnv(proxyEnv, "http:", httpAgent.keepAlive);
  validateProxyEnvUrl(httpsProxyUrl);
  const nextHttpsProxyConfig = parseProxyConfigFromEnv(proxyEnv, "https:", httpsAgent.keepAlive);

  httpAgent[kProxyConfig] = nextHttpProxyConfig;
  httpsAgent[kProxyConfig] = nextHttpsProxyConfig;

  return function restore() {
    httpAgent[kProxyConfig] = prevHttpProxyConfig;
    httpsAgent[kProxyConfig] = prevHttpsProxyConfig;
  };
}

const http_exports = {
  Agent,
  Server,
  METHODS,
  STATUS_CODES,
  createServer,
  ServerResponse,
  IncomingMessage,
  request,
  get,
  get maxHeaderSize() {
    return getMaxHTTPHeaderSize();
  },
  set maxHeaderSize(value) {
    validateInteger(value, "maxHeaderSize", 1);
    setMaxHTTPHeaderSize(value);
  },
  validateHeaderName,
  validateHeaderValue,
  setMaxIdleHTTPParsers(max) {
    validateInteger(max, "max", 1);
    parsers.max = max;
  },
  globalAgent,
  ClientRequest,
  OutgoingMessage,
  WebSocket,
  CloseEvent,
  MessageEvent,
  setGlobalProxyFromEnv,
};

export default http_exports;
