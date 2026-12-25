// Source: bun-v1.5.0 src/jsc/webcore/AbortController.rs | Eco: bun-only

//! https://dom.spec.whatwg.org/#interface-abortcontroller

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsLocal = *!?;
pub type JsStructure = *!?;
pub type JsWrapper = *!?;
pub type JsRealm = *!?;
pub type WeakDomContextHandle = *!?;
pub type AbortSignalHandle = *!?;

/// Common native abort reasons shared with `AbortSignal`.
pub enum CommonAbortReason: u8 {
    Timeout = 0,
    UserAbort = 1,
    ConnectionClosed = 2,
}

/// Result of signaling an abort into JS/native listeners.
pub enum Outcome: u8 {
    Ok = 0,
    Stopped = 1,
    Uncatchable = 2,
}

pub @c {
    fn Bun__WeakDomContext__current(heap: JsHeap): WeakDomContextHandle;
    fn Bun__WeakDomContext__clone(ctx: WeakDomContextHandle): WeakDomContextHandle;
    fn Bun__WeakDomContext__release(ctx: WeakDomContextHandle);

    fn js_AbortController__signal(wrapper: JsWrapper, heap: JsHeap): JsWrapper;
    fn js_AbortController__set_signal(wrapper: JsWrapper, heap: JsHeap, signal: JsWrapper);
    fn js_AbortController__create(
        structure: JsStructure,
        heap: JsHeap,
        context: WeakDomContextHandle,
    ): JsWrapper;
    fn js_AbortController__into_js(heap: JsHeap, context: WeakDomContextHandle): JsWrapper;
    fn js_AbortController__realm(wrapper: JsWrapper, heap: JsHeap): JsRealm;

    fn js_JsScope__heap(cx: JsScope): JsHeap;
    fn js_JsLocal__is_undefined(value: JsLocal): bool;

    fn js_AbortSignal__in_context_object_in(
        context: WeakDomContextHandle,
        realm: JsRealm,
    ): JsWrapper;
    fn js_AbortSignal__payload_guard(wrapper: JsWrapper): AbortSignalHandle;
    fn js_AbortSignal__release_guard(guard: AbortSignalHandle);
    fn js_AbortSignal__abort_for(
        signal: AbortSignalHandle,
        cx: JsScope,
        reason: u8,
    ): u8;
    fn js_AbortSignal__abort_with(
        signal: AbortSignalHandle,
        cx: JsScope,
        reason: JsLocal,
    ): u8;
    fn js_AbortSignal__for_native_caller(outcome: u8): bool;
}

/// Owned weak reference to a DOM execution context; released in `~init()`.
pub struct WeakDomContext {
    raw: WeakDomContextHandle = null,

    static fn current(heap: JsHeap): WeakDomContext {
        return WeakDomContext{
            raw: unsafe { Bun__WeakDomContext__current(heap) },
        };
    }

    fn clone(): WeakDomContext {
        if (_.raw == null) return WeakDomContext{};
        return WeakDomContext{
            raw: unsafe { Bun__WeakDomContext__clone(_.raw) },
        };
    }

    /// Transfers raw ownership out to FFI without releasing on drop.
    fn intoRaw(*_): WeakDomContextHandle {
        const ptr = _.raw;
        _.raw = null;
        return ptr;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__WeakDomContext__release(_.raw); }
            _.raw = null;
        }
    }
}

/// RAII payload guard for `AbortSignal`; deterministically released in `~init()`.
pub struct AbortSignalGuard {
    raw: AbortSignalHandle = null,

    static fn acquire(wrapper: JsWrapper): AbortSignalGuard {
        return AbortSignalGuard{
            raw: unsafe { js_AbortSignal__payload_guard(wrapper) },
        };
    }

    fn abortFor(cx: JsScope, reason: CommonAbortReason): Outcome {
        const code = unsafe { js_AbortSignal__abort_for(_.raw, cx, @intFromEnum(reason)) };
        return @enumFromInt(code);
    }

    fn abortWith(cx: JsScope, reason: JsLocal): Outcome {
        const code = unsafe { js_AbortSignal__abort_with(_.raw, cx, reason) };
        return @enumFromInt(code);
    }

    ~init() {
        if (_.raw != null) {
            unsafe { js_AbortSignal__release_guard(_.raw); }
            _.raw = null;
        }
    }
}

/// WebIDL `AbortController` payload holding its originating `WeakDomContext`.
pub struct AbortController {
    /// For the signal, which is made when it is first needed.
    context: WeakDomContext = WeakDomContext{},

    static fn constructor(heap: JsHeap, structure: JsStructure): JsWrapper {
        let context = WeakDomContext.current(heap);
        return unsafe { js_AbortController__create(structure, heap, context.intoRaw()) };
    }

    static fn createForStream(heap: JsHeap): JsWrapper {
        let context = WeakDomContext.current(heap);
        return unsafe { js_AbortController__into_js(heap, context.intoRaw()) };
    }

    fn getSignal(wrapper: JsWrapper, heap: JsHeap): JsWrapper {
        const existing = unsafe { js_AbortController__signal(wrapper, heap) };
        if (existing != null) return existing;

        let cloned_ctx = _.context.clone();
        const realm = unsafe { js_AbortController__realm(wrapper, heap) };
        const signal = unsafe {
            js_AbortSignal__in_context_object_in(cloned_ctx.intoRaw(), realm)
        };
        unsafe { js_AbortController__set_signal(wrapper, heap, signal); }
        return signal;
    }

    /// Returns `true` on success, `false` if execution stopped (`Stopped`).
    fn abort(wrapper: JsWrapper, cx: JsScope, reason: JsLocal): bool {
        return _.signalAbort(wrapper, cx, reason) == .Ok;
    }

    /// Returns `true` on success, `false` if execution stopped for a native caller.
    fn abortForStream(wrapper: JsWrapper, cx: JsScope, reason: JsLocal): bool {
        const outcome = _.signalAbort(wrapper, cx, reason);
        return unsafe { js_AbortSignal__for_native_caller(@intFromEnum(outcome)) };
    }

    fn signalAbort(wrapper: JsWrapper, cx: JsScope, reason: JsLocal): Outcome {
        const heap = unsafe { js_JsScope__heap(cx) };
        const signal_wrapper = _.getSignal(wrapper, heap);
        const signal = AbortSignalGuard.acquire(signal_wrapper);
        if (unsafe { js_JsLocal__is_undefined(reason) }) {
            return signal.abortFor(cx, .UserAbort);
        }
        return signal.abortWith(cx, reason);
    }
}
