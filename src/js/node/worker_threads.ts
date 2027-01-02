// import type { Readable, Writable } from "node:stream";
// import type { WorkerOptions } from "node:worker_threads";
declare const self: typeof globalThis;
type WebWorker = InstanceType<typeof globalThis.Worker>;

const EventEmitter = require("node:events");
const Readable = require("internal/streams/readable");
const { throwNotImplemented, warnNotImplementedOnce } = require("internal/shared");

type WebWorkerConstructor = new (
  ...args: [...ConstructorParameters<typeof globalThis.Worker>, nodeWorker: Worker]
) => InstanceType<typeof globalThis.Worker>;
const SHARE_ENV = Symbol.for("nodejs.worker_threads.SHARE_ENV");

const isMainThread = Bun.isMainThread;
const {
  0: _workerData,
  1: _threadId,
  2: _receiveMessageOnPort,
  3: environmentData,
  4: _MessagePort,
  5: MessageChannel,
  6: BroadcastChannel,
  7: WebWorker,
  8: markAsUntransferable,
  9: isMarkedAsUntransferable,
  10: markAsUncloneable,
  11: _setStdioPorts,
} = $cpp("Worker.cpp", "createNodeWorkerThreadsBinding") as [
  unknown,
  number,
  (port: unknown) => unknown,
  Map<unknown, unknown>,
  typeof globalThis.MessagePort,
  typeof globalThis.MessageChannel,
  typeof globalThis.BroadcastChannel,
  WebWorkerConstructor,
  (object: object) => void,
  (object: unknown) => boolean,
  (object: object) => void,
  (ports: object, factory: (process: typeof globalThis.process, fd: number, ports: any) => any) => void,
];

type NodeWorkerOptions = import("node:worker_threads").WorkerOptions;

// Used to ensure that Blobs created to hold the source code for `eval: true` Workers get cleaned up
// after their Worker exits
let urlRevokeRegistry: FinalizationRegistry<string> | undefined = undefined;

function injectFakeEmitter(Class) {
  function messageEventHandler(event: MessageEvent) {
    return event.data;
  }

  function errorEventHandler(event: ErrorEvent) {
    return event.error;
  }

  const wrappedListener = Symbol("wrappedListener");

  function wrapped(run, listener) {
    const callback = function (event) {
      return listener(run(event));
    };
    listener[wrappedListener] = callback;
    return callback;
  }

  function functionForEventType(event, listener) {
    switch (event) {
      case "error":
      case "messageerror": {
        return wrapped(errorEventHandler, listener);
      }

      default: {
        return wrapped(messageEventHandler, listener);
      }
    }
  }

  Class.prototype.on = function (event, listener) {
    this.addEventListener(event, functionForEventType(event, listener));

    return this;
  };

  Class.prototype.off = function (event, listener) {
    if (listener) {
      this.removeEventListener(event, listener[wrappedListener] || listener);
    } else {
      this.removeEventListener(event);
    }

    return this;
  };

  Class.prototype.once = function (event, listener) {
    this.addEventListener(event, functionForEventType(event, listener), { once: true });

    return this;
  };

  function EventClass(eventName) {
    if (eventName === "error" || eventName === "messageerror") {
      return ErrorEvent;
    }

    return MessageEvent;
  }

  Class.prototype.emit = function (event, ...args) {
    this.dispatchEvent(new (EventClass(event))(event, ...args));

    return this;
  };

  Class.prototype.prependListener = Class.prototype.on;
  Class.prototype.prependOnceListener = Class.prototype.once;
}

// _MessagePort is captured from Worker.cpp binding above to avoid globalThis tampering (issue #40268)
injectFakeEmitter(_MessagePort);

const MessagePort = _MessagePort;

let resourceLimits = {};

const BUN_WORKER_STDIO_KEY = "@@bunWorkerThreadsStdio";
const { kFlushSync, makePortReadable, makePortWritable, makeEndedReadable } = require("internal/worker/stdio");

let _workerStdioPorts: any = null;
let _workerStdioFactory: ((process: typeof globalThis.process, fd: number, ports: any) => any) | null = null;

function getNodeWorkerStdioStream(process: typeof globalThis.process, fd: number, ports: any) {
  if (fd === 0) {
    return ports.stdin ? makePortReadable(ports.stdin, true) : makeEndedReadable();
  }
  const stream = makePortWritable(fd === 1 ? ports.stdout : ports.stderr);
  process.on("exit", stream[kFlushSync]);
  return stream;
}

function setupWorkerStdio(stdio: any) {
  _workerStdioPorts = stdio;
  _workerStdioFactory = getNodeWorkerStdioStream;
  _setStdioPorts(stdio, getNodeWorkerStdioStream);
  const stdoutStream = process.stdout;
  const stderrStream = process.stderr;
  void process.stdin;
  const { Console } = require("node:console");
  (globalThis as { console: unknown }).console = new Console(stdoutStream, stderrStream);
}

let workerData = _workerData;
if (!isMainThread && workerData && typeof workerData === "object" && BUN_WORKER_STDIO_KEY in workerData) {
  const stdioPorts = (workerData as any)[BUN_WORKER_STDIO_KEY];
  workerData = (workerData as any).data;
  if (stdioPorts) setupWorkerStdio(stdioPorts);
}
let threadId = _threadId;
function receiveMessageOnPort(port: MessagePort) {
  return _receiveMessageOnPort(port);
}

// TODO: parent port emulation is not complete
function fakeParentPort() {
  const fake = Object.create(MessagePort.prototype);
  Object.defineProperty(fake, "onmessage", {
    get() {
      return self.onmessage;
    },
    set(value) {
      self.onmessage = value;
    },
  });

  Object.defineProperty(fake, "onmessageerror", {
    get() {
      return self.onmessageerror;
    },
    set(value) {
      self.onmessageerror = value;
    },
  });

  const postMessage = $newCppFunction("ZigGlobalObject.cpp", "jsFunctionPostMessage", 1);
  Object.defineProperty(fake, "postMessage", {
    value(...args: [any, any]) {
      return postMessage.$apply(null, args);
    },
  });

  Object.defineProperty(fake, "close", {
    value() {},
  });

  Object.defineProperty(fake, "start", {
    value() {},
  });

  Object.defineProperty(fake, "unref", {
    value() {},
  });

  Object.defineProperty(fake, "ref", {
    value() {},
  });

  Object.defineProperty(fake, "hasRef", {
    value() {
      return false;
    },
  });

  Object.defineProperty(fake, "setEncoding", {
    value() {},
  });

  Object.defineProperty(fake, "addEventListener", {
    value: self.addEventListener.bind(self),
  });

  Object.defineProperty(fake, "removeEventListener", {
    value: self.removeEventListener.bind(self),
  });

  Object.defineProperty(fake, "removeListener", {
    value: self.removeEventListener.bind(self),
    enumerable: false,
  });

  Object.defineProperty(fake, "addListener", {
    value: self.addEventListener.bind(self),
    enumerable: false,
  });

  return fake;
}
let parentPort: MessagePort | null = isMainThread ? null : fakeParentPort();

function getEnvironmentData(key: unknown): unknown {
  return environmentData.get(key);
}

function setEnvironmentData(key: unknown, value: unknown): void {
  if (value === undefined) {
    environmentData.delete(key);
  } else {
    environmentData.set(key, value);
  }
}

function moveMessagePortToContext() {
  throwNotImplemented("worker_threads.moveMessagePortToContext");
}

class Worker extends EventEmitter {
  #worker: WebWorker;
  #performance;
  #exited = false;
  #stdinPort: MessagePort | undefined;
  #stdoutPort: MessagePort | undefined;
  #stderrPort: MessagePort | undefined;
  #stdin: any;
  #stdout: any;
  #stderr: any;

  // this is used by terminate();
  // either is the exit code if exited, a promise resolving to the exit code, or undefined if we haven't sent .terminate() yet
  #onExitPromise: Promise<number> | number | undefined = undefined;
  #resolveOnExit: ((code: number) => void) | undefined = undefined;
  #urlToRevoke = "";

  constructor(filename: string, options: NodeWorkerOptions = {}) {
    super();
    options ??= {};

    const builtinsGeneratorHatesEval = "ev" + "a" + "l"[0];
    if (options && options[builtinsGeneratorHatesEval]) {
      // TODO: consider doing this step in native code and letting the Blob be cleaned up by the
      // C++ Worker object's destructor
      const blob = new Blob([filename], { type: "" });
      this.#urlToRevoke = filename = URL.createObjectURL(blob);
    } else {
      if (!(filename instanceof URL) && typeof filename === "string") {
        const isValid =
          filename.startsWith("file:") ||
          filename.startsWith("/") ||
          filename.startsWith("./") ||
          filename.startsWith("../") ||
          (process.platform === "win32" &&
            (/^[a-zA-Z]:[\\/]/.test(filename) ||
              filename.startsWith("\\\\") ||
              filename.startsWith(".\\") ||
              filename.startsWith("..\\")));
        if (!isValid) {
          throw $ERR_WORKER_PATH(
            `The worker script or module filename must be an absolute path or a relative path starting with './' or '../'. Received ${JSON.stringify(filename)}`,
          );
        }
      }
      if (options && builtinsGeneratorHatesEval in options) {
        // if options.eval = false, allow the constructor below to fail, if
        // we convert the code to a blob, it will succeed.
        this.#urlToRevoke = filename;
      }
    }
    try {
      const stdioForWorker: any = {};
      const stdioTransfer: MessagePort[] = [];
      if (options.stdin) {
        const channel = new MessageChannel();
        this.#stdinPort = channel.port1;
        stdioForWorker.stdin = channel.port2;
        stdioTransfer.push(channel.port2);
      }
      const stdoutAutoPipe = !options.stdout;
      const stderrAutoPipe = !options.stderr;
      {
        const channel = new MessageChannel();
        this.#stdoutPort = channel.port1;
        stdioForWorker.stdout = channel.port2;
        stdioTransfer.push(channel.port2);
      }
      {
        const channel = new MessageChannel();
        this.#stderrPort = channel.port1;
        stdioForWorker.stderr = channel.port2;
        stdioTransfer.push(channel.port2);
      }
      const workerOptions: NodeWorkerOptions = {
        ...options,
        workerData: {
          [BUN_WORKER_STDIO_KEY]: stdioForWorker,
          data: options.workerData,
        },
        transferList: options.transferList ? [...options.transferList, ...stdioTransfer] : stdioTransfer,
      };
      this.#worker = new WebWorker(filename, workerOptions as Bun.WorkerOptions, this);
      this.#stdout = makePortReadable(this.#stdoutPort, !stdoutAutoPipe, _receiveMessageOnPort);
      this.#stderr = makePortReadable(this.#stderrPort, !stderrAutoPipe, _receiveMessageOnPort);
      if (stdoutAutoPipe) this.#stdout.on("data", chunk => process.stdout.write(chunk));
      if (stderrAutoPipe) this.#stderr.on("data", chunk => process.stderr.write(chunk));
    } catch (e) {
      if (this.#urlToRevoke) {
        URL.revokeObjectURL(this.#urlToRevoke);
      }
      throw e;
    }
    const asyncContext = $getInternalField($asyncContext, 0);
    const wrapEventListener = (fn: (event: any) => void) => {
      if (asyncContext === undefined) {
        return fn.bind(this);
      }
      return (event: any) => {
        const prev = $getInternalField($asyncContext, 0);
        $putInternalField($asyncContext, 0, asyncContext);
        try {
          fn.$call(this, event);
        } finally {
          $putInternalField($asyncContext, 0, prev);
        }
      };
    };
    this.#worker.addEventListener("close", wrapEventListener(this.#onClose), { once: true });
    this.#worker.addEventListener("error", wrapEventListener(this.#onError));
    this.#worker.addEventListener("message", wrapEventListener(this.#onMessage));
    this.#worker.addEventListener("messageerror", wrapEventListener(this.#onMessageError));
    this.#worker.addEventListener("open", wrapEventListener(this.#onOpen), { once: true });

    if (this.#urlToRevoke) {
      if (!urlRevokeRegistry) {
        urlRevokeRegistry = new FinalizationRegistry<string>(url => {
          URL.revokeObjectURL(url);
        });
      }
      urlRevokeRegistry.register(this.#worker, this.#urlToRevoke);
    }
  }

  get threadId() {
    return this.#worker.threadId;
  }

  ref() {
    this.#worker.ref();
  }

  unref() {
    this.#worker.unref();
  }

  get stdin() {
    if (this.#stdinPort === undefined) return null;
    if (this.#stdin === undefined) {
      this.#stdin = makePortWritable(this.#stdinPort);
      if (this.#exited) this.#stdin.destroy();
    }
    return this.#stdin;
  }

  get stdout() {
    return this.#stdout ?? null;
  }

  get stderr() {
    return this.#stderr ?? null;
  }

  get performance() {
    return (this.#performance ??= {
      eventLoopUtilization() {
        warnNotImplementedOnce("worker_threads.Worker.performance");
        return {
          idle: 0,
          active: 0,
          utilization: 0,
        };
      },
    });
  }

  terminate(callback: unknown) {
    const onExitPromise = this.#onExitPromise;
    if (typeof callback === "function") {
      process.emitWarning(
        "Passing a callback to worker.terminate() is deprecated. It returns a Promise instead.",
        "DeprecationWarning",
        "DEP0132",
      );
      if (typeof onExitPromise !== "number") {
        this.once("exit", (exitCode: number) => callback(null, exitCode));
      }
    }

    if (onExitPromise !== undefined) {
      return $isPromise(onExitPromise) ? onExitPromise : Promise.$resolve(undefined);
    }

    const { resolve, promise } = Promise.withResolvers<number>();
    this.#resolveOnExit = resolve;
    this.#worker.ref();
    this.#worker.terminate();

    return (this.#onExitPromise = promise);
  }

  postMessage(...args: [any, any]) {
    return this.#worker.postMessage.$apply(this.#worker, args);
  }

  getHeapSnapshot(options: unknown) {
    const stringPromise = this.#worker.getHeapSnapshot(options);
    return stringPromise.then(s => new HeapSnapshotStream(s));
  }

  #onClose(e) {
    this.#exited = true;
    try {
      if (this.#stdout) {
        this.#stdout.endFromOwner!();
      }
      if (this.#stderr) {
        this.#stderr.endFromOwner!();
      }
    } finally {
      this.#stdoutPort?.close();
      this.#stderrPort?.close();
      if (this.#stdin) {
        this.#stdin.destroy();
      }
      this.#stdinPort?.close();
      try {
        this.#onExitPromise = e.code;
        this.emit("exit", e.code);
      } finally {
        const resolve = this.#resolveOnExit;
        this.#resolveOnExit = undefined;
        resolve?.(e.code);
      }
    }
  }

  #onError(event: ErrorEvent) {
    let error = event?.error;
    // if the thrown value serialized successfully, the message will be empty
    // if not the message is the actual error
    if (event.message !== "") {
      error = new Error(event.message, { cause: event });
      const stack = event?.stack;
      if (stack) {
        error.stack = stack;
      }
    }
    this.emit("error", error);
  }

  #onMessage(event: MessageEvent) {
    // TODO: is this right?
    this.emit("message", event.data);
  }

  #onMessageError(event: MessageEvent) {
    // TODO: is this right?
    this.emit("messageerror", (event as any).error ?? event.data ?? event);
  }

  #onOpen() {
    this.emit("online");
  }

  async [Symbol.asyncDispose]() {
    await this.terminate();
  }
}

class HeapSnapshotStream extends Readable {
  #json: string | undefined;

  constructor(json: string) {
    super();
    this.#json = json;
  }

  _read() {
    if (this.#json !== undefined) {
      this.push(this.#json);
      this.push(null);
      this.#json = undefined;
    }
  }
}

export default {
  Worker,
  workerData,
  parentPort,
  resourceLimits,
  isMainThread,
  MessageChannel,
  BroadcastChannel,
  MessagePort,
  getEnvironmentData,
  setEnvironmentData,
  getHeapSnapshot() {
    return {};
  },
  markAsUntransferable,
  isMarkedAsUntransferable,
  markAsUncloneable,
  moveMessagePortToContext,
  receiveMessageOnPort,
  SHARE_ENV,
  threadId,
};
