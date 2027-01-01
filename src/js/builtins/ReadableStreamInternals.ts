/*
 * Copyright (C) 2015 Canon Inc. All rights reserved.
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

// @internal

export function readableStreamReaderGenericInitialize(reader: ReadableStreamDefaultReader, stream: ReadableStream) {
  $putByIdDirectPrivate(reader, "ownerReadableStream", stream);
  $putByIdDirectPrivate(stream, "reader", reader);
  if ($getByIdDirectPrivate(stream, "state") === $streamReadable)
    $putByIdDirectPrivate(reader, "closedPromiseCapability", $newPromiseCapability(Promise));
  else if ($getByIdDirectPrivate(stream, "state") === $streamClosed)
    $putByIdDirectPrivate(reader, "closedPromiseCapability", {
      promise: Promise.$resolve(),
    });
  else {
    $assert($getByIdDirectPrivate(stream, "state") === $streamErrored);
    $putByIdDirectPrivate(reader, "closedPromiseCapability", {
      promise: $newHandledRejectedPromise($getByIdDirectPrivate(stream, "storedError")),
    });
  }
}

export function privateInitializeReadableStreamDefaultController(
  this: ReadableStreamDefaultController,
  stream: ReadableStream,
  underlyingSource: UnderlyingSource,
  size: QueuingStrategySize,
  highWaterMark: QueuingStrategyHighWaterMark,
) {
  if (!$isReadableStream(stream)) throw new TypeError("ReadableStreamDefaultController needs a ReadableStream");

  // readableStreamController is initialized with null value.
  if ($getByIdDirectPrivate(stream, "readableStreamController") !== null)
    throw new TypeError("ReadableStream already has a controller");

  $putByIdDirectPrivate(this, "controlledReadableStream", stream);
  $putByIdDirectPrivate(this, "underlyingSource", underlyingSource);
  $putByIdDirectPrivate(this, "queue", $newQueue());
  $putByIdDirectPrivate(this, "started", -1);
  $putByIdDirectPrivate(this, "closeRequested", false);
  $putByIdDirectPrivate(this, "pullAgain", false);
  $putByIdDirectPrivate(this, "pulling", false);
  $putByIdDirectPrivate(this, "strategy", $validateAndNormalizeQueuingStrategy(size, highWaterMark));

  return this;
}

export function readableStreamDefaultControllerError(controller, error) {
  if (!controller) return;
  const stream = $getByIdDirectPrivate(controller, "controlledReadableStream");
  if (!$isObject(stream) || $getByIdDirectPrivate(stream, "state") !== $streamReadable) return;
  $putByIdDirectPrivate(controller, "queue", $newQueue());

  $readableStreamError(stream, error);
}

export function readableStreamPipeTo(stream, sink) {
  $assert($isReadableStream(stream));

  const reader = new ReadableStreamDefaultReader(stream);

  $getByIdDirectPrivate(reader, "closedPromiseCapability").promise.$then(
    () => {},
    e => {
      sink.error(e);
    },
  );

  function doPipe() {
    $readableStreamDefaultReaderRead(reader).$then(
      function (result) {
        if (result.done) {
          sink.close();
          return;
        }
        try {
          sink.enqueue(result.value);
        } catch {
          sink.error("ReadableStream chunk enqueueing in the sink failed");
          return;
        }
        doPipe();
      },
      function (e) {
        sink.error(e);
      },
    );
  }
  doPipe();
}

export function acquireReadableStreamDefaultReader(stream) {
  var start = $getByIdDirectPrivate(stream, "start");
  if (start) {
    $putByIdDirectPrivate(stream, "start", undefined);
    start.$call(stream);
  }

  return new ReadableStreamDefaultReader(stream);
}

// https://streams.spec.whatwg.org/#set-up-readable-stream-default-controller, starting from step 6.
// The other part is implemented in privateInitializeReadableStreamDefaultController.
export function setupReadableStreamDefaultController(
  stream,
  underlyingSource,
  size,
  highWaterMark,
  startMethod,
  pullMethod,
  cancelMethod,
) {
  const controller = new ReadableStreamDefaultController(
    stream,
    underlyingSource,
    size,
    highWaterMark,
    $isReadableStream,
  );

  var asyncContext = stream.$asyncContext;
  const pullAlgorithm =
    pullMethod === undefined ? () => undefined : () => pullMethod.$call(underlyingSource, controller);
  const cancelAlgorithm = asyncContext
    ? reason => {
        var prev = $getInternalField($asyncContext, 0);
        $putInternalField($asyncContext, 0, asyncContext);
        // this does not throw, but can returns a rejected promise
        var result = $promiseInvokeOrNoopMethod(underlyingSource, cancelMethod, [reason]);
        $putInternalField($asyncContext, 0, prev);
        return result;
      }
    : reason => $promiseInvokeOrNoopMethod(underlyingSource, cancelMethod, [reason]);

  $putByIdDirectPrivate(controller, "pullAlgorithm", pullAlgorithm);
  $putByIdDirectPrivate(controller, "cancelAlgorithm", cancelAlgorithm);
  $putByIdDirectPrivate(controller, "pull", $readableStreamDefaultControllerPull);
  $putByIdDirectPrivate(controller, "cancel", $readableStreamDefaultControllerCancel);
  $putByIdDirectPrivate(stream, "readableStreamController", controller);

  $readableStreamDefaultControllerStart(controller);
}

export function createReadableStreamController(stream, underlyingSource, strategy) {
  const type = underlyingSource.type;
  const typeString = $toString(type);

  if (typeString === "bytes") {
    // if (!$readableByteStreamAPIEnabled())
    //     $throwTypeError("ReadableByteStreamController is not implemented");

    if (strategy.highWaterMark === undefined) strategy.highWaterMark = 0;
    if (strategy.size !== undefined) $throwRangeError("Strategy for a ReadableByteStreamController cannot have a size");

    $putByIdDirectPrivate(
      stream,
      "readableStreamController",
      new ReadableByteStreamController(stream, underlyingSource, strategy.highWaterMark, $isReadableStream),
    );
  } else if (typeString === "direct") {
    var highWaterMark = strategy?.highWaterMark;
    $initializeArrayBufferStream.$call(stream, underlyingSource, highWaterMark);
  } else if (type === undefined) {
    if (strategy.highWaterMark === undefined) strategy.highWaterMark = 1;

    $setupReadableStreamDefaultController(
      stream,
      underlyingSource,
      strategy.size,
      strategy.highWaterMark,
      underlyingSource.start,
      underlyingSource.pull,
      underlyingSource.cancel,
    );
  } else
    throw new RangeError(
      `'${typeString}' is not a valid underlying source 'type'; expected "bytes", "direct", or undefined`,
    );
}

export function readableStreamDefaultControllerStart(controller) {
  if ($getByIdDirectPrivate(controller, "started") !== -1) return;

  const underlyingSource = $getByIdDirectPrivate(controller, "underlyingSource");
  const startMethod = underlyingSource.start;
  $putByIdDirectPrivate(controller, "started", 0);

  const onFulfilled = () => {
    $putByIdDirectPrivate(controller, "started", 1);
    $assert(!$getByIdDirectPrivate(controller, "pulling"));
    $assert(!$getByIdDirectPrivate(controller, "pullAgain"));
    $readableStreamDefaultControllerCallPullIfNeeded(controller);
  };
  const onRejected = error => {
    $readableStreamDefaultControllerError(controller, error);
  };

  if (startMethod === undefined) {
    Promise.$resolve().$then(onFulfilled, onRejected);
    return;
  }

  const startResult = startMethod.$apply(underlyingSource, [controller]);
  if ($isPromise(startResult)) {
    startResult.then(onFulfilled, onRejected);
    return;
  }

  $shieldingPromiseResolve(startResult).$then(onFulfilled, onRejected);
}

// FIXME: Replace readableStreamPipeTo by below function.
// This method implements the latest https://streams.spec.whatwg.org/#readable-stream-pipe-to.
export function readableStreamPipeToWritableStream(
  source,
  destination,
  preventClose,
  preventAbort,
  preventCancel,
  signal,
) {
  // const isDirectStream = !!$getByIdDirectPrivate(source, "start");

  $assert($isReadableStream(source));
  $assert($isWritableStream(destination));
  $assert(!$isReadableStreamLocked(source));
  $assert(!$isWritableStreamLocked(destination));
  $assert(signal === undefined || $isAbortSignal(signal));

  if ($getByIdDirectPrivate(source, "underlyingByteSource") !== undefined)
    return Promise.$reject("Piping to a readable bytestream is not supported");

  let pipeState: any = {
    source: source,
    destination: destination,
    preventAbort: preventAbort,
    preventCancel: preventCancel,
    preventClose: preventClose,
    signal: signal,
  };

  pipeState.reader = $acquireReadableStreamDefaultReader(source);
  pipeState.writer = $acquireWritableStreamDefaultWriter(destination);

  source.$disturbed = true;

  pipeState.shuttingDown = false;
  pipeState.promiseCapability = $newPromiseCapability(Promise);
  pipeState.pendingReadPromiseCapability = $newPromiseCapability(Promise);
  pipeState.pendingReadPromiseCapability.resolve.$call();
  pipeState.pendingWritePromise = Promise.$resolve();

  if (signal !== undefined) {
    const algorithm = reason => {
      pipeState.pendingReadPromiseCapability.resolve.$call(undefined, false);
      $pipeToShutdownWithAction(
        pipeState,
        () => {
          const shouldAbortDestination =
            !pipeState.preventAbort && $getByIdDirectPrivate(pipeState.destination, "state") === "writable";
          const promiseDestination = shouldAbortDestination
            ? $writableStreamAbort(pipeState.destination, reason)
            : Promise.$resolve();

          const shouldAbortSource =
            !pipeState.preventCancel && $getByIdDirectPrivate(pipeState.source, "state") === $streamReadable;
          const promiseSource = shouldAbortSource
            ? $readableStreamCancel(pipeState.source, reason)
            : Promise.$resolve();

          let promiseCapability = $newPromiseCapability(Promise);
          let shouldWait = true;
          let handleResolvedPromise = () => {
            if (shouldWait) {
              shouldWait = false;
              return;
            }
            promiseCapability.resolve.$call();
          };
          let handleRejectedPromise = e => {
            promiseCapability.reject.$call(undefined, e);
          };
          promiseDestination.$then(handleResolvedPromise, handleRejectedPromise);
          promiseSource.$then(handleResolvedPromise, handleRejectedPromise);
          return promiseCapability.promise;
        },
        reason,
      );
    };
    const abortAlgorithmIdentifier = (pipeState.abortAlgorithmIdentifier = $addAbortAlgorithmToSignal(
      signal,
      algorithm,
    ));

    if (!abortAlgorithmIdentifier) return pipeState.promiseCapability.promise;
    pipeState.signal = signal;
  }

  $pipeToErrorsMustBePropagatedForward(pipeState);
  $pipeToErrorsMustBePropagatedBackward(pipeState);
  $pipeToClosingMustBePropagatedForward(pipeState);
  $pipeToClosingMustBePropagatedBackward(pipeState);

  $pipeToLoop(pipeState);

  return pipeState.promiseCapability.promise;
}

export function pipeToLoop(pipeState) {
  if (pipeState.shuttingDown) return;

  $pipeToDoReadWrite(pipeState).$then(result => {
    if (result) $pipeToLoop(pipeState);
  });
}

export function pipeToDoReadWrite(pipeState) {
  $assert(!pipeState.shuttingDown);

  pipeState.pendingReadPromiseCapability = $newPromiseCapability(Promise);
  $writableStreamDefaultWriterGetReadyPromise(pipeState.writer).$then(
    () => {
      if (pipeState.shuttingDown) {
        pipeState.pendingReadPromiseCapability.resolve.$call(undefined, false);
        return;
      }

      $readableStreamDefaultReaderRead(pipeState.reader).$then(
        result => {
          const canWrite = !result.done && $getByIdDirectPrivate(pipeState.writer, "stream") !== undefined;
          pipeState.pendingReadPromiseCapability.resolve.$call(undefined, canWrite);
          if (!canWrite) return;

          pipeState.pendingWritePromise = $writableStreamDefaultWriterWrite(pipeState.writer, result.value).$then(
            undefined,
            () => {},
          );
        },
        _e => {
          pipeState.pendingReadPromiseCapability.resolve.$call(undefined, false);
        },
      );
    },
    _e => {
      pipeState.pendingReadPromiseCapability.resolve.$call(undefined, false);
    },
  );
  return pipeState.pendingReadPromiseCapability.promise;
}

export function pipeToErrorsMustBePropagatedForward(pipeState) {
  const action = () => {
    pipeState.pendingReadPromiseCapability.resolve.$call(undefined, false);
    const error = $getByIdDirectPrivate(pipeState.source, "storedError");
    if (!pipeState.preventAbort) {
      $pipeToShutdownWithAction(pipeState, () => $writableStreamAbort(pipeState.destination, error), error);
      return;
    }
    $pipeToShutdown(pipeState, error);
  };

  if ($getByIdDirectPrivate(pipeState.source, "state") === $streamErrored) {
    action();
    return;
  }

  $getByIdDirectPrivate(pipeState.reader, "closedPromiseCapability").promise.$then(undefined, action);
}

export function pipeToErrorsMustBePropagatedBackward(pipeState) {
  const action = () => {
    const error = $getByIdDirectPrivate(pipeState.destination, "storedError");
    if (!pipeState.preventCancel) {
      $pipeToShutdownWithAction(pipeState, () => $readableStreamCancel(pipeState.source, error), error);
      return;
    }
    $pipeToShutdown(pipeState, error);
  };
  if ($getByIdDirectPrivate(pipeState.destination, "state") === "errored") {
    action();
    return;
  }
  $getByIdDirectPrivate(pipeState.writer, "closedPromise").promise.$then(undefined, action);
}

export function pipeToClosingMustBePropagatedForward(pipeState) {
  const action = () => {
    pipeState.pendingReadPromiseCapability.resolve.$call(undefined, false);
    // const error = $getByIdDirectPrivate(pipeState.source, "storedError");
    if (!pipeState.preventClose) {
      $pipeToShutdownWithAction(pipeState, () =>
        $writableStreamDefaultWriterCloseWithErrorPropagation(pipeState.writer),
      );
      return;
    }
    $pipeToShutdown(pipeState);
  };
  if ($getByIdDirectPrivate(pipeState.source, "state") === $streamClosed) {
    action();
    return;
  }
  $getByIdDirectPrivate(pipeState.reader, "closedPromiseCapability").promise.$then(action, () => {});
}

export function pipeToClosingMustBePropagatedBackward(pipeState) {
  if (
    !$writableStreamCloseQueuedOrInFlight(pipeState.destination) &&
    $getByIdDirectPrivate(pipeState.destination, "state") !== "closed"
  )
    return;

  // $assert no chunks have been read/written

  const error = new TypeError("closing is propagated backward");
  if (!pipeState.preventCancel) {
    $pipeToShutdownWithAction(pipeState, () => $readableStreamCancel(pipeState.source, error), error);
    return;
  }
  $pipeToShutdown(pipeState, error);
}

export function pipeToShutdownWithAction(pipeState, action) {
  if (pipeState.shuttingDown) return;

  pipeState.shuttingDown = true;

  const hasError = arguments.length > 2;
  const error = arguments[2];
  const finalize = () => {
    const promise = action();
    promise.$then(
      () => {
        if (hasError) $pipeToFinalize(pipeState, error);
        else $pipeToFinalize(pipeState);
      },
      e => {
        $pipeToFinalize(pipeState, e);
      },
    );
  };

  if (
    $getByIdDirectPrivate(pipeState.destination, "state") === "writable" &&
    !$writableStreamCloseQueuedOrInFlight(pipeState.destination)
  ) {
    pipeState.pendingReadPromiseCapability.promise.$then(
      () => {
        pipeState.pendingWritePromise.$then(finalize, finalize);
      },
      e => $pipeToFinalize(pipeState, e),
    );
    return;
  }

  finalize();
}

export function pipeToShutdown(pipeState) {
  if (pipeState.shuttingDown) return;

  pipeState.shuttingDown = true;

  const hasError = arguments.length > 1;
  const error = arguments[1];
  const finalize = () => {
    if (hasError) $pipeToFinalize(pipeState, error);
    else $pipeToFinalize(pipeState);
  };

  if (
    $getByIdDirectPrivate(pipeState.destination, "state") === "writable" &&
    !$writableStreamCloseQueuedOrInFlight(pipeState.destination)
  ) {
    pipeState.pendingReadPromiseCapability.promise.$then(
      () => {
        pipeState.pendingWritePromise.$then(finalize, finalize);
      },
      e => $pipeToFinalize(pipeState, e),
    );
    return;
  }
  finalize();
}

export function pipeToFinalize(pipeState) {
  $writableStreamDefaultWriterRelease(pipeState.writer);
  $readableStreamReaderGenericRelease(pipeState.reader);

  const signal = pipeState.signal;
  if (signal) $removeAbortAlgorithmFromSignal(signal, pipeState.abortAlgorithmIdentifier);

  if (arguments.length > 1) pipeState.promiseCapability.reject.$call(undefined, arguments[1]);
  else pipeState.promiseCapability.resolve.$call();
}

const enum TeeStateFlags {
  canceled1 = 1 << 0,
  canceled2 = 1 << 1,
  reading = 1 << 2,
  closedOrErrored = 1 << 3,
  readAgain = 1 << 4,
}

export function readableStreamTee(stream, shouldClone) {
  $assert($isReadableStream(stream));
  $assert(typeof shouldClone === "boolean");

  var start_ = $getByIdDirectPrivate(stream, "start");
  if (start_) {
    $putByIdDirectPrivate(stream, "start", undefined);
    start_();
  }

  const reader = new $ReadableStreamDefaultReader(stream);

  const teeState = {
    stream,
    flags: 0,
    reason1: undefined,
    reason2: undefined,
    branch1Source: undefined,
    branch2Source: undefined,
    branch1: undefined,
    branch2: undefined,
    cancelPromiseCapability: $newPromiseCapability(Promise),
  };

  const pullFunction = $readableStreamTeePullFunction(teeState, reader, shouldClone);

  const branch1Source = {
    $pull: pullFunction,
    $cancel: $readableStreamTeeBranch1CancelFunction(teeState, stream),
  };

  const branch2Source = {
    $pull: pullFunction,
    $cancel: $readableStreamTeeBranch2CancelFunction(teeState, stream),
  };

  const branch1 = new $ReadableStream(branch1Source);
  const branch2 = new $ReadableStream(branch2Source);

  $getByIdDirectPrivate(reader, "closedPromiseCapability").promise.$then(undefined, function (e) {
    const flags = teeState.flags;
    if (flags & TeeStateFlags.closedOrErrored) return;
    if (branch1.$readableStreamController) $readableStreamDefaultControllerError(branch1.$readableStreamController, e);
    if (branch2.$readableStreamController) $readableStreamDefaultControllerError(branch2.$readableStreamController, e);
    teeState.flags |= TeeStateFlags.closedOrErrored;

    if (teeState.flags & (TeeStateFlags.canceled1 | TeeStateFlags.canceled2))
      teeState.cancelPromiseCapability.resolve.$call();
  });

  // Additional fields compared to the spec, as they are needed within pull/cancel functions.
  teeState.branch1 = branch1;
  teeState.branch2 = branch2;

  return [branch1, branch2];
}

export function readableStreamTeePullFunction(teeState, reader, shouldClone) {
  "use strict";

  const pullAlgorithm = function () {
    if (teeState.flags & TeeStateFlags.closedOrErrored) {
      return Promise.$resolve();
    }
    if (teeState.flags & TeeStateFlags.reading) {
      teeState.flags |= TeeStateFlags.readAgain;
      return Promise.$resolve();
    }
    teeState.flags |= TeeStateFlags.reading;
    $Promise.prototype.$then.$call(
      $readableStreamDefaultReaderRead(reader),
      function (result) {
        if (teeState.flags & TeeStateFlags.closedOrErrored) {
          teeState.flags &= ~TeeStateFlags.reading;
          return;
        }
        $assert($isObject(result));
        $assert(typeof result.done === "boolean");
        const { done, value } = result;
        if (done) {
          // close steps.
          teeState.flags &= ~TeeStateFlags.reading;
          if (
            !(teeState.flags & TeeStateFlags.canceled1) &&
            $readableStreamDefaultControllerCanCloseOrEnqueue(teeState.branch1.$readableStreamController)
          )
            $readableStreamDefaultControllerClose(teeState.branch1.$readableStreamController);
          if (
            !(teeState.flags & TeeStateFlags.canceled2) &&
            $readableStreamDefaultControllerCanCloseOrEnqueue(teeState.branch2.$readableStreamController)
          )
            $readableStreamDefaultControllerClose(teeState.branch2.$readableStreamController);
          if (!(teeState.flags & TeeStateFlags.canceled1) || !(teeState.flags & TeeStateFlags.canceled2))
            teeState.cancelPromiseCapability.resolve.$call();
          return;
        }
        // chunk steps.
        teeState.flags &= ~TeeStateFlags.readAgain;
        let chunk1 = value;
        let chunk2 = value;
        if (!(teeState.flags & TeeStateFlags.canceled2) && shouldClone) {
          try {
            chunk2 = $structuredCloneForStream(value);
          } catch (e) {
            $readableStreamDefaultControllerError(teeState.branch1.$readableStreamController, e);
            $readableStreamDefaultControllerError(teeState.branch2.$readableStreamController, e);
            $readableStreamCancel(teeState.stream, e).$then(
              teeState.cancelPromiseCapability.resolve,
              teeState.cancelPromiseCapability.reject,
            );
            return;
          }
        }
        if (
          !(teeState.flags & TeeStateFlags.canceled1) &&
          $readableStreamDefaultControllerCanCloseOrEnqueue(teeState.branch1.$readableStreamController)
        )
          $readableStreamDefaultControllerEnqueue(teeState.branch1.$readableStreamController, chunk1);
        if (
          !(teeState.flags & TeeStateFlags.canceled2) &&
          $readableStreamDefaultControllerCanCloseOrEnqueue(teeState.branch2.$readableStreamController)
        )
          $readableStreamDefaultControllerEnqueue(teeState.branch2.$readableStreamController, chunk2);
        teeState.flags &= ~TeeStateFlags.reading;

        Promise.$resolve().$then(() => {
          if (!(teeState.flags & TeeStateFlags.closedOrErrored) && teeState.flags & TeeStateFlags.readAgain)
            pullAlgorithm();
        });
      },
      () => {
        // error steps.
        teeState.flags &= ~TeeStateFlags.reading;
      },
    );
    return Promise.$resolve();
  };
  return pullAlgorithm;
}

export function readableStreamTeeBranch1CancelFunction(teeState, stream) {
  return function (r) {
    teeState.flags |= TeeStateFlags.canceled1;
    teeState.reason1 = r;
    if (teeState.flags & TeeStateFlags.canceled2) {
      Promise.$resolve().$then(() => {
        $readableStreamCancel(stream, [teeState.reason1, teeState.reason2]).$then(
          teeState.cancelPromiseCapability.resolve,
          teeState.cancelPromiseCapability.reject,
        );
      });
    }
    return teeState.cancelPromiseCapability.promise;
  };
}

export function readableStreamTeeBranch2CancelFunction(teeState, stream) {
  return function (r) {
    teeState.flags |= TeeStateFlags.canceled2;
    teeState.reason2 = r;
    if (teeState.flags & TeeStateFlags.canceled1) {
      Promise.$resolve().$then(() => {
        $readableStreamCancel(stream, [teeState.reason1, teeState.reason2]).$then(
          teeState.cancelPromiseCapability.resolve,
          teeState.cancelPromiseCapability.reject,
        );
      });
    }
    return teeState.cancelPromiseCapability.promise;
  };
}

$alwaysInline = true;
export function isReadableStream(stream) {
  // Spec tells to return true only if stream has a readableStreamController internal slot.
  // However, since it is a private slot, it cannot be checked using hasOwnProperty().
  // Therefore, readableStreamController is initialized with null value.
  return $isObject(stream) && $getByIdDirectPrivate(stream, "readableStreamController") !== undefined;
}

$alwaysInline = true;
export function isReadableStreamDefaultReader(reader) {
  // Spec tells to return true only if reader has a readRequests internal slot.
  // However, since it is a private slot, it cannot be checked using hasOwnProperty().
  // Since readRequests is initialized with an empty array, the following test is ok.
  return $isObject(reader) && !!$getByIdDirectPrivate(reader, "readRequests");
}

$alwaysInline = true;
export function isReadableStreamDefaultController(controller) {
  // Spec tells to return true only if controller has an underlyingSource internal slot.
  // However, since it is a private slot, it cannot be checked using hasOwnProperty().
  // underlyingSource is obtained in ReadableStream constructor: if undefined, it is set
  // to an empty object. Therefore, following test is ok.
  return $isObject(controller) && $getByIdDirectPrivate(controller, "underlyingSource") !== undefined;
}

export function readDirectStream(stream, sink, underlyingSource) {
  var closePromise;
  var closeError;
  var hasCloseError = false;
  $putByIdDirectPrivate(stream, "underlyingSource", null); // doing this causes isReadableStreamDefaultController to return false
  $putByIdDirectPrivate(stream, "start", undefined);
  function close(s, reason, isAbort) {
    if (isAbort && underlyingSource?.$abort) {
      try {
        var prom = underlyingSource.$abort();
        if ($isPromise(prom)) {
          $markPromiseAsHandled(prom);
        }
        if (prom && typeof prom.then === "function") {
          prom.then(
            () => {},
            () => {},
          );
        }
      } catch {}
    } else if (isAbort) {
      const cancelFn = underlyingSource?.cancel;
      if (cancelFn) {
        try {
          var prom = cancelFn.$call(underlyingSource, reason);
          if ($isPromise(prom)) {
            $markPromiseAsHandled(prom);
          }
          if (prom && typeof prom.then === "function") {
            prom.then(
              () => {},
              () => {},
            );
          }
        } catch {}
      }
    }
    underlyingSource = undefined;

    if (s) {
      $putByIdDirectPrivate(s, "asyncContext", undefined);
      $putByIdDirectPrivate(s, "underlyingSource", undefined);
      $putByIdDirectPrivate(s, "start", undefined);
      $putByIdDirectPrivate(s, "readableStreamController", null);
      s.$bunNativePtr = -1;
      s.$disturbed = true;
      const isClosedPromise = s[Symbol.for("nodejs.webstream.isClosedPromise")];
      if (reason) {
        $putByIdDirectPrivate(s, "state", $streamErrored);
        $putByIdDirectPrivate(s, "storedError", reason);
        if (isClosedPromise?.reject) {
          isClosedPromise.reject.$call(undefined, reason);
          $markPromiseAsHandled(isClosedPromise.promise);
        } else if (!isClosedPromise) {
          const p = Promise.$reject(reason);
          $markPromiseAsHandled(p);
          s[Symbol.for("nodejs.webstream.isClosedPromise")] = { promise: p };
        }
      } else {
        $putByIdDirectPrivate(s, "state", $streamClosed);
        if (isClosedPromise?.resolve) {
          isClosedPromise.resolve.$call();
        }
      }
      stream = undefined;
    }
    if (closePromise) {
      if (reason) {
        $rejectPromise(closePromise, reason);
        $markPromiseAsHandled(closePromise);
      } else {
        $resolvePromise(closePromise, undefined);
      }
      closePromise = undefined;
    } else if (reason) {
      hasCloseError = true;
      closeError = reason;
    }
  }

  if (!underlyingSource.pull) {
    close();
    return;
  }

  if (!$isCallable(underlyingSource.pull)) {
    close();
    $throwTypeError("pull is not a function");
    return;
  }
  $putByIdDirectPrivate(stream, "readableStreamController", sink);
  const highWaterMark = $getByIdDirectPrivate(stream, "highWaterMark");
  sink.start({
    highWaterMark: !highWaterMark || highWaterMark < 64 ? 64 : highWaterMark,
  });

  $startDirectStream.$call(sink, stream, underlyingSource.pull, close, stream.$asyncContext);

  $putByIdDirectPrivate(stream, "reader", {});

  var maybePromise;
  try {
    maybePromise = underlyingSource.pull(sink);
  } catch (e) {
    close(stream, e, false);
    sink = undefined;
    if (hasCloseError) {
      const rejected = Promise.$reject(closeError);
      $markPromiseAsHandled(rejected);
      return rejected;
    }
    return;
  }
  sink = undefined;
  if (hasCloseError) {
    if (maybePromise && $isPromise(maybePromise)) {
      $markPromiseAsHandled(maybePromise);
    }
    const rejected = Promise.$reject(closeError);
    $markPromiseAsHandled(rejected);
    return rejected;
  }
  if (!stream || $getByIdDirectPrivate(stream, "state") !== $streamReadable) {
    if (maybePromise && $isPromise(maybePromise)) {
      $markPromiseAsHandled(maybePromise);
    }
    return undefined;
  }
  closePromise = $newPromise();
  if (maybePromise && $isPromise(maybePromise)) {
    maybePromise.$then(
      () => close(stream, undefined, false),
      e => close(stream, e, false),
    );
  }
  return closePromise;
}

$linkTimeConstant;
export function assignToStream(stream, sink) {
  if ($isReadableStreamLocked(stream)) {
    throw $ERR_INVALID_STATE_TypeError("ReadableStream is locked");
  }
  // The stream is either a direct stream or a "default" JS stream
  var underlyingSource = $getByIdDirectPrivate(stream, "underlyingSource");

  // we know it's a direct stream when $underlyingSource is set
  if (underlyingSource) {
    try {
      return $readDirectStream(stream, sink, underlyingSource);
    } finally {
      underlyingSource = undefined;
      stream = undefined;
      sink = undefined;
    }
  }

  return $readStreamIntoSink(stream, sink, true);
}

$linkTimeConstant;
export function assignStreamIntoResumableSink(stream, sink) {
  const highWaterMark = $getByIdDirectPrivate(stream, "highWaterMark") || 0;
  let error: Error | null = null;
  let reading = false;
  let closed = false;
  let reader: ReadableStreamDefaultReader | undefined;

  function releaseReader() {
    if (reader) {
      try {
        reader.releaseLock();
      } catch {}
      reader = undefined;
    }
    if (stream) {
      if (!error) {
        stream.$bunNativePtr = -1;
      }
      stream.$disturbed = true;
    }
    sink = undefined;
    if (stream) {
      var streamState = $getByIdDirectPrivate(stream, "state");
      // make it easy for this to be GC'd
      // but don't do property transitions
      var readableStreamController = $getByIdDirectPrivate(stream, "readableStreamController");
      if (readableStreamController) {
        if ($getByIdDirectPrivate(readableStreamController, "underlyingSource"))
          $putByIdDirectPrivate(readableStreamController, "underlyingSource", null);
        if ($getByIdDirectPrivate(readableStreamController, "controlledReadableStream"))
          $putByIdDirectPrivate(readableStreamController, "controlledReadableStream", null);

        $putByIdDirectPrivate(stream, "readableStreamController", null);
        if ($getByIdDirectPrivate(stream, "underlyingSource")) $putByIdDirectPrivate(stream, "underlyingSource", null);
        readableStreamController = undefined;
      }

      if (stream && !error && streamState !== $streamClosed && streamState !== $streamErrored) {
        $readableStreamCloseIfPossible(stream);
      }
      $putByIdDirectPrivate(stream, "reader", undefined);
      stream = undefined;
    }
  }
  function endSink(...args: any[]) {
    try {
      sink?.end(...args);
    } catch {} // should never throw
    releaseReader();
  }

  try {
    // always call start even if reader throws

    sink.start({ highWaterMark });

    var underlyingSource = $getByIdDirectPrivate(stream, "underlyingSource");
    if (underlyingSource) {
      $putByIdDirectPrivate(stream, "underlyingSource", null);
      $putByIdDirectPrivate(stream, "start", undefined);

      if (!underlyingSource.pull) {
        closed = true;
        queueMicrotask(endSink);
        return;
      }

      if (!$isCallable(underlyingSource.pull)) {
        $throwTypeError("pull is not a function");
      }

      let paused = false;
      let drainResolve: (() => void) | undefined;
      let inPull = false;

      function closeDirect(reason?: any) {
        if (closed) return;
        closed = true;
        if (reason) {
          error = reason;
        }
        drainResolve?.();
        drainResolve = undefined;
        const finish = reason ? endSink.bind(null, reason) : endSink;
        if (inPull) {
          queueMicrotask(finish);
        } else {
          finish();
        }
      }

      const controller = {
        write(chunk) {
          if (closed) return 0;
          const len = typeof chunk === "string" ? chunk.length : (chunk?.byteLength ?? 0);
          const ok = sink?.write(chunk);
          if (!ok) {
            paused = true;
            return new Promise(resolve => {
              const prev = drainResolve;
              drainResolve = () => {
                prev?.();
                resolve(len);
              };
            });
          }
          return len;
        },
        flush(wait) {
          if (closed) {
            return wait ? Promise.$resolve(0) : 0;
          }
          if (wait && paused) {
            return new Promise(resolve => {
              const prev = drainResolve;
              drainResolve = () => {
                prev?.();
                resolve(0);
              };
            });
          }
          return wait ? Promise.$resolve(0) : 0;
        },
        close: closeDirect,
        end() {
          closeDirect();
          return Promise.$resolve(0);
        },
        error(reason) {
          closeDirect(reason);
        },
      };

      $putByIdDirectPrivate(stream, "readableStreamController", controller);
      $putByIdDirectPrivate(stream, "reader", {});

      function onDrain() {
        paused = false;
        drainResolve?.();
        drainResolve = undefined;
      }

      function onCancel(_, reason: Error | null) {
        if (closed) return;
        closed = true;
        drainResolve?.();
        drainResolve = undefined;
        if (underlyingSource) {
          const cancelFn = underlyingSource.$abort ?? underlyingSource.cancel;
          if (typeof cancelFn === "function") {
            try {
              const cancelPromise = cancelFn.$call(underlyingSource, reason);
              if ($isPromise(cancelPromise)) $markPromiseAsHandled(cancelPromise);
              if (cancelPromise && typeof cancelPromise.then === "function") {
                cancelPromise.then(
                  () => {},
                  () => {},
                );
              }
            } catch {}
          }
          underlyingSource = undefined;
        }
        releaseReader();
      }

      sink.setHandlers(onDrain, onCancel);

      let maybePromise;
      inPull = true;
      try {
        maybePromise = underlyingSource.pull(controller);
      } finally {
        inPull = false;
      }

      if (maybePromise && $isPromise(maybePromise)) {
        maybePromise.$then(
          () => {
            if (!closed) {
              closed = true;
              drainResolve?.();
              drainResolve = undefined;
              endSink();
            }
          },
          (e: any) => {
            if (!closed) {
              error = e;
              closed = true;
              drainResolve?.();
              drainResolve = undefined;
              endSink(e);
            }
          },
        );
      }
      return;
    }

    reader = stream.getReader();

    async function drainReaderIntoSink() {
      if (error || closed || reading) return;
      reading = true;

      try {
        while (true) {
          var { value, done } = await reader!.read();
          if (closed) break;

          if (done) {
            closed = true;
            // lets cover just in case we have a value when done is true
            // this shouldn't happen but just in case
            if (value) {
              sink.write(value);
            }
            // clean end
            return endSink();
          }

          if (value) {
            // write returns false under backpressure
            if (!sink.write(value)) {
              break;
            }
          }
        }
      } catch (e: any) {
        error = e;
        closed = true;
        try {
          const prom = stream?.cancel(e);
          if ($isPromise(prom)) {
            $markPromiseAsHandled(prom);
          }
        } catch {}
        // end with the error NT so we can simplify the flow to only listen to end
        queueMicrotask(endSink.bind(null, e));
      } finally {
        reading = false;
      }
    }

    // Native ResumableSink invokes this as (undefined, reason) — see
    // ResumableSink.cancel in ResumableSink.zig. The first slot is unused
    // here (we close over `stream`), but the parameter is required so the
    // abort reason lands in the right argument.
    function cancelStream(_, reason: Error | null) {
      if (closed) return;
      let wasClosed = closed;
      closed = true;
      if (stream && !error && !wasClosed && stream.$state !== $streamClosed) {
        const cancelPromise = $readableStreamCancel(stream, reason);
        if ($isPromise(cancelPromise)) $markPromiseAsHandled(cancelPromise);
      }
      releaseReader();
    }
    // drain is called when the backpressure is release so we can continue draining
    // cancel is called if closed or errored by the other side
    sink.setHandlers(drainReaderIntoSink, cancelStream);

    drainReaderIntoSink();
  } catch (e: any) {
    error = e;
    closed = true;
    // end with the error
    queueMicrotask(endSink.bind(null, e));
  }
}

export async function readStreamIntoSink(stream: ReadableStream, sink, isNative, releaseLock) {
  var didClose = false;
  var didThrow = false;
  var started = false;
  var gotReader = false;
  const highWaterMark = $getByIdDirectPrivate(stream, "highWaterMark") || 0;

  try {
    var reader = stream.getReader();
    gotReader = true;
    var many = reader.readMany();
    function onSinkClose(stream, reason) {
      if (!didThrow && !didClose && stream && stream.$state !== $streamClosed) {
        const cancelPromise = $readableStreamCancel(stream, reason);
        if ($isPromise(cancelPromise)) $markPromiseAsHandled(cancelPromise);
      }
    }

    if (many && $isPromise(many)) {
      // Some time may pass before this Promise is fulfilled. The sink may
      // abort, for example. So we have to start it, if only so that we can
      // receive a notification when it closes or cancels.
      // https://github.com/oven-sh/bun/issues/6758
      if (isNative) $startDirectStream.$call(sink, stream, undefined, onSinkClose, stream.$asyncContext);
      sink.start({ highWaterMark });
      started = true;

      many = await many;
    }
    if (many.done) {
      didClose = true;
      return sink.end();
    }

    if (!started) {
      if (isNative) $startDirectStream.$call(sink, stream, undefined, onSinkClose, stream.$asyncContext);
      sink.start({ highWaterMark });
    }

    for (var i = 0, values = many.value, length = many.value.length; i < length; i++) {
      var written = sink.write(values[i]);
      if ($isPromise(written)) {
        await written;
      }
    }

    var streamState = $getByIdDirectPrivate(stream, "state");
    if (streamState === $streamClosed) {
      didClose = true;
      return sink.end();
    }

    while (true) {
      var { value, done } = await reader.read();
      if (done) {
        didClose = true;
        return sink.end();
      }

      var written = sink.write(value);
      if ($isPromise(written)) {
        await written;
      }
    }
  } catch (e) {
    didThrow = true;

    if (gotReader) {
      try {
        const prom = reader.cancel(e);
        reader = undefined;
        if ($isPromise(prom)) {
          $markPromiseAsHandled(prom);
        }
      } catch {}
    }

    if (sink && !didClose) {
      didClose = true;
      try {
        sink.close(e);
      } catch (j) {
        throw new globalThis.AggregateError([e, j]);
      }
    }

    throw e;
  } finally {
    if (gotReader) {
      if (reader && !isNative && releaseLock !== false) {
        try {
          reader.releaseLock();
        } catch {}
        reader = undefined;
      }
      if (isNative && stream) {
        stream.$bunNativePtr = -1;
        stream.$disturbed = true;
      }
      if (stream) {
        var streamState = $getByIdDirectPrivate(stream, "state");
        // make it easy for this to be GC'd
        // but don't do property transitions
        var readableStreamController = $getByIdDirectPrivate(stream, "readableStreamController");
        if (readableStreamController) {
          if ($getByIdDirectPrivate(readableStreamController, "underlyingSource"))
            $putByIdDirectPrivate(readableStreamController, "underlyingSource", null);
          if ($getByIdDirectPrivate(readableStreamController, "controlledReadableStream"))
            $putByIdDirectPrivate(readableStreamController, "controlledReadableStream", null);

          $putByIdDirectPrivate(stream, "readableStreamController", null);
          if ($getByIdDirectPrivate(stream, "underlyingSource"))
            $putByIdDirectPrivate(stream, "underlyingSource", null);
          readableStreamController = undefined;
        }

        if (stream && !didThrow && streamState !== $streamClosed && streamState !== $streamErrored) {
          $readableStreamCloseIfPossible(stream);
        }
      }
    }
    sink = undefined;
    stream = undefined;
  }
}

export function handleDirectStreamError(e) {
  var controller = this;
  controller._needsFlush = false;
  controller._bufferedBytes = 0;
  controller._resolveParkedWrite?.(false);
  var sink = controller.$sink;
  if (sink) {
    $putByIdDirectPrivate(controller, "sink", undefined);
    try {
      sink.close(e);
    } catch {}
  }

  this.error = this.flush = this.close = this.end = $onReadableStreamDirectControllerClosed;
  this.write = $onReadableStreamDirectControllerClosedWrite;

  var closeMethod = this._closeMethod;
  if (closeMethod) {
    try {
      closeMethod.$call(this.$underlyingSource, e);
    } catch {}
  }
  $clearDirectStreamMethods(this);

  try {
    var pend = controller._pendingRead;
    if (pend) {
      controller._pendingRead = undefined;
      $rejectPromise(pend, e);
    }
  } catch {}
  var stream = controller.$controlledReadableStream;
  if (stream) $readableStreamError(stream, e);
}

export function handleDirectStreamErrorReject(e) {
  $handleDirectStreamError.$call(this, e);
  return Promise.$reject(e);
}

export function onPullDirectStream(controller: ReadableStreamDirectController, isInternalPull?: boolean) {
  var stream = controller.$controlledReadableStream;
  if (!stream || $getByIdDirectPrivate(stream, "state") !== $streamReadable) return;

  // pull is in progress
  // this is a recursive call
  // ignore it
  if (controller._deferClose === -1) {
    return;
  }

  if (controller._pulling) {
    if (
      controller._bufferedBytes > 0 &&
      controller.$sink &&
      controller._pendingRead === undefined &&
      !$getByIdDirectPrivate($getByIdDirectPrivate(stream, "reader"), "readRequests")?.isNotEmpty()
    ) {
      var flushed = controller.$sink.flush();
      if (flushed?.byteLength) {
        controller._bufferedBytes = 0;
        controller._needsFlush = false;
        controller._resolveParkedWrite?.();
        return Promise.$resolve({ value: flushed, done: false });
      }
    }
    if (controller._pendingRead === undefined) {
      controller._pendingRead = $newPromise();
      return controller._pendingRead;
    }
    return $readableStreamAddReadRequest(stream);
  }

  if (!isInternalPull && controller._bufferedBytes > 0 && controller.$sink) {
    var flushed = controller.$sink.flush();
    if (flushed?.byteLength) {
      controller._bufferedBytes = 0;
      controller._needsFlush = false;
      controller._resolveParkedWrite?.();
      return Promise.$resolve({ value: flushed, done: false });
    }
  }

  controller._deferClose = -1;
  controller._deferFlush = -1;
  var deferClose;
  var deferFlush;

  var asyncContext = stream.$asyncContext;
  if (asyncContext) {
    var prev = $getInternalField($asyncContext, 0);
    $putInternalField($asyncContext, 0, asyncContext);
  }

  // Direct streams allow $pull to be called multiple times, unlike the spec.
  // Backpressure is handled by the destination, not by the underlying source.
  // In this case, we rely on the heuristic that repeatedly draining in the same tick
  // is bad for performance
  // this code is only run when consuming a direct stream from JS
  // without the HTTP server or anything else
  try {
    var pendingReadBefore = controller._pendingRead;
    var shouldRepull = false;
    var readAtStart = pendingReadBefore;
    var pullMethod = controller._pullMethod;
    var result = pullMethod ? pullMethod.$call(controller.$underlyingSource, controller) : undefined;

    if (result && $isPromise(result)) {
      if (controller._handleError === undefined) {
        controller._handleError = $handleDirectStreamErrorReject.bind(controller);
      }

      controller._pulling = true;
      result.$then(
        () => {
          controller._pulling = false;
          if (
            controller.$sink &&
            $getByIdDirectPrivate(stream, "state") === $streamReadable &&
            (controller._pendingRead !== undefined ||
              $getByIdDirectPrivate($getByIdDirectPrivate(stream, "reader"), "readRequests")?.isNotEmpty()) &&
            controller._pendingRead !== readAtStart
          ) {
            $onPullDirectStream(controller, true);
          }
        },
        e => {
          controller._pulling = false;
          $handleDirectStreamError.$call(controller, e);
        },
      );
    } else if (
      controller._deferClose !== 1 &&
      controller.$sink &&
      $getByIdDirectPrivate(stream, "state") === $streamReadable &&
      controller._pendingRead !== undefined &&
      controller._pendingRead !== pendingReadBefore
    ) {
      shouldRepull = true;
    }
  } catch (e) {
    if (isInternalPull) {
      $handleDirectStreamError.$call(controller, e);
      return;
    }
    return $handleDirectStreamErrorReject.$call(controller, e);
  } finally {
    deferClose = controller._deferClose;
    deferFlush = controller._deferFlush;
    controller._deferFlush = controller._deferClose = 0;

    if (asyncContext) {
      $putInternalField($asyncContext, 0, prev);
    }
  }

  var promiseToReturn;

  if (!isInternalPull) {
    if (controller._pendingRead === undefined) {
      controller._pendingRead = promiseToReturn = $newPromise();
      if (readAtStart === undefined) readAtStart = promiseToReturn;
    } else {
      promiseToReturn = $readableStreamAddReadRequest(stream);
    }
  }

  if (shouldRepull && deferClose !== 1) {
    $onPullDirectStream(controller, true);
  }

  // they called close during $pull()
  // we delay that
  if (deferClose === 1) {
    var reason = controller._deferCloseReason;
    controller._deferCloseReason = undefined;
    try {
      $onCloseDirectStream.$call(controller, reason);
    } catch (e) {
      return $handleDirectStreamErrorReject.$call(controller, e);
    }
    return promiseToReturn;
  }

  // not done, but they called flush() or wrote buffered data during pull()
  if (deferFlush === 1 || controller._needsFlush) {
    $onFlushDirectStream.$call(controller);
  }

  return promiseToReturn;
}

export function noopDoneFunction() {
  return Promise.$resolve({ value: undefined, done: true });
}

export function onReadableStreamDirectControllerClosed(_reason) {
  return undefined;
}

export function onReadableStreamDirectControllerClosedWrite(_chunk) {
  return 0;
}

export function tryUseReadableStreamBufferedFastPath(stream, method) {
  // -- Fast path for Blob.prototype.stream(), fetch body streams, and incoming Request body streams --
  const ptr = stream.$bunNativePtr;
  if (
    // only available on native streams
    ptr &&
    ptr !== -1 &&
    // only when the stream is still readable (not already errored or closed)
    $getByIdDirectPrivate(stream, "state") === $streamReadable &&
    // don't even attempt it if the stream was used in some way
    !$isReadableStreamDisturbed(stream) &&
    // if start was already cleared, the stream has started feeding a controller
    $getByIdDirectPrivate(stream, "start") !== undefined &&
    // feature-detect if supported
    $isCallable(ptr[method])
  ) {
    const promise = ptr[method]();
    // if it throws, let it throw without setting $disturbed
    stream.$disturbed = true;

    // Clear the lazy load function.
    $putByIdDirectPrivate(stream, "start", undefined);
    $putByIdDirectPrivate(stream, "reader", {});

    if (Bun.peek.status(promise) === "fulfilled") {
      $readableStreamCloseIfPossible(stream);
      return promise;
    }

    return promise
      .catch(e => {
        const cancelPromise = $readableStreamCancel(stream, e);
        if ($isPromise(cancelPromise)) $markPromiseAsHandled(cancelPromise);
        return Promise.$reject(e);
      })
      .finally(() => {
        $readableStreamCloseIfPossible(stream);
      });
  }
}

export function onCancelDirectStream(controller, reason) {
  if (!controller) return Promise.$resolve();
  controller._needsFlush = false;
  controller._bufferedBytes = 0;
  controller._resolveParkedWrite?.(false);

  var cancelResult;
  var cancelMethod = controller._cancelMethod;
  if (cancelMethod) {
    var asyncContext = controller._cancelAsyncContext;
    controller._cancelAsyncContext = undefined;
    var prev;
    if (asyncContext) {
      prev = $getInternalField($asyncContext, 0);
      $putInternalField($asyncContext, 0, asyncContext);
    }
    try {
      cancelResult = cancelMethod.$call(controller.$underlyingSource, reason);
    } catch (e) {
      cancelResult = Promise.$reject(e);
    } finally {
      if (asyncContext) {
        $putInternalField($asyncContext, 0, prev);
      }
    }
  }
  controller._cancelAsyncContext = undefined;
  $clearDirectStreamMethods(controller);

  var sink = controller.$sink;
  if (sink) {
    $putByIdDirectPrivate(controller, "sink", undefined);
    try {
      sink.end();
    } catch {}
  }

  controller.error = controller.flush = controller.close = controller.end = $onReadableStreamDirectControllerClosed;
  controller.write = $onReadableStreamDirectControllerClosedWrite;

  if (controller._pendingRead) {
    var read = controller._pendingRead;
    controller._pendingRead = undefined;
    $putByIdDirectPrivate(controller, "pull", $noopDoneFunction);
    $fulfillPromise(read, { value: undefined, done: true });
  }

  return $isPromise(cancelResult) ? cancelResult : Promise.$resolve();
}

export function onCloseDirectStream(reason) {
  var stream = this.$controlledReadableStream;
  if (!stream || $getByIdDirectPrivate(stream, "state") !== $streamReadable) return;

  if (this._deferClose !== 0) {
    this._deferClose = 1;
    this._deferCloseReason = reason;
    this.error = this.flush = this.close = this.end = $onReadableStreamDirectControllerClosed;
    this.write = $onReadableStreamDirectControllerClosedWrite;
    return;
  }

  if (reason) {
    return $handleDirectStreamError.$call(this, reason);
  }

  this._needsFlush = false;
  var sink = this.$sink;
  if (!sink) return;

  $putByIdDirectPrivate(stream, "state", $streamClosing);
  var closeMethod = this._closeMethod;
  var closeThrew = false;
  var closeError;
  if (closeMethod) {
    try {
      closeMethod.$call(this.$underlyingSource, reason);
    } catch (e) {
      closeThrew = true;
      closeError = e;
    }
  }
  $clearDirectStreamMethods(this);

  var flushed;
  try {
    flushed = sink.end();
    $putByIdDirectPrivate(this, "sink", undefined);
  } catch (e) {
    this._bufferedBytes = 0;
    this._resolveParkedWrite?.(false);
    if (this._pendingRead) {
      var read = this._pendingRead;
      this._pendingRead = undefined;
      $rejectPromise(read, e);
    } else {
      throw e;
    }

    return;
  }

  this._bufferedBytes = 0;
  this.error = this.flush = this.close = this.end = $onReadableStreamDirectControllerClosed;
  this.write = $onReadableStreamDirectControllerClosedWrite;

  var reader = $getByIdDirectPrivate(stream, "reader");

  if (reader && $isReadableStreamDefaultReader(reader)) {
    var _pendingRead = this._pendingRead;
    if (_pendingRead && $isPromise(_pendingRead) && flushed?.byteLength) {
      this._pendingRead = undefined;
      $fulfillPromise(_pendingRead, { value: flushed, done: false });
      this._resolveParkedWrite?.();
      $readableStreamCloseIfPossible(stream);
      if (closeThrew) throw closeError;
      return;
    }
  }

  if (flushed?.byteLength) {
    var requests = reader ? $getByIdDirectPrivate(reader, "readRequests") : undefined;
    if (requests?.isNotEmpty()) {
      $readableStreamFulfillReadRequest(stream, flushed, false);
      this._resolveParkedWrite?.();
      $readableStreamCloseIfPossible(stream);
      if (closeThrew) throw closeError;
      return;
    }

    this._resolveParkedWrite?.();
    $putByIdDirectPrivate(stream, "state", $streamReadable);
    this.$pull = () => {
      var thisResult = $createFulfilledPromise({
        value: flushed,
        done: false,
      });
      flushed = undefined;
      $readableStreamCloseIfPossible(stream);
      stream = undefined;
      this.$pull = $noopDoneFunction;
      return thisResult;
    };
    // We will close after the next $pull is called otherwise we would lost the last chunk
    if (closeThrew) throw closeError;
    return;
  }
  this._resolveParkedWrite?.();
  if (this._pendingRead) {
    var read = this._pendingRead;
    this._pendingRead = undefined;
    $putByIdDirectPrivate(this, "pull", $noopDoneFunction);
    $fulfillPromise(read, { value: undefined, done: true });
  }

  $readableStreamCloseIfPossible(stream);
  if (closeThrew) throw closeError;
}

export function onFlushDirectStream(waitForDrain) {
  this._needsFlush = false;
  var stream = this.$controlledReadableStream;
  if (!stream) return;
  var sink = this.$sink;
  if (!sink) return;
  var reader = $getByIdDirectPrivate(stream, "reader");
  if (!reader || !$isReadableStreamDefaultReader(reader)) {
    if (waitForDrain === true && this._parkedWritePromise) {
      return this._parkedWritePromise;
    }
    return;
  }

  var _pendingRead = this._pendingRead;
  this._pendingRead = undefined;
  if (_pendingRead && $isPromise(_pendingRead)) {
    var flushed = sink.flush();
    if (flushed?.byteLength) {
      if (this._bufferedBytes !== undefined) this._bufferedBytes = 0;
      this._pendingRead = $getByIdDirectPrivate(reader, "readRequests")?.shift();
      $fulfillPromise(_pendingRead, { value: flushed, done: false });
      this._resolveParkedWrite?.();
      return;
    } else {
      this._pendingRead = _pendingRead;
    }
  } else if ($getByIdDirectPrivate(reader, "readRequests")?.isNotEmpty()) {
    var flushed = sink.flush();
    if (flushed?.byteLength) {
      if (this._bufferedBytes !== undefined) this._bufferedBytes = 0;
      $readableStreamFulfillReadRequest(stream, flushed, false);
      this._resolveParkedWrite?.();
      return;
    }
  } else if (this._deferFlush === -1) {
    this._deferFlush = 1;
  }

  if (waitForDrain === true && this._parkedWritePromise) {
    return this._parkedWritePromise;
  }
}

export function createTextStream(_highWaterMark: number) {
  var sink;
  var array = [];
  var hasString = false;
  var hasBuffer = false;
  var rope = "";
  var estimatedLength = $toLength(0);
  var capability = $newPromiseCapability(Promise);
  var calledDone = false;

  sink = {
    start() {},
    write(chunk) {
      if (typeof chunk === "string") {
        var chunkLength = $toLength(chunk.length);
        if (chunkLength > 0) {
          rope += chunk;
          hasString = true;
          // TODO: utf16 byte length
          estimatedLength += chunkLength;
        }

        return chunkLength;
      }

      if (!chunk || !(ArrayBuffer.isView(chunk) || chunk instanceof $ArrayBuffer)) {
        $throwTypeError("Expected text, ArrayBuffer or ArrayBufferView");
      }

      const byteLength = $toLength(chunk.byteLength);
      if (byteLength > 0) {
        hasBuffer = true;
        if (rope.length > 0) {
          $arrayPush(array, rope);
          $arrayPush(array, chunk);
          rope = "";
        } else {
          $arrayPush(array, chunk);
        }
      }
      estimatedLength += byteLength;
      return byteLength;
    },

    flush() {
      return 0;
    },

    end() {
      if (calledDone) {
        return "";
      }
      return sink.fulfill();
    },

    fulfill() {
      calledDone = true;
      const result = sink.finishInternal();

      $fulfillPromise(capability.promise, result);
      return result;
    },

    finishInternal() {
      if (!hasString && !hasBuffer) {
        return "";
      }

      if (hasString && !hasBuffer) {
        if (rope.charCodeAt(0) === 0xfeff) {
          rope = rope.slice(1);
        }

        return rope;
      }

      if (hasBuffer && !hasString) {
        return new globalThis.TextDecoder("utf-8", { ignoreBOM: false }).decode(Bun.concatArrayBuffers(array));
      }

      // worst case: mixed content

      var arrayBufferSink = new Bun.ArrayBufferSink();
      arrayBufferSink.start({
        highWaterMark: estimatedLength,
        asUint8Array: true,
      });
      for (let item of array) {
        arrayBufferSink.write(item);
      }
      array.length = 0;
      if (rope.length > 0) {
        arrayBufferSink.write(rope);
        rope = "";
      }

      // TODO: use builtin
      return new globalThis.TextDecoder("utf-8", { ignoreBOM: false }).decode(arrayBufferSink.end());
    },

    close() {
      try {
        if (!calledDone) {
          calledDone = true;
          sink.fulfill();
        }
      } catch {}
    },
  };

  return [sink, capability];
}

export function getDirectStreamMethods(underlyingSource) {
  var pullMethod = underlyingSource.pull;
  if (pullMethod !== undefined && typeof pullMethod !== "function") {
    throw $ERR_INVALID_ARG_TYPE("underlyingSource.pull", "function", pullMethod);
  }
  var cancelMethod = underlyingSource.cancel;
  if (cancelMethod !== undefined && typeof cancelMethod !== "function") {
    throw $ERR_INVALID_ARG_TYPE("underlyingSource.cancel", "function", cancelMethod);
  }
  var closeMethod = underlyingSource.close;
  if (closeMethod !== undefined && typeof closeMethod !== "function") {
    throw $ERR_INVALID_ARG_TYPE("underlyingSource.close", "function", closeMethod);
  }
  return [pullMethod, cancelMethod, closeMethod];
}

export function clearDirectStreamMethods(controller) {
  controller._pullMethod = undefined;
  controller._cancelMethod = undefined;
  controller._closeMethod = undefined;
  controller._handleError = undefined;
  $putByIdDirectPrivate(controller, "underlyingSource", undefined);
}

export function resolveParkedWriteDirectStream(value) {
  var resolve = this._parkedWriteResolve;
  if (resolve) {
    var bytes = value !== undefined ? value : this._parkedWriteBytes;
    this._parkedWritePromise = undefined;
    this._parkedWriteResolve = undefined;
    this._parkedWriteBytes = 0;
    resolve(bytes);
  }
}

export function initializeTextStream(underlyingSource, highWaterMark: number) {
  var [pullMethod, cancelMethod, closeMethod] = $getDirectStreamMethods(underlyingSource);
  var [sink, closingPromise] = $createTextStream(highWaterMark);

  var controller = {
    $underlyingSource: underlyingSource,
    _pullMethod: pullMethod,
    _cancelMethod: cancelMethod,
    _closeMethod: closeMethod,
    $pull: $onPullDirectStream,
    $controlledReadableStream: this,
    $sink: sink,
    _resolveParkedWrite: $resolveParkedWriteDirectStream,
    close: $onCloseDirectStream,
    write: sink.write,
    error: $handleDirectStreamError,
    end: $onCloseDirectStream,
    $close: $onCloseDirectStream,
    $cancel: $onCancelDirectStream,
    flush: $onFlushDirectStream,
    _pendingRead: undefined,
    _deferClose: 0,
    _deferFlush: 0,
    _deferCloseReason: undefined,
    _handleError: undefined,
  };

  $putByIdDirectPrivate(this, "readableStreamController", controller);
  $putByIdDirectPrivate(this, "underlyingSource", null);
  $putByIdDirectPrivate(this, "start", undefined);
  return closingPromise;
}

export function initializeArrayStream(underlyingSource, _highWaterMark: number) {
  var [pullMethod, cancelMethod, closeMethod] = $getDirectStreamMethods(underlyingSource);
  var array = [];
  var closingPromise = $newPromiseCapability(Promise);
  var calledDone = false;

  function fulfill() {
    calledDone = true;
    closingPromise.resolve.$call(undefined, array);
    return array;
  }

  var sink = {
    start() {},
    write(chunk) {
      $arrayPush(array, chunk);
      return chunk.byteLength || chunk.length;
    },

    flush() {
      return 0;
    },

    end() {
      if (calledDone) {
        return [];
      }
      return fulfill();
    },

    close() {
      if (!calledDone) {
        fulfill();
      }
    },
  };

  var controller = {
    $underlyingSource: underlyingSource,
    _pullMethod: pullMethod,
    _cancelMethod: cancelMethod,
    _closeMethod: closeMethod,
    $pull: $onPullDirectStream,
    $controlledReadableStream: this,
    $sink: sink,
    _resolveParkedWrite: $resolveParkedWriteDirectStream,
    close: $onCloseDirectStream,
    write: sink.write,
    error: $handleDirectStreamError,
    end: $onCloseDirectStream,
    $close: $onCloseDirectStream,
    $cancel: $onCancelDirectStream,
    flush: $onFlushDirectStream,
    _pendingRead: undefined,
    _deferClose: 0,
    _deferFlush: 0,
    _deferCloseReason: undefined,
    _handleError: undefined,
  };

  $putByIdDirectPrivate(this, "readableStreamController", controller);
  $putByIdDirectPrivate(this, "underlyingSource", null);
  $putByIdDirectPrivate(this, "start", undefined);
  return closingPromise;
}

export function initializeArrayBufferStream(underlyingSource, highWaterMark: number) {
  // This is the fallback implementation for direct streams
  // When we don't know what the destination type is
  // We assume it is a Uint8Array.

  var [pullMethod, cancelMethod, closeMethod] = $getDirectStreamMethods(underlyingSource);
  var hwm = highWaterMark && typeof highWaterMark === "number" ? highWaterMark : 64 * 1024;
  var opts =
    highWaterMark && typeof highWaterMark === "number"
      ? { highWaterMark, stream: true, asUint8Array: true }
      : { stream: true, asUint8Array: true };
  var sink = new Bun.ArrayBufferSink();
  sink.start(opts);

  var controller = {
    $underlyingSource: underlyingSource,
    _pullMethod: pullMethod,
    _cancelMethod: cancelMethod,
    _closeMethod: closeMethod,
    $pull: $onPullDirectStream,
    $controlledReadableStream: this,
    $sink: sink,
    _resolveParkedWrite: $resolveParkedWriteDirectStream,
    close: $onCloseDirectStream,
    write: chunk => {
      var written = sink.write(chunk);
      if (written === 0) {
        return controller._parkedWritePromise ?? 0;
      }

      controller._bufferedBytes += written;

      var stream = controller.$controlledReadableStream;
      var reader = stream ? $getByIdDirectPrivate(stream, "reader") : undefined;
      if (reader && $isReadableStreamDefaultReader(reader)) {
        var pendingRead = controller._pendingRead;
        var readRequests = $getByIdDirectPrivate(reader, "readRequests");
        if ((pendingRead && $isPromise(pendingRead)) || readRequests?.isNotEmpty()) {
          var flushed = sink.flush();
          if (flushed?.byteLength) {
            controller._bufferedBytes = 0;
            controller._needsFlush = false;
            if (pendingRead && $isPromise(pendingRead)) {
              controller._pendingRead = readRequests?.shift();
              $fulfillPromise(pendingRead, { value: flushed, done: false });
            } else {
              $readableStreamFulfillReadRequest(stream, flushed, false);
            }
            controller._resolveParkedWrite?.();
            return written;
          }
        }
      }

      controller._needsFlush = true;
      if (controller._deferClose === 0 && !controller._flushScheduled) {
        controller._flushScheduled = true;
        process.nextTick(() => {
          controller._flushScheduled = false;
          if (controller._needsFlush) {
            controller._needsFlush = false;
            $onFlushDirectStream.$call(controller);
          }
        });
      }

      if (controller._parkedWritePromise !== undefined) {
        controller._parkedWriteBytes += written;
        return controller._parkedWritePromise;
      }

      if (controller._bufferedBytes >= controller._highWaterMark) {
        controller._parkedWriteBytes = written;
        controller._parkedWritePromise = new Promise(resolve => {
          controller._parkedWriteResolve = resolve;
        });
        return controller._parkedWritePromise;
      }

      return written;
    },
    error: $handleDirectStreamError,
    end: $onCloseDirectStream,
    $close: $onCloseDirectStream,
    $cancel: $onCancelDirectStream,
    flush: $onFlushDirectStream,
    _pendingRead: undefined,
    _deferClose: 0,
    _deferFlush: 0,
    _deferCloseReason: undefined,
    _handleError: undefined,
    _needsFlush: false,
    _flushScheduled: false,
    _highWaterMark: hwm,
    _bufferedBytes: 0,
    _parkedWritePromise: undefined,
    _parkedWriteResolve: undefined,
    _parkedWriteBytes: 0,
  };

  $putByIdDirectPrivate(this, "readableStreamController", controller);
  $putByIdDirectPrivate(this, "underlyingSource", null);
  $putByIdDirectPrivate(this, "start", undefined);
}

export function readableStreamError(stream, error) {
  $assert($isReadableStream(stream));
  $putByIdDirectPrivate(stream, "state", $streamErrored);
  $putByIdDirectPrivate(stream, "storedError", error);
  $putByIdDirectPrivate(stream, "asyncContext", undefined);
  $putByIdDirectPrivate(stream, "underlyingSource", undefined);
  $putByIdDirectPrivate(stream, "start", undefined);
  const controller = $getByIdDirectPrivate(stream, "readableStreamController");
  if (controller) {
    $putByIdDirectPrivate(controller, "pullAlgorithm", undefined);
    $putByIdDirectPrivate(controller, "cancelAlgorithm", undefined);
    if ($getByIdDirectPrivate(controller, "underlyingSource") !== undefined) {
      $putByIdDirectPrivate(controller, "underlyingSource", null);
    }
    if ($getByIdDirectPrivate(controller, "underlyingByteSource") !== undefined) {
      $putByIdDirectPrivate(controller, "underlyingByteSource", null);
    }
    if ($getByIdDirectPrivate(controller, "queue") !== undefined) {
      $putByIdDirectPrivate(controller, "queue", $newQueue());
    }
  }
  const isClosedPromise = stream[Symbol.for("nodejs.webstream.isClosedPromise")];
  if (isClosedPromise?.reject) {
    isClosedPromise.reject.$call(undefined, error);
    $markPromiseAsHandled(isClosedPromise.promise);
  } else if (!isClosedPromise) {
    const p = Promise.$reject(error);
    $markPromiseAsHandled(p);
    stream[Symbol.for("nodejs.webstream.isClosedPromise")] = { promise: p };
  }
  const reader = $getByIdDirectPrivate(stream, "reader");

  if (!reader) return;

  const closedPromiseCapability = $getByIdDirectPrivate(reader, "closedPromiseCapability");
  if (closedPromiseCapability) {
    closedPromiseCapability.reject.$call(undefined, error);
    $markPromiseAsHandled(closedPromiseCapability.promise);
  }

  if ($isReadableStreamDefaultReader(reader)) {
    $readableStreamDefaultReaderErrorReadRequests(reader, error);
  } else if ($isReadableStreamBYOBReader(reader)) {
    const requests = $getByIdDirectPrivate(reader, "readIntoRequests");
    $putByIdDirectPrivate(reader, "readIntoRequests", $createFIFO());
    for (var request = requests.shift(); request; request = requests.shift()) $rejectPromise(request, error);
  }
}

export function readableStreamDefaultControllerShouldCallPull(controller) {
  if (!$readableStreamDefaultControllerCanCloseOrEnqueue(controller)) return false;
  if (!($getByIdDirectPrivate(controller, "started") === 1)) return false;

  const stream = $getByIdDirectPrivate(controller, "controlledReadableStream");

  if (
    (!$isReadableStreamLocked(stream) ||
      !$getByIdDirectPrivate($getByIdDirectPrivate(stream, "reader"), "readRequests")?.isNotEmpty()) &&
    $readableStreamDefaultControllerGetDesiredSize(controller) <= 0
  )
    return false;
  const desiredSize = $readableStreamDefaultControllerGetDesiredSize(controller);
  $assert(desiredSize !== null);
  return desiredSize > 0;
}

export function onRSDefaultControllerPullFulfilled(controller) {
  $putByIdDirectPrivate(controller, "pulling", false);
  if ($getByIdDirectPrivate(controller, "pullAgain")) {
    $putByIdDirectPrivate(controller, "pullAgain", false);

    $readableStreamDefaultControllerCallPullIfNeeded(controller);
  }
}

export function readableStreamDefaultControllerCallPullIfNeeded(controller) {
  // FIXME: use $readableStreamDefaultControllerShouldCallPull
  const stream = $getByIdDirectPrivate(controller, "controlledReadableStream");

  if (!$readableStreamDefaultControllerCanCloseOrEnqueue(controller)) return;
  if (!($getByIdDirectPrivate(controller, "started") === 1)) return;
  if (
    (!$isReadableStreamLocked(stream) ||
      !$getByIdDirectPrivate($getByIdDirectPrivate(stream, "reader"), "readRequests")?.isNotEmpty()) &&
    $readableStreamDefaultControllerGetDesiredSize(controller) <= 0
  )
    return;

  if ($getByIdDirectPrivate(controller, "pulling")) {
    $putByIdDirectPrivate(controller, "pullAgain", true);
    return;
  }

  $assert(!$getByIdDirectPrivate(controller, "pullAgain"));
  $putByIdDirectPrivate(controller, "pulling", true);
  const onRejected = function (error) {
    $readableStreamDefaultControllerError(controller, error);
  };
  let result;
  try {
    result = $getByIdDirectPrivate(controller, "pullAlgorithm").$call(undefined);
  } catch (error) {
    $enqueueJob(() => onRejected(error), undefined);
    return;
  }
  if (
    result === undefined ||
    (!$isPromise(result) && (typeof result !== "object" || result === null) && typeof result !== "function")
  ) {
    $enqueueJob($onRSDefaultControllerPullFulfilled, controller);
  } else if ($isPromise(result)) {
    result.$then(function () {
      $onRSDefaultControllerPullFulfilled(controller);
    }, onRejected);
  } else {
    Promise.$resolve(result).$then(function () {
      $onRSDefaultControllerPullFulfilled(controller);
    }, onRejected);
  }
}

$alwaysInline = true;
export function isReadableStreamLocked(stream) {
  $assert($isReadableStream(stream));
  return (
    // Case 1. Is there a reader actively using it?
    !!$getByIdDirectPrivate(stream, "reader") ||
    // Case 2. Has the native reader been released?
    // Case 3. Has it been converted into a Node.js NativeReadable?
    stream.$bunNativePtr === -1
  );
}

export function readableStreamDefaultControllerGetDesiredSize(controller) {
  const stream = $getByIdDirectPrivate(controller, "controlledReadableStream");
  if (!stream) return null;
  const state = $getByIdDirectPrivate(stream, "state");

  if (state === $streamErrored) return null;
  if (state === $streamClosed) return 0;

  return $getByIdDirectPrivate(controller, "strategy").highWaterMark - $getByIdDirectPrivate(controller, "queue").size;
}

$alwaysInline = true;
export function readableStreamReaderGenericCancel(reader, reason) {
  const stream = $getByIdDirectPrivate(reader, "ownerReadableStream");
  $assert(!!stream);
  return $readableStreamCancel(stream, reason);
}

export function readableStreamCancel(stream: ReadableStream, reason: any) {
  stream.$disturbed = true;
  const state = $getByIdDirectPrivate(stream, "state");
  if (state === $streamClosed) return Promise.$resolve();
  if (state === $streamErrored) {
    if (stream[Symbol.for("bun.webstream.lazyStartFailed")]) return Promise.$resolve();
    return Promise.$reject($getByIdDirectPrivate(stream, "storedError"));
  }
  var start_ = $getByIdDirectPrivate(stream, "start");
  if (start_) {
    $putByIdDirectPrivate(stream, "start", undefined);
    try {
      start_();
    } catch {
      return Promise.$resolve();
    }
  }

  const directAsyncContext = $getByIdDirectPrivate(stream, "asyncContext");
  const currentState = $getByIdDirectPrivate(stream, "state");
  if (currentState !== $streamClosed && currentState !== $streamErrored) {
    $readableStreamClose(stream, false);
  }

  const controller = $getByIdDirectPrivate(stream, "readableStreamController");
  if (controller === null) return Promise.$resolve();

  if (controller.$cancel === $onCancelDirectStream) {
    controller._cancelAsyncContext = directAsyncContext;
  }

  const cancel = controller.$cancel;
  if (cancel) return cancel(controller, reason).$then(function () {});

  const close = controller.close;
  if (close) return Promise.$resolve(controller.close(reason));

  $throwTypeError("ReadableStreamController has no cancel or close method");
}

$alwaysInline = true;
export function readableStreamDefaultControllerCancel(controller, reason) {
  $putByIdDirectPrivate(controller, "queue", $newQueue());
  const cancelAlgorithm = $getByIdDirectPrivate(controller, "cancelAlgorithm");
  $putByIdDirectPrivate(controller, "cancelAlgorithm", undefined);
  $putByIdDirectPrivate(controller, "pullAlgorithm", undefined);
  $putByIdDirectPrivate(controller, "underlyingSource", null);
  return cancelAlgorithm ? cancelAlgorithm.$call(undefined, reason) : Promise.$resolve();
}

export function readableStreamDefaultControllerPull(controller) {
  var queue = $getByIdDirectPrivate(controller, "queue");
  if (queue.content.isNotEmpty()) {
    const chunk = $dequeueValue(queue);
    if ($getByIdDirectPrivate(controller, "closeRequested") && queue.content.isEmpty()) {
      $readableStreamCloseIfPossible($getByIdDirectPrivate(controller, "controlledReadableStream"));
    } else $readableStreamDefaultControllerCallPullIfNeeded(controller);

    return $createFulfilledPromise({ value: chunk, done: false });
  }
  const pendingPromise = $readableStreamAddReadRequest($getByIdDirectPrivate(controller, "controlledReadableStream"));
  $readableStreamDefaultControllerCallPullIfNeeded(controller);
  return pendingPromise;
}

export function readableStreamDefaultControllerClose(controller) {
  $assert($readableStreamDefaultControllerCanCloseOrEnqueue(controller));
  $putByIdDirectPrivate(controller, "closeRequested", true);
  if ($getByIdDirectPrivate(controller, "queue")?.content?.isEmpty()) {
    $readableStreamCloseIfPossible($getByIdDirectPrivate(controller, "controlledReadableStream"));
  }
}

export function readableStreamCloseIfPossible(stream) {
  switch ($getByIdDirectPrivate(stream, "state")) {
    case $streamReadable:
    case $streamClosing: {
      $readableStreamClose(stream);
      break;
    }
  }
}

export function readableStreamClose(stream, clearCancelAlgorithm) {
  $assert(
    $getByIdDirectPrivate(stream, "state") === $streamReadable ||
      $getByIdDirectPrivate(stream, "state") === $streamClosing,
  );
  $putByIdDirectPrivate(stream, "state", $streamClosed);
  $putByIdDirectPrivate(stream, "asyncContext", undefined);
  $putByIdDirectPrivate(stream, "underlyingSource", undefined);
  $putByIdDirectPrivate(stream, "start", undefined);
  const controller = $getByIdDirectPrivate(stream, "readableStreamController");
  if (controller) {
    $putByIdDirectPrivate(controller, "pullAlgorithm", undefined);
    if (clearCancelAlgorithm !== false) {
      $putByIdDirectPrivate(controller, "cancelAlgorithm", undefined);
      if ($getByIdDirectPrivate(controller, "underlyingSource") !== undefined) {
        $putByIdDirectPrivate(controller, "underlyingSource", null);
      }
      if ($getByIdDirectPrivate(controller, "underlyingByteSource") !== undefined) {
        $putByIdDirectPrivate(controller, "underlyingByteSource", null);
      }
    }
  }
  const isClosedPromise = stream[Symbol.for("nodejs.webstream.isClosedPromise")];
  if (isClosedPromise) {
    isClosedPromise.resolve.$call();
  }
  const reader = $getByIdDirectPrivate(stream, "reader");
  if (!reader) return;

  if ($isReadableStreamDefaultReader(reader)) {
    const requests = $getByIdDirectPrivate(reader, "readRequests");
    if (requests.isNotEmpty()) {
      $putByIdDirectPrivate(reader, "readRequests", $createFIFO());

      for (var request = requests.shift(); request; request = requests.shift())
        $fulfillPromise(request, { value: undefined, done: true });
    }
  }

  const closedPromiseCapability = $getByIdDirectPrivate(reader, "closedPromiseCapability");
  if (closedPromiseCapability) {
    closedPromiseCapability.resolve.$call();
  }
}

export function readableStreamFulfillReadRequest(stream, chunk, done) {
  const readRequest = $getByIdDirectPrivate($getByIdDirectPrivate(stream, "reader"), "readRequests").shift();
  $fulfillPromise(readRequest, { value: chunk, done: done });
}

export function readableStreamDefaultControllerEnqueue(controller, chunk) {
  const stream = $getByIdDirectPrivate(controller, "controlledReadableStream");
  // this is checked by callers
  $assert($readableStreamDefaultControllerCanCloseOrEnqueue(controller));

  if (
    $isReadableStreamLocked(stream) &&
    $getByIdDirectPrivate($getByIdDirectPrivate(stream, "reader"), "readRequests")?.isNotEmpty()
  ) {
    $readableStreamFulfillReadRequest(stream, chunk, false);
    $readableStreamDefaultControllerCallPullIfNeeded(controller);
    return;
  }

  try {
    let chunkSize = 1;
    if ($getByIdDirectPrivate(controller, "strategy").size !== undefined)
      chunkSize = $getByIdDirectPrivate(controller, "strategy").size(chunk);
    $enqueueValueWithSize($getByIdDirectPrivate(controller, "queue"), chunk, chunkSize);
  } catch (error) {
    $readableStreamDefaultControllerError(controller, error);
    throw error;
  }
  $readableStreamDefaultControllerCallPullIfNeeded(controller);
}

export function readableStreamDefaultReaderRead(reader) {
  const stream = $getByIdDirectPrivate(reader, "ownerReadableStream");
  $assert(!!stream);
  const state = $getByIdDirectPrivate(stream, "state");

  stream.$disturbed = true;
  if (state === $streamClosed) return $createFulfilledPromise({ value: undefined, done: true });
  if (state === $streamErrored) return Promise.$reject($getByIdDirectPrivate(stream, "storedError"));
  $assert(state === $streamReadable);

  return $getByIdDirectPrivate(stream, "readableStreamController").$pull(
    $getByIdDirectPrivate(stream, "readableStreamController"),
  );
}

export function readableStreamAddReadRequest(stream) {
  $assert($isReadableStreamDefaultReader($getByIdDirectPrivate(stream, "reader")));
  $assert($getByIdDirectPrivate(stream, "state") == $streamReadable);

  const readRequest = $newPromise();

  $getByIdDirectPrivate($getByIdDirectPrivate(stream, "reader"), "readRequests").push(readRequest);

  return readRequest;
}

export function isReadableStreamDisturbed(stream) {
  $assert($isReadableStream(stream));
  return stream.$disturbed;
}

$visibility = "Private";
export function readableStreamDefaultReaderRelease(reader) {
  const stream = $getByIdDirectPrivate(reader, "ownerReadableStream");
  const err = $ERR_STREAM_RELEASE_LOCK("Stream reader cancelled via releaseLock()");
  $readableStreamReaderGenericRelease(reader);
  if (stream) {
    const controller = $getByIdDirectPrivate(stream, "readableStreamController");
    if (controller?._pendingRead && $isPromise(controller._pendingRead)) {
      const pendingRead = controller._pendingRead;
      controller._pendingRead = undefined;
      $rejectPromise(pendingRead, err);
    }
  }
  $readableStreamDefaultReaderErrorReadRequests(reader, err);
}

$visibility = "Private";
export function readableStreamReaderGenericRelease(reader) {
  $assert(!!$getByIdDirectPrivate(reader, "ownerReadableStream"));
  $assert($getByIdDirectPrivate($getByIdDirectPrivate(reader, "ownerReadableStream"), "reader") === reader);

  if ($getByIdDirectPrivate($getByIdDirectPrivate(reader, "ownerReadableStream"), "state") === $streamReadable)
    $getByIdDirectPrivate(reader, "closedPromiseCapability").reject.$call(
      undefined,
      $ERR_STREAM_RELEASE_LOCK("Stream reader cancelled via releaseLock()"),
    );
  else
    $putByIdDirectPrivate(reader, "closedPromiseCapability", {
      promise: $newHandledRejectedPromise($ERR_STREAM_RELEASE_LOCK("Stream reader cancelled via releaseLock()")),
    });

  const promise = $getByIdDirectPrivate(reader, "closedPromiseCapability").promise;
  $markPromiseAsHandled(promise);

  var stream = $getByIdDirectPrivate(reader, "ownerReadableStream");
  if (stream.$bunNativePtr) {
    const controller = $getByIdDirectPrivate(stream, "readableStreamController");
    if (controller) {
      $getByIdDirectPrivate(controller, "underlyingSource")?.$resume?.(false);
    }
  }
  $putByIdDirectPrivate(stream, "reader", undefined);
  $putByIdDirectPrivate(reader, "ownerReadableStream", undefined);
}

export function readableStreamDefaultReaderErrorReadRequests(reader, error) {
  const requests = $getByIdDirectPrivate(reader, "readRequests");
  $putByIdDirectPrivate(reader, "readRequests", $createFIFO());
  for (var request = requests.shift(); request; request = requests.shift()) $rejectPromise(request, error);
}

export function readableStreamDefaultControllerCanCloseOrEnqueue(controller) {
  if ($getByIdDirectPrivate(controller, "closeRequested")) {
    return false;
  }

  const controlledReadableStream = $getByIdDirectPrivate(controller, "controlledReadableStream");

  if (!$isObject(controlledReadableStream)) {
    return false;
  }

  return $getByIdDirectPrivate(controlledReadableStream, "state") === $streamReadable;
}

export function readableStreamFromAsyncIterator(target, fn) {
  var cancelled = false,
    iter: AsyncIterator<any>;

  // We must eagerly start the async generator to ensure that it works if objects are reused later.
  // This impacts Astro, amongst others.
  iter = fn.$call(target);
  fn = target = undefined;

  if (!iter || typeof iter.next !== "function") {
    throw new TypeError("Expected an async generator");
  }

  var runningAsyncIteratorPromise;
  async function runAsyncIterator(controller) {
    var closingError: Error | undefined,
      shouldThrowToIter = false,
      value,
      done,
      immediateTask;

    try {
      while (!cancelled && !done) {
        shouldThrowToIter = false;
        const promise = iter.next(controller);

        if (cancelled) {
          return;
        }

        if ($isPromise(promise) && $isPromiseFulfilled(promise)) {
          clearImmediate(immediateTask);
          const result = $peekPromiseSettledValue(promise);
          if (!$isObject(result)) throw new TypeError("Iterator result is not an object");
          ({ value, done } = result);
          $assert(!$isPromise(value), "Expected a value, not a promise");
        } else {
          immediateTask = setImmediate(() => immediateTask && controller?.flush?.(true));
          const result = await promise;

          if (cancelled) {
            return;
          }

          if (!$isObject(result)) throw new TypeError("Iterator result is not an object");
          ({ value, done } = result);
        }

        if (done) {
          break;
        }

        if (!$isUndefinedOrNull(value)) {
          shouldThrowToIter = true;
          const writeResult = controller.write(value);
          if ($isPromise(writeResult)) {
            await writeResult;
            if (cancelled) return;
          }
        }
      }
    } catch (e) {
      closingError = e;
    } finally {
      clearImmediate(immediateTask);
      immediateTask = undefined;
      // "iter" will be undefined if the stream was closed above.

      // Stream was closed before we tried writing to it.
      if (
        closingError &&
        (controller.write === $onReadableStreamDirectControllerClosedWrite ||
          controller.write === $onReadableStreamDirectControllerClosed)
      ) {
        if (!done) {
          await iter?.return?.();
        }
        return;
      }

      if (closingError) {
        try {
          if (shouldThrowToIter && iter) {
            const returnResult = iter.return?.();
            if (returnResult != null) {
              try {
                await returnResult;
              } catch {}
            }
          }
        } finally {
          iter = undefined;
        }
        // eslint-disable-next-line no-throw-literal
        throw closingError;
      } else {
        const endResult = await controller.end();
        if (iter) {
          const thisIter = iter;
          iter = undefined;
          await thisIter.return?.();
        }
        return endResult;
      }
    }
  }

  return new ReadableStream({
    type: "direct",

    $abort() {
      $debug("readableStreamFromAsyncIterator.$abort");
      cancelled = true;

      if (iter) {
        const thisIter = iter;
        iter = undefined;
        return thisIter?.return?.();
      }
    },

    cancel(reason) {
      $debug("readableStreamFromAsyncIterator.cancel", reason);
      cancelled = true;

      if (iter) {
        const thisIter = iter;
        iter = undefined;
        return thisIter?.return?.();
      }
    },

    close() {
      cancelled = true;
    },

    async pull(controller) {
      // pull() may be called multiple times before a single call completes.
      //
      // But, we only call into the stream once while a stream is in-progress.
      if (!runningAsyncIteratorPromise) {
        const asyncIteratorPromise = runAsyncIterator(controller);
        runningAsyncIteratorPromise = asyncIteratorPromise;
        try {
          const result = await asyncIteratorPromise;
          return result;
        } catch (e) {
          // The stream's sink already swapped its methods to the
          // closed-throw stub; the consumer is gone, so swallow the
          // "controller is now closed" error instead of letting it surface as
          // an unhandled rejection. Builtin async functions used to return
          // JSInternalPromise so this never reached the global tracker.
          if (
            controller.write === $onReadableStreamDirectControllerClosedWrite ||
            controller.write === $onReadableStreamDirectControllerClosed
          )
            return;
          throw e;
        } finally {
          if (runningAsyncIteratorPromise === asyncIteratorPromise) {
            runningAsyncIteratorPromise = undefined;
          }
        }
      }

      return runningAsyncIteratorPromise;
    },
  });
}

export function createLazyLoadedStreamPrototype(): typeof ReadableStreamDefaultController {
  function callClose(controller: ReadableStreamDefaultController) {
    try {
      var source = controller.$underlyingSource;
      if (!$readableStreamDefaultControllerCanCloseOrEnqueue(controller)) return;
      controller.close();
    } catch (e) {
      globalThis.reportError(e);
    } finally {
      if (source?.$stream) {
        source.$stream = undefined;
      }

      if (source) {
        source.$data = undefined;
      }
    }
  }

  function callError(controller: ReadableStreamDefaultController, err: any) {
    try {
      var source = controller.$underlyingSource;
      controller.error(err);
    } catch (e) {
      globalThis.reportError(e);
    } finally {
      if (source?.$stream) {
        source.$stream = undefined;
      }

      if (source) {
        source.$data = undefined;
      }
    }
  }

  // This was a type: "bytes" until Bun v1.1.44, but pendingPullIntos was not really
  // compatible with how we send data to the stream, and "mode: 'byob'" wasn't
  // supported so changing it isn't an observable change.
  //
  // When we receive chunks of data from native code, we sometimes read more
  // than what the input buffer provided. When that happens, we return a typed
  // array instead of the number of bytes read.
  //
  // When that happens, the ReadableByteStreamController creates (byteLength / autoAllocateChunkSize) pending pull into descriptors.
  // So if that number is something like 16 * 1024, and we actually read 2 MB, you're going to create 128 pending pull into descriptors.
  //
  // And those pendingPullIntos were often never actually drained.
  class NativeReadableStreamSource {
    constructor(handle, autoAllocateChunkSize, drainValue, idleChunkSize = autoAllocateChunkSize) {
      $putByIdDirectPrivate(this, "stream", handle);
      this.pull = this.#pull.bind(this);
      this.cancel = this.#cancel.bind(this);
      this.autoAllocateChunkSize = autoAllocateChunkSize;
      this.#idleChunkSize = idleChunkSize;

      if (drainValue !== undefined) {
        this.start = controller => {
          this.start = undefined;
          this.#controller = new WeakRef(controller);
          controller.enqueue(drainValue);
        };
      }

      handle.onClose = this.#onClose.bind(this);
      handle.onDrain = this.#onDrain.bind(this);
    }

    #onDrain(chunk) {
      var controller = this.#controller?.deref?.();
      if (controller) {
        controller.enqueue(chunk);
      }
    }

    #hasResized = false;
    #hasPulled = false;
    #idleChunkSize = 0;
    #pendingDrain?: Uint8Array;
    #pendingDrainClosed = false;

    #afterFirstPull(byteLength) {
      if (!this.#hasPulled) {
        this.#hasPulled = true;
        if (!this.#hasResized && byteLength < this.autoAllocateChunkSize && this.autoAllocateChunkSize > 65536 && this.#idleChunkSize < this.autoAllocateChunkSize) {
          this.autoAllocateChunkSize = 65536;
        }
      }
    }

    #adjustHighWaterMark(result) {
      const autoAllocateChunkSize = this.autoAllocateChunkSize;
      if (result >= autoAllocateChunkSize && !this.#hasResized) {
        this.#hasResized = true;
        this.autoAllocateChunkSize = Math.min(autoAllocateChunkSize * 2, 1024 * 1024 * 2);
      }
    }

    #controller?: WeakRef<ReadableStreamDefaultController>;

    // eslint-disable-next-line no-unused-vars
    pull;
    // eslint-disable-next-line no-unused-vars
    cancel;
    // eslint-disable-next-line no-unused-vars
    start;

    autoAllocateChunkSize = 0;
    #closed = false;

    // EOF signal array passed to `handle.pull(view, closer)`. Native code
    // writes `closer[0] = true` synchronously on EOF and the pull callback
    // reads it back (including after awaiting a pending pull promise).
    // MUST be per-instance: if this were a factory-scope constant it would
    // be shared across every NativeReadableStreamSource backed by the same
    // prototype (e.g. stdin + a fetch() response body, or two concurrent
    // fetch() bodies), and one instance's EOF could incorrectly close
    // another. See #29787.
    #closer: [boolean] = [false];

    $data?: Uint8Array;

    // @ts-ignore-next-line
    $stream: ReadableStream;

    #onClose(err?: any) {
      this.#closed = true;
      var controller = this.#controller?.deref?.();
      this.#controller = undefined;
      this.$data = undefined;
      this.#pendingDrain = undefined;
      this.#pendingDrainClosed = false;

      $putByIdDirectPrivate(this, "stream", undefined);
      if (controller) {
        if (err !== undefined) {
          $enqueueJob(() => callError(controller, err), undefined);
        } else {
          $enqueueJob(callClose, controller);
        }
      }
    }

    #getInternalBuffer(chunkSize) {
      var chunk = this.$data;
      if (!chunk || chunk.length < chunkSize) {
        this.$data = chunk = new Uint8Array(chunkSize);
      }
      return chunk;
    }

    #handleArrayBufferViewResult(result, view, isClosed, controller) {
      if (result.byteLength > 0) {
        controller.enqueue(result);
      }

      if (isClosed) {
        $enqueueJob(callClose, controller);
        return undefined;
      }

      return view;
    }

    #handleNumberResult(result, view, isClosed, controller) {
      if (result > 0) {
        const remaining = view.length - result;
        let toEnqueue = view;

        if (remaining > 0) {
          if (result <= view.length >> 1) {
            toEnqueue = view.slice(0, result);
          } else {
            toEnqueue = view.subarray(0, result);
            view = view.subarray(result);
          }
        } else {
          view = undefined;
        }

        controller.enqueue(toEnqueue);
      }

      if (isClosed) {
        $enqueueJob(callClose, controller);
        return undefined;
      }

      return view;
    }

    #onNativeReadableStreamResult(result, view, isClosed, controller) {
      if (typeof result === "number") {
        if (!isClosed) this.#adjustHighWaterMark(result);
        return this.#handleNumberResult(result, view, isClosed, controller);
      } else if (typeof result === "boolean") {
        $enqueueJob(callClose, controller);
        return undefined;
      } else if ($isTypedArrayView(result)) {
        if (!isClosed) this.#adjustHighWaterMark(result.byteLength);
        return this.#handleArrayBufferViewResult(result, view, isClosed, controller);
      }

      $debug("Unknown result type", result);
      throw $ERR_INVALID_STATE("Internal error: invalid result from pull. This is a bug in Bun. Please report it.");
    }

    #pull(controller) {
      var handle = $getByIdDirectPrivate(this, "stream");

      if (!handle || this.#closed) {
        this.#controller = undefined;
        this.#closed = true;
        $putByIdDirectPrivate(this, "stream", undefined);
        $enqueueJob(callClose, controller);
        this.$data = undefined;
        return;
      }

      if (!this.#controller) {
        this.#controller = new WeakRef(controller);
      }

      const closer = this.#closer;
      closer[0] = false;

      let drained = this.#pendingDrain;
      let drainedClosed = this.#pendingDrainClosed;
      if (drained === undefined) {
        const drainResult = handle.drain();
        if (drainResult) {
          drained = drainResult;
          drainedClosed = closer[0];
        }
      }
      if (drained !== undefined) {
        const limit = this.autoAllocateChunkSize;
        if (drained.byteLength > limit) {
          const slice = drained.subarray(0, limit);
          this.#pendingDrain = drained.subarray(limit);
          this.#pendingDrainClosed = drainedClosed;
          this.#adjustHighWaterMark(limit);
          this.#afterFirstPull(limit);
          controller.enqueue(slice);
          return;
        }
        this.#pendingDrain = undefined;
        this.#pendingDrainClosed = false;
        this.#adjustHighWaterMark(drained.byteLength);
        this.#afterFirstPull(drained.byteLength);
        this.$data = this.#handleArrayBufferViewResult(drained, this.$data, drainedClosed, controller);
        return;
      }

      const view = this.#getInternalBuffer(this.#hasPulled ? this.autoAllocateChunkSize : this.#idleChunkSize);
      const result = handle.pull(view, closer);
      if ($isPromise(result)) {
        return result.$then(
          result => {
            this.$data = this.#onNativeReadableStreamResult(result, view, closer[0], controller);
            if (typeof result === "number") this.#afterFirstPull(result);
            else if ($isTypedArrayView(result)) this.#afterFirstPull(result.byteLength);
            if (this.#closed) {
              this.$data = undefined;
            }
          },
          err => {
            this.$data = undefined;
            this.#closed = true;
            this.#controller = undefined;
            controller.error(err);
            this.#onClose();
          },
        );
      }

      this.$data = this.#onNativeReadableStreamResult(result, view, closer[0], controller);
      if (typeof result === "number") this.#afterFirstPull(result);
      else if ($isTypedArrayView(result)) this.#afterFirstPull(result.byteLength);
      if (this.#closed) {
        this.$data = undefined;
      }
    }

    #cancel(reason) {
      var handle = $getByIdDirectPrivate(this, "stream");
      this.$data = undefined;
      this.#pendingDrain = undefined;
      this.#pendingDrainClosed = false;
      if (handle) {
        handle.updateRef(false);
        handle.cancel(reason);
        $putByIdDirectPrivate(this, "stream", undefined);
      }
    }
  }
  // this is reuse of an existing private symbol
  NativeReadableStreamSource.prototype.$resume = function (has_ref) {
    var handle = $getByIdDirectPrivate(this, "stream");
    if (handle) handle.updateRef(has_ref);
  };

  return NativeReadableStreamSource;
}

export function lazyLoadStream(stream, autoAllocateChunkSize) {
  $debug("lazyLoadStream", stream, autoAllocateChunkSize);
  var handle = stream.$bunNativePtr;
  if (handle === -1) return;
  var Prototype = $lazyStreamPrototypeMap.$get($getPrototypeOf(handle));
  if (Prototype === undefined) {
    $lazyStreamPrototypeMap.$set($getPrototypeOf(handle), (Prototype = $createLazyLoadedStreamPrototype()));
  }

  if (autoAllocateChunkSize === undefined) {
    // This default is what Node.js uses as well.
    autoAllocateChunkSize = 256 * 1024;
  }

  const chunkSizeOrCompleteBuffer = handle.start(autoAllocateChunkSize);
  let chunkSize, drainValue;
  if ($isTypedArrayView(chunkSizeOrCompleteBuffer)) {
    chunkSize = 0;
    drainValue = chunkSizeOrCompleteBuffer;
  } else {
    chunkSize = chunkSizeOrCompleteBuffer;
    drainValue = handle.drain();
  }

  // empty file, no need for native back-and-forth on this
  if (chunkSize === 0) {
    if ((drainValue?.byteLength ?? 0) > 0) {
      return {
        start(controller) {
          controller.enqueue(drainValue);
          controller.close();
        },
        pull(controller) {
          controller.close();
        },
      };
    }

    return {
      start(controller) {
        controller.close();
      },
      pull(controller) {
        controller.close();
      },
    };
  }

  return new Prototype(handle, Math.max(chunkSize, autoAllocateChunkSize), drainValue, Math.min(chunkSize, autoAllocateChunkSize));
}

export function readableStreamIntoArray(stream) {
  var reader;
  var manyResult;
  try {
    reader = stream.getReader();
    manyResult = reader.readMany();
  } catch (e) {
    return Promise.$reject(e);
  }

  async function processManyResult(result) {
    let { done, value } = result;
    var chunks = value || [];

    while (!done) {
      var thisResult = reader.readMany();
      if ($isPromise(thisResult)) {
        thisResult = await thisResult;
      }

      ({ done, value = [] } = thisResult);
      const length = value.length || 0;
      if (length > 1) {
        chunks = chunks.concat(value);
      } else if (length === 1) {
        chunks.push(value[0]);
      }
    }

    return chunks;
  }

  if (manyResult && $isPromise(manyResult)) {
    return manyResult.$then(processManyResult);
  }

  return processManyResult(manyResult);
}

export function withoutUTF8BOM(result) {
  if (result.charCodeAt(0) === 0xfeff) {
    return result.slice(1);
  }

  return result;
}

export function readableStreamIntoText(stream: ReadableStream) {
  const highWaterMark = $getByIdDirectPrivate(stream, "highWaterMark");
  const [textStream, closer] = $createTextStream(highWaterMark);
  const prom = $readStreamIntoSink(stream, textStream, false, false);

  if (prom && $isPromise(prom)) {
    return Promise.$resolve(prom).$then(closer.promise);
  }

  return closer.promise;
}

export function readableStreamTextStream(stream: ReadableStream) {
  let reader: ReadableStreamDefaultReader | undefined = stream.getReader();
  stream.$disturbed = true;
  const decoder = new TextDecoder("utf-8", { fatal: false, ignoreBOM: false });
  return new ReadableStream({
    async pull(controller) {
      while (true) {
        const r = reader;
        if (!r) {
          controller.close();
          return;
        }
        const { value, done } = await r.read();
        if (done) {
          if (reader === r) {
            reader = undefined;
            r.releaseLock();
          }
          const tail = $TextDecoderDecode.$call(decoder, undefined, { stream: false });
          if (tail) {
            controller.enqueue(tail);
          }
          controller.close();
          return;
        }
        let text;
        try {
          text = $TextDecoderDecode.$call(decoder, value, { stream: true });
        } catch (e) {
          if (reader === r) {
            reader = undefined;
            try {
              await r.cancel(e);
            } finally {
              r.releaseLock();
            }
          }
          throw e;
        }
        if (text) {
          controller.enqueue(text);
          return;
        }
      }
    },
    async cancel(reason) {
      if (reader) {
        const r = reader;
        reader = undefined;
        try {
          await Promise.$resolve();
          await r.cancel(reason);
        } finally {
          r.releaseLock();
        }
      }
    },
  });
}

export function readableStreamToArrayBufferDirect(
  stream: ReadableStream,
  underlyingSource: any,
  asUint8Array: boolean,
) {
  var sink = new Bun.ArrayBufferSink();
  $putByIdDirectPrivate(stream, "underlyingSource", null);
  $putByIdDirectPrivate(stream, "start", undefined);
  $putByIdDirectPrivate(stream, "reader", {});
  stream.$disturbed = true;
  var highWaterMark = $getByIdDirectPrivate(stream, "highWaterMark");
  sink.start({ highWaterMark, asUint8Array });
  var capability = $newPromiseCapability(Promise);
  var ended = false;
  var pull = underlyingSource.pull;
  var close = underlyingSource.close;

  var controller = {
    start() {},
    close(_reason) {
      if (!ended) {
        ended = true;
        if (close) {
          close();
        }

        $fulfillPromise(capability.promise, sink.end());
      }
    },
    end() {
      if (!ended) {
        ended = true;
        if (close) {
          close();
        }
        $fulfillPromise(capability.promise, sink.end());
      }
    },
    flush() {
      return 0;
    },
    write: sink.write.bind(sink),
  };

  var didError = false;
  try {
    var firstPull = pull(controller);
  } catch (e) {
    didError = true;
    $putByIdDirectPrivate(stream, "reader", undefined);
    $readableStreamError(stream, e);
    return Promise.$reject(e);
  } finally {
    if (!$isPromise(firstPull) && !didError) {
      if (stream) {
        $putByIdDirectPrivate(stream, "reader", undefined);
        $readableStreamCloseIfPossible(stream);
      }
      controller = close = sink = pull = stream = undefined;
      return capability.promise;
    }
  }

  $assert($isPromise(firstPull));
  return firstPull.then(
    () => {
      if (!didError && stream) {
        $putByIdDirectPrivate(stream, "reader", undefined);
        $readableStreamCloseIfPossible(stream);
      }
      controller = close = sink = pull = stream = undefined;
      return capability.promise;
    },
    e => {
      didError = true;
      $putByIdDirectPrivate(stream, "reader", undefined);
      if ($getByIdDirectPrivate(stream, "state") === $streamReadable) $readableStreamError(stream, e);
      return Promise.$reject(e);
    },
  );
}

export async function readableStreamToTextDirect(stream, underlyingSource) {
  const capability = $initializeTextStream.$call(stream, underlyingSource, undefined);
  var reader = stream.getReader();

  while ($getByIdDirectPrivate(stream, "state") === $streamReadable) {
    var thisResult = await reader.read();
    if (thisResult.done) {
      break;
    }
  }

  try {
    reader.releaseLock();
  } catch {}
  reader = undefined;
  stream = undefined;

  return capability.promise;
}

export async function readableStreamToArrayDirect(stream, underlyingSource) {
  const capability = $initializeArrayStream.$call(stream, underlyingSource, undefined);
  underlyingSource = undefined;
  var reader = stream.getReader();
  try {
    while ($getByIdDirectPrivate(stream, "state") === $streamReadable) {
      var thisResult = await reader.read();
      if (thisResult.done) {
        break;
      }
    }

    try {
      reader.releaseLock();
    } catch {}
    reader = undefined;

    return Promise.$resolve(capability.promise);
  } finally {
    stream = undefined;
    reader = undefined;
  }
}

export function readableStreamDefineLazyIterators(prototype) {
  var asyncIterator = globalThis.Symbol.asyncIterator;

  var ReadableStreamAsyncIterator = async function* ReadableStreamAsyncIterator(stream, preventCancel) {
    var reader = stream.getReader();
    var deferredError;
    try {
      while (true) {
        var done, value;
        const firstResult = reader.readMany();
        if ($isPromise(firstResult)) {
          ({ done, value } = await firstResult);
        } else {
          ({ done, value } = firstResult);
        }

        if (done) {
          return;
        }
        yield* value;
      }
    } catch (e) {
      deferredError = e;
      throw e;
    } finally {
      reader.releaseLock();

      if (!preventCancel && !$isReadableStreamLocked(stream)) {
        const promise = stream.cancel(deferredError);
        if (Bun.peek.status(promise) === "rejected") {
          $markPromiseAsHandled(promise);
        }
      }
    }
  };
  var createAsyncIterator = function asyncIterator() {
    return ReadableStreamAsyncIterator(this, false);
  };
  var createValues = function values({ preventCancel = false } = { preventCancel: false }) {
    return ReadableStreamAsyncIterator(this, preventCancel);
  };
  $Object.$defineProperty(prototype, asyncIterator, { value: createAsyncIterator });
  $Object.$defineProperty(prototype, "values", { value: createValues });
  return prototype;
}
