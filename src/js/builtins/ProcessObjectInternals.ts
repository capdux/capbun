/*
 * Copyright Joyent, Inc. and other Node contributors.
 * Copyright 2023 Codeblog Corp. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

const enum BunProcessStdinFdType {
  file = 0,
  pipe = 1,
  socket = 2,
}

export function getStdioWriteStream(
  process: typeof globalThis.process,
  fd: number,
  isTTY: boolean,
  fdType: BunProcessStdinFdType,
) {
  $assert(fd === 1 || fd === 2, `Expected fd to be 1 or 2, got ${fd}`);

  let stream;
  if (isTTY) {
    const tty = require("node:tty");
    stream = new tty.WriteStream(fd);
    // TODO: this is the wrong place for this property.
    // but the TTY is technically duplex
    // see test-fs-syncwritestream.js
    stream.readable = true;
    process.on("SIGWINCH", () => {
      stream._refreshSize();
    });
    stream._type = "tty";
  } else {
    const fs = require("node:fs");
    stream = new fs.WriteStream(null, { autoClose: false, fd, $fastPath: true });
    stream.readable = false;
    stream._type = "fs";
    if (fdType === BunProcessStdinFdType.file) {
      stream._writableState.autoDestroy = true;
    }

    // When stdout/stderr are piped or connected to a socket, they should have Symbol.asyncIterator
    // to match Node.js behavior where they become Duplex streams (Socket)
    // But when redirected to a file, they shouldn't have it
    if (fdType === BunProcessStdinFdType.pipe || fdType === BunProcessStdinFdType.socket) {
      stream[Symbol.asyncIterator] = function () {
        return (async function* () {
          // stdout/stderr don't produce readable data, so yield nothing
        })();
      };
    }
  }

  if (fd === 1 || fd === 2) {
    stream.destroySoon = stream.destroy;
    stream._destroy = function (err, cb) {
      cb(err);
      this._undestroy();

      if (!this._writableState.emitClose) {
        process.nextTick(() => {
          this.emit("close");
        });
      }
    };

    const kFastPath = require("internal/fs/streams").kWriteStreamFastPath;
    stream._final = function (cb) {
      try {
        const sink = this[kFastPath];
        if (sink && sink !== true) {
          const result = sink.flush();
          if ($isPromise(result)) {
            result.then(
              () => cb(null),
              err => cb(err),
            );
            return;
          }
        }
        cb(null);
      } catch (err) {
        cb(err);
      }
    };
  }

  stream._isStdio = true;
  stream.fd = fd;

  const underlyingSink = stream[require("internal/fs/streams").kWriteStreamFastPath];
  if (isTTY || fdType === BunProcessStdinFdType.pipe || fdType === BunProcessStdinFdType.socket) {
    let refed = true;
    stream._handle = {
      fd,
      ref() {
        refed = true;
        if (underlyingSink && typeof underlyingSink.ref === "function") {
          underlyingSink.ref();
        }
      },
      unref() {
        refed = false;
        if (underlyingSink && typeof underlyingSink.unref === "function") {
          underlyingSink.unref();
        }
      },
      hasRef() {
        return refed;
      },
    };
  }
  return [stream, underlyingSink];
}

export function getStdinStream(
  process: typeof globalThis.process,
  fd: number,
  isTTY: boolean,
  fdType: BunProcessStdinFdType,
) {
  $assert(fd === 0);
  const native = Bun.stdin.stream();
  const source = native.$bunNativePtr;

  var reader: ReadableStreamDefaultReader<Uint8Array> | undefined;

  var shouldDisown = false;
  let needsInternalReadRefresh = false;
  // if true, while the stream is own()ed it will not
  let forceUnref = false;

  function own() {
    $debug("ref();", reader ? "already has reader" : "getting reader");
    reader ??= native.getReader();
    source?.updateRef?.(forceUnref ? false : true);
    source?.setFlowing?.(true);

    shouldDisown = false;
    if (needsInternalReadRefresh) {
      needsInternalReadRefresh = false;
      internalRead(stream);
    }
  }

  function disown() {
    $debug("unref();");
    source?.setFlowing?.(false);

    if (reader) {
      try {
        reader.releaseLock();
        reader = undefined;
        $debug("released reader");
      } catch (e: any) {
        $debug("reader lock cannot be released, waiting");
        $assert(e.message === "There are still pending read requests, cannot release the lock");

        // Releasing the lock is not possible as there are active reads
        // we will instead pretend we are unref'd, and release the lock once the reads are finished.
        shouldDisown = true;
        source?.updateRef?.(false);
      }
    } else if (source) {
      source.updateRef(false);
    }
  }

  const ReadStream = isTTY ? require("node:tty").ReadStream : require("node:fs").ReadStream;
  const stream = new ReadStream(null, { fd, autoClose: false });
  stream._readableState.autoDestroy = true;

  const originalOn = stream.on;

  let stream_destroyed = false;
  let stream_endEmitted = false;
  stream.addListener = stream.on = function (event, listener) {
    // Streams don't generally required to present any data when only
    // `readable` events are present, i.e. `readableFlowing === false`
    //
    // However, Node.js has a this quirk whereby `process.stdin.read()`
    // blocks under TTY mode, thus looping `.read()` in this particular
    // case would not result in truncation.
    //
    // Therefore the following hack is only specific to `process.stdin`
    // and does not apply to the underlying Stream implementation.
    if (event === "readable") {
      own();
    }
    return originalOn.$call(this, event, listener);
  };

  stream.fd = fd;

  // tty.ReadStream is supposed to extend from net.Socket.
  // but we haven't made that work yet. Until then, we need to manually add some of net.Socket's methods
  if (isTTY || fdType !== BunProcessStdinFdType.file) {
    stream.ref = function () {
      forceUnref = false;
      own();
      return this;
    };

    stream.unref = function () {
      forceUnref = true;
      source?.updateRef?.(false);
      return this;
    };
  }

  const originalPause = stream.pause;
  stream.pause = function () {
    return originalPause.$call(this);
  };

  const originalResume = stream.resume;
  stream.resume = function () {
    own();
    return originalResume.$call(this);
  };

  async function internalRead(stream) {
    $debug("internalRead();");
    let value;
    try {
      $assert(reader);
      ({ value } = await reader.read());
    } catch (err) {
      if (err?.code === "ERR_STREAM_RELEASE_LOCK") {
        // The stream was unref()ed. It may be ref()ed again in the future,
        // or maybe it has already been ref()ed again and we just need to
        // restart the internalRead() function. triggerRead() will figure that out.
        triggerRead.$call(stream, undefined);
        return;
      }
      stream.destroy(err);
      return;
    }

    if (value) {
      process.nextTick(() => {
        let threw = true;
        try {
          stream.push(value);
          threw = false;
        } finally {
          if (shouldDisown) {
            disown();
          } else if (threw && !stream.isPaused() && !stream_destroyed && !stream_endEmitted) {
            stream.read(0);
          }
        }
      });
    } else {
      process.nextTick(() => {
        if (!stream_endEmitted) {
          stream_endEmitted = true;
          stream.push(null);
        }
        if (!stream_destroyed) {
          stream_destroyed = true;
          disown();
        }
      });
    }
  }

  function triggerRead(_size) {
    $debug("_read();", reader);

    if (
      !reader &&
      !forceUnref &&
      !shouldDisown &&
      !stream_endEmitted &&
      !stream_destroyed &&
      !(stream.isPaused() && !stream._readableState.readableListening)
    ) {
      own();
    }

    if (reader && !shouldDisown) {
      internalRead(this);
    } else {
      // The stream has not been ref()ed yet. If it is ever ref()ed,
      // run internalRead()
      needsInternalReadRefresh = true;
    }
  }
  stream._read = triggerRead;

  stream.on("resume", () => {
    if (stream.isPaused() || stream_endEmitted) return; // fake resume or already ended
    $debug('on("resume");');
    own();
    if (!stream_endEmitted) {
      stream._undestroy();
      stream_destroyed = false;
    }
  });

  stream._readableState.reading = false;

  stream.on("pause", () => {
    process.nextTick(() => {
      // Only disown if the stream is still paused (not resumed in the meantime)
      if (!stream.readableFlowing) {
        stream._readableState.reading = false;
        disown();
      }
    });
  });

  stream.on("close", () => {
    if (!stream_destroyed) {
      stream_destroyed = true;
      process.nextTick(() => {
        stream.destroy();
        disown();
      });
    }
  });

  return stream;
}
export function initializeNextTickQueue(
  process: typeof globalThis.process,
  nextTickQueue,
  drainMicrotasksFn,
  reportUncaughtExceptionFn,
  callNextTickCallbackFn,
) {
  var queue;
  var process;
  var nextTickQueue = nextTickQueue;
  var drainMicrotasks = drainMicrotasksFn;
  var reportUncaughtException = reportUncaughtExceptionFn;
  var callNextTickCallback = callNextTickCallbackFn;

  const { validateFunction } = require("internal/validators");

  var tickInitHooks;
  var newAsyncId;
  var draining = false;
  var setup;
  setup = () => {
    const fq = require("internal/fixed_queue");
    queue = new fq.FixedQueue();
    tickInitHooks = fq.tickInitHooks;
    newAsyncId = fq.newAsyncId;

    function processTicksAndRejections() {
      var tock;
      draining = true;
      try {
        do {
          while ((tock = queue.shift()) !== null) {
            var callback = tock.callback;
            var args = tock.args;
            var frame = tock.frame;
            var restore = $getInternalField($asyncContext, 0);
            $putInternalField($asyncContext, 0, frame);
            try {
              if (callNextTickCallback) {
                callNextTickCallback(callback, args);
              } else if (args === undefined) {
                callback();
              } else {
                switch (args.length) {
                  case 1:
                    callback(args[0]);
                    break;
                  case 2:
                    callback(args[0], args[1]);
                    break;
                  case 3:
                    callback(args[0], args[1], args[2]);
                    break;
                  case 4:
                    callback(args[0], args[1], args[2], args[3]);
                    break;
                  default:
                    callback.$apply(undefined, args);
                    break;
                }
              }
            } catch (e) {
              reportUncaughtException(e);
            } finally {
              $putInternalField($asyncContext, 0, restore);
            }
          }

          $putInternalField(nextTickQueue, 0, 0);
          drainMicrotasks();
        } while (!queue.isEmpty());
      } finally {
        draining = false;
        $putInternalField(nextTickQueue, 0, queue.isEmpty() ? 0 : 1);
      }
    }

    $putInternalField(nextTickQueue, 0, 0);
    $putInternalField(nextTickQueue, 1, queue);
    $putInternalField(nextTickQueue, 2, processTicksAndRejections);
    setup = undefined;
  };

  function nextTick(cb, ...args) {
    validateFunction(cb, "callback");
    if (setup) {
      setup();
    }
    if (process._exiting) return;

    const tock = {
      callback: cb,
      // We want to avoid materializing the args if there are none because it's
      // a waste of memory and Array.prototype.slice shows up in profiling.
      args: $argumentCount() > 1 ? args : undefined,
      frame: $getInternalField($asyncContext, 0),
    };
    if (tickInitHooks.length !== 0) {
      const asyncId = newAsyncId();
      const hooks = tickInitHooks.slice();
      for (let i = 0; i < hooks.length; i++) {
        hooks[i](asyncId, "TickObject", 0, tock);
      }
    }
    queue.push(tock);
    if (!draining) {
      $putInternalField(nextTickQueue, 0, 1);
    }
  }

  return nextTick;
}

type InternalEnvMap = Record<string, string>;
type EditWindowsEnvVarCb = (key: string, value: null | string) => void;

export function windowsEnv(
  internalEnv: InternalEnvMap,
  envMapList: Array<string>,
  editWindowsEnvVar: EditWindowsEnvVarCb,
) {
  // The use of String(key) here is intentional because Node.js as of v21.5.0 will throw
  // on symbol keys as it seems they assume the user uses string keys:
  //
  // it throws "Cannot convert a Symbol value to a string"

  (internalEnv as any)[Bun.inspect.custom] = () => {
    let o = {};
    for (let k of envMapList) {
      o[k] = internalEnv[k.toUpperCase()];
    }
    return o;
  };

  (internalEnv as any).toJSON = () => {
    return { ...internalEnv };
  };

  return new Proxy(internalEnv, {
    get(_, p) {
      return typeof p === "string" ? internalEnv[p.toUpperCase()] : undefined;
    },
    set(_, p, value) {
      const k = String(p).toUpperCase();
      $assert(typeof p === "string"); // proxy is only string and symbol. the symbol would have thrown by now
      value = String(value); // If toString() throws, we want to avoid it existing in the envMapList
      if (!(k in internalEnv) && !envMapList.includes(p)) {
        envMapList.push(p);
      }
      if (internalEnv[k] !== value) {
        editWindowsEnvVar(k, value);
        internalEnv[k] = value;
      }
      return true;
    },
    has(_, p) {
      return typeof p !== "symbol" ? String(p).toUpperCase() in internalEnv : false;
    },
    deleteProperty(_, p) {
      const k = String(p).toUpperCase();
      const i = envMapList.findIndex(x => x.toUpperCase() === k);
      if (i !== -1) {
        envMapList.splice(i, 1);
      }
      editWindowsEnvVar(k, null);
      return typeof p !== "symbol" ? delete internalEnv[k] : false;
    },
    defineProperty(_, p, attributes) {
      const k = String(p).toUpperCase();
      $assert(typeof p === "string"); // proxy is only string and symbol. the symbol would have thrown by now
      const isNew = !(k in internalEnv);
      const ok = $Object.$defineProperty(internalEnv, k, attributes);
      if (ok) {
        if (isNew && !envMapList.includes(p)) {
          envMapList.push(p);
        }
        editWindowsEnvVar(k, internalEnv[k]);
      }
      return ok;
    },
    getOwnPropertyDescriptor(target, p) {
      return typeof p === "string" ? Reflect.getOwnPropertyDescriptor(target, p.toUpperCase()) : undefined;
    },
    ownKeys() {
      // .slice() because paranoia that there is a way to call this without the engine cloning it for us
      return envMapList.slice();
    },
  });
}

export function getChannel() {
  const EventEmitter = require("node:events");
  const setRef = $newZigFunction("node_cluster_binding.zig", "setRef", 1);
  return new (class Control extends EventEmitter {
    constructor() {
      super();
    }

    ref() {
      setRef(true);
    }

    unref() {
      setRef(false);
    }
  })();
}

export function getFinalization(process: typeof globalThis.process) {
  const { validateObject } = require("internal/validators");
  const validateOpts = { allowArray: true, allowFunction: true };

  type Entry = { wr: WeakRef<object>; fn: any };
  const exitMap = new WeakMap<object, Entry>();
  const exitRefs = new Set<WeakRef<object>>();
  const beforeExitMap = new WeakMap<object, Entry>();
  const beforeExitRefs = new Set<WeakRef<object>>();

  let exitInstalled = false;
  let beforeExitInstalled = false;

  function onExit() {
    for (const wr of exitRefs) {
      const ref = wr.deref();
      if (ref === undefined) {
        exitRefs.delete(wr);
        continue;
      }
      const entry = exitMap.get(ref);
      if (entry !== undefined) {
        entry.fn(ref, "exit");
      }
    }
  }

  function onBeforeExit() {
    for (const wr of beforeExitRefs) {
      const ref = wr.deref();
      if (ref === undefined) {
        beforeExitRefs.delete(wr);
        continue;
      }
      const entry = beforeExitMap.get(ref);
      if (entry !== undefined) {
        entry.fn(ref, "beforeExit");
      }
    }
  }

  function register(ref: object, fn: unknown) {
    validateObject(ref, "ref", validateOpts);
    const existing = exitMap.get(ref);
    if (existing !== undefined) {
      existing.fn = fn;
    } else {
      const wr = new WeakRef(ref);
      exitMap.set(ref, { wr, fn });
      exitRefs.add(wr);
    }
    if (!exitInstalled) {
      exitInstalled = true;
      process.on("exit", onExit);
    }
  }

  function registerBeforeExit(ref: object, fn: unknown) {
    validateObject(ref, "ref", validateOpts);
    const existing = beforeExitMap.get(ref);
    if (existing !== undefined) {
      existing.fn = fn;
    } else {
      const wr = new WeakRef(ref);
      beforeExitMap.set(ref, { wr, fn });
      beforeExitRefs.add(wr);
    }
    if (!beforeExitInstalled) {
      beforeExitInstalled = true;
      process.on("beforeExit", onBeforeExit);
    }
  }

  function unregister(ref: object) {
    validateObject(ref, "ref", validateOpts);
    const exitEntry = exitMap.get(ref);
    if (exitEntry !== undefined) {
      exitMap.delete(ref);
      exitRefs.delete(exitEntry.wr);
      if (exitRefs.size === 0 && exitInstalled) {
        exitInstalled = false;
        process.removeListener("exit", onExit);
      }
    }
    const beforeExitEntry = beforeExitMap.get(ref);
    if (beforeExitEntry !== undefined) {
      beforeExitMap.delete(ref);
      beforeExitRefs.delete(beforeExitEntry.wr);
      if (beforeExitRefs.size === 0 && beforeExitInstalled) {
        beforeExitInstalled = false;
        process.removeListener("beforeExit", onBeforeExit);
      }
    }
  }

  return {
    register,
    registerBeforeExit,
    unregister,
  };
}

export function loadEnvFile(path?: string | Buffer | URL) {
  if (path === undefined) {
    path = ".env";
  } else if (typeof path === "number") {
    throw $ERR_INVALID_ARG_TYPE("path", ["string", "Buffer", "URL"], path);
  }
  const fs = require("node:fs");
  const parseEnv = $newZigFunction("node_util_binding.zig", "parseEnv", 1);
  const content = fs.readFileSync(path, "utf8");
  const parsed = parseEnv(content);
  const env = globalThis.process.env;
  for (const key of Object.keys(parsed)) {
    if (env[key] === undefined) {
      env[key] = parsed[key];
    }
  }
}

export function createAllowedNodeEnvironmentFlags() {
  const leadingDashes = /^--?/;
  const underscores = /_/g;

  const setAdd = Set.prototype.add;
  const setHas = Set.prototype.has;

  class NodeEnvironmentFlagsSet extends Set<string> {
    constructor(array: string[]) {
      super();
      for (let i = 0; i < array.length; i++) {
        setAdd.$call(this, array[i]);
      }
    }

    add(_value: string) {
      return this;
    }

    delete(_value: string) {
      return false;
    }

    clear() {}

    has(key: unknown): boolean {
      if (typeof key === "string") {
        const eq = key.indexOf("=");
        let normalized = eq !== -1 ? key.slice(0, eq) : key;
        normalized = normalized.replace(leadingDashes, "").replace(underscores, "-");
        if (normalized.startsWith("-")) {
          return false;
        }
        return setHas.$call(this, "--" + normalized) || setHas.$call(this, "-" + normalized);
      }
      return false;
    }
  }

  const flags = new NodeEnvironmentFlagsSet([
    "--abort-on-uncaught-exception",
    "--allow-addons",
    "--allow-child-process",
    "--allow-fs-read",
    "--allow-fs-write",
    "--allow-inspector",
    "--allow-wasi",
    "--allow-worker",
    "--async-context-frame",
    "--conditions",
    "-C",
    "--cpu-prof",
    "--cpu-prof-dir",
    "--cpu-prof-interval",
    "--cpu-prof-name",
    "--diagnostic-dir",
    "--disable-proto",
    "--disable-warning",
    "--disallow-code-generation-from-strings",
    "--dns-result-order",
    "--enable-fips",
    "--enable-source-maps",
    "--env-file",
    "--env-file-if-exists",
    "--es-module-specifier-resolution",
    "--experimental-addon-modules",
    "--experimental-async-context-frame",
    "--experimental-default-type",
    "--experimental-detect-module",
    "--experimental-eventsource",
    "--experimental-import-meta-resolve",
    "--experimental-loader",
    "--experimental-network-inspection",
    "--experimental-permission",
    "--experimental-policy",
    "--experimental-require-module",
    "--experimental-sea-config",
    "--experimental-shadow-realm",
    "--experimental-specifier-resolution",
    "--experimental-sqlite",
    "--experimental-strip-types",
    "--experimental-test-coverage",
    "--experimental-test-isolation",
    "--experimental-test-module-mocks",
    "--experimental-transform-types",
    "--experimental-vm-modules",
    "--experimental-wasi-unstable-preview1",
    "--experimental-wasm-modules",
    "--experimental-websocket",
    "--expose-gc",
    "--force-fips",
    "--frozen-intrinsics",
    "--heap-prof",
    "--heap-prof-dir",
    "--heap-prof-interval",
    "--heap-prof-name",
    "--heapsnapshot-near-heap-limit",
    "--heapsnapshot-signal",
    "--http-parser",
    "--huge-max-old-space-size",
    "--icu-data-dir",
    "--import",
    "--input-type",
    "--insecure-http-parser",
    "--inspect",
    "--inspect-brk",
    "--inspect-port",
    "--inspect-publish-uid",
    "--inspect-wait",
    "--interpreted-frames-native-stack",
    "--jitless",
    "--loader",
    "--localstorage-file",
    "--max-http-header-size",
    "--max-old-space-size",
    "--max-semi-space-size",
    "--network-family-autoselection-attempt-timeout",
    "--no-addons",
    "--no-async-context-frame",
    "--no-deprecation",
    "--no-experimental-detect-module",
    "--no-experimental-fetch",
    "--no-experimental-global-customevent",
    "--no-experimental-global-navigator",
    "--no-experimental-global-webcrypto",
    "--no-experimental-repl-await",
    "--no-experimental-require-module",
    "--no-experimental-sqlite",
    "--no-experimental-strip-types",
    "--no-experimental-websocket",
    "--no-expose-gc",
    "--no-force-async-hooks-checks",
    "--no-global-search-paths",
    "--no-network-family-autoselection",
    "--no-warnings",
    "--node-memory-debug",
    "--openssl-config",
    "--openssl-legacy-provider",
    "--openssl-shared-config",
    "--pending-deprecation",
    "--perf-basic-prof",
    "--perf-basic-prof-only-functions",
    "--perf-prof",
    "--perf-prof-unwinding-info",
    "--permission",
    "--preserve-symlinks",
    "--preserve-symlinks-main",
    "--prof-process",
    "--redirect-warnings",
    "--report-compact",
    "--report-directory",
    "--report-filename",
    "--report-on-fatalerror",
    "--report-on-signal",
    "--report-signal",
    "--report-uncaught-exception",
    "--require",
    "-r",
    "--secure-heap",
    "--secure-heap-min",
    "--stack-trace-limit",
    "--test",
    "--test-concurrency",
    "--test-coverage-branches",
    "--test-coverage-exclude",
    "--test-coverage-functions",
    "--test-coverage-include",
    "--test-coverage-lines",
    "--test-force-exit",
    "--test-name-pattern",
    "--test-only",
    "--test-reporter",
    "--test-reporter-destination",
    "--test-rerun-failures",
    "--test-shard",
    "--test-skip-pattern",
    "--test-timeout",
    "--test-update-snapshots",
    "--throw-deprecation",
    "--title",
    "--tls-cipher-list",
    "--tls-max-v1.2",
    "--tls-max-v1.3",
    "--tls-min-v1.0",
    "--tls-min-v1.1",
    "--tls-min-v1.2",
    "--tls-min-v1.3",
    "--trace-deprecation",
    "--trace-exit",
    "--trace-sigint",
    "--trace-sync-io",
    "--trace-tls",
    "--trace-uncaught",
    "--trace-warnings",
    "--track-heap-objects",
    "--unhandled-rejections",
    "--use-bundled-ca",
    "--use-openssl-ca",
    "--v8-pool-size",
    "--watch",
    "--watch-path",
    "--watch-preserve-output",
    "--zero-fill-buffers",
  ]);

  Object.freeze(flags);
  Object.freeze(NodeEnvironmentFlagsSet.prototype);
  Object.freeze(NodeEnvironmentFlagsSet);
  return flags;
}
