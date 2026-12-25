// Source: bun-v1.5.0 src/jsc/webcore/AbortSignal.rs | Eco: bun-only

//! https://dom.spec.whatwg.org/#interface-AbortSignal

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsGlobalObject = *!?;
pub type JsLocal = *!?;
pub type JSObject = *!?;
pub type JSValue = i64;
pub type JsWrapper = *!?;
pub type JsRealm = *!?;
pub type WeakDomContextHandle = *!?;
pub type JsRefHandle = *!?;
pub type StrongCellHandle = *!?;
pub type StrongHandleRaw = *!?;
pub type WeakValueHandle = *!?;
pub type ArmedTimeoutHandle = *!?;
pub type AbortFollowersHandle = *!?;
pub type MarkedListHandle = *!?;
pub type EventTargetHandle = *!?;
pub type WeakTargetHandle = *!?;
pub type AbortSignalRcHandle = *!?;
pub type AbortSignalWeakHandle = *!?;
pub type EventLoopHandle = *!?;

pub const TASK_TAG_ABORT_STEPS: u32 = 2;
pub const CONTEXT_ID_NONE: u64 = 0;
pub const EVENT_NAME_ABORT: u32 = 1;

pub enum CommonAbortReason: u8 {
    Timeout = 0,
    UserAbort = 1,
    ConnectionClosed = 2,
    RequestBodyTooLarge = 3,
}

pub enum DOMExceptionCode: u8 {
    AbortError = 20,
    TimeoutError = 23,
}

pub enum Terminated: u8 {
    NativeCode = 0,
    Listener = 1,
}

pub enum OutcomeKind: u8 {
    Ok = 0,
    TerminatedNative = 1,
    TerminatedListener = 2,
}

pub enum AbortReasonKind: u8 {
    Common = 0,
    Js = 1,
}

pub struct AbortReason {
    kind: AbortReasonKind = .Common,
    common: CommonAbortReason = .UserAbort,
    js_value: JSValue = 0,

    static fn fromCommon(reason: CommonAbortReason): AbortReason {
        return AbortReason{
            kind: .Common,
            common: reason,
            js_value: 0,
        };
    }

    static fn fromJs(val: JSValue): AbortReason {
        return AbortReason{
            kind: .Js,
            common: .UserAbort,
            js_value: val,
        };
    }
}

pub struct Timespec {
    sec: i64 = 0,
    nsec: i64 = 0,
}

pub struct Slot {
    index: u32 = 0,
}

pub struct Cursor {
    ids_start: u64 = 0,
    ids_end: u64 = 0,
    index: usize = 0,

    static fn upTo(end: u64): Cursor {
        return Cursor{
            ids_start: 0,
            ids_end: end,
            index: 0,
        };
    }
}

pub struct Progress {
    has_capture: bool = false,
    capture: Cursor = Cursor{},
    has_bubble: bool = false,
    bubble: Cursor = Cursor{},
    is_propagation_stopped: bool = false,

    fn endWithListenersOf(*_, target: EventTargetHandle) {
        const end = if (target != null)
            unsafe { js_EventTarget__next_listener_id(target) }
        else
            @as(u64, 0);
        const end_of_capture = if (_.has_bubble) @as(u64, 0) else end;
        if (!_.has_capture) {
            _.capture = Cursor.upTo(end_of_capture);
            _.has_capture = true;
        }
        if (!_.has_bubble) {
            _.bubble = Cursor.upTo(end);
            _.has_bubble = true;
        }
    }
}

pub err AbortSignalError {
    Stopped,
    TerminatedNative,
    TerminatedListener,
    JsException,
    InvalidArgType,
    OutOfMemory,
}

pub enum ListenerChangeKind: u8 {
    Added = 0,
    Removed = 1,
}

pub @c {
    fn bun_analytics__inc_abort_signal();

    fn Bun__VirtualMachine__global(): JsGlobalObject;
    fn Bun__VirtualMachine__script_allowed(): bool;
    fn Bun__VirtualMachine__event_loop(): EventLoopHandle;

    fn Bun__WeakDomContext__current(heap: JsHeap): WeakDomContextHandle;
    fn Bun__WeakDomContext__clone(ctx: WeakDomContextHandle): WeakDomContextHandle;
    fn Bun__WeakDomContext__release(ctx: WeakDomContextHandle);
    fn Bun__WeakDomContext__realm(ctx: WeakDomContextHandle, heap: JsHeap): JsHeap;
    fn Bun__WeakDomContext__is_stopped(ctx: WeakDomContextHandle): bool;
    fn Bun__WeakDomContext__is_js_execution_forbidden(ctx: WeakDomContextHandle): bool;
    fn Bun__WeakDomContext__enter_call(
        ctx: WeakDomContextHandle,
        cx: JsScope,
        callable: JsLocal,
        reason: JsLocal,
    ): bool;

    fn Bun__JsRef__empty(): JsRefHandle;
    fn Bun__JsRef__try_get(ref_handle: JsRefHandle): JsLocal;
    fn Bun__JsRef__release(ref_handle: JsRefHandle);

    fn Bun__StrongCell__empty(): StrongCellHandle;
    fn Bun__StrongCell__is_some(cell: StrongCellHandle): bool;
    fn Bun__StrongCell__set(cell: StrongCellHandle, strong_val: StrongHandleRaw);
    fn Bun__StrongCell__clear(cell: StrongCellHandle);
    fn Bun__StrongCell__release(cell: StrongCellHandle);

    fn Bun__Strong__get(strong_val: StrongHandleRaw): JsLocal;
    fn Bun__Strong__release(strong_val: StrongHandleRaw);

    fn Bun__WeakValue__undefined(): WeakValueHandle;
    fn Bun__WeakValue__new(val: JsLocal): WeakValueHandle;
    fn Bun__WeakValue__get(weak_val: WeakValueHandle, heap: JsHeap): JsLocal;
    fn Bun__WeakValue__release(weak_val: WeakValueHandle);

    fn Bun__ArmedTimeout__new(weak_sig: AbortSignalWeakHandle, milliseconds: u64): ArmedTimeoutHandle;
    fn Bun__ArmedTimeout__real_deadline(timeout: ArmedTimeoutHandle, out_ts: *Timespec!): bool;
    fn Bun__ArmedTimeout__release(timeout: ArmedTimeoutHandle);

    fn Bun__AbortFollowers__new(): AbortFollowersHandle;
    fn Bun__AbortFollowers__is_empty(followers: AbortFollowersHandle): bool;
    fn Bun__AbortFollowers__abort(followers: AbortFollowersHandle, reason: JSValue);
    fn Bun__AbortFollowers__release(followers: AbortFollowersHandle);

    fn Bun__MarkedList__begin(): MarkedListHandle;
    fn Bun__MarkedList__push(list: MarkedListHandle, obj: JsWrapper);
    fn Bun__MarkedList__len(list: MarkedListHandle): usize;
    fn Bun__MarkedList__get(list: MarkedListHandle, idx: usize): JsWrapper;
    fn Bun__MarkedList__end(list: MarkedListHandle);

    fn js_JsHeap__from_global(global: JsGlobalObject): JsHeap;
    fn js_JsHeap__create_latin1_string(heap: JsHeap, ptr: [*]const u8!, len: usize): JsLocal;
    fn js_JsHeap__has_pending_termination(heap: JsHeap): bool;
    fn js_JsHeap__async_local_stores(heap: JsHeap): JsLocal;
    fn js_JsHeap__error_invalid_arg_type(heap: JsHeap, msg_ptr: [*]const u8!, msg_len: usize): JsLocal;

    fn js_JsScope__heap(cx: JsScope): JsHeap;
    fn js_JsScope__global(cx: JsScope): JsGlobalObject;
    fn js_JsScope__take_termination(cx: JsScope): bool;
    fn js_JsScope__in_realm_of(cx: JsScope, obj: JSObject): JsScope;
    fn js_JsScope__begin(global: JsGlobalObject): JsScope;
    fn js_JsScope__end(cx: JsScope);
    fn js_JsScope__with_async_context_timeout(
        cx: JsScope,
        stores: JsLocal,
        sig: *const AbortSignal!,
        global: JsGlobalObject,
    );

    fn js_JsLocal__undefined(): JsLocal;
    fn js_JsLocal__null_value(): JSValue;
    fn js_JsLocal__is_undefined(val: JsLocal): bool;
    fn js_JsLocal__is_undefined_or_null(val: JsLocal): bool;
    fn js_JsLocal__to_js(val: JsLocal): JSValue;
    fn js_JsLocal__from_js(heap: JsHeap, raw: JsLocal): JsLocal;
    fn js_JsLocal__number(n: f64): JsLocal;
    fn js_JsLocal__to_strong(val: JsLocal, heap: JsHeap): StrongHandleRaw;
    fn js_JsLocal__as_callable(val: JsLocal): JsLocal;
    fn js_JsLocal__downcast_object(val: JsLocal): JSObject;
    fn js_JsLocal__as_abort_signal_wrapper(val: JsLocal): JsWrapper;

    fn js_JsWrapper__base(wrapper: JsWrapper): EventTargetHandle;
    fn js_JsWrapper__as_value(wrapper: JsWrapper): JsLocal;
    fn js_JsWrapper__to_js(wrapper: JsWrapper): JSValue;
    fn js_JsWrapper__set_js_ref_weak(wrapper: JsWrapper);
    fn js_JsWrapper__downgrade_target(target: EventTargetHandle): WeakTargetHandle;
    fn js_WeakTarget__get(weak_target: WeakTargetHandle, heap: JsHeap): EventTargetHandle;
    fn js_WeakTarget__release(weak_target: WeakTargetHandle);

    fn js_DOMException__create_with_code(heap: JsHeap, code: u8, message: JsLocal): JsLocal;
    fn js_Global__create_node_abort_error(global: JsGlobalObject, reason: JSValue): JSValue;
    fn js_Global__throw_stopped(global: JsGlobalObject);
    fn js_Global__throw_value(heap: JsHeap, val: JsLocal);
    fn js_Global__throw_invalid_arg_type_signal(
        global: JsGlobalObject,
        index: usize,
        item: JSValue,
    );

    fn js_Event__create(realm: JsHeap, event_name: u32): JsWrapper;
    fn js_EventTarget__new_for_abort_signal(ctx: WeakDomContextHandle): EventTargetHandle;
    fn js_EventTarget__has_listeners(target: EventTargetHandle, heap: JsHeap, event_name: u32): bool;
    fn js_EventTarget__next_listener_id(target: EventTargetHandle): u64;
    fn js_EventTarget__remove(target: EventTargetHandle, heap: JsHeap, listener_id: u64);
    fn js_EventTarget__keep(target: EventTargetHandle, heap: JsHeap, func: JSObject, out_slot: *u32!): bool;
    fn js_EventTarget__kept(target: EventTargetHandle, heap: JsHeap, slot: u32): JSObject;
    fn js_EventTarget__release_slot(target: EventTargetHandle, heap: JsHeap, slot: u32);
    fn js_EventTarget__event_handler(target: EventTargetHandle, heap: JsHeap, event_name: u32): JsLocal;
    fn js_EventTarget__set_event_handler(
        target: EventTargetHandle,
        heap: JsHeap,
        event_name: u32,
        value: JsLocal,
    ): bool;
    fn js_EventTarget__fire_from(
        target: EventTargetHandle,
        cx: JsScope,
        event: JsWrapper,
        progress: *Progress!,
    ): bool;
    fn js_EventTarget__downcast_abort_signal(target: EventTargetHandle): JsWrapper;

    fn js_AbortSignal__create(
        heap: JsHeap,
        target: EventTargetHandle,
        sig_rc: AbortSignalRcHandle,
    ): JsWrapper;
    fn js_AbortSignal__from_js(value: JSValue): AbortSignalRcHandle;
    fn js_AbortSignal__payload_from_wrapper(wrapper: JsWrapper): *AbortSignal!;
    fn js_AbortSignal__set_reason(wrapper: JsWrapper, heap: JsHeap, reason: JsLocal);
    fn js_AbortSignal__async_context(wrapper: JsWrapper, heap: JsHeap): JsLocal;
    fn js_AbortSignal__set_async_context(wrapper: JsWrapper, heap: JsHeap, stores: JsLocal);
    fn js_AbortSignal__iter_signals(
        cx: JsScope,
        signals: JsLocal,
        out_list: MarkedListHandle,
    ): bool;

    fn Bun__AbortSignalRc__alloc(sig: *const AbortSignal!): AbortSignalRcHandle;
    fn Bun__AbortSignalRc__clone(rc: AbortSignalRcHandle): AbortSignalRcHandle;
    fn Bun__AbortSignalRc__downgrade(rc: AbortSignalRcHandle): AbortSignalWeakHandle;
    fn Bun__AbortSignalRc__deref(rc: AbortSignalRcHandle): *AbortSignal!;
    fn Bun__AbortSignalRc__release(rc: AbortSignalRcHandle);

    fn Bun__AbortSignalWeak__clone(w: AbortSignalWeakHandle): AbortSignalWeakHandle;
    fn Bun__AbortSignalWeak__upgrade(w: AbortSignalWeakHandle): AbortSignalRcHandle;
    fn Bun__AbortSignalWeak__ptr_eq(a: AbortSignalWeakHandle, b: AbortSignalWeakHandle): bool;
    fn Bun__AbortSignalWeak__release(w: AbortSignalWeakHandle);

    fn Bun__EventLoop__enqueue_abort_steps(
        loop_handle: EventLoopHandle,
        sig_rc: AbortSignalRcHandle,
        progress: *const Progress!,
        reason_strong: StrongHandleRaw,
    );
}

/// Owned weak reference to a DOM execution context; deterministically released in `~init()`.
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

    fn realm(heap: JsHeap): JsHeap {
        if (_.raw == null) return @as(JsHeap, null);
        return unsafe { Bun__WeakDomContext__realm(_.raw, heap) };
    }

    fn isStopped(): bool {
        if (_.raw == null) return true;
        return unsafe { Bun__WeakDomContext__is_stopped(_.raw) };
    }

    fn isJsExecutionForbidden(): bool {
        if (_.raw == null) return true;
        return unsafe { Bun__WeakDomContext__is_js_execution_forbidden(_.raw) };
    }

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

/// Owned `StrongCell` wrapper keeping the JS wrapper alive while observed.
pub struct StrongCell {
    raw: StrongCellHandle = null,

    static fn empty(): StrongCell {
        return StrongCell{
            raw: unsafe { Bun__StrongCell__empty() },
        };
    }

    fn isSome(): bool {
        if (_.raw == null) return false;
        return unsafe { Bun__StrongCell__is_some(_.raw) };
    }

    fn set(*_, strong_val: StrongHandleRaw) {
        if (_.raw != null) {
            unsafe { Bun__StrongCell__set(_.raw, strong_val); }
        }
    }

    fn clear(*_) {
        if (_.raw != null) {
            unsafe { Bun__StrongCell__clear(_.raw); }
        }
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__StrongCell__release(_.raw); }
            _.raw = null;
        }
    }
}

/// Owned `Strong` GC root handle; deterministically released in `~init()`.
pub struct StrongHandle {
    raw: StrongHandleRaw = null,

    fn get(): JsLocal {
        if (_.raw == null) return unsafe { js_JsLocal__undefined() };
        return unsafe { Bun__Strong__get(_.raw) };
    }

    fn intoRaw(*_): StrongHandleRaw {
        const ptr = _.raw;
        _.raw = null;
        return ptr;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__Strong__release(_.raw); }
            _.raw = null;
        }
    }
}

/// Owned `WeakValue` cell for `signal.reason`.
pub struct WeakValueCell {
    raw: WeakValueHandle = null,

    static fn undefinedVal(): WeakValueCell {
        return WeakValueCell{
            raw: unsafe { Bun__WeakValue__undefined() },
        };
    }

    fn get(heap: JsHeap): JsLocal {
        if (_.raw == null) return @as(JsLocal, null);
        return unsafe { Bun__WeakValue__get(_.raw, heap) };
    }

    fn replace(*_, val: JsLocal) {
        const next = unsafe { Bun__WeakValue__new(val) };
        if (_.raw != null) {
            unsafe { Bun__WeakValue__release(_.raw); }
        }
        _.raw = next;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__WeakValue__release(_.raw); }
            _.raw = null;
        }
    }
}

/// Owned `ArmedTimeout` handle; cancels timer on drop.
pub struct ArmedTimeout {
    raw: ArmedTimeoutHandle = null,

    static fn new(weak_sig: AbortSignalWeakHandle, milliseconds: u64): ArmedTimeout {
        return ArmedTimeout{
            raw: unsafe { Bun__ArmedTimeout__new(weak_sig, milliseconds) },
        };
    }

    fn isSome(): bool {
        return _.raw != null;
    }

    fn realDeadline(): Timespec? {
        if (_.raw == null) return null;
        let ts = Timespec{};
        const ok = unsafe { Bun__ArmedTimeout__real_deadline(_.raw, &ts) };
        if (ok) return ts;
        return null;
    }

    fn clear(*_) {
        if (_.raw != null) {
            unsafe { Bun__ArmedTimeout__release(_.raw); }
            _.raw = null;
        }
    }

    ~init() {
        _.clear();
    }
}

/// Owned `AbortFollowers` list.
pub struct AbortFollowers {
    raw: AbortFollowersHandle = null,

    static fn init(): AbortFollowers {
        return AbortFollowers{
            raw: unsafe { Bun__AbortFollowers__new() },
        };
    }

    fn isEmpty(): bool {
        if (_.raw == null) return true;
        return unsafe { Bun__AbortFollowers__is_empty(_.raw) };
    }

    fn abort(*_, reason: JSValue) {
        if (_.raw != null) {
            unsafe { Bun__AbortFollowers__abort(_.raw, reason); }
        }
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__AbortFollowers__release(_.raw); }
            _.raw = null;
        }
    }
}

/// Scoped `MarkedList` guard preventing GC collection of JS wrappers during abort dispatch.
pub struct MarkedListGuard {
    raw: MarkedListHandle = null,

    static fn begin(): MarkedListGuard {
        return MarkedListGuard{
            raw: unsafe { Bun__MarkedList__begin() },
        };
    }

    fn push(*_, obj: JsWrapper) {
        if (_.raw != null && obj != null) {
            unsafe { Bun__MarkedList__push(_.raw, obj); }
        }
    }

    fn len(): usize {
        if (_.raw == null) return 0;
        return unsafe { Bun__MarkedList__len(_.raw) };
    }

    fn get(idx: usize): JsWrapper {
        if (_.raw == null) return @as(JsWrapper, null);
        return unsafe { Bun__MarkedList__get(_.raw, idx) };
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__MarkedList__end(_.raw); }
            _.raw = null;
        }
    }
}

/// Entry describing a listener on an `EventTarget` to be removed when this signal aborts.
pub struct ListenerToRemove {
    id: u64 = 0,
    target: WeakTargetHandle = null,
    listener: u64 = 0,
    active: bool = false,

    ~init() {
        if (_.target != null) {
            unsafe { js_WeakTarget__release(_.target); }
            _.target = null;
        }
    }
}

/// A JS abort algorithm registered via `addAbortAlgorithm`.
pub struct Algorithm {
    id: u64 = 0,
    slot: Slot = Slot{},
    context: WeakDomContextHandle = null,
    active: bool = false,

    ~init() {
        if (_.context != null) {
            unsafe { Bun__WeakDomContext__release(_.context); }
            _.context = null;
        }
    }
}

/// Source signal link entry: `(weak_source, id_in_source_dependents)`.
pub struct SourceLink {
    source: AbortSignalWeakHandle = null,
    dependent_id: u64 = 0,

    ~init() {
        if (_.source != null) {
            unsafe { Bun__AbortSignalWeak__release(_.source); }
            _.source = null;
        }
    }
}

/// Dependent signal link entry: `(id, weak_dependent)`.
pub struct DependentLink {
    id: u64 = 0,
    dependent: AbortSignalWeakHandle = null,
    active: bool = false,

    ~init() {
        if (_.dependent != null) {
            unsafe { Bun__AbortSignalWeak__release(_.dependent); }
            _.dependent = null;
        }
    }
}

/// RAII handle held by an event listener; dropping it cancels automatic removal on abort.
pub struct ListenerRemoval {
    signal: AbortSignalWeakHandle = null,
    id: u64 = 0,

    ~init() {
        if (_.signal != null) {
            const rc = unsafe { Bun__AbortSignalWeak__upgrade(_.signal) };
            if (rc != null) {
                const sig = unsafe { Bun__AbortSignalRc__deref(rc) };
                unsafe {
                    sig.removePendingListenerRemoval(_.id);
                    sig.didLoseObserver();
                    Bun__AbortSignalRc__release(rc);
                }
            }
            unsafe { Bun__AbortSignalWeak__release(_.signal); }
            _.signal = null;
        }
    }
}

/// Owned strong reference to an `AbortSignal` (`Rc<AbortSignal>`).
pub struct AbortSignalRef {
    raw: AbortSignalRcHandle = null,

    fn clone(): AbortSignalRef {
        if (_.raw == null) return AbortSignalRef{};
        return AbortSignalRef{
            raw: unsafe { Bun__AbortSignalRc__clone(_.raw) },
        };
    }

    fn deref(): *AbortSignal! {
        return unsafe { Bun__AbortSignalRc__deref(_.raw) };
    }

    fn intoRaw(*_): AbortSignalRcHandle {
        const ptr = _.raw;
        _.raw = null;
        return ptr;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__AbortSignalRc__release(_.raw); }
            _.raw = null;
        }
    }

    fn memoryCost(): usize {
        const sig = _.deref();
        return unsafe { sig.memoryCost() };
    }

    fn getAborted(): bool {
        const sig = _.deref();
        return unsafe { sig.aborted() };
    }

    fn getReason(heap: JsHeap): JsLocal {
        const sig = _.deref();
        return unsafe { sig.reason(heap) };
    }

    fn getOnabort(wrapper: JsWrapper, heap: JsHeap): JsLocal {
        const base = unsafe { js_JsWrapper__base(wrapper) };
        return unsafe { js_EventTarget__event_handler(base, heap, EVENT_NAME_ABORT) };
    }

    fn setOnabort(wrapper: JsWrapper, heap: JsHeap, value: JsLocal)! {
        const base = unsafe { js_JsWrapper__base(wrapper) };
        if (!unsafe { js_EventTarget__set_event_handler(base, heap, EVENT_NAME_ABORT, value) }) {
            return error.JsException;
        }
    }

    fn throwIfAborted(heap: JsHeap)! {
        const sig = _.deref();
        if (unsafe { sig.aborted() }) {
            const r = unsafe { sig.reason(heap) };
            unsafe { js_Global__throw_value(heap, r); }
            return error.JsException;
        }
    }

    static fn abort(heap: JsHeap, reason_val: JsLocal): JsWrapper {
        const ctx = WeakDomContext.current(heap);
        let sig_ref = AbortSignal.inContext(move ctx);
        const sig = sig_ref.deref();
        unsafe {
            sig.setAbortedAtomic(true);
            if (js_JsLocal__is_undefined(reason_val)) {
                sig.common_reason = .UserAbort;
                sig.has_common_reason = true;
            } else {
                sig.setReason(heap, reason_val);
            }
            return sig.objectIn(heap);
        }
    }

    static fn timeout(heap: JsHeap, milliseconds: u64): JsWrapper {
        const ctx = WeakDomContext.current(heap);
        let sig_ref = AbortSignal.inContext(move ctx);
        const sig = sig_ref.deref();
        unsafe {
            const weak = Bun__AbortSignalWeak__clone(sig.self_weak);
            let t = ArmedTimeout.new(weak, milliseconds);
            sig.setTimeout(move t);
            const obj = sig.objectIn(heap);
            const stores = js_JsHeap__async_local_stores(heap);
            if (stores != null) {
                js_AbortSignal__set_async_context(obj, heap, stores);
            }
            return obj;
        }
    }

    static fn any(cx: JsScope, signals: JsLocal): JsWrapper! {
        const heap = unsafe { js_JsScope__heap(cx) };
        let ctx = WeakDomContext.current(heap);
        if (unsafe { js_JsLocal__is_undefined_or_null(signals) }) {
            const msg = "signals can not be converted to sequence";
            * = unsafe { js_JsHeap__error_invalid_arg_type(heap, msg.ptr, msg.len) };
            return error.InvalidArgType;
        }
        let sources = MarkedListGuard.begin();
        if (!unsafe { js_AbortSignal__iter_signals(cx, signals, sources.raw) }) {
            return error.JsException;
        }
        let sig_ref = AbortSignal.inContext(move ctx);
        const sig = sig_ref.deref();
        const obj = unsafe { sig.objectIn(heap) };
        const count = sources.len();
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const src_wrapper = sources.get(i);
            const src_sig = unsafe { js_AbortSignal__payload_from_wrapper(src_wrapper) };
            if (unsafe { src_sig.aborted() }) {
                const r = unsafe { src_sig.reason(heap) };
                const out = unsafe { sig.abortWith(cx, r) };
                if (out != .Ok) return error.Stopped;
                return obj;
            }
        }
        unsafe { sig.markDependent(); }
        let j: usize = 0;
        while (j < count) : (j += 1) {
            const src_wrapper = sources.get(j);
            const src_sig = unsafe { js_AbortSignal__payload_from_wrapper(src_wrapper) };
            unsafe { sig.addSource(src_sig)?; }
        }
        return obj;
    }

    fn addAbortAlgorithm(wrapper: JsWrapper, heap: JsHeap, algorithm: JsLocal): JsLocal! {
        const sig = _.deref();
        std.debug.assert(!unsafe { sig.aborted() });
        const func = unsafe { js_JsLocal__downcast_object(algorithm) };
        std.debug.assert(func != null);
        const base = unsafe { js_JsWrapper__base(wrapper) };
        let slot_idx: u32 = 0;
        if (!unsafe { js_EventTarget__keep(base, heap, func, &slot_idx) }) {
            return error.OutOfMemory;
        }
        const ctx = unsafe { Bun__WeakDomContext__current(heap) };
        const id = unsafe { sig.pushAlgorithm(Slot{ index: slot_idx }, ctx)? };
        unsafe { sig.didGainObserver(); }
        return unsafe { js_JsLocal__number(@floatFromInt(id)) };
    }

    fn removeAbortAlgorithm(wrapper: JsWrapper, heap: JsHeap, id_f64: f64) {
        const sig = _.deref();
        const id: u64 = @intFromFloat(id_f64);
        if (slot := unsafe { sig.removeAlgorithm(id) }) {
            const base = unsafe { js_JsWrapper__base(wrapper) };
            unsafe {
                js_EventTarget__release_slot(base, heap, slot.index);
                sig.didLoseObserver();
            }
        }
    }
}

/// Owned weak reference to an `AbortSignal`.
pub struct WeakAbortSignal {
    raw: AbortSignalWeakHandle = null,

    fn upgrade(): AbortSignalRef? {
        if (_.raw == null) return null;
        const rc = unsafe { Bun__AbortSignalWeak__upgrade(_.raw) };
        if (rc == null) return null;
        return AbortSignalRef{ raw: rc };
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__AbortSignalWeak__release(_.raw); }
            _.raw = null;
        }
    }
}

/// Keeps the signal's JS object and listeners alive while a native operation is pending.
pub struct PendingAbortSignal {
    signal: AbortSignalRef = AbortSignalRef{},

    static fn new(move sig: AbortSignalRef): PendingAbortSignal {
        const raw_sig = sig.deref();
        unsafe {
            raw_sig.pending += 1;
            raw_sig.didGainObserver();
        }
        return PendingAbortSignal{ signal: move sig };
    }

    ~init() {
        if (_.signal.raw != null) {
            const raw_sig = _.signal.deref();
            unsafe {
                if (raw_sig.pending > 0) {
                    raw_sig.pending -= 1;
                }
                raw_sig.didLoseObserver();
            }
        }
    }
}

/// Lazily allocated link state for signals with timeouts, listeners, algorithms, or dependents.
pub struct Links {
    last_id: u64 = 0,
    timeout: ArmedTimeout = ArmedTimeout{},
    listeners_ptr: ([*]ListenerToRemove!)? = null,
    listeners_len: usize = 0,
    listeners_cap: usize = 0,
    listeners_active: usize = 0,
    algorithms_ptr: ([*]Algorithm!)? = null,
    algorithms_len: usize = 0,
    algorithms_cap: usize = 0,
    algorithms_active: usize = 0,
    is_dependent: bool = false,
    sources_ptr: ([*]SourceLink!)? = null,
    sources_len: usize = 0,
    sources_cap: usize = 0,
    live_sources: usize = 0,
    dependents_ptr: ([*]DependentLink!)? = null,
    dependents_len: usize = 0,
    dependents_cap: usize = 0,
    dependents_active: usize = 0,

    fn nextId(*_): u64 {
        _.last_id += 1;
        return _.last_id;
    }

    fn bytesOnHeap(): usize {
        return _.listeners_cap * @sizeOf(ListenerToRemove)
            + _.algorithms_cap * @sizeOf(Algorithm)
            + _.sources_cap * @sizeOf(SourceLink)
            + _.dependents_cap * @sizeOf(DependentLink);
    }

    fn pushListenerToRemove(*_, id: u64, target: WeakTargetHandle, listener: u64)! {
        if (_.listeners_len == _.listeners_cap) {
            const new_cap = if (_.listeners_cap == 0) @as(usize, 4) else _.listeners_cap * 2;
            let new_slice = unsafe { std.heap.c_allocator.alloc(ListenerToRemove, new_cap)? };
            if (old_ptr := _.listeners_ptr) {
                let i: usize = 0;
                while (i < _.listeners_len) : (i += 1) {
                    new_slice[i] = unsafe { old_ptr[i] };
                }
                unsafe { std.heap.c_allocator.free(old_ptr[0.._.listeners_cap]); }
            }
            _.listeners_ptr = new_slice.ptr;
            _.listeners_cap = new_cap;
        }
        if (_.listeners_ptr != null) {
            let ptr = _.listeners_ptr.?;
            unsafe {
                ptr[_.listeners_len] = ListenerToRemove{
                    id: id,
                    target: target,
                    listener: listener,
                    active: true,
                };
            }
            _.listeners_len += 1;
            _.listeners_active += 1;
        }
    }

    fn removeListenerToRemove(*_, id: u64) {
        if (ptr := _.listeners_ptr) {
            let i: usize = 0;
            while (i < _.listeners_len) : (i += 1) {
                if (unsafe { ptr[i].active && ptr[i].id == id }) {
                    unsafe {
                        ptr[i].active = false;
                        if (ptr[i].target != null) {
                            js_WeakTarget__release(ptr[i].target);
                            ptr[i].target = null;
                        }
                    }
                    if (_.listeners_active > 0) _.listeners_active -= 1;
                    return;
                }
            }
        }
    }

    fn pushAlgorithm(*_, id: u64, slot: Slot, ctx: WeakDomContextHandle)! {
        if (_.algorithms_len == _.algorithms_cap) {
            const new_cap = if (_.algorithms_cap == 0) @as(usize, 4) else _.algorithms_cap * 2;
            let new_slice = unsafe { std.heap.c_allocator.alloc(Algorithm, new_cap)? };
            if (old_ptr := _.algorithms_ptr) {
                let i: usize = 0;
                while (i < _.algorithms_len) : (i += 1) {
                    new_slice[i] = unsafe { old_ptr[i] };
                }
                unsafe { std.heap.c_allocator.free(old_ptr[0.._.algorithms_cap]); }
            }
            _.algorithms_ptr = new_slice.ptr;
            _.algorithms_cap = new_cap;
        }
        if (_.algorithms_ptr != null) {
            let ptr = _.algorithms_ptr.?;
            unsafe {
                ptr[_.algorithms_len] = Algorithm{
                    id: id,
                    slot: slot,
                    context: ctx,
                    active: true,
                };
            }
            _.algorithms_len += 1;
            _.algorithms_active += 1;
        }
    }

    fn removeAlgorithm(*_, id: u64): Slot? {
        if (ptr := _.algorithms_ptr) {
            let i: usize = 0;
            while (i < _.algorithms_len) : (i += 1) {
                if (unsafe { ptr[i].active && ptr[i].id == id }) {
                    const found_slot = unsafe { ptr[i].slot };
                    unsafe {
                        ptr[i].active = false;
                        if (ptr[i].context != null) {
                            Bun__WeakDomContext__release(ptr[i].context);
                            ptr[i].context = null;
                        }
                    }
                    if (_.algorithms_active > 0) _.algorithms_active -= 1;
                    return found_slot;
                }
            }
        }
        return null;
    }

    fn clearAlgorithms(*_) {
        if (ptr := _.algorithms_ptr) {
            let i: usize = 0;
            while (i < _.algorithms_len) : (i += 1) {
                if (unsafe { ptr[i].context != null }) {
                    unsafe {
                        Bun__WeakDomContext__release(ptr[i].context);
                        ptr[i].context = null;
                    }
                }
                unsafe { ptr[i].active = false; }
            }
        }
        _.algorithms_len = 0;
        _.algorithms_active = 0;
    }

    fn pushSource(*_, src: AbortSignalWeakHandle, dep_id: u64)! {
        if (_.sources_len == _.sources_cap) {
            const new_cap = if (_.sources_cap == 0) @as(usize, 4) else _.sources_cap * 2;
            let new_slice = unsafe { std.heap.c_allocator.alloc(SourceLink, new_cap)? };
            if (old_ptr := _.sources_ptr) {
                let i: usize = 0;
                while (i < _.sources_len) : (i += 1) {
                    new_slice[i] = unsafe { old_ptr[i] };
                }
                unsafe { std.heap.c_allocator.free(old_ptr[0.._.sources_cap]); }
            }
            _.sources_ptr = new_slice.ptr;
            _.sources_cap = new_cap;
        }
        if (_.sources_ptr != null) {
            let ptr = _.sources_ptr.?;
            unsafe {
                ptr[_.sources_len] = SourceLink{
                    source: src,
                    dependent_id: dep_id,
                };
            }
            _.sources_len += 1;
        }
    }

    fn lastDependentMatches(weak_sig: AbortSignalWeakHandle): bool {
        if (_.dependents_len == 0) return false;
        if (ptr := _.dependents_ptr) {
            let i: usize = _.dependents_len;
            while (i > 0) {
                i -= 1;
                if (unsafe { ptr[i].active }) {
                    return unsafe { Bun__AbortSignalWeak__ptr_eq(ptr[i].dependent, weak_sig) };
                }
            }
        }
        return false;
    }

    fn pushDependent(*_, id: u64, dep: AbortSignalWeakHandle)! {
        if (_.dependents_len == _.dependents_cap) {
            const new_cap = if (_.dependents_cap == 0) @as(usize, 4) else _.dependents_cap * 2;
            let new_slice = unsafe { std.heap.c_allocator.alloc(DependentLink, new_cap)? };
            if (old_ptr := _.dependents_ptr) {
                let i: usize = 0;
                while (i < _.dependents_len) : (i += 1) {
                    new_slice[i] = unsafe { old_ptr[i] };
                }
                unsafe { std.heap.c_allocator.free(old_ptr[0.._.dependents_cap]); }
            }
            _.dependents_ptr = new_slice.ptr;
            _.dependents_cap = new_cap;
        }
        if (_.dependents_ptr != null) {
            let ptr = _.dependents_ptr.?;
            unsafe {
                ptr[_.dependents_len] = DependentLink{
                    id: id,
                    dependent: dep,
                    active: true,
                };
            }
            _.dependents_len += 1;
            _.dependents_active += 1;
        }
    }

    fn removeDependent(*_, id: u64) {
        if (ptr := _.dependents_ptr) {
            let i: usize = 0;
            while (i < _.dependents_len) : (i += 1) {
                if (unsafe { ptr[i].active && ptr[i].id == id }) {
                    unsafe {
                        ptr[i].active = false;
                        if (ptr[i].dependent != null) {
                            Bun__AbortSignalWeak__release(ptr[i].dependent);
                            ptr[i].dependent = null;
                        }
                    }
                    if (_.dependents_active > 0) _.dependents_active -= 1;
                    return;
                }
            }
        }
    }

    ~init() {
        _.timeout.clear();
        if (ptr := _.listeners_ptr) {
            let i: usize = 0;
            while (i < _.listeners_len) : (i += 1) {
                if (unsafe { ptr[i].target != null }) {
                    unsafe { js_WeakTarget__release(ptr[i].target); }
                }
            }
            unsafe { std.heap.c_allocator.free(ptr[0.._.listeners_cap]); }
            _.listeners_ptr = null;
            _.listeners_len = 0;
            _.listeners_cap = 0;
        }
        if (ptr := _.algorithms_ptr) {
            let i: usize = 0;
            while (i < _.algorithms_len) : (i += 1) {
                if (unsafe { ptr[i].context != null }) {
                    unsafe { Bun__WeakDomContext__release(ptr[i].context); }
                }
            }
            unsafe { std.heap.c_allocator.free(ptr[0.._.algorithms_cap]); }
            _.algorithms_ptr = null;
            _.algorithms_len = 0;
            _.algorithms_cap = 0;
        }
        if (ptr := _.sources_ptr) {
            let i: usize = 0;
            while (i < _.sources_len) : (i += 1) {
                if (unsafe { ptr[i].source != null }) {
                    unsafe { Bun__AbortSignalWeak__release(ptr[i].source); }
                }
            }
            unsafe { std.heap.c_allocator.free(ptr[0.._.sources_cap]); }
            _.sources_ptr = null;
            _.sources_len = 0;
            _.sources_cap = 0;
        }
        if (ptr := _.dependents_ptr) {
            let i: usize = 0;
            while (i < _.dependents_len) : (i += 1) {
                if (unsafe { ptr[i].dependent != null }) {
                    unsafe { Bun__AbortSignalWeak__release(ptr[i].dependent); }
                }
            }
            unsafe { std.heap.c_allocator.free(ptr[0.._.dependents_cap]); }
            _.dependents_ptr = null;
            _.dependents_len = 0;
            _.dependents_cap = 0;
        }
    }
}

/// Core DOM `AbortSignal` state. Native code can hold one without an attached JS wrapper.
pub struct AbortSignal {
    self_weak: AbortSignalWeakHandle = null,
    context: WeakDomContext = WeakDomContext{},
    this_value: JsRefHandle = null,
    kept_object: StrongCell = StrongCell{},
    is_aborted: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    has_js_listener: bool = false,
    is_aborting: bool = false,
    has_common_reason: bool = false,
    common_reason: CommonAbortReason = .UserAbort,
    reason_cell: WeakValueCell = WeakValueCell{},
    pending: u32 = 0,
    followers: AbortFollowers = AbortFollowers{},
    has_links: bool = false,
    links_data: Links = Links{},

    static fn new(global: JsGlobalObject): AbortSignalRef {
        const heap = unsafe { js_JsHeap__from_global(global) };
        const ctx = WeakDomContext.current(heap);
        return AbortSignal.inContext(move ctx);
    }

    static fn inContext(move context: WeakDomContext): AbortSignalRef {
        let sig = AbortSignal{
            self_weak: null,
            context: move context,
            this_value: unsafe { Bun__JsRef__empty() },
            kept_object: StrongCell.empty(),
            is_aborted: std.atomic.Value(bool).init(false),
            has_js_listener: false,
            is_aborting: false,
            has_common_reason: false,
            common_reason: .UserAbort,
            reason_cell: WeakValueCell.undefinedVal(),
            pending: 0,
            followers: AbortFollowers.init(),
            has_links: false,
            links_data: Links{},
        };
        const rc = unsafe { Bun__AbortSignalRc__alloc(&sig) };
        const placed = unsafe { Bun__AbortSignalRc__deref(rc) };
        unsafe {
            placed.self_weak = Bun__AbortSignalRc__downgrade(rc);
        }
        return AbortSignalRef{ raw: rc };
    }

    static fn create(global: JsGlobalObject): JSValue {
        let sig_ref = AbortSignal.new(global);
        const sig = sig_ref.deref();
        return unsafe { sig.toJs(global) };
    }

    fn refHandle(): AbortSignalRef {
        const rc = unsafe { Bun__AbortSignalWeak__upgrade(_.self_weak) };
        std.debug.assert(rc != null);
        return AbortSignalRef{ raw: rc };
    }

    static fn refFromJs(value: JSValue): AbortSignalRef? {
        const rc = unsafe { js_AbortSignal__from_js(value) };
        if (rc == null) return null;
        return AbortSignalRef{ raw: rc };
    }

    fn toJs(*_, global: JsGlobalObject): JSValue {
        const heap = unsafe { js_JsHeap__from_global(global) };
        const obj = _.objectIn(heap);
        return unsafe { js_JsWrapper__to_js(obj) };
    }

    fn ensureLinks(*_): *Links {
        _.has_links = true;
        return &_.links_data;
    }

    fn memoryCost(): usize {
        const links_bytes = if (_.has_links)
            @sizeOf(Links) + _.links_data.bytesOnHeap()
        else
            @as(usize, 0);
        return @sizeOf(AbortSignal) + links_bytes;
    }

    fn object(heap: JsHeap): JsWrapper {
        const raw = unsafe { Bun__JsRef__try_get(_.this_value) };
        if (raw == null) return @as(JsWrapper, null);
        const local = unsafe { js_JsLocal__from_js(heap, raw) };
        return unsafe { js_JsLocal__as_abort_signal_wrapper(local) };
    }

    /// Creates the JS wrapper in `heap` if none exists yet.
    fn objectIn(*_, heap: JsHeap): JsWrapper {
        const existing = _.object(heap);
        if (existing != null) return existing;

        _.has_js_listener = false;
        if (_.has_links) {
            _.links_data.clearAlgorithms();
        }
        const r = _.reason_cell.get(heap);
        let cloned_ctx = _.context.clone();
        const target = unsafe { js_EventTarget__new_for_abort_signal(cloned_ctx.intoRaw()) };
        let sig_ref = _.refHandle();
        const obj = unsafe { js_AbortSignal__create(heap, target, sig_ref.intoRaw()) };
        unsafe { js_JsWrapper__set_js_ref_weak(obj); }
        if (r != null) {
            unsafe { js_AbortSignal__set_reason(obj, heap, r); }
        }
        _.didGainObserver();
        return obj;
    }

    fn hasListener(): bool {
        return _.has_js_listener || !_.followers.isEmpty();
    }

    fn mustKeepObject(): bool {
        if (_.aborted()) {
            return _.is_aborting;
        }
        const is_pending = _.pending > 0;
        if (!_.has_links) {
            return is_pending && _.hasListener();
        }
        if (_.hasListener() && (is_pending || _.links_data.live_sources > 0)) {
            return true;
        }
        return _.links_data.timeout.isSome()
            && (is_pending
                || _.hasListener()
                || _.links_data.listeners_active > 0
                || _.links_data.algorithms_active > 0
                || _.links_data.dependents_active > 0);
    }

    fn didGainObserver(*_) {
        if (!_.mustKeepObject() || _.kept_object.isSome()) return;
        const global = unsafe { Bun__VirtualMachine__global() };
        const heap = unsafe { js_JsHeap__from_global(global) };
        const obj = _.object(heap);
        if (obj != null) {
            const val = unsafe { js_JsWrapper__as_value(obj) };
            const strong_val = unsafe { js_JsLocal__to_strong(val, heap) };
            _.kept_object.set(strong_val);
            _.didLoseObserver();
        }
    }

    fn didLoseObserver(*_) {
        if (_.kept_object.isSome() && !_.mustKeepObject()) {
            _.kept_object.clear();
        }
    }

    fn aborted(): bool {
        return _.is_aborted.load(.monotonic);
    }

    fn setAbortedAtomic(*_, val: bool) {
        _.is_aborted.store(val, .monotonic);
    }

    fn setReason(*_, heap: JsHeap, reason_val: JsLocal) {
        _.reason_cell.replace(reason_val);
        const obj = _.object(heap);
        if (obj != null) {
            unsafe { js_AbortSignal__set_reason(obj, heap, reason_val); }
        }
    }

    fn reason(*_, heap: JsHeap): JsLocal {
        let r = _.reason_cell.get(heap);
        if (r == null) {
            r = unsafe { js_JsLocal__undefined() };
        }
        if (unsafe { js_JsLocal__is_undefined(r) } && _.has_common_reason) {
            const common = _.common_reason;
            _.has_common_reason = false;
            const created = createCommonReason(heap, common);
            _.setReason(heap, created);
            return created;
        }
        return r;
    }

    fn jsReason(*_, global: JsGlobalObject): JSValue {
        const heap = unsafe { js_JsHeap__from_global(global) };
        return unsafe { js_JsLocal__to_js(_.reason(heap)) };
    }

    fn reasonIfAborted(*_, global: JsGlobalObject): AbortReason? {
        if (!_.aborted()) return null;
        if (_.has_common_reason) {
            return AbortReason.fromCommon(_.common_reason);
        }
        return AbortReason.fromJs(_.jsReason(global));
    }

    fn nodeAbortErrorIfAborted(*_, global: JsGlobalObject): JSValue? {
        if (!_.aborted()) return null;
        return unsafe { js_Global__create_node_abort_error(global, _.jsReason(global)) };
    }

    fn reasonForLateFollower(*_): JSValue? {
        if (!_.aborted()) return null;
        const global = unsafe { Bun__VirtualMachine__global() };
        const heap = unsafe { js_JsHeap__from_global(global) };
        const realm = _.context.realm(heap);
        if (realm != null) {
            return unsafe { js_JsLocal__to_js(_.reason(realm)) };
        }
        const existing = _.reason_cell.get(heap);
        if (existing != null) {
            return unsafe { js_JsLocal__to_js(existing) };
        }
        return unsafe { js_JsLocal__null_value() };
    }

    fn realTimeout(): Timespec? {
        if (!_.has_links) return null;
        return _.links_data.timeout.realDeadline();
    }

    fn setTimeout(*_, move t: ArmedTimeout) {
        const links = _.ensureLinks();
        links.timeout.clear();
        links.timeout = move t;
    }

    fn cancelTimeout(*_) {
        if (_.has_links) {
            _.links_data.timeout.clear();
        }
        _.didLoseObserver();
    }

    fn markDependent(*_) {
        const links = _.ensureLinks();
        links.is_dependent = true;
    }

    fn pushAlgorithm(*_, slot: Slot, ctx: WeakDomContextHandle): u64! {
        const links = _.ensureLinks();
        const id = links.nextId();
        links.pushAlgorithm(id, slot, ctx)?;
        return id;
    }

    fn removeAlgorithm(*_, id: u64): Slot? {
        if (!_.has_links) return null;
        return _.links_data.removeAlgorithm(id);
    }

    fn removePendingListenerRemoval(*_, id: u64) {
        if (!_.has_links) return;
        _.links_data.removeListenerToRemove(id);
    }

    fn addSource(*_, source: *AbortSignal!)! {
        let src = source;
        const of_source = unsafe { src.ensureLinks() };
        if (of_source.is_dependent) {
            if (src_ptr := of_source.sources_ptr) {
                const count = of_source.sources_len;
                let i: usize = 0;
                while (i < count) : (i += 1) {
                    const weak = unsafe { src_ptr[i].source };
                    const rc = unsafe { Bun__AbortSignalWeak__upgrade(weak) };
                    if (rc != null) {
                        const live_sig = unsafe { Bun__AbortSignalRc__deref(rc) };
                        _.addSource(live_sig)?;
                        unsafe { Bun__AbortSignalRc__release(rc); }
                    }
                }
            }
            return;
        }
        if (of_source.lastDependentMatches(_.self_weak)) {
            return;
        }
        const id = of_source.nextId();
        const self_weak_clone = unsafe { Bun__AbortSignalWeak__clone(_.self_weak) };
        of_source.pushDependent(id, self_weak_clone)?;
        const links = _.ensureLinks();
        const src_weak_clone = unsafe { Bun__AbortSignalWeak__clone(src.self_weak) };
        links.pushSource(src_weak_clone, id)?;
        links.live_sources += 1;
        unsafe { src.didGainObserver(); }
    }

    fn leaveSources(*_) {
        if (!_.has_links) return;
        _.links_data.live_sources = 0;
        if (ptr := _.links_data.sources_ptr) {
            const count = _.links_data.sources_len;
            _.links_data.sources_len = 0;
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const weak = unsafe { ptr[i].source };
                const dep_id = unsafe { ptr[i].dependent_id };
                unsafe { ptr[i].source = null; }
                if (weak != null) {
                    const rc = unsafe { Bun__AbortSignalWeak__upgrade(weak) };
                    if (rc != null) {
                        const src_sig = unsafe { Bun__AbortSignalRc__deref(rc) };
                        unsafe {
                            if (src_sig.has_links) {
                                src_sig.links_data.removeDependent(dep_id);
                            }
                            src_sig.didLoseObserver();
                            Bun__AbortSignalRc__release(rc);
                        }
                    }
                    unsafe { Bun__AbortSignalWeak__release(weak); }
                }
            }
        }
    }

    fn removeListenerWhenAborted(*_, target: EventTargetHandle, listener: u64): ListenerRemoval! {
        const weak_target = unsafe { js_JsWrapper__downgrade_target(target) };
        const links = _.ensureLinks();
        const id = links.nextId();
        links.pushListenerToRemove(id, weak_target, listener)?;
        _.didGainObserver();
        const sig_weak = unsafe { Bun__AbortSignalWeak__clone(_.self_weak) };
        return ListenerRemoval{
            signal: sig_weak,
            id: id,
        };
    }

    /// For native code. Throws a pending termination if required by `forNativeCaller`.
    fn signal(*_, global: JsGlobalObject, reason_code: CommonAbortReason) {
        unsafe { bun_analytics__inc_abort_signal(); }
        const cx = unsafe { js_JsScope__begin(global) };
        const outcome = _.abortFor(cx, reason_code);
        unsafe { js_JsScope__end(cx); }
        if (!forNativeCaller(outcome)) {
            unsafe { js_Global__throw_stopped(global); }
        }
    }

    /// Fires timeout abort in the async context captured by `AbortSignal.timeout()`.
    fn timeOut(*_, global: JsGlobalObject) {
        const cx = unsafe { js_JsScope__begin(global) };
        const heap = unsafe { js_JsScope__heap(cx) };
        const obj = _.object(heap);
        const stores = if (obj != null)
            unsafe { js_AbortSignal__async_context(obj, heap) }
        else
            null;
        unsafe { js_JsScope__with_async_context_timeout(cx, stores, _, global); }
        unsafe { js_JsScope__end(cx); }
    }

    fn abortFor(*_, cx: JsScope, reason_code: CommonAbortReason): OutcomeKind {
        if (_.aborted()) return .Ok;
        let self_ref = _.refHandle();
        const so_far = takeTermination(cx);
        _.common_reason = reason_code;
        _.has_common_reason = true;
        const heap = unsafe { js_JsScope__heap(cx) };
        const reason_val = createCommonReason(heap, reason_code);
        const sig = self_ref.deref();
        return unsafe { sig.abortAfter(cx, reason_val, so_far) };
    }

    fn abortWith(*_, cx: JsScope, reason_val: JsLocal): OutcomeKind {
        return _.abortAfter(cx, reason_val, .Ok);
    }

    /// https://dom.spec.whatwg.org/#abortsignal-signal-abort
    fn abortAfter(*_, cx: JsScope, reason_val: JsLocal, so_far: OutcomeKind): OutcomeKind {
        if (_.aborted()) return so_far;
        let objects = MarkedListGuard.begin();
        const heap = unsafe { js_JsScope__heap(cx) };
        let current = Aborting.start(_.refHandle(), heap, reason_val, *objects);

        // Snapshot dependents before running steps.
        let dep_count: usize = 0;
        let dep_buf: [16]AbortSignalRcHandle = undefined;
        let dep_heap: ([*]AbortSignalRcHandle!)? = null;
        let dep_heap_cap: usize = 0;

        if (_.has_links) {
            if (dptr := _.links_data.dependents_ptr) {
                const total = _.links_data.dependents_len;
                _.links_data.dependents_len = 0;
                _.links_data.dependents_active = 0;
                let i: usize = 0;
                while (i < total) : (i += 1) {
                    const active = unsafe { dptr[i].active };
                    const weak = unsafe { dptr[i].dependent };
                    unsafe {
                        dptr[i].active = false;
                        dptr[i].dependent = null;
                    }
                    if (active && weak != null) {
                        const rc = unsafe { Bun__AbortSignalWeak__upgrade(weak) };
                        if (rc != null) {
                            let dep_ab = Aborting.start(
                                AbortSignalRef{ raw: rc },
                                heap,
                                reason_val,
                                *objects,
                            );
                            const dep_rc = dep_ab.intoSignalRaw();
                            if (dep_count < 16) {
                                dep_buf[dep_count] = dep_rc;
                                dep_count += 1;
                            } else {
                                if (dep_count - 16 == dep_heap_cap) {
                                    const next_cap = if (dep_heap_cap == 0) @as(usize, 16) else dep_heap_cap * 2;
                                    const grown = unsafe {
                                        std.heap.c_allocator.alloc(AbortSignalRcHandle, next_cap)
                                    } catch null;
                                    if (grown != null) {
                                        let ns = grown.?;
                                        if (op := dep_heap) {
                                            let k: usize = 0;
                                            while (k < dep_count - 16) : (k += 1) {
                                                ns[k] = unsafe { op[k] };
                                            }
                                            unsafe { std.heap.c_allocator.free(op[0..dep_heap_cap]); }
                                        }
                                        dep_heap = ns.ptr;
                                        dep_heap_cap = next_cap;
                                    }
                                }
                                if (dep_heap != null) {
                                    let hp = dep_heap.?;
                                    unsafe { hp[dep_count - 16] = dep_rc; }
                                    dep_count += 1;
                                } else {
                                    unsafe { Bun__AbortSignalRc__release(dep_rc); }
                                }
                            }
                        }
                    }
                    if (weak != null) {
                        unsafe { Bun__AbortSignalWeak__release(weak); }
                    }
                }
            }
        }

        let result = current.runSteps(cx, reason_val, so_far);
        let d: usize = 0;
        while (d < dep_count) : (d += 1) {
            let dep_rc: AbortSignalRcHandle = null;
            if (d < 16) {
                dep_rc = dep_buf[d];
            } else if (dep_heap != null) {
                const hp = dep_heap.?;
                dep_rc = unsafe { hp[d - 16] };
            }
            if (dep_rc != null) {
                let dep_aborting = Aborting{
                    signal: AbortSignalRef{ raw: dep_rc },
                    event: Progress{},
                };
                result = dep_aborting.runSteps(cx, reason_val, result);
            }
        }
        if (hp := dep_heap) {
            unsafe { std.heap.c_allocator.free(hp[0..dep_heap_cap]); }
        }
        return result;
    }

    ~init() {
        _.leaveSources();
        if (_.has_links) {
            if (dptr := _.links_data.dependents_ptr) {
                const total = _.links_data.dependents_len;
                _.links_data.dependents_len = 0;
                _.links_data.dependents_active = 0;
                let i: usize = 0;
                while (i < total) : (i += 1) {
                    const active = unsafe { dptr[i].active };
                    const weak = unsafe { dptr[i].dependent };
                    unsafe {
                        dptr[i].active = false;
                        dptr[i].dependent = null;
                    }
                    if (active && weak != null) {
                        const rc = unsafe { Bun__AbortSignalWeak__upgrade(weak) };
                        if (rc != null) {
                            const dep_sig = unsafe { Bun__AbortSignalRc__deref(rc) };
                            unsafe {
                                if (dep_sig.has_links && dep_sig.links_data.live_sources > 0) {
                                    dep_sig.links_data.live_sources -= 1;
                                }
                                dep_sig.didLoseObserver();
                                Bun__AbortSignalRc__release(rc);
                            }
                        }
                    }
                    if (weak != null) {
                        unsafe { Bun__AbortSignalWeak__release(weak); }
                    }
                }
            }
        }
        if (_.this_value != null) {
            unsafe { Bun__JsRef__release(_.this_value); }
            _.this_value = null;
        }
        if (_.self_weak != null) {
            unsafe { Bun__AbortSignalWeak__release(_.self_weak); }
            _.self_weak = null;
        }
    }
}

/// Active abort propagation state; resets `is_aborting` and releases observer on drop.
pub struct Aborting {
    signal: AbortSignalRef = AbortSignalRef{},
    event: Progress = Progress{},

    static fn start(
        move sig: AbortSignalRef,
        heap: JsHeap,
        reason_val: JsLocal,
        objects: *MarkedListGuard,
    ): Aborting {
        const raw_sig = sig.deref();
        unsafe {
            const obj = raw_sig.object(heap);
            if (obj != null) {
                objects.push(obj);
            }
            raw_sig.is_aborting = true;
            raw_sig.setAbortedAtomic(true);
            raw_sig.leaveSources();
            raw_sig.setReason(heap, reason_val);
            raw_sig.cancelTimeout();
        }
        return Aborting{
            signal: move sig,
            event: Progress{},
        };
    }

    fn intoSignalRaw(*_): AbortSignalRcHandle {
        return _.signal.intoRaw();
    }

    fn runSteps(*_, cx: JsScope, reason_val: JsLocal, so_far: OutcomeKind): OutcomeKind {
        const global = unsafe { js_JsScope__global(cx) };
        const heap = unsafe { js_JsScope__heap(cx) };
        if (so_far != .Ok) {
            unsafe { js_Global__throw_stopped(global); }
        }
        const raw_sig = _.signal.deref();
        unsafe {
            raw_sig.followers.abort(js_JsLocal__to_js(reason_val));
        }
        const taken = takeTermination(cx);

        // Remove all listeners bound to this signal.
        if (unsafe { raw_sig.has_links }) {
            if (lptr := unsafe { raw_sig.links_data.listeners_ptr }) {
                const total = unsafe { raw_sig.links_data.listeners_len };
                unsafe {
                    raw_sig.links_data.listeners_len = 0;
                    raw_sig.links_data.listeners_active = 0;
                }
                let i: usize = 0;
                while (i < total) : (i += 1) {
                    const active = unsafe { lptr[i].active };
                    const weak_target = unsafe { lptr[i].target };
                    const listener_id = unsafe { lptr[i].listener };
                    unsafe {
                        lptr[i].active = false;
                        lptr[i].target = null;
                    }
                    if (active && weak_target != null) {
                        const target = unsafe { js_WeakTarget__get(weak_target, heap) };
                        if (target != null) {
                            unsafe { js_EventTarget__remove(target, heap, listener_id); }
                        }
                    }
                    if (weak_target != null) {
                        unsafe { js_WeakTarget__release(weak_target); }
                    }
                }
            }
        }

        let outcome = if (so_far != .Ok) so_far else taken;
        if (outcome == .Ok) {
            if (!_.tellScript(cx)) {
                outcome = .TerminatedListener;
            }
        }
        if (outcome != .Ok) {
            _.goOnLater(heap, reason_val);
        }
        return outcome;
    }

    fn tellScript(*_, cx: JsScope): bool {
        const heap = unsafe { js_JsScope__heap(cx) };
        const raw_sig = _.signal.deref();
        const obj = unsafe { raw_sig.object(heap) };
        if (obj == null) return true;
        const target = unsafe { js_JsWrapper__base(obj) };

        if (unsafe { raw_sig.has_links }) {
            if (aptr := unsafe { raw_sig.links_data.algorithms_ptr }) {
                const total = unsafe { raw_sig.links_data.algorithms_len };
                let i: usize = 0;
                while (i < total) : (i += 1) {
                    if (!unsafe { aptr[i].active }) continue;
                    const slot = unsafe { aptr[i].slot };
                    const ctx_handle = unsafe { aptr[i].context };
                    unsafe {
                        aptr[i].active = false;
                        aptr[i].context = null;
                        if (raw_sig.links_data.algorithms_active > 0) {
                            raw_sig.links_data.algorithms_active -= 1;
                        }
                    }
                    const func = unsafe { js_EventTarget__kept(target, heap, slot.index) };
                    unsafe { js_EventTarget__release_slot(target, heap, slot.index); }
                    if (func != null) {
                        const r = unsafe { raw_sig.reason(heap) };
                        const ok = runAlgorithm(cx, ctx_handle, func, r);
                        if (ctx_handle != null) {
                            unsafe { Bun__WeakDomContext__release(ctx_handle); }
                        }
                        if (!ok) {
                            return false;
                        }
                    } else if (ctx_handle != null) {
                        unsafe { Bun__WeakDomContext__release(ctx_handle); }
                    }
                }
                unsafe { raw_sig.links_data.algorithms_len = 0; }
            }
        }

        const realm = unsafe { raw_sig.context.realm(heap) };
        if (realm != null && unsafe { raw_sig.has_js_listener }) {
            const ev = unsafe { js_Event__create(realm, EVENT_NAME_ABORT) };
            return unsafe { js_EventTarget__fire_from(target, cx, ev, &_.event) };
        }
        return true;
    }

    fn goOnLater(*_, heap: JsHeap, reason_val: JsLocal) {
        if (!unsafe { Bun__VirtualMachine__script_allowed() }) return;
        const raw_sig = _.signal.deref();
        const obj = unsafe { raw_sig.object(heap) };
        const target = if (obj != null) unsafe { js_JsWrapper__base(obj) } else null;
        _.event.endWithListenersOf(target);
        unsafe { raw_sig.didGainObserver(); }
        const strong_reason = unsafe { js_JsLocal__to_strong(reason_val, heap) };
        const loop_handle = unsafe { Bun__VirtualMachine__event_loop() };
        const sig_raw = _.signal.intoRaw();
        unsafe {
            Bun__EventLoop__enqueue_abort_steps(loop_handle, sig_raw, &_.event, strong_reason);
        }
    }

    ~init() {
        if (_.signal.raw != null) {
            const raw_sig = _.signal.deref();
            unsafe {
                raw_sig.is_aborting = false;
                raw_sig.didLoseObserver();
            }
        }
    }
}

/// Event loop task resuming deferred abort steps after a VM timeout.
pub struct AbortStepsTask {
    aborting: Aborting = Aborting{},
    reason: StrongHandle = StrongHandle{},

    static fn tag(): u32 {
        return TASK_TAG_ABORT_STEPS;
    }

    fn contextId(): u64 {
        return CONTEXT_ID_NONE;
    }

    fn run(*_, global: JsGlobalObject)! {
        const cx = unsafe { js_JsScope__begin(global) };
        const heap = unsafe { js_JsScope__heap(cx) };
        const r = unsafe { js_JsLocal__from_js(heap, _.reason.get()) };
        const outcome = _.aborting.runSteps(cx, r, .Ok);
        unsafe { js_JsScope__end(cx); }
        if (outcome != .Ok) {
            unsafe { js_Global__throw_stopped(global); }
            return error.Stopped;
        }
    }
}

pub fn didChangeListeners(target: EventTargetHandle, heap: JsHeap, change: ListenerChangeKind) {
    const obj = unsafe { js_EventTarget__downcast_abort_signal(target) };
    if (obj == null) return;
    const sig = unsafe { js_AbortSignal__payload_from_wrapper(obj) };
    const has_l = unsafe { js_EventTarget__has_listeners(target, heap, EVENT_NAME_ABORT) };
    unsafe {
        sig.has_js_listener = has_l;
        if (change == .Added) {
            sig.didGainObserver();
        } else {
            sig.didLoseObserver();
        }
    }
}

pub fn createCommonReason(heap: JsHeap, reason_code: CommonAbortReason): JsLocal {
    let code: DOMExceptionCode = .AbortError;
    let msg: string = "The operation was aborted.";
    switch (reason_code) {
        .Timeout => {
            code = .TimeoutError;
            msg = "The operation timed out.";
        },
        .UserAbort => {
            code = .AbortError;
            msg = "The operation was aborted.";
        },
        .ConnectionClosed => {
            code = .AbortError;
            msg = "The connection was closed.";
        },
        .RequestBodyTooLarge => {
            code = .AbortError;
            msg = "Request body exceeded maxRequestBodySize";
        },
    }
    const js_msg = unsafe { js_JsHeap__create_latin1_string(heap, msg.ptr, msg.len) };
    return unsafe { js_DOMException__create_with_code(heap, @intFromEnum(code), js_msg) };
}

pub fn takeTermination(cx: JsScope): OutcomeKind {
    if (unsafe { js_JsScope__take_termination(cx) }) {
        return .TerminatedNative;
    }
    return .Ok;
}

pub fn forNativeCaller(outcome: OutcomeKind): bool {
    if (outcome == .Ok) return true;
    if (outcome == .TerminatedListener && unsafe { Bun__VirtualMachine__script_allowed() }) {
        return true;
    }
    return false;
}

pub fn runAlgorithm(
    cx: JsScope,
    context: WeakDomContextHandle,
    function_obj: JSObject,
    reason_val: JsLocal,
): bool {
    if (context == null) return true;
    if (unsafe { Bun__WeakDomContext__is_stopped(context) }
        || unsafe { Bun__WeakDomContext__is_js_execution_forbidden(context) })
    {
        return true;
    }
    const realm_cx = unsafe { js_JsScope__in_realm_of(cx, function_obj) };
    if (realm_cx == null) return true;
    const callable = unsafe { js_JsLocal__as_callable(function_obj) };
    if (callable == null) return true;
    return unsafe { Bun__WeakDomContext__enter_call(context, realm_cx, callable, reason_val) };
}

pub fn notASignal(cx: JsScope, index: usize, item: JsLocal) {
    const global = unsafe { js_JsScope__global(cx) };
    const js_val = unsafe { js_JsLocal__to_js(item) };
    unsafe { js_Global__throw_invalid_arg_type_signal(global, index, js_val); }
}
