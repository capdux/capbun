export function initializeCompressionStream(this, format) {
  const zlib = require("node:zlib");
  const { Z_NO_FLUSH, Z_FINISH, BROTLI_OPERATION_PROCESS, BROTLI_OPERATION_FINISH, ZSTD_e_continue, ZSTD_e_end } =
    zlib.constants;

  const builders = {
    "deflate": zlib.createDeflate,
    "deflate-raw": zlib.createDeflateRaw,
    "gzip": zlib.createGzip,
    "brotli": zlib.createBrotliCompress,
    "zstd": zlib.createZstdCompress,
  };

  if (typeof format !== "string" || !Object.hasOwn(builders, format)) {
    throw $ERR_INVALID_ARG_VALUE("format", format, "must be one of: " + Object.keys(builders).join(", "));
  }

  const options = arguments.length > 1 ? arguments[1] : undefined;
  if (options !== undefined && (typeof options !== "object" || options === null)) {
    throw $ERR_INVALID_ARG_TYPE("options", "object", options);
  }
  const readableStrategy = options ?? {};
  const rawHighWaterMark = $extractHighWaterMark(readableStrategy, 65536);
  const readableHighWaterMark = rawHighWaterMark === 0 ? 0 : 1;
  const sizeAlgorithm = () => 1;

  const kDefaultHighWaterMark = 65536;
  const collectAll = rawHighWaterMark === Infinity;
  const outChunkSize = collectAll ? kDefaultHighWaterMark : Math.max(64, rawHighWaterMark);

  const isBrotli = format === "brotli";
  const isZstd = format === "zstd";
  const flushFlag = isBrotli ? BROTLI_OPERATION_PROCESS : isZstd ? ZSTD_e_continue : Z_NO_FLUSH;
  const finishFlushFlag = isBrotli ? BROTLI_OPERATION_FINISH : isZstd ? ZSTD_e_end : Z_FINISH;

  const level = options !== undefined ? options.level : undefined;
  const streamOpts = { chunkSize: outChunkSize };
  if (level !== undefined) {
    const minLevel = isZstd ? 1 : 0;
    const maxLevel = isBrotli ? 11 : isZstd ? 22 : 9;
    if (typeof level !== "number" || !Number.isInteger(level) || level < minLevel || level > maxLevel) {
      throw new RangeError(
        `The compression level must be an integer between ${minLevel} and ${maxLevel} for ${format}`,
      );
    }
    if (isBrotli) {
      streamOpts.params = { [zlib.constants.BROTLI_PARAM_QUALITY]: level };
    } else if (isZstd) {
      streamOpts.params = { [zlib.constants.ZSTD_c_compressionLevel]: level };
    } else {
      streamOpts.level = level;
    }
  }

  const nodeStream = builders[format](streamOpts);
  const handle = nodeStream._handle;
  let handleClosed = false;
  function closeHandle() {
    if (handleClosed) return;
    handleClosed = true;
    nodeStream._webStreamCallback = null;
    nodeStream.close();
    if (pendingResolve) {
      const resolve = pendingResolve;
      pendingResolve = null;
      pendingReject = null;
      resolve({ availOutAfter: outChunkSize, availInAfter: 0 });
    }
  }

  let pendingResolve = null;
  let pendingReject = null;
  nodeStream._webStreamCallback = (err, availOutAfter, availInAfter) => {
    const resolve = pendingResolve;
    const reject = pendingReject;
    pendingResolve = null;
    pendingReject = null;
    if (err) {
      if (reject) reject(err);
    } else if (resolve) {
      resolve({ availOutAfter, availInAfter });
    }
  };

  function writeStep(flag, input, inOff, inLen, outBuf, outLen) {
    if (inLen <= 128 * 1024) {
      const prevCallback = nodeStream._webStreamCallback;
      let syncErr = null;
      nodeStream._webStreamCallback = err => {
        if (err) syncErr = err;
      };
      try {
        handle.writeSync(flag, input, inOff, inLen, outBuf, 0, outLen);
      } catch (e) {
        syncErr = e;
      } finally {
        nodeStream._webStreamCallback = prevCallback;
      }
      if (syncErr) return Promise.$reject(syncErr);
      const state = nodeStream._writeState;
      return Promise.$resolve({ availOutAfter: state[0], availInAfter: state[1] });
    }
    return new Promise((resolve, reject) => {
      pendingResolve = resolve;
      pendingReject = reject;
      handle.write(flag, input, inOff, inLen, outBuf, 0, outLen);
    });
  }

  const closedCapability = $newPromiseCapability(Promise);
  closedCapability.promise.catch(() => {});
  const abortCapability = $newPromiseCapability(Promise);
  abortCapability.promise.catch(() => {});
  let transform;
  let isFlushing = false;
  let readableAborted = false;

  function isCancelledOrErrored() {
    const readable = $getByIdDirectPrivate(transform, "readable");
    return (
      $getByIdDirectPrivate(readable, "state") !== $streamReadable ||
      (!isFlushing &&
        $getByIdDirectPrivate($getByIdDirectPrivate(transform, "internalWritable"), "state") !== "writable")
    );
  }

  async function runWrite(flag, input) {
    const controller = $getByIdDirectPrivate(transform, "controller");
    let inOff = 0;
    let inLen = input ? input.byteLength : 0;
    const stepCap = collectAll ? outChunkSize : Math.max(outChunkSize, inLen);
    const collected = collectAll ? [] : null;
    if (readableAborted) {
      closeHandle();
      throw new TypeError(
        "Cannot enqueue a chunk into a TransformStream whose readable side is closed or has already requested close",
      );
    }
    while (true) {
      if (isCancelledOrErrored()) {
        closeHandle();
        return;
      }
      const outBuf = new Uint8Array(stepCap);
      const { availOutAfter, availInAfter } = await writeStep(flag, input, inOff, inLen, outBuf, stepCap);
      if (isCancelledOrErrored()) {
        closeHandle();
        return;
      }
      const have = stepCap - availOutAfter;
      if (have > 0) {
        const piece = have === stepCap ? outBuf : outBuf.subarray(0, have);
        if (collected) {
          collected.push(piece);
        } else {
          $transformStreamDefaultControllerEnqueue(controller, piece);
        }
      }
      const inDelta = inLen - availInAfter;
      if (availOutAfter !== 0 && availInAfter === 0) break;
      if (!collected && $getByIdDirectPrivate(transform, "backpressure")) {
        await Promise.race([
          $getByIdDirectPrivate(transform, "backpressureChangePromise").promise,
          abortCapability.promise,
        ]);
        if (isCancelledOrErrored()) {
          closeHandle();
          return;
        }
      }
      inOff += inDelta;
      inLen = availInAfter;
      if (inLen === 0) input = null;
    }
    if (collected && collected.length > 0) {
      const out = collected.length === 1 ? collected[0] : new Uint8Array(Buffer.concat(collected));
      $transformStreamDefaultControllerEnqueue(controller, out);
    }
  }

  const startAlgorithm = () => Promise.$resolve();
  const transformAlgorithm = async chunk => {
    let input;
    if (chunk instanceof ArrayBuffer) {
      input = new Uint8Array(chunk);
    } else if (ArrayBuffer.isView(chunk)) {
      if (chunk.buffer instanceof SharedArrayBuffer) {
        throw $ERR_INVALID_ARG_TYPE("chunk", ["BufferSource"], chunk);
      }
      input = new Uint8Array(chunk.buffer, chunk.byteOffset, chunk.byteLength);
    } else {
      throw $ERR_INVALID_ARG_TYPE("chunk", ["BufferSource"], chunk);
    }
    try {
      await runWrite(flushFlag, input);
    } catch (e) {
      closeHandle();
      closedCapability.reject.$call(undefined, e);
      throw e;
    }
  };
  const flushAlgorithm = async () => {
    try {
      isFlushing = true;
      try {
        await runWrite(finishFlushFlag, null);
      } finally {
        isFlushing = false;
      }
      closeHandle();
      closedCapability.resolve.$call();
    } catch (e) {
      closeHandle();
      closedCapability.reject.$call(undefined, e);
      throw e;
    }
  };

  transform = $createTransformStream(
    startAlgorithm,
    transformAlgorithm,
    flushAlgorithm,
    1,
    () => 1,
    readableHighWaterMark,
    sizeAlgorithm,
  );
  $putByIdDirectPrivate($getByIdDirectPrivate(transform, "internalWritable"), "onErroring", () => {
    if (!isFlushing) {
      closeHandle();
      abortCapability.resolve.$call();
    }
  });
  const writable = $getByIdDirectPrivate(transform, "writable");
  writable[Symbol.for("nodejs.webstream.isClosedPromise")] = closedCapability;
  writable[Symbol.for("nodejs.webstream.controllerErrorFunction")] = e => {
    closeHandle();
    abortCapability.resolve.$call();
    $transformStreamError(transform, e);
    closedCapability.reject.$call(undefined, e);
  };

  const readable = $getByIdDirectPrivate(transform, "readable");
  readable[Symbol.for("nodejs.webstream.controllerErrorFunction")] = e => {
    readableAborted = true;
    closeHandle();
    abortCapability.resolve.$call();
    const readableController = $getByIdDirectPrivate(readable, "readableStreamController");
    if (readableController) $readableStreamDefaultControllerError(readableController, e);
  };

  $putByIdDirectPrivate(this, "compressionStreamReadable", readable);
  $putByIdDirectPrivate(this, "compressionStreamWritable", writable);

  return this;
}

$getter;
export function readable(this) {
  const r = $getByIdDirectPrivate(this, "compressionStreamReadable");
  if (!r) throw $makeGetterTypeError("CompressionStream", "readable");
  return r;
}

$getter;
export function writable(this) {
  const w = $getByIdDirectPrivate(this, "compressionStreamWritable");
  if (!w) throw $makeGetterTypeError("CompressionStream", "writable");
  return w;
}

export function inspectCompressionStream(this: any, depth, options, inspectFn) {
  const readable = $isObject(this) ? $getByIdDirectPrivate(this, "compressionStreamReadable") : undefined;
  if (!readable) throw $ERR_INVALID_THIS("CompressionStream");
  return $inspectWebStream(
    this,
    "CompressionStream",
    {
      readable,
      writable: $getByIdDirectPrivate(this, "compressionStreamWritable"),
    },
    depth,
    options,
    inspectFn,
  );
}
