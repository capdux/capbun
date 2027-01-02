export function initializeDecompressionStream(this, format) {
  const zlib = require("node:zlib");
  const { Z_NO_FLUSH, Z_FINISH, BROTLI_OPERATION_PROCESS, BROTLI_OPERATION_FINISH, ZSTD_e_continue, ZSTD_e_end } =
    zlib.constants;

  const builders = {
    "deflate": zlib.createInflate,
    "deflate-raw": zlib.createInflateRaw,
    "gzip": zlib.createGunzip,
    "brotli": zlib.createBrotliDecompress,
    "zstd": zlib.createZstdDecompress,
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
  const isDeflate = format === "deflate" || format === "deflate-raw";
  const isZstd = format === "zstd";
  const flushFlag = isBrotli ? BROTLI_OPERATION_PROCESS : isZstd ? ZSTD_e_continue : Z_NO_FLUSH;
  const finishFlushFlag = isBrotli ? BROTLI_OPERATION_FINISH : isZstd ? ZSTD_e_end : Z_FINISH;

  const nodeStream = builders[format]({ chunkSize: outChunkSize });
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

  let hasProcessedInput = false;
  let pendingResolve = null;
  let pendingReject = null;
  nodeStream._webStreamCallback = (err, availOutAfter, availInAfter) => {
    const resolve = pendingResolve;
    const reject = pendingReject;
    pendingResolve = null;
    pendingReject = null;
    if (err) {
      if (err.code === "Z_BUF_ERROR") {
        const typeErr = new TypeError(err.message);
        Object.defineProperty(typeErr, "cause", { value: err, writable: true, configurable: true });
        err = typeErr;
      } else if (isBrotli) {
        let code = err.code;
        let msg = err.message;
        if (typeof code === "string" && code.startsWith("ERR__")) {
          const shortCode = code.slice("ERR_".length);
          err.message = shortCode;
          msg = "brotli decode failed";
        } else if (typeof code === "string" && code.startsWith("ERR_BROTLI_DECODER_")) {
          const suffix = code.slice("ERR_BROTLI_DECODER_".length);
          const shortCode = code.startsWith("ERR_BROTLI_DECODER_ERROR_") ? `_${suffix}` : suffix;
          code = `ERR_${shortCode}`;
          err.code = code;
          err.message = shortCode;
          msg = "brotli decode failed";
        }
        const typeErr = new TypeError(msg);
        Object.defineProperty(typeErr, "cause", { value: err, writable: true, configurable: true });
        if (code !== undefined) typeErr.code = code;
        err = typeErr;
      } else if (isZstd && err.code === "ZSTD_error_prefix_unknown" && hasProcessedInput) {
        const typeErr = new TypeError("Trailing junk found after the end of the compressed stream");
        Object.defineProperty(typeErr, "cause", { value: err, writable: true, configurable: true });
        typeErr.code = "ERR_TRAILING_JUNK_AFTER_STREAM_END";
        err = typeErr;
      } else if (isZstd) {
        const typeErr = new TypeError("zstd decode failed");
        Object.defineProperty(typeErr, "cause", { value: err, writable: true, configurable: true });
        if (err.code !== undefined) typeErr.code = err.code;
        err = typeErr;
      } else if (!isBrotli && !isZstd && err.code === "Z_DATA_ERROR") {
        const typeErr = new TypeError("inflate failed");
        Object.defineProperty(typeErr, "cause", { value: err, writable: true, configurable: true });
        typeErr.code = err.code;
        if ("errno" in err) typeErr.errno = err.errno;
        err = typeErr;
      }
      if (reject) reject(err);
    } else if (resolve) {
      resolve({ availOutAfter, availInAfter });
    }
  };

  function writeStep(flag, input, inOff, inLen, outBuf, outLen) {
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
      if (inDelta > 0) hasProcessedInput = true;
      if ((isBrotli || isDeflate) && have === 0 && inDelta === 0 && availInAfter > 0) {
        const err = new TypeError("Trailing junk found after the end of the compressed stream");
        err.code = "ERR_TRAILING_JUNK_AFTER_STREAM_END";
        closeHandle();
        throw err;
      }
      const needMore = availOutAfter === 0 || availInAfter > 0;
      if (!needMore) break;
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

  function toTypeError(e) {
    if (e instanceof TypeError) return e;
    const err = new TypeError(e?.message ?? String(e));
    Object.defineProperty(err, "cause", { value: e, writable: true, configurable: true });
    if (e && typeof e === "object") {
      if ("code" in e) err.code = e.code;
      if ("errno" in e) err.errno = e.errno;
    }
    return err;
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
    if (isZstd && input.byteLength === 0) return;
    try {
      await runWrite(flushFlag, input);
    } catch (e) {
      const err = toTypeError(e);
      closeHandle();
      closedCapability.reject.$call(undefined, err);
      throw err;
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
      const err = toTypeError(e);
      closeHandle();
      closedCapability.reject.$call(undefined, err);
      throw err;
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

  $putByIdDirectPrivate(this, "decompressionStreamReadable", readable);
  $putByIdDirectPrivate(this, "decompressionStreamWritable", writable);

  return this;
}

$getter;
export function readable(this) {
  const r = $getByIdDirectPrivate(this, "decompressionStreamReadable");
  if (!r) throw $makeGetterTypeError("DecompressionStream", "readable");
  return r;
}

$getter;
export function writable(this) {
  const w = $getByIdDirectPrivate(this, "decompressionStreamWritable");
  if (!w) throw $makeGetterTypeError("DecompressionStream", "writable");
  return w;
}

export function inspectDecompressionStream(this: any, depth, options, inspectFn) {
  const readable = $isObject(this) ? $getByIdDirectPrivate(this, "decompressionStreamReadable") : undefined;
  if (!readable) throw $ERR_INVALID_THIS("DecompressionStream");
  return $inspectWebStream(
    this,
    "DecompressionStream",
    {
      readable,
      writable: $getByIdDirectPrivate(this, "decompressionStreamWritable"),
    },
    depth,
    options,
    inspectFn,
  );
}
