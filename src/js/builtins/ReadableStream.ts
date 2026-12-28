/*
 * Copyright (C) 2015 Canon Inc.
 * Copyright (C) 2015 Igalia.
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

export function initializeReadableStream(
  this: ReadableStream,
  underlyingSource: UnderlyingSource,
  strategy: QueuingStrategy,
) {
  if (underlyingSource === undefined) underlyingSource = { $bunNativePtr: undefined, $lazy: false } as UnderlyingSource;
  if (strategy === undefined) strategy = {};

  if (!$isObject(underlyingSource)) throw new TypeError("ReadableStream constructor takes an object as first argument");

  if (strategy !== undefined && !$isObject(strategy))
    throw new TypeError("ReadableStream constructor takes an object as second argument, if any");

  $putByIdDirectPrivate(this, "state", $streamReadable);

  $putByIdDirectPrivate(this, "reader", undefined);

  $putByIdDirectPrivate(this, "storedError", undefined);

  this.$disturbed = false;

  // Initialized with null value to enable distinction with undefined case.
  $putByIdDirectPrivate(this, "readableStreamController", null);
  this.$bunNativePtr = $getByIdDirectPrivate(underlyingSource, "bunNativePtr") ?? undefined;

  $putByIdDirectPrivate(this, "asyncContext", $getInternalField($asyncContext, 0));

  const isDirect = underlyingSource.type === "direct";
  // direct streams are always lazy
  const isUnderlyingSourceLazy = !!underlyingSource.$lazy;
  const isLazy = isDirect || isUnderlyingSourceLazy;
  let pullFn;

  // FIXME: We should introduce https://streams.spec.whatwg.org/#create-readable-stream.
  // For now, we emulate this with underlyingSource with private properties.
  if (!isLazy && (pullFn = $getByIdDirectPrivate(underlyingSource, "pull")) !== undefined) {
    const size = $getByIdDirectPrivate(strategy, "size");
    const highWaterMark = $getByIdDirectPrivate(strategy, "highWaterMark") ?? strategy.highWaterMark;
    $putByIdDirectPrivate(this, "highWaterMark", highWaterMark);
    $putByIdDirectPrivate(this, "underlyingSource", undefined);
    $setupReadableStreamDefaultController(
      this,
      underlyingSource,
      size,
      highWaterMark !== undefined ? highWaterMark : 1,
      $getByIdDirectPrivate(underlyingSource, "start"),
      pullFn,
      $getByIdDirectPrivate(underlyingSource, "cancel"),
    );

    return this;
  }
  if (isDirect) {
    $putByIdDirectPrivate(this, "underlyingSource", underlyingSource);
    $putByIdDirectPrivate(this, "highWaterMark", strategy.highWaterMark);
    $putByIdDirectPrivate(this, "start", () => $createReadableStreamController(this, underlyingSource, strategy));
  } else if (isLazy) {
    const autoAllocateChunkSize = underlyingSource.autoAllocateChunkSize;
    $putByIdDirectPrivate(this, "highWaterMark", undefined);
    $putByIdDirectPrivate(this, "underlyingSource", undefined);
    $putByIdDirectPrivate(
      this,
      "highWaterMark",
      autoAllocateChunkSize || strategy.highWaterMark,
    );

    $putByIdDirectPrivate(this, "start", () => {
      try {
        const instance = $lazyLoadStream(this, autoAllocateChunkSize);
        if (instance) {
          $createReadableStreamController(this, instance, strategy);
        }
      } catch (e) {
        $readableStreamError(this, e);
        this[Symbol.for("bun.webstream.lazyStartFailed")] = true;
        throw e;
      }
    });
  } else {
    $putByIdDirectPrivate(this, "underlyingSource", undefined);
    $putByIdDirectPrivate(this, "highWaterMark", strategy.highWaterMark);
    $putByIdDirectPrivate(this, "start", undefined);
    $createReadableStreamController(this, underlyingSource, strategy);
  }

  return this;
}

$linkTimeConstant;
export function readableStreamToArray(stream: ReadableStream): Promise<unknown[]> {
  if (!$isReadableStream(stream)) throw $ERR_INVALID_ARG_TYPE("stream", "ReadableStream", typeof stream);
  // this is a direct stream
  var underlyingSource = $getByIdDirectPrivate(stream, "underlyingSource");
  if (underlyingSource != null) {
    return $readableStreamToArrayDirect(stream, underlyingSource);
  }
  if ($isReadableStreamLocked(stream)) return Promise.$reject($ERR_INVALID_STATE_TypeError("ReadableStream is locked"));
  return $readableStreamIntoArray(stream);
}

$linkTimeConstant;
export function readableStreamToText(stream: ReadableStream): Promise<string> {
  if (!$isReadableStream(stream)) throw $ERR_INVALID_ARG_TYPE("stream", "ReadableStream", typeof stream);
  if ($isReadableStreamDisturbed(stream)) return Promise.$reject($ERR_INVALID_STATE_TypeError("ReadableStream has already been used"));
  if ($isReadableStreamLocked(stream)) return Promise.$reject($ERR_INVALID_STATE_TypeError("ReadableStream is locked"));
  // this is a direct stream
  var underlyingSource = $getByIdDirectPrivate(stream, "underlyingSource");
  if (underlyingSource != null) {
    return $readableStreamToTextDirect(stream, underlyingSource);
  }

  const result = $tryUseReadableStreamBufferedFastPath(stream, "text");

  if (result) {
    return result;
  }

  return $readableStreamIntoText(stream);
}

$linkTimeConstant;
export function readableStreamToArrayBuffer(stream: ReadableStream<ArrayBuffer>): Promise<ArrayBuffer> | ArrayBuffer {
  if (!$isReadableStream(stream)) throw $ERR_INVALID_ARG_TYPE("stream", "ReadableStream", typeof stream);
  // this is a direct stream
  var underlyingSource = $getByIdDirectPrivate(stream, "underlyingSource");
  if (underlyingSource != null) {
    return $readableStreamToArrayBufferDirect(stream, underlyingSource, false);
  }
  if ($isReadableStreamLocked(stream)) return Promise.$reject($ERR_INVALID_STATE_TypeError("ReadableStream is locked"));

  let result = $tryUseReadableStreamBufferedFastPath(stream, "arrayBuffer");

  if (result) {
    return result;
  }

  result = Bun.readableStreamToArray(stream);

  function toArrayBuffer(result: unknown[]) {
    switch (result.length) {
      case 0: {
        return new ArrayBuffer(0);
      }
      case 1: {
        const view = result[0];
        if (view instanceof ArrayBuffer) {
          return view.detached ? new ArrayBuffer(0) : view.slice(0);
        }

        if (view instanceof SharedArrayBuffer) {
          return view.slice(0);
        }

        if (ArrayBuffer.isView(view)) {
          const buffer = view.buffer;
          if (buffer.detached) {
            return new ArrayBuffer(0);
          }

          return buffer.slice(view.byteOffset, view.byteOffset + view.byteLength);
        }

        if (typeof view === "string") {
          return new TextEncoder().encode(view).buffer;
        }
      }
      default: {
        let anyStrings = false;
        for (const chunk of result) {
          if (typeof chunk === "string") {
            anyStrings = true;
            break;
          }
        }

        if (!anyStrings) {
          return Bun.concatArrayBuffers(result, Infinity, false);
        }

        let totalBytes = 0;
        for (const chunk of result) {
          if (typeof chunk === "string") {
            totalBytes += chunk.length;
          } else if (
            ArrayBuffer.isView(chunk) ||
            chunk instanceof ArrayBuffer ||
            chunk instanceof SharedArrayBuffer
          ) {
            totalBytes += chunk.byteLength;
          }
          if (totalBytes > 0x7fffffff) {
            throw new RangeError("Out of memory");
          }
        }

        const sink = new Bun.ArrayBufferSink();
        sink.start();

        for (const chunk of result) {
          sink.write(chunk);
        }

        return sink.end() as Uint8Array;
      }
    }
  }

  if ($isPromise(result)) {
    const status = Bun.peek.status(result);
    if (status === "rejected") {
      return result;
    }
    if (status === "fulfilled") {
      result = Bun.peek(result);
    } else {
      return result.then(toArrayBuffer);
    }
  }
  return $createFulfilledPromise(toArrayBuffer(result));
}

$linkTimeConstant;
export function readableStreamToBytes(stream: ReadableStream<ArrayBuffer>): Promise<Uint8Array> | Uint8Array {
  if (!$isReadableStream(stream)) throw $ERR_INVALID_ARG_TYPE("stream", "ReadableStream", typeof stream);
  // this is a direct stream
  var underlyingSource = $getByIdDirectPrivate(stream, "underlyingSource");

  if (underlyingSource != null) {
    return $readableStreamToArrayBufferDirect(stream, underlyingSource, true);
  }
  if ($isReadableStreamLocked(stream)) return Promise.$reject($ERR_INVALID_STATE_TypeError("ReadableStream is locked"));

  let result = $tryUseReadableStreamBufferedFastPath(stream, "bytes");

  if (result) {
    return result;
  }

  result = Bun.readableStreamToArray(stream);

  function toBytes(result: unknown[]) {
    switch (result.length) {
      case 0: {
        return new Uint8Array(0);
      }
      case 1: {
        const view = result[0];
        if (ArrayBuffer.isView(view)) {
          const buffer = view.buffer;
          if (buffer.detached) {
            return new Uint8Array(0);
          }
          return new Uint8Array(buffer.slice(view.byteOffset, view.byteOffset + view.byteLength));
        }

        if (view instanceof ArrayBuffer) {
          return view.detached ? new Uint8Array(0) : new Uint8Array(view.slice(0));
        }

        if (view instanceof SharedArrayBuffer) {
          return new Uint8Array(view.slice(0));
        }

        if (typeof view === "string") {
          return new TextEncoder().encode(view);
        }
      }
      default: {
        let anyStrings = false;
        for (const chunk of result) {
          if (typeof chunk === "string") {
            anyStrings = true;
            break;
          }
        }

        if (!anyStrings) {
          return Bun.concatArrayBuffers(result, Infinity, true);
        }

        let totalBytes = 0;
        for (const chunk of result) {
          if (typeof chunk === "string") {
            totalBytes += chunk.length;
          } else if (
            ArrayBuffer.isView(chunk) ||
            chunk instanceof ArrayBuffer ||
            chunk instanceof SharedArrayBuffer
          ) {
            totalBytes += chunk.byteLength;
          }
          if (totalBytes > 0x7fffffff) {
            throw new RangeError("Out of memory");
          }
        }

        const sink = new Bun.ArrayBufferSink();
        sink.start({ asUint8Array: true });

        for (const chunk of result) {
          sink.write(chunk);
        }

        return sink.end() as Uint8Array;
      }
    }
  }

  if ($isPromise(result)) {
    const status = Bun.peek.status(result);
    if (status === "rejected") {
      return result;
    }
    if (status === "fulfilled") {
      result = Bun.peek(result);
    } else {
      return result.then(toBytes);
    }
  }

  return $createFulfilledPromise(toBytes(result));
}

$linkTimeConstant;
export function readableStreamToFormData(
  stream: ReadableStream<ArrayBuffer>,
  contentType: string | ArrayBuffer | ArrayBufferView,
): Promise<FormData> {
  if (!$isReadableStream(stream)) throw $ERR_INVALID_ARG_TYPE("stream", "ReadableStream", typeof stream);
  if ($isReadableStreamLocked(stream)) return Promise.$reject($ERR_INVALID_STATE_TypeError("ReadableStream is locked"));
  return Bun.readableStreamToBlob(stream).then(blob => {
    return FormData.from(blob, contentType);
  });
}

$linkTimeConstant;
export function readableStreamToJSON(stream: ReadableStream): unknown {
  if (!$isReadableStream(stream)) throw $ERR_INVALID_ARG_TYPE("stream", "ReadableStream", typeof stream);
  if ($isReadableStreamLocked(stream)) return Promise.$reject($ERR_INVALID_STATE_TypeError("ReadableStream is locked"));
  let result = $tryUseReadableStreamBufferedFastPath(stream, "json");
  if (result) {
    return result;
  }

  let text = Bun.readableStreamToText(stream);
  if ($isPromise(text)) {
    const status = Bun.peek.status(text);
    if (status === "rejected") {
      return text;
    }
    if (status === "fulfilled") {
      text = Bun.peek(text);
    } else {
      return text.then(globalThis.JSON.parse);
    }
  }
  try {
    return $createFulfilledPromise(globalThis.JSON.parse(text));
  } catch (e) {
    return Promise.$reject(e);
  }
}

$linkTimeConstant;
export function readableStreamToBlob(stream: ReadableStream): Promise<Blob> {
  if (!$isReadableStream(stream)) throw $ERR_INVALID_ARG_TYPE("stream", "ReadableStream", typeof stream);
  if ($isReadableStreamDisturbed(stream)) return Promise.$reject($ERR_INVALID_STATE_TypeError("ReadableStream has already been used"));
  if ($isReadableStreamLocked(stream)) return Promise.$reject($ERR_INVALID_STATE_TypeError("ReadableStream is locked"));

  return (
    $tryUseReadableStreamBufferedFastPath(stream, "blob") ||
    Promise.$resolve(Bun.readableStreamToArray(stream)).then(array => new Blob(array))
  );
}

$linkTimeConstant;
export function readableStreamToBlobWithType(stream: ReadableStream, contentType?: string): Promise<Blob> {
  if (!$isReadableStream(stream)) throw $ERR_INVALID_ARG_TYPE("stream", "ReadableStream", typeof stream);
  if ($isReadableStreamDisturbed(stream)) return Promise.$reject($ERR_INVALID_STATE_TypeError("ReadableStream has already been used"));
  if ($isReadableStreamLocked(stream)) return Promise.$reject($ERR_INVALID_STATE_TypeError("ReadableStream is locked"));

  const promise =
    $tryUseReadableStreamBufferedFastPath(stream, "blob") ||
    Promise.$resolve(Bun.readableStreamToArray(stream)).then(array => new Blob(array));
  if (contentType) {
    return promise.then(blob => blob.slice(0, blob.size, contentType));
  }
  return promise;
}

$linkTimeConstant;
export function createEmptyReadableStream(shouldError?: boolean, reason?: any) {
  var stream = new ReadableStream({
    pull() {},
  } as any);
  if (shouldError) {
    $readableStreamError(stream, reason);
  } else {
    $readableStreamClose(stream);
  }
  return stream;
}

$linkTimeConstant;
export function createUsedReadableStream(closed?: boolean) {
  var stream = new ReadableStream({
    start(c) {
      if (closed !== false) c.close();
    },
  } as any);
  stream.getReader();
  stream.$disturbed = true;
  return stream;
}

$linkTimeConstant;
export function createNativeReadableStream(nativePtr, autoAllocateChunkSize) {
  $assert(nativePtr, "nativePtr must be a valid pointer");
  return new ReadableStream({
    $lazy: true,
    $bunNativePtr: nativePtr,
    autoAllocateChunkSize: autoAllocateChunkSize,
  });
}

export function cancel(this, reason) {
  if (!$isReadableStream(this)) return Promise.$reject($ERR_INVALID_THIS("ReadableStream"));

  if ($isReadableStreamLocked(this)) return Promise.$reject($ERR_INVALID_STATE_TypeError("ReadableStream is locked"));

  return $readableStreamCancel(this, reason);
}

export function getReader(this, options) {
  if (!$isReadableStream(this)) throw $ERR_INVALID_THIS("ReadableStream");

  const mode = $toDictionary(options, {}, "ReadableStream.getReader takes an object as first argument").mode;
  if (mode === undefined) {
    var start_ = $getByIdDirectPrivate(this, "start");
    if (start_) {
      $putByIdDirectPrivate(this, "start", undefined);
      start_();
    }

    return new ReadableStreamDefaultReader(this);
  }
  // String conversion is required by spec, hence double equals.
  if (mode == "byob") {
    return new ReadableStreamBYOBReader(this);
  }

  throw $ERR_INVALID_ARG_VALUE("mode", mode, "byob");
}

export function pipeThrough(this, streams, options) {
  const transforms = streams;

  const readable = transforms["readable"];
  if (!$isReadableStream(readable)) throw $makeTypeError("readable should be ReadableStream");

  const writable = transforms["writable"];
  const internalWritable = $getInternalWritableStream(writable);
  if (!$isWritableStream(internalWritable)) throw $makeTypeError("writable should be WritableStream");

  let preventClose = false;
  let preventAbort = false;
  let preventCancel = false;
  let signal;
  if (!$isUndefinedOrNull(options)) {
    if (!$isObject(options)) throw $makeTypeError("options must be an object");

    preventAbort = !!options["preventAbort"];
    preventCancel = !!options["preventCancel"];
    preventClose = !!options["preventClose"];

    signal = options["signal"];
    if (signal !== undefined && !$isAbortSignal(signal)) throw $makeTypeError("options.signal must be AbortSignal");
  }

  if (!$isReadableStream(this)) throw $ERR_INVALID_THIS("ReadableStream");

  if ($isReadableStreamLocked(this)) throw $ERR_INVALID_STATE_TypeError("ReadableStream is locked");

  if ($isWritableStreamLocked(internalWritable)) throw $makeTypeError("WritableStream is locked");

  const promise = $readableStreamPipeToWritableStream(
    this,
    internalWritable,
    preventClose,
    preventAbort,
    preventCancel,
    signal,
  );
  $markPromiseAsHandled(promise);

  return readable;
}

export function pipeTo(this, destination) {
  if (!$isReadableStream(this)) return Promise.$reject($ERR_INVALID_THIS("ReadableStream"));

  if ($isReadableStreamLocked(this)) return Promise.$reject($ERR_INVALID_STATE_TypeError("ReadableStream is locked"));

  // FIXME: https://bugs.webkit.org/show_bug.cgi?id=159869.
  // Built-in generator should be able to parse function signature to compute the function length correctly.
  let options = $argument(1);

  let preventClose = false;
  let preventAbort = false;
  let preventCancel = false;
  let signal;
  if (!$isUndefinedOrNull(options)) {
    if (!$isObject(options)) return Promise.$reject($makeTypeError("options must be an object"));

    try {
      preventAbort = !!options["preventAbort"];
      preventCancel = !!options["preventCancel"];
      preventClose = !!options["preventClose"];

      signal = options["signal"];
    } catch (e) {
      return Promise.$reject(e);
    }

    if (signal !== undefined && !$isAbortSignal(signal))
      return Promise.$reject(new TypeError("options.signal must be AbortSignal"));
  }

  const internalDestination = $getInternalWritableStream(destination);
  if (!$isWritableStream(internalDestination))
    return Promise.$reject(new TypeError("ReadableStream pipeTo requires a WritableStream"));

  if ($isWritableStreamLocked(internalDestination)) return Promise.$reject(new TypeError("WritableStream is locked"));

  try {
    return $readableStreamPipeToWritableStream(
      this,
      internalDestination,
      preventClose,
      preventAbort,
      preventCancel,
      signal,
    );
  } catch (e) {
    if (this[Symbol.for("bun.webstream.lazyStartFailed")]) {
      return $readableStreamPipeToWritableStream(
        this,
        internalDestination,
        preventClose,
        preventAbort,
        preventCancel,
        signal,
      );
    }
    return Promise.$reject(e);
  }
}

export function tee(this) {
  if (!$isReadableStream(this)) throw $ERR_INVALID_THIS("ReadableStream");

  return $readableStreamTee(this, false);
}

$getter;
export function locked(this) {
  if (!$isReadableStream(this)) throw $makeGetterTypeError("ReadableStream", "locked");

  return $isReadableStreamLocked(this);
}

export function values(this, options) {
  var prototype = ReadableStream.prototype;
  $readableStreamDefineLazyIterators(prototype);
  return prototype.values.$call(this, options);
}

$linkTimeConstant;
export function lazyAsyncIterator(this) {
  var prototype = ReadableStream.prototype;
  $readableStreamDefineLazyIterators(prototype);
  return prototype[globalThis.Symbol.asyncIterator].$call(this);
}

export function from(iterable) {
  const asyncMethod = iterable[globalThis.Symbol.asyncIterator];
  let iterator;
  let isAsync = true;
  if (asyncMethod === undefined || asyncMethod === null) {
    const syncMethod = iterable[globalThis.Symbol.iterator];
    if (syncMethod === undefined || syncMethod === null || typeof syncMethod !== "function") {
      throw $ERR_ARG_NOT_ITERABLE(`${globalThis.String(iterable)} must be iterable`);
    }
    iterator = syncMethod.$call(iterable);
    if (!$isObject(iterator)) {
      throw $ERR_INVALID_STATE_TypeError("Invalid state: The iterator method must return an object");
    }
    isAsync = false;
  } else {
    if (typeof asyncMethod !== "function") {
      throw $ERR_ARG_NOT_ITERABLE(`${globalThis.String(iterable)} must be iterable`);
    }
    iterator = asyncMethod.$call(iterable);
    if (!$isObject(iterator)) {
      throw $ERR_INVALID_STATE_TypeError("Invalid state: The iterator method must return an object");
    }
  }

  const nextMethod = iterator.next;
  return new ReadableStream(
    {
      pull(controller) {
        let nextPromise;
        try {
          const nextResult = nextMethod.$call(iterator);
          if (isAsync) {
            nextPromise = Promise.$resolve(nextResult);
          } else {
            nextPromise = Promise.$resolve(nextResult).$then(iterResult => {
              if (!$isObject(iterResult)) {
                throw new TypeError("The promise returned by the async iterator's next() method must fulfill with an object");
              }
              if (iterResult.done) return iterResult;
              return Promise.$resolve(iterResult.value).$then(value => ({ value, done: false }));
            });
          }
        } catch (e) {
          return Promise.$reject(e);
        }
        return nextPromise.$then(iterResult => {
          if (!$isObject(iterResult)) {
            throw new TypeError("The promise returned by the async iterator's next() method must fulfill with an object");
          }
          if (iterResult.done) {
            controller.close();
          } else {
            controller.enqueue(iterResult.value);
          }
        });
      },
      cancel(reason) {
        let returnPromise;
        try {
          const returnMethod = iterator.return;
          if (returnMethod === undefined || returnMethod === null) {
            return Promise.$resolve(undefined);
          }
          if (typeof returnMethod !== "function") {
            return Promise.$reject(new TypeError("The async iterator's return property must be callable"));
          }
          const returnResult = returnMethod.$call(iterator, reason);
          returnPromise = Promise.$resolve(returnResult);
        } catch (e) {
          return Promise.$reject(e);
        }
        return returnPromise.$then(iterResult => {
          if (!$isObject(iterResult)) {
            throw new TypeError("The promise returned by the async iterator's return() method must fulfill with an object");
          }
          return undefined;
        });
      },
    },
    { highWaterMark: 0 },
  );
}
