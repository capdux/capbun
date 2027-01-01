const { SafeArrayIterator } = require("internal/primordials");

const ObjectFreeze = Object.freeze;

class NotImplementedError extends Error {
  code: string;
  constructor(feature: string, issue?: number, extra?: string) {
    super(
      feature +
        " is not yet implemented in Bun." +
        (issue ? " Track the status & thumbs up the issue: https://github.com/oven-sh/bun/issues/" + issue : "") +
        (extra ? ". " + extra : ""),
    );
    this.name = "NotImplementedError";
    this.code = "ERR_NOT_IMPLEMENTED";

    // in the definition so that it isn't bundled unless used
    hideFromStack(NotImplementedError);
  }
  get ["constructor"]() {
    return Error;
  }
}

function throwNotImplemented(feature: string, issue?: number, extra?: string): never {
  // in the definition so that it isn't bundled unless used
  hideFromStack(throwNotImplemented);

  throw new NotImplementedError(feature, issue, extra);
}

function hideFromStack(...fns: Function[]) {
  for (const fn of fns) {
    Object.defineProperty(fn, "name", {
      value: "::bunternal::",
    });
  }
}

let warned: Set<string>;
function warnNotImplementedOnce(feature: string, issue?: number) {
  if (!warned) {
    warned = new Set();
  }

  if (warned.has(feature)) {
    return;
  }
  warned.add(feature);
  console.warn(new NotImplementedError(feature, issue));
}

let util: typeof import("node:util");
class ExceptionWithHostPort extends Error {
  errno: number;
  syscall: string;
  port?: number;
  address: string;

  constructor(err: number, syscall: string, address: string, port?: number) {
    // TODO(joyeecheung): We have to use the type-checked
    // getSystemErrorName(err) to guard against invalid arguments from users.
    // This can be replaced with [ code ] = errmap.get(err) when this method
    // is no longer exposed to user land.
    util ??= require("node:util");
    const code = util.getSystemErrorName(err);
    let details = "";
    if (port && port > 0) {
      details = ` ${address}:${port}`;
    } else if (address) {
      details = ` ${address}`;
    }

    super(`${syscall} ${code}${details}`);

    this.errno = err;
    this.code = code;
    this.syscall = syscall;
    this.address = address;
    if (port) {
      this.port = port;
    }
  }
  get ["constructor"]() {
    return Error;
  }
}

class NodeAggregateError extends AggregateError {
  constructor(errors, message) {
    super(new SafeArrayIterator(errors), message);
    this.code = errors[0]?.code;
  }
  get ["constructor"]() {
    return AggregateError;
  }
}

class ConnResetException extends Error {
  constructor(msg) {
    super(msg);
    this.code = "ECONNRESET";
  }
  get ["constructor"]() {
    return Error;
  }
}

class ErrnoException extends Error {
  errno: number;
  syscall: string;

  constructor(err, syscall, original) {
    util ??= require("node:util");
    const code = util.getSystemErrorName(err);
    const message = original ? `${syscall} ${code} ${original}` : `${syscall} ${code}`;

    super(message);

    this.errno = err;
    this.code = code;
    this.syscall = syscall;
  }
  get ["constructor"]() {
    return Error;
  }
}

function once(callback, { preserveReturnValue = false } = kEmptyObject) {
  let called = false;
  let returnValue;
  return function (...args) {
    if (called) return returnValue;
    called = true;
    const fn = callback;
    callback = undefined;
    const result = fn.$apply(this, args);
    returnValue = preserveReturnValue ? result : undefined;
    return result;
  };
}

const kEmptyObject = ObjectFreeze(Object.create(null));

function getLazy<T>(initializer: () => T) {
  let value: T;
  let initialized = false;
  return function () {
    if (initialized) return value;
    value = initializer();
    initialized = true;
    return value;
  };
}

// ─── Node-style performance-entry observation ────────────────────────────────
const observerCounts = new Map<string, number>();
const kObservers = new Set<{ bufferEntry(entry: PerformanceNodeEntry): void }>();

/** Entry types routed through this JS-side registry instead of the native observer. */
const kNodeEntryTypes = new Set(["net", "dns", "http", "http2", "function", "quic"]);

function hasObserver(type: string) {
  return (observerCounts.get(type) ?? 0) > 0;
}

function enqueueNodeEntry(entry: PerformanceNodeEntry) {
  for (const observer of kObservers) {
    observer.bufferEntry(entry);
  }
}

class PerformanceNodeEntry {
  name: string;
  entryType: string;
  startTime: number;
  duration: number;
  detail: unknown;

  constructor(name: string, entryType: string, startTime: number, duration: number, detail: unknown) {
    this.name = name;
    this.entryType = entryType;
    this.startTime = startTime;
    this.duration = duration;
    this.detail = detail;
  }

  toJSON() {
    return {
      name: this.name,
      entryType: this.entryType,
      startTime: this.startTime,
      duration: this.duration,
      detail: this.detail,
    };
  }
}

interface PerformanceContext {
  type: string;
  name: string;
  detail?: object;
  startTime?: number;
}

function startPerf(target: object, key: symbol, context: PerformanceContext) {
  context.startTime = performance.now();
  target[key] = context;
}

function stopPerf(target: object, key: symbol, context?: { detail?: object }) {
  const ctx: (PerformanceContext & { startTime: number }) | undefined = target[key];
  if (!ctx) {
    return;
  }
  target[key] = undefined;
  const startTime = ctx.startTime;
  const detail =
    ctx.detail !== undefined || context?.detail !== undefined ? { ...ctx.detail, ...context?.detail } : undefined;
  enqueueNodeEntry(new PerformanceNodeEntry(ctx.name, ctx.type, startTime, performance.now() - startTime, detail));
}

//

const nodeModulesRE = /[\\/]node_modules[\\/]/;
const ErrorCaptureStackTrace = Error.captureStackTrace;
function returnStackFrames(_err: unknown, frames: unknown[]) {
  return frames;
}
function isInsideNodeModules(frameLimit: number): boolean {
  let prevLimit: unknown, prevPrepare: unknown;
  let frames: { getFileName(): string | null }[] | undefined;
  try {
    prevLimit = Error.stackTraceLimit;
    prevPrepare = Error.prepareStackTrace;
    Error.stackTraceLimit = frameLimit;
    Error.prepareStackTrace = returnStackFrames;
    const target: { stack?: unknown } = {};
    ErrorCaptureStackTrace(target, isInsideNodeModules);
    frames = target.stack as typeof frames;
  } catch {
  } finally {
    try {
      Error.stackTraceLimit = prevLimit as typeof Error.stackTraceLimit;
      Error.prepareStackTrace = prevPrepare as typeof Error.prepareStackTrace;
    } catch {}
  }
  if (!$isJSArray(frames)) return false;
  try {
    for (const frame of frames) {
      const filename = frame.getFileName();
      if (!filename || filename.startsWith("node:") || filename.startsWith("internal:") || filename === "native") {
        continue;
      }
      return nodeModulesRE.test(filename);
    }
  } catch {}
  return false;
}

// `options` with some members replaced. A spread would drop its inherited and non-enumerable members.
function withMembers<T extends object, M extends object>(options: T, members: M): Omit<T, keyof M> & M {
  const result = { __proto__: options, ...members };
  for (let object = options; object && object !== $Object.prototype; object = $Object.$getPrototypeOf(object)) {
    const keys = $Object.$getOwnPropertyNames(object);
    for (let i = 0; i < keys.length; i++) {
      const key = keys[i];
      if ($Object.$getOwnPropertyDescriptor(result, key)) continue;
      const descriptor = $Object.$getOwnPropertyDescriptor(object, key);
      if (descriptor && $getByIdDirect(descriptor, "get")) {
        $Object.$defineProperty(result, key, { __proto__: null, get: () => options[key] } as PropertyDescriptor);
      }
    }
  }
  return result as unknown as Omit<T, keyof M> & M;
}

const isFrameOfStoppedModuleGraph: (frame: unknown) => boolean = $newCppFunction(
  "ModuleGraph.cpp",
  "jsFunctionIsFrameOfStoppedModuleGraph",
  1,
);
function isStoppedModuleGraphRunning() {
  return isFrameOfStoppedModuleGraph($getInternalField($asyncContext, 0));
}

export default {
  isFrameOfStoppedModuleGraph,
  isStoppedModuleGraphRunning,
  withMembers,
  NotImplementedError,
  throwNotImplemented,
  hideFromStack,
  warnNotImplementedOnce,
  ExceptionWithHostPort,
  NodeAggregateError,
  ConnResetException,
  ErrnoException,
  once,
  getLazy,

  hasObserver,
  startPerf,
  stopPerf,
  enqueueNodeEntry,
  kNodeEntryTypes,
  PerformanceNodeEntry,

  kHandle: Symbol("kHandle"),
  kAutoDestroyed: Symbol("kAutoDestroyed"),
  autoDestroyedStreams: new WeakSet(),
  kResistStopPropagation: Symbol.for("nodejs.internal.kResistStopPropagation"),
  kWeakHandler: Symbol("kWeak"),
  kGetNativeReadableProto: Symbol("kGetNativeReadableProto"),
  kEmptyObject,
  isInsideNodeModules,
};
