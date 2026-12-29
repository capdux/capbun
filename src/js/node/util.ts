// Hardcoded module "node:util"
const types = require("node:util/types");
const { promisify } = require("internal/promisify");
const { validateString, validateOneOf, validateBoolean, validateObject } = require("internal/validators");
const { MIMEType, MIMEParams } = require("internal/util/mime");
const { deprecate } = require("internal/util/deprecate");
const { kResistStopPropagation } = require("internal/shared");

const internalErrorName = $newZigFunction("node_util_binding.zig", "internalErrorName", 1);
const parseEnv = $newZigFunction("node_util_binding.zig", "parseEnv", 1);

const NumberIsSafeInteger = Number.isSafeInteger;
const ObjectKeys = Object.keys;
const NativeInt32Array = Int32Array;
const ArrayIsArray = Array.isArray;
const MathMin = Math.min;
const MathMax = Math.max;

var cjs_exports;

function isBuffer(value) {
  return Buffer.isBuffer(value);
}
function isFunction(value) {
  return typeof value === "function";
}

const deepEquals = Bun.deepEquals;
const isDeepStrictEqual = (a, b, skipPrototype) => {
  if (a !== b && a instanceof DataView && b instanceof DataView) {
    void a.byteLength;
    void b.byteLength;
  }
  return deepEquals(a, b, true, Boolean(skipPrototype));
};

const parseArgs = $newZigFunction("parse_args.zig", "parseArgs", 1);

var debugs = {};
var debugEnvRegex = /^$/;
if (process.env.NODE_DEBUG) {
  debugEnv = process.env.NODE_DEBUG;
  debugEnv = debugEnv
    .replace(/[|\\{}()[\]^$+?.]/g, "\\$&")
    .replace(/\*/g, ".*")
    .replace(/,/g, "$|^")
    .toUpperCase();
  debugEnvRegex = new RegExp("^" + debugEnv + "$", "i");
}
var debugEnv;
function debuglog(set) {
  set = set.toUpperCase();
  if (!debugs[set]) {
    if (debugEnvRegex.test(set)) {
      var pid = process.pid;
      debugs[set] = function () {
        var msg = require("internal/util/inspect").format.$apply(cjs_exports, arguments);
        console.error("%s %d: %s", set, pid, msg);
      };
    } else {
      debugs[set] = function () {};
    }
  }
  return debugs[set];
}

function isBoolean(arg) {
  return typeof arg === "boolean";
}

function isNull(arg) {
  return arg === null;
}

function isNullOrUndefined(arg) {
  return arg == null;
}

function isNumber(arg) {
  return typeof arg === "number";
}

function isString(arg) {
  return typeof arg === "string";
}

function isSymbol(arg) {
  return typeof arg === "symbol";
}
function isUndefined(arg) {
  return arg === void 0;
}
var isRegExp = types.isRegExp;
function isObject(arg) {
  return typeof arg === "object" && arg !== null;
}
var isDate = types.isDate;
var isError = $newCppFunction("NodeUtilTypesModule.cpp", "jsFunctionIsError", 1);
function isPrimitive(arg) {
  return (
    arg === null ||
    typeof arg === "boolean" ||
    typeof arg === "number" ||
    typeof arg === "string" ||
    typeof arg === "symbol" ||
    typeof arg === "undefined"
  );
}
function pad(n) {
  return n < 10 ? "0" + n.toString(10) : n.toString(10);
}
var months = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
function timestamp() {
  var d = new Date();
  var time = [pad(d.getHours()), pad(d.getMinutes()), pad(d.getSeconds())].join(":");
  return [d.getDate(), months[d.getMonth()], time].join(" ");
}
var log = function log() {
  console.log("%s - %s", timestamp(), require("internal/util/inspect").format.$apply(cjs_exports, arguments));
};
var inherits = function inherits(ctor, superCtor) {
  if (ctor === undefined || ctor === null) {
    throw $ERR_INVALID_ARG_TYPE("ctor", "function", ctor);
  }

  if (superCtor === undefined || superCtor === null) {
    throw $ERR_INVALID_ARG_TYPE("superCtor", "function", superCtor);
  }

  if (superCtor.prototype === undefined) {
    throw $ERR_INVALID_ARG_TYPE("superCtor.prototype", "object", superCtor.prototype);
  }
  Object.defineProperty(ctor, "super_", {
    // @ts-ignore
    __proto__: null,
    value: superCtor,
    writable: true,
    configurable: true,
  });
  Object.setPrototypeOf(ctor.prototype, superCtor.prototype);
};
var _extend = function (origin, add) {
  if (!add || !isObject(add)) return origin;
  var keys = Object.keys(add);
  var i = keys.length;
  while (i--) {
    origin[keys[i]] = add[keys[i]];
  }
  return origin;
};

function callbackifyOnRejected(reason, cb) {
  if (!reason) {
    var newReason = new Error("Promise was rejected with a falsy value");
    newReason.reason = reason;
    newReason.code = "ERR_FALSY_VALUE_REJECTION";
    reason = newReason;
  }
  return cb(reason);
}
function callbackify(original) {
  const { validateFunction } = require("internal/validators");
  validateFunction(original, "original");

  // We DO NOT return the promise as it gives the user a false sense that
  // the promise is actually somehow related to the callback's execution
  // and that the callback throwing will reject the promise.
  function callbackified(...args) {
    const maybeCb = Array.prototype.pop.$call(args);
    validateFunction(maybeCb, "last argument");
    const cb = Function.prototype.bind.$call(maybeCb, this);
    // In true node style we process the callback on `nextTick` with all the
    // implications (stack, `uncaughtException`, `async_hooks`)
    original.$apply(this, args).then(
      ret => process.nextTick(cb, null, ret),
      rej => process.nextTick(callbackifyOnRejected, rej, cb),
    );
  }

  const descriptors = Object.getOwnPropertyDescriptors(original);
  // It is possible to manipulate a functions `length` or `name` property. This
  // guards against the manipulation.
  if (typeof descriptors.length.value === "number") {
    descriptors.length.value++;
  }
  if (typeof descriptors.name.value === "string") {
    descriptors.name.value += "Callbackified";
  }
  const propertiesValues = Object.values(descriptors);
  for (let i = 0; i < propertiesValues.length; i++) {
    // We want to use null-prototype objects to not rely on globally mutable
    // %Object.prototype%.
    Object.setPrototypeOf(propertiesValues[i], null);
  }
  Object.defineProperties(callbackified, descriptors);
  return callbackified;
}
var toUSVString = input => {
  return (input + "").toWellFormed();
};

function getFormatCodes(key) {
  if (key === "none") return null;
  const colors = require("internal/util/inspect").inspect.colors;
  const named = colors[key];
  if (named != null) return [`\u001b[${named[0]}m`, `\u001b[${named[1]}m`];
  if (typeof key === "string" && key.length > 0 && key[0] === "#") {
    let r, g, b;
    if (key.length === 7 && /^#[0-9a-fA-F]{6}$/.test(key)) {
      r = Number.parseInt(key.slice(1, 3), 16);
      g = Number.parseInt(key.slice(3, 5), 16);
      b = Number.parseInt(key.slice(5, 7), 16);
      return [`\u001b[38;2;${r};${g};${b}m`, "\u001b[39m"];
    }
    if (key.length === 4 && /^#[0-9a-fA-F]{3}$/.test(key)) {
      r = Number.parseInt(key[1], 16) * 17;
      g = Number.parseInt(key[2], 16) * 17;
      b = Number.parseInt(key[3], 16) * 17;
      return [`\u001b[38;2;${r};${g};${b}m`, "\u001b[39m"];
    }
  }
  validateOneOf(key, "format", ObjectKeys(colors));
}

function styleText(format, text, options) {
  validateString(text, "text");
  if (options !== undefined) {
    validateObject(options, "options");
  }
  const validateStream = options?.validateStream ?? true;
  validateBoolean(validateStream, "options.validateStream");

  let skipColorize = false;
  if (validateStream) {
    const stream = options?.stream ?? process.stdout;
    const { isNodeStream, isReadableStream, isWritableStream } = require("internal/streams/utils");
    if (!isReadableStream(stream) && !isWritableStream(stream) && !isNodeStream(stream)) {
      throw $ERR_INVALID_ARG_TYPE("stream", ["ReadableStream", "WritableStream", "Stream"], stream);
    }
    skipColorize = !require("internal/util/colors").shouldColorize(stream);
  }

  if ($isJSArray(format)) {
    let left = "";
    let right = "";
    let out = text;
    for (const key of format) {
      const codes = getFormatCodes(key);
      if (codes == null || skipColorize) continue;
      if (out.includes(codes[1])) {
        out = out.replaceAll(codes[1], codes[0]);
      }
      left += codes[0];
      right = `${codes[1]}${right}`;
    }

    return skipColorize ? text : `${left}${out}${right}`;
  }

  const codes = getFormatCodes(format);
  if (codes == null || skipColorize) return text;
  let out = text;
  if (out.includes(codes[1])) {
    out = out.replaceAll(codes[1], codes[0]);
  }
  return `${codes[0]}${out}${codes[1]}`;
}

function getSystemErrorName(err: any) {
  if (typeof err !== "number") throw $ERR_INVALID_ARG_TYPE("err", "number", err);
  if (err >= 0 || !NumberIsSafeInteger(err)) throw $ERR_OUT_OF_RANGE("err", "a negative integer", err);
  return internalErrorName(err);
}

function getSystemErrorMap() {
  return process.binding("uv").getErrorMap();
}

function getSystemErrorMessage(err: any) {
  if (typeof err !== "number") throw $ERR_INVALID_ARG_TYPE("err", "number", err);
  if (err >= 0 || !NumberIsSafeInteger(err)) throw $ERR_OUT_OF_RANGE("err", "a negative integer", err);
  const entry = getSystemErrorMap().get(err);
  return entry !== undefined ? entry[1] : `Unknown system error ${err}`;
}

let lazySignals;
function getSignals() {
  lazySignals ??= require("node:os").constants.signals;
  return lazySignals;
}

function convertProcessSignalToExitCode(signalCode) {
  const signals = getSignals();
  validateOneOf(signalCode, "signalCode", ObjectKeys(signals));
  return 128 + signals[signalCode];
}

function setTraceSigInt(enable) {
  validateBoolean(enable, "enable");
  if (!Bun.isMainThread) {
    throw $ERR_WORKER_UNSUPPORTED_OPERATION("Calling util.setTraceSigInt is not supported in workers");
  }
}

let lazyAbortedRegistry: FinalizationRegistry<{
  ref: WeakRef<AbortSignal>;
  listener: (...args: any[]) => void;
}>;
function onAbortedCallback(promise: Promise<void>) {
  lazyAbortedRegistry.unregister(promise);

  $resolvePromiseWithFirstResolvingFunctionCallCheck(promise, undefined);
}

function aborted(signal: AbortSignal, resource: object) {
  if (!$isObject(signal) || !(signal instanceof AbortSignal)) {
    throw $ERR_INVALID_ARG_TYPE("signal", "AbortSignal", signal);
  }

  if (!$isObject(resource)) {
    throw $ERR_INVALID_ARG_TYPE("resource", "object", resource);
  }

  if (signal.aborted) {
    return Promise.$resolve();
  }

  const promise = $newPromise();
  const listener = onAbortedCallback.bind(undefined, promise);
  signal.addEventListener(
    "abort",
    // Do not leak the current scope into the listener.
    // Instead, create a new function.
    listener,
    { once: true, [kResistStopPropagation]: true },
  );

  if (!lazyAbortedRegistry) {
    lazyAbortedRegistry = new FinalizationRegistry(({ ref, listener }) => {
      const signal = ref.deref();
      if (signal) signal.removeEventListener("abort", listener);
    });
  }

  // When the resource is garbage collected, clear the listener from the
  // AbortSignal so we do not cause the AbortSignal itself to leak (AbortSignal
  // keeps alive until it is signaled).
  lazyAbortedRegistry.register(
    resource,
    {
      ref: new WeakRef(signal),
      listener,
    },
    promise,
  );

  return promise;
}

function getCallSites(frameCountOrOptions?: number | { sourceMap?: boolean }, options?: { sourceMap?: boolean }) {
  let frameCount = 10;
  if (typeof frameCountOrOptions === "number") {
    frameCount = frameCountOrOptions;
  } else if (typeof frameCountOrOptions === "object" && frameCountOrOptions !== null) {
    options = frameCountOrOptions;
  }

  const savedPrepare = Error.prepareStackTrace;
  const desc = Object.getOwnPropertyDescriptor(Error, "stackTraceLimit");
  let changedLimit = false;
  let rawSites: any[] = [];
  try {
    if (!desc || desc.writable || desc.set) {
      try {
        Error.stackTraceLimit = frameCount;
        changedLimit = true;
      } catch {}
    }
    Error.prepareStackTrace = (_err, stack) => stack;
    const obj: { stack?: any } = {};
    Error.captureStackTrace(obj, getCallSites);
    const stack = obj.stack;
    if (Array.isArray(stack)) {
      rawSites = stack;
    }
  } finally {
    Error.prepareStackTrace = savedPrepare;
    if (changedLimit && desc) {
      try {
        Error.stackTraceLimit = desc.value;
      } catch {}
    }
  }

  const limit = Math.max(0, Math.min(rawSites.length, frameCount | 0));
  const result = new Array(limit);
  for (let i = 0; i < limit; i++) {
    const site = rawSites[i];
    const columnNumber = site.getColumnNumber() ?? 0;
    result[i] = {
      functionName: site.getFunctionName() || "",
      scriptId: "",
      scriptName: site.getScriptNameOrSourceURL() || site.getFileName() || "",
      lineNumber: site.getLineNumber() ?? 0,
      columnNumber,
      column: columnNumber,
    };
  }
  return result;
}

function _errnoException(err: number, syscall?: string, original?: string) {
  let errname = "";
  try {
    errname = internalErrorName(err);
  } catch {
    errname = `Unknown system error ${err}`;
  }
  if (!errname) errname = `Unknown system error ${err}`;
  let message = `${syscall} ${errname}`;
  if (original) message += ` ${original}`;
  const e: any = new Error(message);
  e.errno = err;
  e.code = errname;
  e.syscall = syscall;
  return e;
}

function myersLinearSpace(a, aStart, aEnd, b, bStart, bEnd, result, vf, vb, offset) {
  while (aStart < aEnd && bStart < bEnd && a[aStart] === b[bStart]) {
    result.push([0, a[aStart]]);
    aStart++;
    bStart++;
  }
  const n = aEnd - aStart;
  const m = bEnd - bStart;
  if (n === 0) {
    for (let j = bStart; j < bEnd; j++) result.push([-1, b[j]]);
    return;
  }
  if (m === 0) {
    for (let i = aStart; i < aEnd; i++) result.push([1, a[i]]);
    return;
  }

  const delta = n - m;
  const odd = (delta & 1) !== 0;
  const maxD = (n + m + 1) >> 1;

  vf[offset + 1] = 0;
  vb[offset + 1] = 0;

  let midX = 0,
    midY = 0,
    midU = 0,
    midV = 0;
  outer: for (let d = 0; d <= maxD; d++) {
    const kMinF = MathMax(-d, d - 2 * m);
    const kMaxF = MathMin(d, 2 * n - d);
    for (let k = kMinF; k <= kMaxF; k += 2) {
      let x;
      if (k === -d || (k !== d && vf[offset + k - 1] < vf[offset + k + 1])) {
        x = vf[offset + k + 1];
      } else {
        x = vf[offset + k - 1] + 1;
      }
      let y = x - k;
      const x0 = x,
        y0 = y;
      while (x < n && y < m && a[aStart + x] === b[bStart + y]) {
        x++;
        y++;
      }
      vf[offset + k] = x;
      if (odd && k >= delta - (d - 1) && k <= delta + (d - 1)) {
        const bk = delta - k;
        if (x + vb[offset + bk] >= n) {
          midX = x0;
          midY = y0;
          midU = x;
          midV = y;
          break outer;
        }
      }
    }
    const kMinB = MathMax(-d, d - 2 * m);
    const kMaxB = MathMin(d, 2 * n - d);
    for (let k = kMinB; k <= kMaxB; k += 2) {
      let x;
      if (k === -d || (k !== d && vb[offset + k - 1] < vb[offset + k + 1])) {
        x = vb[offset + k + 1];
      } else {
        x = vb[offset + k - 1] + 1;
      }
      let y = x - k;
      const x0 = x,
        y0 = y;
      while (x < n && y < m && a[aEnd - 1 - x] === b[bEnd - 1 - y]) {
        x++;
        y++;
      }
      vb[offset + k] = x;
      if (!odd && k >= delta - d && k <= delta + d) {
        const fk = delta - k;
        if (vf[offset + fk] + x >= n) {
          midX = n - x;
          midY = m - y;
          midU = n - x0;
          midV = m - y0;
          break outer;
        }
      }
    }
  }

  myersLinearSpace(a, aStart, aStart + midX, b, bStart, bStart + midY, result, vf, vb, offset);
  for (let i = midX; i < midU; i++) result.push([0, a[aStart + i]]);
  myersLinearSpace(a, aStart + midU, aEnd, b, bStart + midV, bEnd, result, vf, vb, offset);
}

function diff(actual, expected) {
  if (actual === expected) return [];

  if (ArrayIsArray(actual)) {
    for (let i = 0; i < actual.length; i++) {
      validateString(actual[i], `actual[${i}]`);
    }
  } else {
    validateString(actual, "actual");
  }

  if (ArrayIsArray(expected)) {
    for (let i = 0; i < expected.length; i++) {
      validateString(expected[i], `expected[${i}]`);
    }
  } else {
    validateString(expected, "expected");
  }

  const result = [];
  const aLen = actual.length;
  const bLen = expected.length;
  if (aLen === 0) {
    for (let j = 0; j < bLen; j++) result.push([-1, expected[j]]);
    return result;
  }
  if (bLen === 0) {
    for (let i = 0; i < aLen; i++) result.push([1, actual[i]]);
    return result;
  }

  let prefix = 0;
  while (prefix < aLen && prefix < bLen && actual[prefix] === expected[prefix]) {
    result.push([0, actual[prefix]]);
    prefix++;
  }
  const n0 = aLen - prefix;
  const m0 = bLen - prefix;
  if (n0 === 0) {
    for (let j = prefix; j < bLen; j++) result.push([-1, expected[j]]);
    return result;
  }
  if (m0 === 0) {
    for (let i = prefix; i < aLen; i++) result.push([1, actual[i]]);
    return result;
  }

  if (n0 * m0 > 65536) {
    const bSet = Object.create(null);
    for (let j = prefix; j < bLen; j++) bSet[expected[j]] = 1;
    let disjoint = true;
    for (let i = prefix; i < aLen; i++) {
      if (bSet[actual[i]] === 1) {
        disjoint = false;
        break;
      }
    }
    if (disjoint) {
      for (let i = prefix; i < aLen; i++) result.push([1, actual[i]]);
      for (let j = prefix; j < bLen; j++) result.push([-1, expected[j]]);
      return result;
    }
  }

  const maxTraceD = MathMin(n0 + m0, 2048);
  const offset = maxTraceD;
  const v = new NativeInt32Array(2 * maxTraceD + 1);
  const trace = [];
  let foundD = -1;

  outer: for (let d = 0; d <= maxTraceD; d++) {
    const snap = new NativeInt32Array(2 * d + 1);
    for (let k = -d; k <= d; k += 2) {
      let x;
      if (k === -d || (k !== d && v[offset + k - 1] < v[offset + k + 1])) {
        x = v[offset + k + 1];
      } else {
        x = v[offset + k - 1] + 1;
      }
      let y = x - k;
      while (x < n0 && y < m0 && actual[prefix + x] === expected[prefix + y]) {
        x++;
        y++;
      }
      v[offset + k] = x;
      snap[k + d] = x;
      if (x >= n0 && y >= m0) {
        trace.push(snap);
        foundD = d;
        break outer;
      }
    }
    trace.push(snap);
  }

  if (foundD >= 0) {
    const ops = [];
    let x = n0,
      y = m0;
    for (let d = foundD; d > 0; d--) {
      const prev = trace[d - 1];
      const k = x - y;
      let prevK;
      if (k === -d || (k !== d && prev[k - 1 + (d - 1)] < prev[k + 1 + (d - 1)])) {
        prevK = k + 1;
      } else {
        prevK = k - 1;
      }
      const prevX = prev[prevK + (d - 1)];
      const prevY = prevX - prevK;
      while (x > prevX && y > prevY) {
        ops.push([0, actual[prefix + x - 1]]);
        x--;
        y--;
      }
      if (x === prevX) {
        ops.push([-1, expected[prefix + y - 1]]);
        y--;
      } else {
        ops.push([1, actual[prefix + x - 1]]);
        x--;
      }
    }
    while (x > 0 && y > 0) {
      ops.push([0, actual[prefix + x - 1]]);
      x--;
      y--;
    }
    for (let i = ops.length - 1; i >= 0; i--) result.push(ops[i]);
    return result;
  }

  const halfMax = ((n0 + m0 + 1) >> 1) + 2;
  const vf = new NativeInt32Array(2 * halfMax + 1);
  const vb = new NativeInt32Array(2 * halfMax + 1);
  myersLinearSpace(actual, prefix, aLen, expected, prefix, bLen, result, vf, vb, halfMax);
  return result;
}

cjs_exports = {
  // This is in order of `node --print 'Object.keys(util)'`
  _errnoException,
  // _exceptionWithHostPort,
  _extend,
  callbackify,
  convertProcessSignalToExitCode,
  debug: debuglog,
  debuglog,
  deprecate,
  get format() {
    return require("internal/util/inspect").format;
  },
  set format(value) {
    Object.defineProperty(cjs_exports, "format", { value, writable: true, enumerable: true, configurable: true });
  },
  styleText,
  get formatWithOptions() {
    return require("internal/util/inspect").formatWithOptions;
  },
  set formatWithOptions(value) {
    Object.defineProperty(cjs_exports, "formatWithOptions", {
      value,
      writable: true,
      enumerable: true,
      configurable: true,
    });
  },
  // getCallSite,
  getCallSites,
  getSystemErrorMap,
  getSystemErrorName,
  getSystemErrorMessage,
  inherits,
  get inspect() {
    return require("internal/util/inspect").inspect;
  },
  set inspect(value) {
    Object.defineProperty(cjs_exports, "inspect", { value, writable: true, enumerable: true, configurable: true });
  },
  isDeepStrictEqual,
  promisify,
  setTraceSigInt,
  get stripVTControlCharacters() {
    return require("internal/util/inspect").stripVTControlCharacters;
  },
  set stripVTControlCharacters(value) {
    Object.defineProperty(cjs_exports, "stripVTControlCharacters", {
      value,
      writable: true,
      enumerable: true,
      configurable: true,
    });
  },
  toUSVString,
  // transferableAbortSignal,
  // transferableAbortController,
  aborted,
  types,
  parseEnv,
  parseArgs,
  TextDecoder,
  TextEncoder,
  MIMEType,
  MIMEParams,
  diff,

  // Deprecated in Node.js 22, removed in 23
  isArray: $isArray,
  isBoolean,
  isBuffer,
  isNull,
  isNullOrUndefined,
  isNumber,
  isString,
  isSymbol,
  isUndefined,
  isRegExp,
  isObject,
  isDate,
  isError,
  isFunction,
  isPrimitive,
  log,
};

export default cjs_exports;
