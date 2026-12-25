// Source: bun-v1.5.0 src/jsc/webcore/MessagePort.rs | Eco: bun-only

//! https://html.spec.whatwg.org/multipage/web-messaging.html#message-ports

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsGlobalObject = *!?;
pub type JsLocal = i64;
pub type JsEvent = *!?;
pub type JsAtom = *!?;
pub type EventTargetHandle = *!?;
pub type OwnerContextHandle = *!?;
pub type WeakDomContextHandle = *!?;
pub type JsRefHandle = *!?;
pub type KeepAliveHandle = *!?;
pub type EndHandle = *!?;
pub type QueueHandle = *!?;
pub type EnvelopeHandle = *!?;
pub type TransferredPortHandle = *!?;
pub type MarkedListHandle = *!?;
pub type TransferListHandle = *!?;
pub type WeakPortHandle = *!?;
pub type StrongPortHandle = *!?;
pub type MessagePortObject = *!?;
pub type VmHandle = *!?;
pub type OpaquePtr = *!?;

pub type DrainLaterFn = *const fn (OpaquePtr);

/// Then timers and I/O have their turn.
pub const MESSAGES_PER_TURN: usize = 1024;
/// A listener can go on posting to the port that is closing.
pub const MIN_MESSAGES_BEFORE_CLOSE: usize = 1000;

pub const EVENT_NAME_MESSAGE: u8 = 0;
pub const EVENT_NAME_MESSAGE_ERROR: u8 = 1;
pub const EVENT_NAME_CLOSE: u8 = 2;

pub const CLOSED_BY_REQUEST: u8 = 0;
pub const CLOSED_COLLECTED: u8 = 1;

pub const CHANGE_ADDED: u8 = 0;
pub const CHANGE_REMOVED: u8 = 1;

pub const FAILURE_NONE: u8 = 0;
pub const FAILURE_PORT_IS_SOURCE: u8 = 1;
pub const FAILURE_PORT_IS_GONE: u8 = 2;
pub const FAILURE_INVALID_TRANSFERABLE: u8 = 3;
pub const FAILURE_DATA_CLONE: u8 = 4;

pub const TASK_TAG_MESSAGE_PORT_CLOSE_EVENT: u32 = 2;
pub const CONTEXT_ID_NONE: u64 = 0;

pub const FLAG_STARTED: u16 = 1 << 0;
pub const FLAG_START_HELD_BACK: u16 = 1 << 1;
pub const FLAG_DISPATCHING: u16 = 1 << 2;
pub const FLAG_CLOSING: u16 = 1 << 3;
pub const FLAG_DETACHED: u16 = 1 << 4;
pub const FLAG_CLOSE_EVENT_QUEUED: u16 = 1 << 5;
pub const FLAG_CLOSE_EVENT_DISPATCHED: u16 = 1 << 6;
pub const FLAG_HAS_MESSAGE_LISTENER: u16 = 1 << 7;
pub const FLAG_HAS_CLOSE_LISTENER: u16 = 1 << 8;
pub const FLAG_UNREFED: u16 = 1 << 9;
pub const FLAG_GLOBAL_SCOPE_LISTENS: u16 = 1 << 10;

pub err MessagePortError {
    Thrown,
    Stopped,
    PortIsSource,
    PortIsGone,
    InvalidTransferable,
    DataClone,
}

pub @c {
    fn MP__Port__createObject(
        heap: JsHeap,
        context: WeakDomContextHandle,
        end: EndHandle,
    ): MessagePortObject;
    fn MP__Port__payload(obj: MessagePortObject): *MessagePort!;
    fn MP__Port__base(obj: MessagePortObject): EventTargetHandle;
    fn MP__Port__asyncContext(obj: MessagePortObject, heap: JsHeap, out_has: *bool!): JsLocal;
    fn MP__Port__setAsyncContext(obj: MessagePortObject, heap: JsHeap, stores: JsLocal);
    fn MP__Port__setJsRefWeak(obj: MessagePortObject);

    fn MP__WeakPort__upgrade(weak: WeakPortHandle): StrongPortHandle;
    fn MP__WeakPort__release(weak: WeakPortHandle);
    fn MP__StrongPort__payload(strong: StrongPortHandle): *MessagePort!;
    fn MP__StrongPort__release(strong: StrongPortHandle);

    fn MP__OwnerContext__enterScope(ctx: OwnerContextHandle): JsScope;
    fn MP__OwnerContext__exitScope(ctx: OwnerContextHandle, cx: JsScope);
    fn MP__OwnerContext__realm(ctx: OwnerContextHandle, heap: JsHeap): JsGlobalObject;
    fn MP__OwnerContext__isDestroyed(ctx: OwnerContextHandle): bool;
    fn MP__OwnerContext__isRealmRunning(ctx: OwnerContextHandle): bool;
    fn MP__OwnerContext__hasStoppedActiveObjects(ctx: OwnerContextHandle): bool;
    fn MP__OwnerContext__leave(ctx: OwnerContextHandle);
    fn MP__OwnerContext__release(ctx: OwnerContextHandle);

    fn MP__JsRef__tryGetWrapper(ref_handle: JsRefHandle, heap: JsHeap): MessagePortObject;
    fn MP__JsRef__keepObjectIf(ref_handle: JsRefHandle, keep: bool);
    fn MP__JsRef__downgrade(ref_handle: JsRefHandle);
    fn MP__JsRef__release(ref_handle: JsRefHandle);

    fn MP__KeepAlive__setActive(ka: KeepAliveHandle, active: bool);
    fn MP__KeepAlive__isActive(ka: KeepAliveHandle): bool;
    fn MP__KeepAlive__release(ka: KeepAliveHandle);

    fn MP__End__watchOther(end: EndHandle, weak: WeakPortHandle);
    fn MP__End__isOtherOpen(end: EndHandle): bool;
    fn MP__End__hasSomethingToDrain(end: EndHandle): bool;
    fn MP__End__isOtherClosedByRequest(end: EndHandle): bool;
    fn MP__End__attach(end: EndHandle, weak: WeakPortHandle, has_taken: bool);
    fn MP__End__takeAll(end: EndHandle, taken: QueueHandle);
    fn MP__End__takeAllOrEndDrain(end: EndHandle, taken: QueueHandle);
    fn MP__End__endDrain(end: EndHandle);
    fn MP__End__arrived(end: EndHandle): usize;
    fn MP__End__send(end: EndHandle, envelope: EnvelopeHandle);
    fn MP__End__detach(end: EndHandle, taken: QueueHandle): TransferredPortHandle;
    fn MP__End__close(end: EndHandle, reason: u8, taken: QueueHandle);
    fn MP__End__release(end: EndHandle);

    fn MP__Queue__isEmpty(q: QueueHandle): bool;
    fn MP__Queue__len(q: QueueHandle): usize;
    fn MP__Queue__popFront(q: QueueHandle): EnvelopeHandle;
    fn MP__Queue__takeAll(q: QueueHandle): QueueHandle;
    fn MP__Queue__release(q: QueueHandle);

    fn MP__Envelope__new(
        cx: JsScope,
        message: JsLocal,
        list: TransferListHandle,
        out_env: *EnvelopeHandle!,
    ): u8;
    fn MP__Envelope__intoValue(
        env: EnvelopeHandle,
        heap: JsHeap,
        ctx: OwnerContextHandle,
        out_val: *JsLocal!,
    ): u8;
    fn MP__Envelope__intoEvent(
        env: EnvelopeHandle,
        cx: JsScope,
        ctx: OwnerContextHandle,
        out_ev: *JsEvent!,
    ): u8;
    fn MP__Envelope__hasPortEntangledWith(env: EnvelopeHandle, end: EndHandle): bool;
    fn MP__Envelope__discard(env: EnvelopeHandle);

    fn MP__MarkedList__begin(): MarkedListHandle;
    fn MP__MarkedList__end(list: MarkedListHandle);
    fn MP__TransferList__readForPort(cx: JsScope, options: JsLocal, list: MarkedListHandle): u8;
    fn MP__TransferList__unlessEmpty(list: MarkedListHandle): TransferListHandle;
    fn MP__TransferList__len(list: TransferListHandle): usize;
    fn MP__TransferList__at(list: TransferListHandle, idx: usize): JsLocal;
    fn MP__JsLocal__asPortWrapper(val: JsLocal): MessagePortObject;
    fn MP__JsLocal__isArrayBuffer(val: JsLocal): bool;
    fn MP__JsLocal__isUndefinedOrNull(val: JsLocal): bool;
    fn MP__JsLocal__isCallable(val: JsLocal): bool;

    fn MP__EventTarget__downcastPort(target: EventTargetHandle): MessagePortObject;
    fn MP__EventTarget__hasListeners(target: EventTargetHandle, heap: JsHeap, event_name: u8): bool;
    fn MP__EventTarget__fire(target: EventTargetHandle, cx: JsScope, event: JsEvent): u8;
    fn MP__EventTarget__removeAllListeners(target: EventTargetHandle, heap: JsHeap);
    fn MP__EventTarget__leaveContext(target: EventTargetHandle);
    fn MP__EventTarget__eventHandler(target: EventTargetHandle, heap: JsHeap, event_name: u8): JsLocal;
    fn MP__EventTarget__setEventHandler(
        target: EventTargetHandle,
        heap: JsHeap,
        event_name: u8,
        value: JsLocal,
    ): u8;

    fn MP__EventName__matchesAtom(event_name: u8, heap: JsHeap, atom: JsAtom): bool;
    fn MP__Event__create(heap: JsHeap, event_name: u8): JsEvent;
    fn MP__GlobalScope__holdsBack(realm: JsGlobalObject, port_obj: MessagePortObject): bool;
    fn MP__GlobalScope__target(heap: JsHeap): EventTargetHandle;

    fn MP__JsScope__heap(cx: JsScope): JsHeap;
    fn MP__JsScope__drainMicrotasks(cx: JsScope): u8;
    fn MP__JsScope__inRealmOf(cx: JsScope, realm: JsGlobalObject): JsScope;
    fn MP__JsScope__withAsyncContextFire(
        cx: JsScope,
        stores: JsLocal,
        has_stores: bool,
        target: EventTargetHandle,
        event: JsEvent,
    ): u8;
    fn MP__JsScope__emitWarning(
        cx: JsScope,
        msg_ptr: [*]const u8!,
        msg_len: usize,
        kind_ptr: [*]const u8!,
        kind_len: usize,
    ): u8;
    fn MP__JsHeap__throwFailure(heap: JsHeap, failure: u8);
    fn MP__JsHeap__fromGlobal(global: JsGlobalObject): JsHeap;
    fn MP__JsHeap__throwStopped(global: JsGlobalObject);

    fn MP__VM__get(): VmHandle;
    fn MP__VM__global(vm: VmHandle): JsGlobalObject;
    fn MP__VM__enqueueCloseEventTask(vm: VmHandle, strong: StrongPortHandle);
}

/// Bitflags for `MessagePort` lifecycle state.
pub struct Flags {
    bits: u16 = 0,

    static fn empty(): Flags {
        return Flags{ bits: 0 };
    }

    fn has(mask: u16): bool {
        return (_.bits & mask) != 0;
    }

    fn set(*_, mask: u16, value: bool) {
        if (value) {
            _.bits |= mask;
        } else {
            _.bits &= ~mask;
        }
    }
}

/// RAII scope guard for `OwnerContext::with_scope`.
pub struct OwnerScopeGuard {
    context: OwnerContextHandle = null,
    cx: JsScope = null,

    static fn enter(context: OwnerContextHandle): OwnerScopeGuard {
        const cx = unsafe { MP__OwnerContext__enterScope(context) };
        return OwnerScopeGuard{ context: context, cx: cx };
    }

    fn scope(): JsScope {
        return _.cx;
    }

    ~init() {
        if (_.cx != null) {
            unsafe { MP__OwnerContext__exitScope(_.context, _.cx); }
            _.cx = null;
        }
    }
}

/// RAII guard for `MarkedList::scope`.
pub struct MarkedListGuard {
    list: MarkedListHandle = null,

    static fn begin(): MarkedListGuard {
        return MarkedListGuard{ list: unsafe { MP__MarkedList__begin() } };
    }

    fn raw(): MarkedListHandle {
        return _.list;
    }

    ~init() {
        if (_.list != null) {
            unsafe { MP__MarkedList__end(_.list); }
            _.list = null;
        }
    }
}

/// RAII guard for an owned `EnvelopeHandle` that discards on drop unless transferred.
pub struct EnvelopeGuard {
    handle: EnvelopeHandle = null,

    static fn wrap(handle: EnvelopeHandle): EnvelopeGuard {
        return EnvelopeGuard{ handle: handle };
    }

    fn raw(): EnvelopeHandle {
        return _.handle;
    }

    fn take(*_): EnvelopeHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            unsafe { MP__Envelope__discard(_.handle); }
            _.handle = null;
        }
    }
}

/// What the JS object holds (`Rc<MessagePort>`).
pub struct MessagePortRef {
    strong: StrongPortHandle = null,

    static fn wrap(strong: StrongPortHandle): MessagePortRef {
        return MessagePortRef{ strong: strong };
    }

    fn payload(): *MessagePort! {
        return unsafe { MP__StrongPort__payload(_.strong) };
    }

    ~init() {
        if (_.strong != null) {
            unsafe { MP__StrongPort__release(_.strong); }
            _.strong = null;
        }
    }
}

/// As in Node, a listener that is added after `close()` gets the event.
pub struct CloseEventTask {
    port: StrongPortHandle = null,

    static fn create(port: StrongPortHandle): CloseEventTask {
        return CloseEventTask{ port: port };
    }

    static fn tag(): u32 {
        return TASK_TAG_MESSAGE_PORT_CLOSE_EVENT;
    }

    /// A listener is called in the context of the port.
    fn context(): u64 {
        return CONTEXT_ID_NONE;
    }

    fn releaseUnrun(move _) {
        if (_.port == null) return;
        // `~init()` clears CLOSE_EVENT_QUEUED, releases object if unneeded, and drops strong ref.
    }

    fn run(move _, global: JsGlobalObject)!MessagePortError {
        if (_.port == null) return;
        const p = unsafe { MP__StrongPort__payload(_.port) };
        let dispatch_err = false;
        {
            const guard = OwnerScopeGuard.enter(p.context);
            const cx = guard.scope();
            if (cx != null) {
                p.dispatchCloseEvent(cx) catch {
                    dispatch_err = true;
                };
            }
        }
        const heap = unsafe { MP__JsHeap__fromGlobal(global) };
        p.removeAllListeners(heap);
        if (dispatch_err) {
            unsafe { MP__JsHeap__throwStopped(global); }
            return error.Stopped;
        }
    }

    ~init() {
        if (_.port != null) {
            const p = unsafe { MP__StrongPort__payload(_.port) };
            p.set(FLAG_CLOSE_EVENT_QUEUED, false);
            p.releaseObjectUnlessNeeded();
            unsafe { MP__StrongPort__release(_.port); }
            _.port = null;
        }
    }
}

/// EventTarget listener change hook for `MessagePort`.
pub fn didChangeListeners(
    target: EventTargetHandle,
    heap: JsHeap,
    change_kind: u8,
    event_kind_atom: JsAtom,
) {
    const object = unsafe { MP__EventTarget__downcastPort(target) };
    if (object == null) return;
    const port = unsafe { MP__Port__payload(object) };
    const has_msg = unsafe { MP__EventTarget__hasListeners(target, heap, EVENT_NAME_MESSAGE) };
    const has_close = unsafe { MP__EventTarget__hasListeners(target, heap, EVENT_NAME_CLOSE) };
    port.set(FLAG_HAS_MESSAGE_LISTENER, has_msg);
    port.set(FLAG_HAS_CLOSE_LISTENER, has_close);
    if (change_kind == CHANGE_ADDED && !port.has(FLAG_DETACHED)) {
        if (unsafe { MP__EventName__matchesAtom(EVENT_NAME_CLOSE, heap, event_kind_atom) }) {
            unsafe { MP__End__watchOther(port.end, port.this_weak); }
        } else if (unsafe { MP__EventName__matchesAtom(EVENT_NAME_MESSAGE, heap, event_kind_atom) }) {
            if (port.has(FLAG_STARTED)) {
                port.attach();
            } else {
                port.start(object, heap);
            }
        }
    }
    port.updateKeepAlive();
    port.keepObjectIfNeeded();
}

/// EventTarget dispatch hook that suppresses events once detached.
pub fn dispatchUnlessDetached(
    target: EventTargetHandle,
    cx: JsScope,
    event: JsEvent,
)!MessagePortError {
    const object = unsafe { MP__EventTarget__downcastPort(target) };
    if (object == null) return;
    const port = unsafe { MP__Port__payload(object) };
    if (port.has(FLAG_DETACHED)) return;
    const rc = unsafe { MP__EventTarget__fire(target, cx, event) };
    if (rc != 0) return error.Stopped;
}

/// Web Messaging `MessagePort` with deterministic `~init()` pipe closure and cleanup.
pub struct MessagePort {
    this_weak: WeakPortHandle = null,
    context: OwnerContextHandle = null,
    /// Strong while `mustKeepObject()`.
    this_value: JsRefHandle = null,
    end: EndHandle = null,
    /// What has left the pipe and has not been dispatched.
    taken: QueueHandle = null,
    flags: Flags = Flags.empty(),
    keep_alive: KeepAliveHandle = null,
    /// From `ref()` to `unref()`, so that it hears of the other end closing once collected.
    kept_by_ref: StrongPortHandle = null,

    static fn create(
        heap: JsHeap,
        context: WeakDomContextHandle,
        end: EndHandle,
    ): MessagePortObject {
        return unsafe { MP__Port__createObject(heap, context, end) };
    }

    fn has(any_of: u16): bool {
        return _.flags.has(any_of);
    }

    fn set(*_, bits: u16, value: bool) {
        _.flags.set(bits, value);
    }

    fn isListening(): bool {
        return _.has(FLAG_STARTED)
            && _.has(FLAG_HAS_MESSAGE_LISTENER | FLAG_GLOBAL_SCOPE_LISTENS);
    }

    /// It cannot be transferred.
    fn isGone(): bool {
        return _.has(FLAG_DETACHED | FLAG_CLOSING);
    }

    fn isActive(): bool {
        return !_.has(FLAG_DETACHED) && unsafe { MP__End__isOtherOpen(_.end) };
    }

    // ── what it keeps alive ──

    fn object(heap: JsHeap): MessagePortObject {
        return unsafe { MP__JsRef__tryGetWrapper(_.this_value, heap) };
    }

    /// A listener can still be called.
    fn mustKeepObject(): bool {
        if (_.has(FLAG_DETACHED)) {
            return _.has(FLAG_CLOSE_EVENT_QUEUED);
        }
        if (_.has(FLAG_HAS_CLOSE_LISTENER) && !_.has(FLAG_CLOSE_EVENT_DISPATCHED)) {
            return true;
        }
        if (!_.has(FLAG_HAS_MESSAGE_LISTENER)) {
            return false;
        }
        return unsafe {
            MP__End__isOtherOpen(_.end)
                || !MP__Queue__isEmpty(_.taken)
                || MP__End__hasSomethingToDrain(_.end)
        };
    }

    fn keepObjectIfNeeded() {
        const keep = _.mustKeepObject();
        unsafe { MP__JsRef__keepObjectIf(_.this_value, keep); }
    }

    /// The collector can be sweeping.
    fn releaseObjectUnlessNeeded() {
        if (!_.mustKeepObject()) {
            unsafe { MP__JsRef__downgrade(_.this_value); }
        }
    }

    fn updateKeepAlive() {
        const is_wanted = _.has(FLAG_HAS_MESSAGE_LISTENER) || _.kept_by_ref != null;
        unsafe { MP__KeepAlive__setActive(_.keep_alive, is_wanted && !_.has(FLAG_UNREFED)); }
    }

    fn doRef(*_) {
        if (_.has(FLAG_DETACHED) || unsafe { MP__End__isOtherClosedByRequest(_.end) }) {
            return;
        }
        _.set(FLAG_UNREFED, false);
        if (_.kept_by_ref != null) {
            unsafe { MP__StrongPort__release(_.kept_by_ref); }
        }
        _.kept_by_ref = unsafe { MP__WeakPort__upgrade(_.this_weak) };
        _.updateKeepAlive();
    }

    fn doUnref(*_) {
        _.set(FLAG_UNREFED, true);
        if (_.kept_by_ref != null) {
            unsafe { MP__StrongPort__release(_.kept_by_ref); }
            _.kept_by_ref = null;
        }
        _.updateKeepAlive();
    }

    fn hasRef(): bool {
        return unsafe { MP__KeepAlive__isActive(_.keep_alive) };
    }

    // ── to receive ──

    fn attach() {
        const has_taken = !unsafe { MP__Queue__isEmpty(_.taken) };
        unsafe { MP__End__attach(_.end, _.this_weak, has_taken); }
    }

    fn start(*_, this_obj: MessagePortObject, heap: JsHeap) {
        if (_.has(FLAG_STARTED | FLAG_DETACHED)) return;
        const realm = unsafe { MP__OwnerContext__realm(_.context, heap) };
        if (realm != null && unsafe { MP__GlobalScope__holdsBack(realm, this_obj) }) {
            _.set(FLAG_START_HELD_BACK, true);
            return;
        }
        _.set(FLAG_STARTED, true);
        _.attach();
    }

    fn startIfHeldBack(*_, this_obj: MessagePortObject, heap: JsHeap) {
        if (_.has(FLAG_START_HELD_BACK)) {
            _.set(FLAG_START_HELD_BACK, false);
            _.start(this_obj, heap);
        }
    }

    /// The global scope of a worker gets the messages of a `parentPort` that has no listener.
    fn setGlobalScopeListens(*_, listens: bool) {
        _.set(FLAG_GLOBAL_SCOPE_LISTENS, listens);
        if (listens && _.has(FLAG_STARTED) && !_.has(FLAG_DETACHED)) {
            _.attach();
        }
    }

    fn takeMessage(): EnvelopeHandle {
        if (unsafe { MP__Queue__isEmpty(_.taken) }) {
            unsafe { MP__End__takeAll(_.end, _.taken); }
        }
        return unsafe { MP__Queue__popFront(_.taken) };
    }

    /// `receiveMessageOnPort()`
    fn receive(heap: JsHeap, out_value: *JsLocal!): u8 {
        if (_.has(FLAG_DETACHED) || unsafe { MP__OwnerContext__isDestroyed(_.context) }) {
            return 0;
        }
        const env = _.takeMessage();
        if (env == null) return 0;
        const rc = unsafe { MP__Envelope__intoValue(env, heap, _.context, out_value) };
        if (rc != 0) return rc;
        return 255;
    }

    /// With the microtask checkpoint that follows.
    fn dispatchMessage(*_, cx: JsScope, envelope: EnvelopeHandle)!MessagePortError {
        let env_guard = EnvelopeGuard.wrap(envelope);
        if (unsafe { MP__OwnerContext__isRealmRunning(_.context) }) {
            const heap = unsafe { MP__JsScope__heap(cx) };
            const obj = _.object(heap);
            if (obj == null) {
                return;
            }
            let event: JsEvent = null;
            const taken_env = env_guard.take();
            const ev_rc = unsafe { MP__Envelope__intoEvent(taken_env, cx, _.context, &event) };
            if (ev_rc != 0) return error.Stopped;

            const was_dispatching = _.has(FLAG_DISPATCHING);
            _.set(FLAG_DISPATCHING, true);
            const is_for_global_scope =
                _.has(FLAG_GLOBAL_SCOPE_LISTENS) && !_.has(FLAG_HAS_MESSAGE_LISTENER);
            const target = if (is_for_global_scope)
                unsafe { MP__GlobalScope__target(heap) }
            else
                unsafe { MP__Port__base(obj) };
            let has_stores = false;
            const stores = unsafe { MP__Port__asyncContext(obj, heap, &has_stores) };
            const fire_rc = unsafe {
                MP__JsScope__withAsyncContextFire(cx, stores, has_stores, target, event)
            };
            _.set(FLAG_DISPATCHING, was_dispatching);
            if (fire_rc != 0) return error.Stopped;
        } else {
            // `env_guard.~init()` discards `envelope` if realm is not running.
        }
        const micro_rc = unsafe { MP__JsScope__drainMicrotasks(cx) };
        if (micro_rc != 0) return error.Stopped;
    }

    /// Ends the drain if not.
    fn hasMoreToDrain(): bool {
        if (!_.isListening()) {
            unsafe { MP__End__endDrain(_.end); }
            return false;
        }
        if (unsafe { MP__Queue__isEmpty(_.taken) }) {
            unsafe { MP__End__takeAllOrEndDrain(_.end, _.taken); }
        }
        return !unsafe { MP__Queue__isEmpty(_.taken) };
    }

    fn drain(*_, later_ctx: OpaquePtr, go_on_later: DrainLaterFn)!MessagePortError {
        let entered = false;
        let stopped = false;
        {
            const guard = OwnerScopeGuard.enter(_.context);
            const cx = guard.scope();
            if (cx != null) {
                entered = true;
                let budget: usize = MESSAGES_PER_TURN;
                while (!_.has(FLAG_DETACHED) && _.hasMoreToDrain()) {
                    if (budget == 0) {
                        unsafe { go_on_later(later_ctx); }
                        break;
                    }
                    budget -= 1;
                    const next = unsafe { MP__Queue__popFront(_.taken) };
                    if (next != null) {
                        _.dispatchMessage(cx, next) catch {
                            stopped = true;
                            break;
                        };
                    }
                }
            }
        }
        _.keepObjectIfNeeded();
        if (!entered) {
            unsafe { MP__End__endDrain(_.end); }
            return;
        }
        if (stopped) return error.Stopped;
    }

    fn dispatchWhatHasArrived(*_, cx: JsScope)!MessagePortError {
        if (!unsafe { MP__OwnerContext__isRealmRunning(_.context) }) {
            return;
        }
        const arrived_count = unsafe { MP__Queue__len(_.taken) + MP__End__arrived(_.end) };
        const limit = if (arrived_count > MIN_MESSAGES_BEFORE_CLOSE) arrived_count else MIN_MESSAGES_BEFORE_CLOSE;
        let i: usize = 0;
        while (i < limit) : (i += 1) {
            if (_.has(FLAG_DETACHED) || !(_.has(FLAG_CLOSING) || _.isListening())) {
                break;
            }
            const envelope = _.takeMessage();
            if (envelope == null) break;
            _.dispatchMessage(cx, envelope)?;
        }
    }

    // ── to send ──

    fn checkTransferList(list: TransferListHandle): u8 {
        if (list == null) return FAILURE_NONE;
        const count = unsafe { MP__TransferList__len(list) };
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const val = unsafe { MP__TransferList__at(list, i) };
            const port_obj = unsafe { MP__JsLocal__asPortWrapper(val) };
            if (port_obj != null) {
                const other = unsafe { MP__Port__payload(port_obj) };
                if (other == unsafe { @constCast(_) }) {
                    return FAILURE_PORT_IS_SOURCE;
                }
                if (other.isGone()) {
                    return FAILURE_PORT_IS_GONE;
                }
            } else if (!unsafe { MP__JsLocal__isArrayBuffer(val) }) {
                return FAILURE_INVALID_TRANSFERABLE;
            }
        }
        return FAILURE_NONE;
    }

    fn postMessage(*_, cx: JsScope, message: JsLocal, options: JsLocal)!MessagePortError {
        const heap = unsafe { MP__JsScope__heap(cx) };
        let env_handle: EnvelopeHandle = null;
        let failure: u8 = FAILURE_NONE;

        if (unsafe { MP__JsLocal__isUndefinedOrNull(options) }) {
            failure = unsafe { MP__Envelope__new(cx, message, null, &env_handle) };
        } else {
            const list_guard = MarkedListGuard.begin();
            const read_rc = unsafe { MP__TransferList__readForPort(cx, options, list_guard.raw()) };
            if (read_rc != 0) return error.Thrown;
            const list = unsafe { MP__TransferList__unlessEmpty(list_guard.raw()) };
            failure = _.checkTransferList(list);
            if (failure == FAILURE_NONE) {
                failure = unsafe { MP__Envelope__new(cx, message, list, &env_handle) };
            }
        }

        if (failure != FAILURE_NONE) {
            unsafe { MP__JsHeap__throwFailure(heap, failure); }
            return error.Thrown;
        }
        let env_guard = EnvelopeGuard.wrap(env_handle);
        if (_.has(FLAG_DETACHED)) {
            return;
        }
        if (unsafe { MP__Envelope__hasPortEntangledWith(env_guard.raw(), _.end) }) {
            _.closeWithWarning(cx)?;
            return;
        }
        const send_env = env_guard.take();
        unsafe { MP__End__send(_.end, send_env); }
    }

    fn closeWithWarning(*_, cx: JsScope)!MessagePortError {
        const msg = "The target port was posted to itself, and the communication channel was lost";
        const kind = "Warning";
        const rc = unsafe { MP__JsScope__emitWarning(cx, msg.ptr, msg.len, kind.ptr, kind.len) };
        if (rc != 0) {
            _.closeNow();
            return error.Stopped;
        }
        _.close(cx)?;
    }

    static fn disentangle(this_obj: MessagePortObject, heap: JsHeap): TransferredPortHandle {
        const port = unsafe { MP__Port__payload(this_obj) };
        port.set(FLAG_DETACHED, true);
        port.set(FLAG_STARTED, false);
        const base = unsafe { MP__Port__base(this_obj) };
        unsafe { MP__EventTarget__removeAllListeners(base, heap); }
        port.doUnref();
        unsafe {
            MP__OwnerContext__leave(port.context);
            MP__EventTarget__leaveContext(base);
        }
        const drained = unsafe { MP__Queue__takeAll(port.taken) };
        return unsafe { MP__End__detach(port.end, drained) };
    }

    // ── to close ──

    /// As in Node, a listener that closes the port gets the messages that have arrived.
    fn close(*_, cx: JsScope)!MessagePortError {
        if (_.isGone()) return;
        _.set(FLAG_CLOSING, true);
        const heap = unsafe { MP__JsScope__heap(cx) };
        const realm = unsafe { MP__OwnerContext__realm(_.context, heap) };
        let dispatch_stopped = false;
        if (realm != null && _.has(FLAG_DISPATCHING)) {
            const realm_cx = unsafe { MP__JsScope__inRealmOf(cx, realm) };
            if (realm_cx != null) {
                _.dispatchWhatHasArrived(realm_cx) catch {
                    dispatch_stopped = true;
                };
            }
        }
        _.closeNow();
        if (dispatch_stopped) return error.Stopped;
    }

    /// False if it was detached.
    fn closeEnd(*_): bool {
        if (_.has(FLAG_DETACHED)) return false;
        _.set(FLAG_CLOSING | FLAG_DETACHED, true);
        const drained = unsafe { MP__Queue__takeAll(_.taken) };
        unsafe { MP__End__close(_.end, CLOSED_BY_REQUEST, drained); }
        _.doUnref();
        return true;
    }

    fn closeNow(*_) {
        if (!_.closeEnd()) return;
        const vm = unsafe { MP__VM__get() };
        if (unsafe { MP__OwnerContext__hasStoppedActiveObjects(_.context) }) {
            const global = unsafe { MP__VM__global(vm) };
            const heap = unsafe { MP__JsHeap__fromGlobal(global) };
            _.removeAllListeners(heap);
            _.keepObjectIfNeeded();
            return;
        }
        _.set(FLAG_CLOSE_EVENT_QUEUED, true);
        _.keepObjectIfNeeded();
        const strong = unsafe { MP__WeakPort__upgrade(_.this_weak) };
        if (strong != null) {
            unsafe { MP__VM__enqueueCloseEventTask(vm, strong); }
        }
    }

    fn removeAllListeners(heap: JsHeap) {
        const obj = _.object(heap);
        if (obj != null) {
            const base = unsafe { MP__Port__base(obj) };
            unsafe { MP__EventTarget__removeAllListeners(base, heap); }
        }
    }

    fn dispatchCloseEvent(*_, cx: JsScope)!MessagePortError {
        if (_.has(FLAG_CLOSE_EVENT_DISPATCHED)) return;
        const heap = unsafe { MP__JsScope__heap(cx) };
        const obj = _.object(heap);
        _.set(FLAG_CLOSE_EVENT_DISPATCHED, true);
        if (obj != null && _.has(FLAG_HAS_CLOSE_LISTENER) && unsafe { MP__OwnerContext__isRealmRunning(_.context) }) {
            const event = unsafe { MP__Event__create(heap, EVENT_NAME_CLOSE) };
            let has_stores = false;
            const stores = unsafe { MP__Port__asyncContext(obj, heap, &has_stores) };
            const base = unsafe { MP__Port__base(obj) };
            const rc = unsafe {
                MP__JsScope__withAsyncContextFire(cx, stores, has_stores, base, event)
            };
            if (rc != 0) return error.Stopped;
        }
    }

    fn otherClosed(*_)!MessagePortError {
        let stopped = false;
        {
            const guard = OwnerScopeGuard.enter(_.context);
            const cx = guard.scope();
            if (cx != null) {
                _.dispatchWhatHasArrived(cx) catch {
                    stopped = true;
                };
                if (!stopped) {
                    _.dispatchCloseEvent(cx) catch {
                        stopped = true;
                    };
                }
                _.doUnref();
                _.keepObjectIfNeeded();
            }
        }
        if (stopped) return error.Stopped;
    }

    // ── ActiveObject ──

    fn stop(*_) {
        _.closeNow();
    }

    fn contextDestroyed(*_) {
        * = _.closeEnd();
        _.releaseObjectUnlessNeeded();
    }

    // ── JS bindings ──

    fn doClose(*_, cx: JsScope)!MessagePortError {
        _.doUnref();
        _.close(cx)?;
    }

    fn getOnMessage(this_obj: MessagePortObject, heap: JsHeap): JsLocal {
        const base = unsafe { MP__Port__base(this_obj) };
        return unsafe { MP__EventTarget__eventHandler(base, heap, EVENT_NAME_MESSAGE) };
    }

    fn setOnMessage(*_, this_obj: MessagePortObject, heap: JsHeap, value: JsLocal)!MessagePortError {
        const base = unsafe { MP__Port__base(this_obj) };
        const rc = unsafe { MP__EventTarget__setEventHandler(base, heap, EVENT_NAME_MESSAGE, value) };
        if (rc != 0) return error.Thrown;
        if (unsafe { MP__JsLocal__isCallable(value) }) {
            _.doRef();
        } else {
            _.doUnref();
        }
    }

    fn getOnMessageError(this_obj: MessagePortObject, heap: JsHeap): JsLocal {
        const base = unsafe { MP__Port__base(this_obj) };
        return unsafe { MP__EventTarget__eventHandler(base, heap, EVENT_NAME_MESSAGE_ERROR) };
    }

    fn setOnMessageError(this_obj: MessagePortObject, heap: JsHeap, value: JsLocal)!MessagePortError {
        const base = unsafe { MP__Port__base(this_obj) };
        const rc = unsafe { MP__EventTarget__setEventHandler(base, heap, EVENT_NAME_MESSAGE_ERROR, value) };
        if (rc != 0) return error.Thrown;
    }

    ~init() {
        if (!_.has(FLAG_DETACHED) && _.end != null) {
            const drained = if (_.taken != null) unsafe { MP__Queue__takeAll(_.taken) } else null;
            unsafe { MP__End__close(_.end, CLOSED_COLLECTED, drained); }
        }
        if (_.kept_by_ref != null) {
            unsafe { MP__StrongPort__release(_.kept_by_ref); }
            _.kept_by_ref = null;
        }
        if (_.keep_alive != null) {
            unsafe { MP__KeepAlive__release(_.keep_alive); }
            _.keep_alive = null;
        }
        if (_.taken != null) {
            unsafe { MP__Queue__release(_.taken); }
            _.taken = null;
        }
        if (_.end != null) {
            unsafe { MP__End__release(_.end); }
            _.end = null;
        }
        if (_.this_value != null) {
            unsafe { MP__JsRef__release(_.this_value); }
            _.this_value = null;
        }
        if (_.context != null) {
            unsafe { MP__OwnerContext__release(_.context); }
            _.context = null;
        }
        if (_.this_weak != null) {
            unsafe { MP__WeakPort__release(_.this_weak); }
            _.this_weak = null;
        }
    }
}
