// Hardcoded module "node:fs/promises"
const types = require("node:util/types");
const EventEmitter = require("node:events");
const fs = $zig("node_fs_binding.zig", "createBinding") as $ZigGeneratedClasses.NodeJSFS;
const { glob } = require("internal/fs/glob");
const { validateInteger, validateAbortSignal } = require("internal/validators");

const constants = $processBindingConstants.fs;

var PromisePrototypeFinally = $Promise.prototype.finally; //TODO
var SymbolAsyncDispose = Symbol.asyncDispose;
var ObjectFreeze = Object.freeze;

const kFd = Symbol("kFd");
const kRefs = Symbol("kRefs");
const kClosePromise = Symbol("kClosePromise");
const kCloseResolve = Symbol("kCloseResolve");
const kCloseReject = Symbol("kCloseReject");
const kRef = Symbol("kRef");
const kUnref = Symbol("kUnref");
const kTransfer = Symbol("kTransfer");
const kTransferList = Symbol("kTransferList");
const kDeserialize = Symbol("kDeserialize");
const kEmptyObject = ObjectFreeze(Object.create(null));
const kFlag = Symbol("kFlag");
const kFinalizer = Symbol("kFinalizer");

const fileHandleRegistry = new FinalizationRegistry<{ fd: number }>(held => {
  if (held.fd !== -1) {
    const fd = held.fd;
    held.fd = -1;
    try {
      fs.closeSync(fd);
    } catch {}
    const err = $ERR_INVALID_STATE(`A FileHandle was garbage collected without being closed. File descriptor: ${fd}`);
    setTimeout(() => {
      throw err;
    }, 0);
  }
});

let Interface; // lazy value for require("node:readline").Interface.

function watch(
  filename: string | Buffer | URL,
  options: { encoding?: BufferEncoding; persistent?: boolean; recursive?: boolean; signal?: AbortSignal } = {},
) {
  type Event = {
    eventType: string;
    filename: string | Buffer | undefined;
  };

  if (filename instanceof URL) {
    throw new TypeError("Watch URLs are not supported yet");
  } else if (Buffer.isBuffer(filename)) {
    filename = filename.toString();
  } else if (typeof filename !== "string") {
    throw $ERR_INVALID_ARG_TYPE("filename", ["string", "Buffer", "URL"], filename);
  }
  let nextEventResolve: Function | null = null;
  if (typeof options === "string") {
    options = { encoding: options };
  }
  const queue = $createFIFO();
  const signal = options?.signal;
  validateAbortSignal(signal, "options.signal");
  function makeAbortError() {
    return $makeAbortError(undefined, { cause: signal!.reason });
  }

  // node never creates the native handle when the signal is already
  // aborted (its async generator throws on first next() before opening
  // it); creating one here would leak it, since the "abort" event never
  // fires for a pre-aborted signal.
  if (signal?.aborted) {
    return {
      [Symbol.asyncIterator]() {
        let closed = false;
        return {
          async next() {
            if (closed) return { value: undefined, done: true };
            closed = true;
            throw makeAbortError();
          },
          return() {
            closed = true;
            return { value: undefined, done: true };
          },
        };
      },
    };
  }

  const watcher = fs.watch(filename, options || {}, (eventType: string, filename: string | Buffer | undefined) => {
    queue.push({ __proto__: null, eventType, filename });
    if (nextEventResolve) {
      const resolve = nextEventResolve;
      nextEventResolve = null;
      resolve();
    }
  });

  function onAbort() {
    watcher.close();
    if (nextEventResolve) {
      const resolve = nextEventResolve;
      nextEventResolve = null;
      resolve();
    }
  }
  signal?.addEventListener("abort", onAbort, { once: true });
  function removeAbortListener() {
    signal?.removeEventListener("abort", onAbort);
  }

  return {
    [Symbol.asyncIterator]() {
      let closed = false;
      return {
        async next() {
          while (!closed) {
            if (signal?.aborted) {
              closed = true;
              throw makeAbortError();
            }
            let event: Event;
            while ((event = queue.shift() as Event)) {
              if (event.eventType === "close") {
                closed = true;
                removeAbortListener();
                return { value: undefined, done: true };
              }
              if (event.eventType === "error") {
                closed = true;
                watcher.close();
                removeAbortListener();
                throw event.filename;
              }
              return { value: event, done: false };
            }
            const { promise, resolve } = Promise.withResolvers();
            nextEventResolve = resolve;
            await promise;
          }
          return { value: undefined, done: true };
        },

        return() {
          if (!closed) {
            watcher.close();
            closed = true;
            removeAbortListener();
            if (nextEventResolve) {
              const resolve = nextEventResolve;
              nextEventResolve = null;
              resolve();
            }
          }
          return { value: undefined, done: true };
        },
      };
    },
  };
}

// attempt to use the native code version if possible
// and on MacOS, simple cases of recursive directory trees can be done in a single `clonefile()`
// using filter and other options uses a lazily loaded js fallback ported from node.js
async function cp(src, dest, options) {
  if (!options) return fs.cp(src, dest);
  if (typeof options !== "object") {
    throw new TypeError("options must be an object");
  }
  if (options.dereference || options.filter || options.preserveTimestamps || options.verbatimSymlinks) {
    return require("internal/fs/cp")(src, dest, options);
  }
  if (options.recursive) {
    try {
      const st = await fs.lstat(src, { bigint: true });
      st.isFile();
    } catch {}
  }
  return fs.cp(src, dest, options.recursive, options.errorOnExist, options.force ?? true, options.mode);
}

function opendir(dir: string, options) {
  return new Promise((resolve, reject) => {
    require("node:fs").opendir(dir, options, (err, d) => {
      if (err) reject(err);
      else resolve(d);
    });
  });
}

const private_symbols = {
  kRef,
  kUnref,
  kFd,
  FileHandle: null as any,
  fs,
};

const _readFile = fs.readFile.bind(fs);
const _writeFile = fs.writeFile.bind(fs);
const _appendFile = fs.appendFile.bind(fs);

// Keep FileHandle strongly referenced while an fs.promises.{readFile,writeFile,appendFile}
// call using its fd is in flight, without touching kRefs (so close() does not wait).
const inFlightHandles = new Map<any, number>();
function retainHandle(handle: any) {
  inFlightHandles.set(handle, (inFlightHandles.get(handle) ?? 0) + 1);
}
function releaseHandle(handle: any) {
  const next = inFlightHandles.get(handle)! - 1;
  if (next === 0) inFlightHandles.delete(handle);
  else inFlightHandles.set(handle, next);
}

const exports = {
  access: asyncWrap(fs.access, "access"),
  appendFile: async function (fileHandleOrFdOrPath, ...args) {
    const fd = fileHandleOrFdOrPath?.[kFd];
    if (fd !== undefined) {
      retainHandle(fileHandleOrFdOrPath);
      try {
        return await _appendFile(fd, ...args);
      } finally {
        releaseHandle(fileHandleOrFdOrPath);
      }
    }
    return _appendFile(fileHandleOrFdOrPath, ...args);
  },
  close: asyncWrap(fs.close, "close"),
  copyFile: asyncWrap(fs.copyFile, "copyFile"),
  cp,
  exists: async function exists() {
    try {
      return await fs.exists.$apply(fs, arguments);
    } catch {
      return false;
    }
  },
  chown: asyncWrap(fs.chown, "chown"),
  chmod: asyncWrap(fs.chmod, "chmod"),
  fchmod: asyncWrap(fs.fchmod, "fchmod"),
  fchown: asyncWrap(fs.fchown, "fchown"),
  fstat: asyncWrap(fs.fstat, "fstat"),
  fsync: asyncWrap(fs.fsync, "fsync"),
  fdatasync: asyncWrap(fs.fdatasync, "fdatasync"),
  ftruncate: asyncWrap(fs.ftruncate, "ftruncate"),
  futimes: asyncWrap(fs.futimes, "futimes"),
  glob,
  lchmod: asyncWrap(fs.lchmod, "lchmod"),
  lchown: asyncWrap(fs.lchown, "lchown"),
  link: asyncWrap(fs.link, "link"),
  lstat: asyncWrap(fs.lstat, "lstat"),
  mkdir: asyncWrap(fs.mkdir, "mkdir"),
  mkdtemp: asyncWrap(fs.mkdtemp, "mkdtemp"),
  statfs: asyncWrap(fs.statfs, "statfs"),
  open: async (path, flags = "r", mode = 0o666) => {
    return new private_symbols.FileHandle(await fs.open(path, flags, mode), flags);
  },
  read: asyncWrap(fs.read, "read"),
  write: asyncWrap(fs.write, "write"),
  readdir: asyncWrap(fs.readdir, "readdir"),
  readFile: async function (fileHandleOrFdOrPath, ...args) {
    const fd = fileHandleOrFdOrPath?.[kFd];
    if (fd !== undefined) {
      retainHandle(fileHandleOrFdOrPath);
      try {
        return await _readFile(fd, ...args);
      } finally {
        releaseHandle(fileHandleOrFdOrPath);
      }
    }
    return _readFile(fileHandleOrFdOrPath, ...args);
  },
  writeFile: async function (fileHandleOrFdOrPath, ...args: any[]) {
    const fd = fileHandleOrFdOrPath?.[kFd];
    const target = fd !== undefined ? fd : fileHandleOrFdOrPath;
    if (fd !== undefined) retainHandle(fileHandleOrFdOrPath);
    try {
      if (
        !$isTypedArrayView(args[0]) &&
        typeof args[0] !== "string" &&
        ($isCallable(args[0]?.[Symbol.iterator]) || $isCallable(args[0]?.[Symbol.asyncIterator]))
      ) {
        $debug("fs.promises.writeFile async iterator slow path!");
        // Node accepts an arbitrary async iterator here
        // @ts-expect-error
        return await writeFileAsyncIterator(target, ...args);
      }
      return await _writeFile(target, ...args);
    } finally {
      if (fd !== undefined) releaseHandle(fileHandleOrFdOrPath);
    }
  },
  readlink: asyncWrap(fs.readlink, "readlink"),
  realpath: asyncWrap(fs.realpathNative, "realpath"),
  rename: asyncWrap(fs.rename, "rename"),
  stat: asyncWrap(fs.stat, "stat"),
  symlink: asyncWrap(fs.symlink, "symlink"),
  truncate: asyncWrap(fs.truncate, "truncate"),
  unlink: asyncWrap(fs.unlink, "unlink"),
  utimes: asyncWrap(fs.utimes, "utimes"),
  lutimes: asyncWrap(fs.lutimes, "lutimes"),
  rm: asyncWrap(fs.rm, "rm"),
  rmdir: asyncWrap(fs.rmdir, "rmdir"),
  writev: async (fd, buffers, position) => {
    var bytesWritten = await fs.writev(fd, buffers, position);
    return {
      bytesWritten,
      buffers,
    };
  },
  readv: async (fd, buffers, position) => {
    var bytesRead = await fs.readv(fd, buffers, position);

    return {
      bytesRead,
      buffers,
    };
  },
  constants,
  watch,
  opendir,

  // "$data" is reuse of private symbol
  // this is used to export the private symbols to 'fs.js' without making it public.
  $data: private_symbols,
};
export default exports;

// TODO: remove this in favor of just returning js functions that don't check `this`
function asyncWrap(fn: any, name: string) {
  const wrapped = async function (...args) {
    return fn.$apply(fs, args);
  };
  Object.defineProperty(wrapped, "name", { value: name });
  Object.defineProperty(wrapped, "length", { value: fn.length });
  return wrapped;
}

{
  const {
    writeFile,
    readFile,
    fchmod,
    fchown,
    fdatasync,
    fsync,
    read,
    readv,
    fstat,
    ftruncate,
    futimes,
    write,
    writev,
    close,
  } = exports;
  let isArrayBufferView;

  // Partially taken from https://github.com/nodejs/node/blob/c25878d370/lib/internal/fs/promises.js#L148
  // These functions await the result so that errors propagate correctly with
  // async stack traces and so that the ref counting is correct.
  class FileHandle extends EventEmitter {
    constructor(fd, flag) {
      super();
      const realFd = fd ? fd : -1;
      this[kFd] = realFd;
      this[kRefs] = 1;
      this[kClosePromise] = null;
      this[kFlag] = flag;
      if (realFd !== -1) {
        const held = { fd: realFd };
        this[kFinalizer] = held;
        fileHandleRegistry.register(this, held, this);
      }
    }

    getAsyncId() {
      throw new Error("BUN TODO FileHandle.getAsyncId");
    }

    get fd() {
      return this[kFd];
    }

    [kCloseResolve];
    [kFd];
    [kFlag];
    [kClosePromise];
    [kRefs];
    // needs to exist for https://github.com/nodejs/node/blob/8641d941893/test/parallel/test-worker-message-port-transfer-fake-js-transferable.js to pass
    [Symbol("messaging_transfer_symbol")]() {}

    async appendFile(data, options) {
      const fd = this[kFd];
      throwEBADFIfNecessary("writeFile", fd);
      let encoding = "utf8";
      let flush = false;
      if (options == null || typeof options === "function") {
      } else if (typeof options === "string") {
        encoding = options;
      } else {
        encoding = options?.encoding ?? encoding;
        flush = options?.flush ?? flush;
      }

      try {
        this[kRef]();
        return await writeFile(fd, data, { encoding, flush, flag: this[kFlag] });
      } finally {
        this[kUnref]();
      }
    }

    async chmod(mode) {
      const fd = this[kFd];
      throwEBADFIfNecessary("fchmod", fd);

      try {
        this[kRef]();
        return await fchmod(fd, mode);
      } finally {
        this[kUnref]();
      }
    }

    async chown(uid, gid) {
      const fd = this[kFd];
      throwEBADFIfNecessary("fchown", fd);

      try {
        this[kRef]();
        return await fchown(fd, uid, gid);
      } finally {
        this[kUnref]();
      }
    }

    async datasync() {
      const fd = this[kFd];
      throwEBADFIfNecessary("fdatasync", fd);

      try {
        this[kRef]();
        return await fdatasync(fd);
      } finally {
        this[kUnref]();
      }
    }

    async sync() {
      const fd = this[kFd];
      throwEBADFIfNecessary("read", fd);

      try {
        this[kRef]();
        return await fsync(fd);
      } finally {
        this[kUnref]();
      }
    }

    async read(bufferOrParams, offset, length, position) {
      const fd = this[kFd];
      throwEBADFIfNecessary("read", fd);

      let buffer = bufferOrParams;
      if (!types.isArrayBufferView(buffer)) {
        // This is fh.read(params)
        if (bufferOrParams !== undefined) {
          // validateObject(bufferOrParams, 'options', kValidateObjectAllowNullable);
          if (typeof bufferOrParams !== "object" || $isArray(bufferOrParams)) {
            throw $ERR_INVALID_ARG_TYPE("options", "object", bufferOrParams);
          }
        }
        ({
          buffer = Buffer.alloc(16384),
          offset = 0,
          length = buffer.byteLength - offset,
          position = null,
        } = bufferOrParams ?? kEmptyObject);
      }

      if (offset !== null && typeof offset === "object") {
        // This is fh.read(buffer, options)
        ({ offset = 0, length = buffer?.byteLength - offset, position = null } = offset);
      }

      if (offset == null) {
        offset = 0;
      } else {
        validateInteger(offset, "offset", 0);
      }

      length ??= buffer?.byteLength - offset;

      try {
        this[kRef]();
        const bytesRead = await read(fd, buffer, offset, length, position);
        return { buffer, bytesRead };
      } finally {
        this[kUnref]();
      }
    }

    async readv(buffers, position) {
      const fd = this[kFd];
      throwEBADFIfNecessary("readv", fd);

      try {
        this[kRef]();
        return await readv(fd, buffers, position);
      } finally {
        this[kUnref]();
      }
    }

    async readFile(options) {
      const fd = this[kFd];
      throwEBADFIfNecessary("readFile", fd);

      try {
        this[kRef]();
        return await readFile(fd, options);
      } finally {
        this[kUnref]();
      }
    }

    readLines(options = undefined) {
      if (Interface === undefined) Interface = require("node:readline").Interface;
      return new Interface({
        input: this.createReadStream(options),
        crlfDelay: Infinity,
      });
    }

    async stat(options) {
      const fd = this[kFd];
      throwEBADFIfNecessary("fstat", fd);

      try {
        this[kRef]();
        return await fstat(fd, options);
      } finally {
        this[kUnref]();
      }
    }

    async truncate(len = 0) {
      const fd = this[kFd];
      throwEBADFIfNecessary("ftruncate", fd);

      try {
        this[kRef]();
        return await ftruncate(fd, len);
      } finally {
        this[kUnref]();
      }
    }

    async utimes(atime, mtime) {
      const fd = this[kFd];
      throwEBADFIfNecessary("futimes", fd);

      try {
        this[kRef]();
        return await futimes(fd, atime, mtime);
      } finally {
        this[kUnref]();
      }
    }

    async write(buffer, offset, length, position) {
      const fd = this[kFd];
      throwEBADFIfNecessary("write", fd);

      if (buffer?.byteLength === 0) return { __proto__: null, bytesWritten: 0, buffer };

      isArrayBufferView ??= require("node:util/types").isArrayBufferView;
      if (isArrayBufferView(buffer)) {
        if (typeof offset === "object") {
          ({ offset = 0, length = buffer.byteLength - offset, position = null } = offset ?? kEmptyObject);
        }

        if (offset == null) {
          offset = 0;
        }
        if (typeof length !== "number") length = buffer.byteLength - offset;
        if (typeof position !== "number") position = null;
      }
      try {
        this[kRef]();
        return { buffer, bytesWritten: await write(fd, buffer, offset, length, position) };
      } finally {
        this[kUnref]();
      }
    }

    async writev(buffers, position) {
      const fd = this[kFd];
      throwEBADFIfNecessary("writev", fd);

      try {
        this[kRef]();
        return await writev(fd, buffers, position);
      } finally {
        this[kUnref]();
      }
    }

    async writeFile(data: string, options: any = "utf8") {
      const fd = this[kFd];
      throwEBADFIfNecessary("writeFile", fd);
      let encoding: string = "utf8";
      let signal: AbortSignal | undefined = undefined;

      if (options == null || typeof options === "function") {
      } else if (typeof options === "string") {
        encoding = options;
      } else {
        encoding = options?.encoding ?? encoding;
        signal = options?.signal ?? undefined;
      }

      try {
        this[kRef]();
        return await writeFile(fd, data, { encoding, flag: this[kFlag], signal });
      } finally {
        this[kUnref]();
      }
    }

    async close() {
      const fd = this[kFd];
      if (fd === -1) {
        return Promise.$resolve();
      }

      if (this[kClosePromise]) {
        return this[kClosePromise];
      }

      if (--this[kRefs] === 0) {
        this[kFd] = -1;
        if (this[kFinalizer]) {
          this[kFinalizer].fd = -1;
          fileHandleRegistry.unregister(this);
          this[kFinalizer] = undefined;
        }
        this[kClosePromise] = PromisePrototypeFinally.$call(close(fd), () => {
          this[kClosePromise] = undefined;
        });
      } else {
        this[kClosePromise] = PromisePrototypeFinally.$call(
          new Promise((resolve, reject) => {
            this[kCloseResolve] = resolve;
            this[kCloseReject] = reject;
          }),
          () => {
            this[kClosePromise] = undefined;
            this[kCloseReject] = undefined;
            this[kCloseResolve] = undefined;
          },
        );
      }

      this.emit("close");
      return this[kClosePromise];
    }

    async [SymbolAsyncDispose]() {
      return this.close();
    }

    readableWebStream(_options = kEmptyObject) {
      const fd = this[kFd];
      throwEBADFIfNecessary("readableWebStream", fd);

      return Bun.file(fd).stream();
    }

    createReadStream(options = kEmptyObject) {
      const fd = this[kFd];
      throwEBADFIfNecessary("createReadStream", fd);
      return new (require("internal/fs/streams").ReadStream)(undefined, {
        highWaterMark: 64 * 1024,
        ...options,
        fd: this,
      });
    }

    createWriteStream(options = kEmptyObject) {
      const fd = this[kFd];
      throwEBADFIfNecessary("createWriteStream", fd);
      return new (require("internal/fs/streams").WriteStream)(undefined, {
        highWaterMark: 64 * 1024,
        ...options,
        fd: this,
      });
    }

    [kTransfer]() {
      throw new Error("BUN TODO FileHandle.kTransfer");
    }

    [kTransferList]() {
      throw new Error("BUN TODO FileHandle.kTransferList");
    }

    [kDeserialize](_) {
      throw new Error("BUN TODO FileHandle.kDeserialize");
    }

    [kRef]() {
      this[kRefs]++;
    }

    [kUnref]() {
      if (--this[kRefs] === 0) {
        const fd = this[kFd];
        this[kFd] = -1;
        if (this[kFinalizer]) {
          this[kFinalizer].fd = -1;
          fileHandleRegistry.unregister(this);
          this[kFinalizer] = undefined;
        }
        if (fd !== -1) {
          close(fd).$then(this[kCloseResolve], this[kCloseReject]);
        } else {
          this[kCloseResolve]?.();
        }
      }
    }

    writer(options = kEmptyObject) {
      const fh = this;
      throwEBADFIfNecessary("writer", fh[kFd]);
      const autoClose = Boolean(options?.autoClose);
      let position: number | null = options?.start !== undefined ? options.start : null;
      let inFlight = 0;
      let totalWritten = 0;
      let ended = false;
      let failed = false;
      let endResolve: ((total: number) => void) | undefined;
      let endReject: ((err: any) => void) | undefined;
      let endPromise: Promise<number> | undefined;

      const finishIfIdle = () => {
        if (inFlight !== 0) return;
        if (autoClose && (ended || failed) && fh[kFd] !== -1) {
          const p = fh.close();
          if (endResolve) {
            const resolve = endResolve;
            const reject = endReject!;
            endResolve = undefined;
            endReject = undefined;
            p.then(() => resolve(totalWritten), reject);
          }
          return;
        }
        if (ended && endResolve) {
          const resolve = endResolve;
          endResolve = undefined;
          endReject = undefined;
          resolve(totalWritten);
        }
      };

      return {
        async write(chunk: any) {
          if (ended || failed || fh[kFd] === -1) {
            throw $ERR_INVALID_STATE("FileHandle is closed or writer has ended");
          }
          const buf = typeof chunk === "string" ? Buffer.from(chunk) : chunk;
          const writePos = position;
          if (position !== null) {
            position += buf.byteLength;
          }
          inFlight++;
          fh[kRef]();
          try {
            const written = await write(fh[kFd], buf, 0, buf.byteLength, writePos);
            totalWritten += written;
            return written;
          } finally {
            inFlight--;
            fh[kUnref]();
            finishIfIdle();
          }
        },
        writeSync(chunk: any) {
          if (ended || failed || fh[kFd] === -1) {
            throw $ERR_INVALID_STATE("FileHandle is closed or writer has ended");
          }
          const buf = typeof chunk === "string" ? Buffer.from(chunk) : chunk;
          let offset = 0;
          let remaining = buf.byteLength;
          let retries = 0;
          const maxRetries = 10;
          while (remaining > 0) {
            const writePos = position;
            const written = require("node:fs").writeSync(fh[kFd], buf, offset, remaining, writePos);
            if (written === 0) {
              if (++retries > maxRetries) {
                throw $ERR_OPERATION_FAILED("Operation failed: write failed after retries");
              }
              continue;
            }
            retries = 0;
            offset += written;
            remaining -= written;
            totalWritten += written;
            if (position !== null) {
              position += written;
            }
          }
          return offset;
        },
        end() {
          if (endPromise) return endPromise;
          ended = true;
          endPromise = new Promise<number>((resolve, reject) => {
            endResolve = resolve;
            endReject = reject;
            finishIfIdle();
          });
          return endPromise;
        },
        fail(_err?: any) {
          if (failed) return;
          failed = true;
          finishIfIdle();
        },
      };
    }

    async *pull(options = kEmptyObject) {
      if (this[kFd] === -1) {
        throw $ERR_INVALID_STATE("FileHandle is closed");
      }
      const chunkSize = options?.highWaterMark ?? 64 * 1024;
      this[kRef]();
      try {
        while (true) {
          if (this[kFd] === -1) {
            throw $ERR_INVALID_STATE("FileHandle is closed");
          }
          const buf = Buffer.allocUnsafe(chunkSize);
          const bytesRead = await read(this[kFd], buf, 0, chunkSize, null);
          if (bytesRead === 0) break;
          yield bytesRead === chunkSize ? buf : buf.subarray(0, bytesRead);
        }
      } finally {
        this[kUnref]();
      }
    }

    *pullSync(options = kEmptyObject) {
      if (this[kFd] === -1) {
        throw $ERR_INVALID_STATE("FileHandle is closed");
      }
      const chunkSize = options?.highWaterMark ?? 64 * 1024;
      while (true) {
        if (this[kFd] === -1) {
          throw $ERR_INVALID_STATE("FileHandle is closed");
        }
        const buf = Buffer.allocUnsafe(chunkSize);
        const bytesRead = fs.readSync(this[kFd], buf, 0, chunkSize, null);
        if (bytesRead === 0) break;
        yield bytesRead === chunkSize ? buf : buf.subarray(0, bytesRead);
      }
    }
  }
  private_symbols.FileHandle = FileHandle;
}

function throwEBADFIfNecessary(fn: string, fd) {
  if (fd === -1) {
    const err: any = new Error("Bad file descriptor");
    err.code = "EBADF";
    err.name = "SystemError";
    err.syscall = fn;
    throw err;
  }
}

async function writeFileAsyncIteratorInner(fd, iterable, encoding, signal: AbortSignal | null) {
  const writer = Bun.file(fd).writer();

  const mustRencode = !(encoding === "utf8" || encoding === "utf-8" || encoding === "binary" || encoding === "buffer");
  let totalBytesWritten = 0;

  let hasError = false;
  try {
    for await (let chunk of iterable) {
      if (signal?.aborted) {
        throw $makeAbortError(undefined, { cause: signal.reason });
      }

      if (mustRencode && typeof chunk === "string") {
        $debug("Re-encoding chunk to", encoding);
        chunk = Buffer.from(chunk, encoding);
      } else if ($isUndefinedOrNull(chunk)) {
        throw $ERR_INVALID_ARG_TYPE("chunk", ["string", "ArrayBufferView", "ArrayBuffer"], chunk);
      }

      const prom = writer.write(chunk);
      if (prom && $isPromise(prom)) {
        totalBytesWritten += await prom;
      } else {
        totalBytesWritten += prom;
      }
    }
  } catch (e) {
    hasError = true;
    throw e;
  } finally {
    if (hasError) {
      try {
        await writer.end();
      } catch {}
    } else {
      await writer.end();
    }
  }

  return totalBytesWritten;
}

async function writeFileAsyncIterator(fdOrPath, iterable, optionsOrEncoding, flag, mode) {
  let encoding;
  let signal: AbortSignal | null = null;
  if (typeof optionsOrEncoding === "object") {
    encoding = optionsOrEncoding?.encoding ?? (encoding || "utf8");
    const rawFlag = optionsOrEncoding?.flag;
    flag = rawFlag === undefined || rawFlag === "" || rawFlag === 0 ? flag || "w" : rawFlag;
    mode = optionsOrEncoding?.mode ?? (mode || 0o666);
    signal = optionsOrEncoding?.signal ?? null;
    if (signal?.aborted) {
      throw $makeAbortError(undefined, { cause: signal.reason });
    }
  } else if (typeof optionsOrEncoding === "string" || optionsOrEncoding == null) {
    encoding = optionsOrEncoding || "utf8";
    flag = flag === undefined || flag === "" || flag === 0 ? "w" : flag;
    mode ??= 0o666;
  }

  if (!Buffer.isEncoding(encoding)) {
    // ERR_INVALID_OPT_VALUE_ENCODING was removed in Node v15.
    throw new TypeError(`Unknown encoding: ${encoding}`);
  }

  let mustClose = typeof fdOrPath !== "number";
  if (mustClose) {
    // Rely on fs.open for further argument validaiton.
    fdOrPath = await fs.open(fdOrPath, flag, mode);
  }

  if (signal?.aborted) {
    if (mustClose) await fs.close(fdOrPath);
    throw $makeAbortError(undefined, { cause: signal.reason });
  }

  let hasError = false;
  let error: any;

  try {
    await writeFileAsyncIteratorInner(fdOrPath, iterable, encoding, signal);
  } catch (err) {
    hasError = true;
    error = err;
  }

  // Handle cleanup outside of try-catch
  if (mustClose) {
    await fs.close(fdOrPath);
  }

  // Abort signal shadows other errors
  if (signal?.aborted) {
    hasError = true;
    error = $makeAbortError(undefined, { cause: signal.reason });
  }

  if (hasError) {
    throw error;
  }
}
