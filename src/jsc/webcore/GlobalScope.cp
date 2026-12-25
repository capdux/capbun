// Source: bun-v1.5.0 src/jsc/webcore/GlobalScope.rs | Eco: bun-only

//! https://html.spec.whatwg.org/multipage/workers.html#the-global-scope

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsGlobal = *!?;
pub type JsLocal = *!?;
pub type JsObject = *!?;
pub type JsWrapper = *!?;
pub type JsRealm = *!?;
pub type Target = *!?;
pub type EventType = *!?;
pub type OptionsToAdd = *!?;
pub type OptionsToRemove = *!?;
pub type WeakDomContextHandle = *!?;
pub type EventTargetHandle = *!?;
pub type MessagePortHandle = *!?;
pub type GlobalScopeHandle = *!?;

pub enum EventName: u8 {
    Message = 0,
    Error = 1,
}

pub enum Writable: u8 {
    No = 0,
    Yes = 1,
}

pub err GlobalScopeError {
    JsException,
    Stopped,
}

pub type DidChangeListenersFn = *const fn (Target, JsHeap, u8) callconv(.c);

pub @c {
    struct EventTargetOverrides {
        did_change_listeners: DidChangeListenersFn?,
        is_global_scope: bool,
    }

    fn js_JsHeap__global_scope_object(heap: JsHeap): JsLocal;
    fn js_JsHeap__set_global_scope_object(heap: JsHeap, value: JsLocal);
    fn js_JsHeap__default_realm(heap: JsHeap): JsRealm;
    fn js_JsHeap__create_object_without_prototype(realm: JsRealm): JsObject;
    fn js_JsHeap__create_object_with_prototype(realm: JsRealm, proto: JsObject): JsObject;

    fn js_JsScope__heap(cx: JsScope): JsHeap;
    fn js_JsScope__global(cx: JsScope): JsGlobal;
    fn js_JsScope__catch_thrown(cx: JsScope): bool;
    fn js_JsScope__catch_error(cx: JsScope, error_val: JsLocal): bool;

    fn js_JsLocal__null(): JsLocal;
    fn js_JsLocal__undefined(): JsLocal;
    fn js_JsLocal__as_wrapper(value: JsLocal): JsWrapper;
    fn js_JsLocal__as_callable(value: JsLocal): JsLocal;
    fn js_JsLocal__equals(a: JsLocal, b: JsLocal): bool;
    fn js_JsLocal__call_empty(callee: JsLocal, cx: JsScope, this_arg: JsLocal, out_error: *JsLocal!): bool;

    fn js_JSObject__put_to_string_tag(
        obj: JsObject,
        realm: JsRealm,
        tag_ptr: *const u8!,
        tag_len: usize,
        writable: u8,
    );

    fn js_GlobalScope__into_js(heap: JsHeap, has_entry_settled: bool): JsWrapper;
    fn js_GlobalScope__payload_guard(wrapper: JsWrapper): GlobalScopeHandle;
    fn js_GlobalScope__release_guard(guard: GlobalScopeHandle);
    fn js_GlobalScope__has_entry_settled(guard: GlobalScopeHandle): bool;
    fn js_GlobalScope__set_has_entry_settled(guard: GlobalScopeHandle, settled: bool);

    fn js_GlobalScope__event_target(wrapper: JsWrapper, heap: JsHeap): Target;
    fn js_GlobalScope__set_event_target(wrapper: JsWrapper, heap: JsHeap, target: Target);
    fn js_GlobalScope__request_params_prototype(wrapper: JsWrapper, realm: JsRealm): JsObject;
    fn js_GlobalScope__set_request_params_prototype(wrapper: JsWrapper, realm: JsRealm, proto: JsObject);
    fn js_GlobalScope__environment_data(wrapper: JsWrapper, heap: JsHeap): JsLocal;
    fn js_GlobalScope__set_environment_data(wrapper: JsWrapper, heap: JsHeap, data: JsLocal);
    fn js_GlobalScope__stdio_ports(wrapper: JsWrapper, heap: JsHeap): JsLocal;
    fn js_GlobalScope__set_stdio_ports(wrapper: JsWrapper, heap: JsHeap, ports: JsObject);
    fn js_GlobalScope__parent_port(wrapper: JsWrapper, heap: JsHeap): JsWrapper;
    fn js_GlobalScope__set_parent_port(wrapper: JsWrapper, heap: JsHeap, port: JsWrapper);
    fn js_GlobalScope__entry_evaluated_hook(wrapper: JsWrapper, heap: JsHeap): JsObject;
    fn js_GlobalScope__set_entry_evaluated_hook(wrapper: JsWrapper, heap: JsHeap, hook: JsObject);
    fn js_GlobalScope__clear_entry_evaluated_hook(wrapper: JsWrapper);

    fn js_WeakDomContext__of_realm(heap: JsHeap): WeakDomContextHandle;
    fn js_WeakDomContext__set_global_scope_awaits_messages(ctx: WeakDomContextHandle, awaits: bool);
    fn js_WeakDomContext__release(ctx: WeakDomContextHandle);

    fn js_EventTarget__new_into_js(
        heap: JsHeap,
        context: WeakDomContextHandle,
        overrides: *const EventTargetOverrides!,
    ): Target;
    fn js_EventTarget__payload_guard(target: Target): EventTargetHandle;
    fn js_EventTarget__release_guard(guard: EventTargetHandle);
    fn js_EventTarget__has_listeners(guard: EventTargetHandle, heap: JsHeap, name: u8): bool;
    fn js_EventTarget__context(guard: EventTargetHandle): WeakDomContextHandle;
    fn js_EventTarget__event_handler(target: Target, heap: JsHeap, name: u8): JsLocal;
    fn js_EventTarget__set_event_handler(target: Target, heap: JsHeap, name: u8, value: JsLocal): bool;
    fn js_EventTarget__remove_all_listeners(target: Target, heap: JsHeap);
    fn js_EventTarget__add_with_options(
        guard: EventTargetHandle,
        target: Target,
        heap: JsHeap,
        kind: EventType,
        listener: JsObject,
        options: OptionsToAdd,
    ): bool;
    fn js_EventTarget__remove_event_listener(
        guard: EventTargetHandle,
        target: Target,
        heap: JsHeap,
        kind: EventType,
        listener: JsObject,
        options: OptionsToRemove,
    );
    fn js_EventTarget__dispatch_event(
        guard: EventTargetHandle,
        target: Target,
        cx: JsScope,
        event: JsWrapper,
        out_result: *bool!,
    ): bool;

    fn js_MessagePort__payload_guard(port: JsWrapper): MessagePortHandle;
    fn js_MessagePort__release_guard(guard: MessagePortHandle);
    fn js_MessagePort__set_global_scope_listens(guard: MessagePortHandle, listens: bool);
    fn js_MessagePort__start_if_held_back(guard: MessagePortHandle, port: JsWrapper, heap: JsHeap);
}

/// Owned `WeakDomContext` guard deterministically released in `~init()`.
pub struct WeakDomContextGuard {
    raw: WeakDomContextHandle = null,

    static fn ofRealm(heap: JsHeap): WeakDomContextGuard {
        return WeakDomContextGuard{ raw: unsafe { js_WeakDomContext__of_realm(heap) } };
    }

    fn intoRaw(*_): WeakDomContextHandle {
        const ptr = _.raw;
        _.raw = null;
        return ptr;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { js_WeakDomContext__release(_.raw); }
            _.raw = null;
        }
    }
}

/// RAII payload guard for `EventTarget`.
pub struct EventTargetGuard {
    raw: EventTargetHandle = null,

    static fn acquire(target: Target): EventTargetGuard {
        return EventTargetGuard{ raw: unsafe { js_EventTarget__payload_guard(target) } };
    }

    fn hasListeners(heap: JsHeap, name: EventName): bool {
        return unsafe { js_EventTarget__has_listeners(_.raw, heap, @intFromEnum(name)) };
    }

    fn context(): WeakDomContextHandle {
        return unsafe { js_EventTarget__context(_.raw) };
    }

    ~init() {
        if (_.raw != null) {
            unsafe { js_EventTarget__release_guard(_.raw); }
            _.raw = null;
        }
    }
}

/// RAII payload guard for `MessagePort`.
pub struct MessagePortGuard {
    raw: MessagePortHandle = null,

    static fn acquire(port: JsWrapper): MessagePortGuard {
        return MessagePortGuard{ raw: unsafe { js_MessagePort__payload_guard(port) } };
    }

    fn setGlobalScopeListens(listens: bool) {
        unsafe { js_MessagePort__set_global_scope_listens(_.raw, listens); }
    }

    fn startIfHeldBack(port: JsWrapper, heap: JsHeap) {
        unsafe { js_MessagePort__start_if_held_back(_.raw, port, heap); }
    }

    ~init() {
        if (_.raw != null) {
            unsafe { js_MessagePort__release_guard(_.raw); }
            _.raw = null;
        }
    }
}

/// RAII payload guard for `GlobalScope`.
pub struct GlobalScopeGuard {
    raw: GlobalScopeHandle = null,

    static fn acquire(wrapper: JsWrapper): GlobalScopeGuard {
        return GlobalScopeGuard{ raw: unsafe { js_GlobalScope__payload_guard(wrapper) } };
    }

    fn hasEntrySettled(): bool {
        return unsafe { js_GlobalScope__has_entry_settled(_.raw) };
    }

    fn setHasEntrySettled(settled: bool) {
        unsafe { js_GlobalScope__set_has_entry_settled(_.raw, settled); }
    }

    ~init() {
        if (_.raw != null) {
            unsafe { js_GlobalScope__release_guard(_.raw); }
            _.raw = null;
        }
    }
}

fn didChangeListeners(target: Target, heap: JsHeap, change: u8) callconv(.c) {
    * = change;
    const guard = EventTargetGuard.acquire(target);
    const awaits_messages = guard.hasListeners(heap, .Message);
    const ctx = guard.context();
    if (ctx != null) {
        unsafe { js_WeakDomContext__set_global_scope_awaits_messages(ctx, awaits_messages); }
    }
    const scope = GlobalScope.existing(heap);
    if (scope != null) {
        const parent_port = unsafe { js_GlobalScope__parent_port(scope, heap) };
        if (parent_port != null) {
            const port_guard = MessagePortGuard.acquire(parent_port);
            port_guard.setGlobalScopeListens(awaits_messages);
        }
    }
}

const GLOBAL_SCOPE_OVERRIDES: EventTargetOverrides = EventTargetOverrides{
    did_change_listeners: &didChangeListeners,
    is_global_scope: true,
};

pub struct GlobalScope {
    has_entry_settled: bool = false,

    fn isEntrySettled(): bool {
        return _.has_entry_settled;
    }

    fn markEntrySettled(*_) {
        _.has_entry_settled = true;
    }

    static fn existing(heap: JsHeap): JsWrapper {
        const obj = unsafe { js_JsHeap__global_scope_object(heap) };
        if (obj == null) {
            const none: JsWrapper = null;
            return none;
        }
        return unsafe { js_JsLocal__as_wrapper(obj) };
    }

    static fn of(heap: JsHeap): JsWrapper {
        const found = GlobalScope.existing(heap);
        if (found != null) return found;
        const created = unsafe { js_GlobalScope__into_js(heap, false) };
        unsafe { js_JsHeap__set_global_scope_object(heap, created); }
        return created;
    }

    // ── events ──

    /// `null` if it has never had a listener.
    static fn existingTarget(heap: JsHeap): Target {
        const scope = GlobalScope.existing(heap);
        if (scope == null) {
            const none: Target = null;
            return none;
        }
        return unsafe { js_GlobalScope__event_target(scope, heap) };
    }

    static fn target(heap: JsHeap): Target {
        const scope = GlobalScope.of(heap);
        const existing_target = unsafe { js_GlobalScope__event_target(scope, heap) };
        if (existing_target != null) return existing_target;
        let ctx = WeakDomContextGuard.ofRealm(heap);
        const created = unsafe {
            js_EventTarget__new_into_js(heap, ctx.intoRaw(), &GLOBAL_SCOPE_OVERRIDES)
        };
        unsafe { js_GlobalScope__set_event_target(scope, heap, created); }
        return created;
    }

    static fn eventHandler(heap: JsHeap, name: EventName): JsLocal {
        const tgt = GlobalScope.existingTarget(heap);
        if (tgt == null) return unsafe { js_JsLocal__null() };
        return unsafe { js_EventTarget__event_handler(tgt, heap, @intFromEnum(name)) };
    }

    static fn onmessage(heap: JsHeap): JsLocal {
        return GlobalScope.eventHandler(heap, .Message);
    }

    static fn setOnmessage(heap: JsHeap, value: JsLocal)!GlobalScopeError {
        const tgt = GlobalScope.target(heap);
        if (!unsafe { js_EventTarget__set_event_handler(tgt, heap, @intFromEnum(EventName.Message), value) }) {
            return error.JsException;
        }
    }

    static fn onerror(heap: JsHeap): JsLocal {
        return GlobalScope.eventHandler(heap, .Error);
    }

    static fn setOnerror(heap: JsHeap, value: JsLocal)!GlobalScopeError {
        const tgt = GlobalScope.target(heap);
        if (!unsafe { js_EventTarget__set_event_handler(tgt, heap, @intFromEnum(EventName.Error), value) }) {
            return error.JsException;
        }
    }

    static fn removeAllEventListeners(heap: JsHeap) {
        const tgt = GlobalScope.existingTarget(heap);
        if (tgt != null) {
            unsafe { js_EventTarget__remove_all_listeners(tgt, heap); }
        }
    }

    // ── Bun.serve() ──

    /// What `request.params` inherits from. No name of a parameter is found there.
    static fn requestParamsPrototype(heap: JsHeap): JsObject {
        const realm = unsafe { js_JsHeap__default_realm(heap) };
        const scope = GlobalScope.of(realm);
        const existing_proto = unsafe { js_GlobalScope__request_params_prototype(scope, realm) };
        if (existing_proto != null) return existing_proto;
        const root = unsafe { js_JsHeap__create_object_without_prototype(realm) };
        const tag = "RequestParams";
        unsafe {
            js_JSObject__put_to_string_tag(root, realm, tag.ptr, tag.len, @intFromEnum(Writable.Yes));
        }
        const proto = unsafe { js_JsHeap__create_object_with_prototype(realm, root) };
        unsafe { js_GlobalScope__set_request_params_prototype(scope, realm, proto); }
        return proto;
    }

    // ── node:worker_threads ──

    /// The `Map` of `setEnvironmentData()`, of which a new worker gets a clone.
    static fn environmentData(heap: JsHeap): JsLocal {
        const scope = GlobalScope.existing(heap);
        if (scope == null) {
            const none: JsLocal = null;
            return none;
        }
        return unsafe { js_GlobalScope__environment_data(scope, heap) };
    }

    static fn setEnvironmentData(heap: JsHeap, data: JsLocal) {
        unsafe { js_GlobalScope__set_environment_data(GlobalScope.of(heap), heap, data); }
    }

    static fn stdioPorts(heap: JsHeap): JsLocal {
        const scope = GlobalScope.existing(heap);
        if (scope != null) {
            const ports = unsafe { js_GlobalScope__stdio_ports(scope, heap) };
            if (ports != null) return ports;
        }
        return unsafe { js_JsLocal__undefined() };
    }

    static fn setStdioPorts(heap: JsHeap, ports: JsObject) {
        unsafe { js_GlobalScope__set_stdio_ports(GlobalScope.of(heap), heap, ports); }
    }

    static fn setParentPort(heap: JsHeap, port: JsWrapper) {
        unsafe { js_GlobalScope__set_parent_port(GlobalScope.of(heap), heap, port); }
        let has_listeners = false;
        const tgt = GlobalScope.existingTarget(heap);
        if (tgt != null) {
            const tgt_guard = EventTargetGuard.acquire(tgt);
            has_listeners = tgt_guard.hasListeners(heap, .Message);
        }
        const port_guard = MessagePortGuard.acquire(port);
        port_guard.setGlobalScopeListens(has_listeners);
    }

    static fn setEntryEvaluatedHook(heap: JsHeap, hook: JsObject) {
        unsafe { js_GlobalScope__set_entry_evaluated_hook(GlobalScope.of(heap), heap, hook); }
    }

    /// As in Node, `parentPort` delivers nothing while the module that handles its messages is loading.
    static fn holdsBack(heap: JsHeap, port: JsWrapper): bool {
        const scope = GlobalScope.existing(heap);
        if (scope == null) return false;
        const guard = GlobalScopeGuard.acquire(scope);
        if (guard.hasEntrySettled()) return false;
        const parent_port = unsafe { js_GlobalScope__parent_port(scope, heap) };
        if (parent_port == null) return false;
        return unsafe { js_JsLocal__equals(parent_port, port) };
    }

    /// The entry module of the worker has been evaluated, or has failed. What it has thrown is dropped.
    static fn entrySettled(cx: JsScope)!GlobalScopeError {
        const heap = unsafe { js_JsScope__heap(cx) };
        const scope = GlobalScope.of(heap);
        const guard = GlobalScopeGuard.acquire(scope);
        guard.setHasEntrySettled(true);

        const parent_port = unsafe { js_GlobalScope__parent_port(scope, heap) };
        if (parent_port != null) {
            const port_guard = MessagePortGuard.acquire(parent_port);
            port_guard.startIfHeldBack(parent_port, heap);
        }

        const hook = unsafe { js_GlobalScope__entry_evaluated_hook(scope, heap) };
        if (hook == null) return;
        unsafe { js_GlobalScope__clear_entry_evaluated_hook(scope); }
        if (!unsafe { js_JsScope__catch_thrown(cx) }) {
            return error.Stopped;
        }
        const callable = unsafe { js_JsLocal__as_callable(hook) };
        if (callable == null) return;
        let call_error: JsLocal = null;
        if (!unsafe { js_JsLocal__call_empty(callable, cx, callable, &call_error) }) {
            if (!unsafe { js_JsScope__catch_error(cx, call_error) }) {
                return error.Stopped;
            }
        }
    }
}

pub fn addEventListener(
    heap: JsHeap,
    kind: EventType,
    listener: JsObject,
    options: OptionsToAdd,
)!GlobalScopeError {
    if (listener == null) return;
    const tgt = GlobalScope.target(heap);
    const guard = EventTargetGuard.acquire(tgt);
    if (!unsafe { js_EventTarget__add_with_options(guard.raw, tgt, heap, kind, listener, options) }) {
        return error.JsException;
    }
}

pub fn removeEventListener(
    heap: JsHeap,
    kind: EventType,
    listener: JsObject,
    options: OptionsToRemove,
) {
    if (listener == null) return;
    const tgt = GlobalScope.existingTarget(heap);
    if (tgt != null) {
        const guard = EventTargetGuard.acquire(tgt);
        unsafe { js_EventTarget__remove_event_listener(guard.raw, tgt, heap, kind, listener, options); }
    }
}

pub fn dispatchEvent(
    cx: JsScope,
    event: JsWrapper,
): bool!GlobalScopeError {
    const heap = unsafe { js_JsScope__heap(cx) };
    const tgt = GlobalScope.target(heap);
    const guard = EventTargetGuard.acquire(tgt);
    let result = false;
    if (!unsafe { js_EventTarget__dispatch_event(guard.raw, tgt, cx, event, &result) }) {
        return error.JsException;
    }
    return result;
}
