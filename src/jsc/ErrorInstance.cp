// Source: bun-v1.5.0 src/jsc/ErrorInstance.rs | Eco: bun-only

//! Bindings to `JSC::ErrorInstance` materialization and part-based construction.

pub type JSGlobalObject = *!?;
pub type JsHeap = *!?;
pub type JSString = *!?;
pub type ErrorInstanceHandle = *!?;

/// `JSC::ErrorType`.
pub enum ErrorType: u8 {
    Error = 0,
    EvalError = 1,
    RangeError = 2,
    ReferenceError = 3,
    SyntaxError = 4,
    TypeError = 5,
    URIError = 6,
}

/// Fields used to construct a `JSC::ErrorInstance` without capturing a new stack trace.
pub struct ErrorParts {
    kind: ErrorType = .Error,
    message: JSString = null,
    line: u32 = 0,
    column: u32 = 0,
    source_url: JSString = null,
    stack: JSString = null,
}

pub @c {
    fn JSC__ErrorInstance__materialize(error: ErrorInstanceHandle, global: JSGlobalObject);
    fn JSC__ErrorInstance__createFromParts(
        heap: JsHeap,
        kind: u8,
        message: JSString,
        line: u32,
        column: u32,
        source_url: JSString,
        stack: JSString,
    ): ErrorInstanceHandle;
}

/// Computes `stack`, `line`, `column` and `sourceURL` (invoking `Error.prepareStackTrace`).
pub fn materialize(error: ErrorInstanceHandle, global: JSGlobalObject) {
    unsafe { JSC__ErrorInstance__materialize(error, global); }
}

/// Constructs a `JSC::ErrorInstance` from explicit parts without capturing a stack trace.
pub fn createErrorFromParts(heap: JsHeap, parts: ErrorParts): ErrorInstanceHandle {
    return unsafe {
        JSC__ErrorInstance__createFromParts(
            heap,
            @intFromEnum(parts.kind),
            parts.message,
            parts.line,
            parts.column,
            parts.source_url,
            parts.stack,
        )
    };
}
