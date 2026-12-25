// Source: bun-v1.5.0 src/jsc/webcore/EventTarget.rs | Eco: bun-only

//! https://dom.spec.whatwg.org/#interface-eventtarget

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsGlobalObject = *!?;
pub type JsLocal = *!?;
pub type JsStructure = *!?;
pub type JsWrapper = *!?;
pub type JSObject = *!?;
pub type JSArray = *!?;
pub type JSValue = i64;
pub type Target = *!?;
pub type Callback = *!?;
pub type EventType = *!?;
pub type EventName = u32;
pub type WeakDomContextHandle = *!?;
pub type WTFStringHandle = *!?;
pub type ListenerRemovalHandle = *!?;
pub type SlotsHandle = *!?;
pub type StringBuilderHandle = *!?;

pub const FLAG_CAPTURE: u8 = 1 << 0;
/// An event handler: `onabort`.
pub const FLAG_ATTRIBUTE: u8 = 1 << 1;
pub const FLAG_ONCE: u8 = 1 << 2;
pub const FLAG_PASSIVE: u8 = 1 << 3;
pub const FLAG_RESISTS_STOP_PROPAGATION: u8 = 1 << 4;

pub const FEW_SLOTS: u32 = 4;

pub err EventTargetError {
    Stopped,
    JsException,
    OutOfMemory,
    EventRecursion,
    InvalidArgType,
}

pub enum ChangeKind: u8 {
    Added = 0,
    Removed = 1,
}

pub struct Change {
    kind: ChangeKind = .Removed,
    event_type: EventType = null,

    static fn added(event_type: EventType): Change {
        return Change{ kind: .Added, event_type: event_type };
    }

    static fn removed(): Change {
        return Change{ kind: .Removed, event_type: null };
    }
}

pub type DidChangeListenersFn = *const fn (Target, JsHeap, Change);
pub type DispatchFn = *const fn (Target, JsScope, JsWrapper): bool;

/// What a subclass does differently.
pub struct Overrides {
    did_change_listeners: DidChangeListenersFn? = null,
    dispatch: DispatchFn? = null,
    is_global_scope: bool = false,

    static fn none(): Overrides {
        return Overrides{
            did_change_listeners: null,
            dispatch: null,
            is_global_scope: false,
        };
    }
}

pub enum ListenerToAddKind: u8 {
    Object = 0,
    Null = 1,
    Undefined = 2,
}

pub struct ListenerToAdd {
    kind: ListenerToAddKind = .Undefined,
    callback: Callback = null,
}

pub struct OptionsToAdd {
    capture: bool = false,
    once: bool = false,
    passive: bool = false,
    resist_stop_propagation: bool = false,
    signal: JsWrapper = null,
}

pub struct OptionsToRemove {
    capture: bool = false,
}

pub struct ListenerForInspector {
    callback: Callback = null,
    capture: bool = false,
    passive: bool = false,
    once: bool = false,
}

/// Where the object keeps a value: 0 is `firstKept`, others are in `otherKept`.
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

pub struct NextListenerResult {
    id: u64 = 0,
    slot: Slot = Slot{},
    flags: u8 = 0,
}

pub struct FoundHandler {
    id: u64 = 0,
    slot: Slot = Slot{},
}

pub struct FoundListener {
    group_idx: usize = 0,
    id: u64 = 0,
}

/// How far a dispatch has got.
pub struct Progress {
    has_capture: bool = false,
    capture: Cursor = Cursor{},
    has_bubble: bool = false,
    bubble: Cursor = Cursor{},
    is_propagation_stopped: bool = false,

    fn endWithListenersOf(*_, target: Target) {
        let end: u64 = 0;
        if (target != null) {
            const payload = unsafe { js_EventTarget__payload(target) };
            if (payload != null) {
                end = unsafe { payload.nextListenerId() };
            }
        }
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

pub @c {
    fn Bun__EventTarget__reportRejection(cx: JsScope, reason: JsLocal): bool;
    fn Bun__EventTarget__reportRejectionOnNextTick(cx: JsScope, reason: JsLocal): bool;

    fn Bun__WeakDomContext__current(heap: JsHeap): WeakDomContextHandle;
    fn Bun__WeakDomContext__of_realm(heap: JsHeap): WeakDomContextHandle;
    fn Bun__WeakDomContext__clone(ctx: WeakDomContextHandle): WeakDomContextHandle;
    fn Bun__WeakDomContext__is_destroyed(ctx: WeakDomContextHandle): bool;
    fn Bun__WeakDomContext__is_js_execution_forbidden(ctx: WeakDomContextHandle): bool;
    fn Bun__WeakDomContext__release(ctx: WeakDomContextHandle);

    fn Bun__WTFString__atom(s: WTFStringHandle): usize;
    fn Bun__WTFString__clone(s: WTFStringHandle): WTFStringHandle;
    fn Bun__WTFString__release(s: WTFStringHandle);

    fn Bun__ListenerRemoval__release(removal: ListenerRemovalHandle);
    fn js_AbortSignal__is_aborted(wrapper: JsWrapper): bool;
    fn js_AbortSignal__remove_listener_when_aborted(
        wrapper: JsWrapper,
        heap: JsHeap,
        target: Target,
        listener_id: u64,
    ): ListenerRemovalHandle;

    fn js_EventType__atom(kind: EventType): usize;
    fn js_EventType__to_atom(kind: EventType): WTFStringHandle;
    fn js_EventName__to_js_string(name: EventName, heap: JsHeap): EventType;

    fn js_EventTarget__payload(target: Target): *EventTarget!;
    fn js_EventTarget__create(
        structure: JsStructure,
        heap: JsHeap,
        context: WeakDomContextHandle,
    ): Target;
    fn js_EventTarget__first_kept(target: Target, heap: JsHeap): JsLocal;
    fn js_EventTarget__set_first_kept(target: Target, heap: JsHeap, val: JsLocal);
    fn js_EventTarget__clear_first_kept(target: Target);
    fn js_EventTarget__other_kept(target: Target, heap: JsHeap): SlotsHandle;
    fn js_EventTarget__set_other_kept(target: Target, heap: JsHeap, slots: SlotsHandle);
    fn js_EventTarget__clear_other_kept(target: Target);
    fn js_EventTarget__realm_global_object(target: Target, heap: JsHeap): JSObject;
    fn js_EventTarget__as_value(target: Target): JSObject;

    fn js_Slots__count(slots: SlotsHandle): u32;
    fn js_Slots__get(slots: SlotsHandle, idx: u32): JsLocal;
    fn js_Slots__set(slots: SlotsHandle, heap: JsHeap, idx: u32, val: JsLocal);
    fn js_JsHeap__try_create_slots(heap: JsHeap, count: u32): SlotsHandle;

    fn js_JsScope__heap(cx: JsScope): JsHeap;
    fn js_JsScope__global(cx: JsScope): JsGlobalObject;
    fn js_JsScope__default_realm_global(cx: JsScope): JsGlobalObject;
    fn js_JsScope__in_realm_of(cx: JsScope, obj: JSObject): JsScope;
    fn js_JsScope__report(cx: JsScope, err_val: JsLocal): bool;

    fn js_JsHeap__realm_of_global_receiver(heap: JsHeap, val: JsLocal): JsHeap;
    fn js_JsHeap__realm_of_global_object(heap: JsHeap, val: JsLocal): JsHeap;
    fn js_JsHeap__note_global_stood_in_for_events(heap: JsHeap);
    fn js_JsHeap__create_latin1_string(heap: JsHeap, ptr: [*]const u8!, len: usize): JsLocal;
    fn js_JsHeap__create_empty_object(heap: JsHeap): JSObject;
    fn js_JsHeap__create_empty_array(heap: JsHeap, len: usize): JSArray;
    fn js_JsHeap__array_push(heap: JsHeap, arr: JSArray, idx: usize, val: JsLocal);
    fn js_JsHeap__object_set_wtf(heap: JsHeap, obj: JSObject, key: WTFStringHandle, val: JsLocal): bool;
    fn js_JsHeap__create_inspector_listener(
        heap: JsHeap,
        callback: Callback,
        capture: bool,
        passive: bool,
        once: bool,
    ): JsLocal;
    fn js_JsHeap__type_error(heap: JsHeap, msg_ptr: [*]const u8!, msg_len: usize): JsLocal;
    fn js_JsHeap__error_invalid_arg_type(heap: JsHeap, msg_ptr: [*]const u8!, msg_len: usize): JsLocal;

    fn js_JsLocal__null(): JsLocal;
    fn js_JsLocal__undefined(): JsLocal;
    fn js_JsLocal__undefined_value(): JSValue;
    fn js_JsLocal__boolean(val: bool): JsLocal;
    fn js_JsLocal__int32(val: i32): JsLocal;
    fn js_JsLocal__as_int32(val: JsLocal, out: *i32!): bool;
    fn js_JsLocal__is_undefined_or_null(val: JsLocal): bool;
    fn js_JsLocal__is_false(val: JsLocal): bool;
    fn js_JsLocal__address(val: JsLocal): usize;
    fn js_JsLocal__downcast_object(val: JsLocal): JSObject;
    fn js_JsLocal__as_callable(val: JsLocal): JsLocal;
    fn js_JsLocal__as_event_target_wrapper(val: JsLocal): Target;
    fn js_JsLocal__to_atom_string(val: JsLocal, cx: JsScope): EventType;
    fn js_JsLocal__to_js(val: JsLocal): JSValue;

    fn js_GlobalScope__target(realm: JsHeap): Target;

    fn js_Event__kind(event: JsWrapper, heap: JsHeap): EventType;
    fn js_Event__current_target(event: JsWrapper, heap: JsHeap): JsLocal;
    fn js_Event__begin_dispatch(event: JsWrapper, heap: JsHeap, target: JSObject);
    fn js_Event__end_dispatch(event: JsWrapper);
    fn js_Event__is_being_dispatched(event: JsWrapper): bool;
    fn js_Event__is_immediate_propagation_stopped(event: JsWrapper): bool;
    fn js_Event__stop_immediate_propagation(event: JsWrapper);
    fn js_Event__set_in_passive_listener(event: JsWrapper, value: bool);
    fn js_Event__set_untrusted(event: JsWrapper);
    fn js_Event__get_return_value(event: JsWrapper): bool;
    fn js_Event__prevent_default(event: JsWrapper);

    fn js_MessageEvent__create_of_type(heap: JsHeap, kind: EventType, data: JsLocal): JsWrapper;

    fn js_Listener__invoke_in_context(
        ctx: WeakDomContextHandle,
        cx: JsScope,
        callable: JsLocal,
        this_arg: JsLocal,
        event: JsWrapper,
        out_result: *JsLocal!,
    ): bool;
    fn js_Object__get_handle_event(obj: JSObject, cx: JsScope, out_val: *JsLocal!): bool;
    fn js_Object__get_then(obj: JSObject, cx: JsScope, out_val: *JsLocal!): bool;
    fn js_Object__call_then(
        then_fn: JsLocal,
        cx: JsScope,
        receiver: JSObject,
        on_rejected: JsLocal,
    ): bool;
    fn js_Function__create_report_rejection_next_tick(global: JsGlobalObject): JsLocal;
    fn js_Function__call_report_rejection_next_tick(global: JsGlobalObject, reason: JSValue): bool;

    fn js_Global__warn_missing_listener(
        cx: JsScope,
        target: JSObject,
        kind: EventType,
        given_ptr: [*]const u8!,
        given_len: usize,
    ): bool;
    fn js_Global__throw_event_recursion(cx: JsScope, event: JsWrapper);
}

/// Owned weak reference to a DOM execution context.
pub struct WeakDomContext {
    raw: WeakDomContextHandle = null,

    static fn current(heap: JsHeap): WeakDomContext {
        return WeakDomContext{ raw: unsafe { Bun__WeakDomContext__current(heap) } };
    }

    static fn ofRealm(heap: JsHeap): WeakDomContext {
        return WeakDomContext{ raw: unsafe { Bun__WeakDomContext__of_realm(heap) } };
    }

    fn clone(): WeakDomContext {
        if (_.raw == null) return WeakDomContext{};
        return WeakDomContext{ raw: unsafe { Bun__WeakDomContext__clone(_.raw) } };
    }

    fn isDestroyed(): bool {
        if (_.raw == null) return true;
        return unsafe { Bun__WeakDomContext__is_destroyed(_.raw) };
    }

    fn isJsExecutionForbidden(): bool {
        if (_.raw == null) return true;
        return unsafe { Bun__WeakDomContext__is_js_execution_forbidden(_.raw) };
    }

    fn clear(*_) {
        if (_.raw != null) {
            unsafe { Bun__WeakDomContext__release(_.raw); }
            _.raw = null;
        }
    }

    fn intoRaw(*_): WeakDomContextHandle {
        const ptr = _.raw;
        _.raw = null;
        return ptr;
    }

    ~init() {
        _.clear();
    }
}

/// A single registered event listener entry.
pub struct ListenerEntry {
    id: u64 = 0,
    callback_addr: usize = 0,
    slot: Slot = Slot{},
    flags: u8 = 0,
    removal: ListenerRemovalHandle = null,
    active: bool = false,

    ~init() {
        if (_.removal != null) {
            unsafe { Bun__ListenerRemoval__release(_.removal); }
            _.removal = null;
        }
    }
}

/// Ordered listener group for a single event type atom.
pub struct Group {
    kind: WTFStringHandle = null,
    entries_ptr: ([*]ListenerEntry!)? = null,
    entries_len: usize = 0,
    entries_cap: usize = 0,
    active_count: usize = 0,

    fn isFor(atom: usize): bool {
        if (_.kind == null) return false;
        return unsafe { Bun__WTFString__atom(_.kind) } == atom;
    }

    fn len(): usize {
        return _.active_count;
    }

    fn isEmpty(): bool {
        return _.active_count == 0;
    }

    /// `flags` are those that tell two listeners apart (`CAPTURE | ATTRIBUTE`).
    fn find(callback: Callback, flags: u8): u64? {
        const addr = unsafe { js_JsLocal__address(callback) };
        const mask: u8 = FLAG_CAPTURE | FLAG_ATTRIBUTE;
        if (ptr := _.entries_ptr) {
            let i: usize = 0;
            while (i < _.entries_len) : (i += 1) {
                if (unsafe { ptr[i].active }) {
                    if (unsafe { ptr[i].callback_addr == addr && (ptr[i].flags & mask) == flags }) {
                        return unsafe { ptr[i].id };
                    }
                }
            }
        }
        return null;
    }

    fn findAttributeHandler(): FoundHandler? {
        if (ptr := _.entries_ptr) {
            let i: usize = 0;
            while (i < _.entries_len) : (i += 1) {
                if (unsafe { ptr[i].active && (ptr[i].flags & FLAG_ATTRIBUTE) != 0 }) {
                    return FoundHandler{
                        id: unsafe { ptr[i].id },
                        slot: unsafe { ptr[i].slot },
                    };
                }
            }
        }
        return null;
    }

    fn updateCallback(*_, id: u64, new_addr: usize) {
        if (ptr := _.entries_ptr) {
            let i: usize = 0;
            while (i < _.entries_len) : (i += 1) {
                if (unsafe { ptr[i].active && ptr[i].id == id }) {
                    unsafe { ptr[i].callback_addr = new_addr; }
                    return;
                }
            }
        }
    }

    fn push(*_, id: u64, callback_addr: usize, slot: Slot, flags: u8, removal: ListenerRemovalHandle)! {
        if (_.entries_len == _.entries_cap) {
            const new_cap = if (_.entries_cap == 0) @as(usize, 4) else _.entries_cap * 2;
            let new_slice = unsafe { std.heap.c_allocator.alloc(ListenerEntry, new_cap)? };
            if (old_ptr := _.entries_ptr) {
                let i: usize = 0;
                while (i < _.entries_len) : (i += 1) {
                    new_slice[i] = unsafe { old_ptr[i] };
                }
                unsafe { std.heap.c_allocator.free(old_ptr[0.._.entries_cap]); }
            }
            _.entries_ptr = new_slice.ptr;
            _.entries_cap = new_cap;
        }
        if (_.entries_ptr != null) {
            let ptr = _.entries_ptr.?;
            unsafe {
                ptr[_.entries_len] = ListenerEntry{
                    id: id,
                    callback_addr: callback_addr,
                    slot: slot,
                    flags: flags,
                    removal: removal,
                    active: true,
                };
            }
            _.entries_len += 1;
            _.active_count += 1;
        }
    }

    fn remove(*_, id: u64): Slot? {
        if (ptr := _.entries_ptr) {
            let i: usize = 0;
            while (i < _.entries_len) : (i += 1) {
                if (unsafe { ptr[i].active && ptr[i].id == id }) {
                    const slot = unsafe { ptr[i].slot };
                    unsafe {
                        ptr[i].active = false;
                        if (ptr[i].removal != null) {
                            Bun__ListenerRemoval__release(ptr[i].removal);
                            ptr[i].removal = null;
                        }
                    }
                    if (_.active_count > 0) _.active_count -= 1;
                    return slot;
                }
            }
        }
        return null;
    }

    fn next(cursor: *Cursor): NextListenerResult? {
        if (cursor.ids_start >= cursor.ids_end) return null;
        if (ptr := _.entries_ptr) {
            let idx = cursor.index;
            if (idx > _.entries_len) idx = 0;
            while (idx < _.entries_len) : (idx += 1) {
                const entry_id = unsafe { ptr[idx].id };
                if (entry_id >= cursor.ids_end) {
                    cursor.ids_start = cursor.ids_end;
                    return null;
                }
                if (entry_id >= cursor.ids_start && unsafe { ptr[idx].active }) {
                    cursor.ids_start = entry_id + 1;
                    cursor.index = idx + 1;
                    return NextListenerResult{
                        id: entry_id,
                        slot: unsafe { ptr[idx].slot },
                        flags: unsafe { ptr[idx].flags },
                    };
                }
            }
        }
        cursor.ids_start = cursor.ids_end;
        return null;
    }

    ~init() {
        if (ptr := _.entries_ptr) {
            let i: usize = 0;
            while (i < _.entries_len) : (i += 1) {
                if (unsafe { ptr[i].removal != null }) {
                    unsafe { Bun__ListenerRemoval__release(ptr[i].removal); }
                }
            }
            unsafe { std.heap.c_allocator.free(ptr[0.._.entries_cap]); }
            _.entries_ptr = null;
            _.entries_len = 0;
            _.entries_cap = 0;
            _.active_count = 0;
        }
        if (_.kind != null) {
            unsafe { Bun__WTFString__release(_.kind); }
            _.kind = null;
        }
    }
}

/// Listener table lazily initialized on an `EventTarget`.
pub struct Listeners {
    groups_ptr: ([*]Group!)? = null,
    groups_len: usize = 0,
    groups_cap: usize = 0,
    next_id: u64 = 0,
    has_had_capture: bool = false,
    first_is_taken: bool = false,
    others_taken: u32 = 0,
    first_free: u32 = 0,

    fn position(atom: usize): usize? {
        if (ptr := _.groups_ptr) {
            let i: usize = 0;
            while (i < _.groups_len) : (i += 1) {
                if (unsafe { ptr[i].isFor(atom) }) {
                    return i;
                }
            }
        }
        return null;
    }

    fn next(atom: usize, group_idx: *usize, cursor: *Cursor): NextListenerResult? {
        if (ptr := _.groups_ptr) {
            if (group_idx.* >= _.groups_len || !unsafe { ptr[group_idx.*].isFor(atom) }) {
                if (pos := _.position(atom)) {
                    group_idx.* = pos;
                } else {
                    return null;
                }
            }
            return unsafe { ptr[group_idx.*].next(cursor) };
        }
        return null;
    }

    fn addGroup(*_, kind: WTFStringHandle): usize! {
        if (_.groups_len == _.groups_cap) {
            const new_cap = if (_.groups_cap == 0) @as(usize, 2) else _.groups_cap * 2;
            let new_slice = unsafe { std.heap.c_allocator.alloc(Group, new_cap)? };
            if (old_ptr := _.groups_ptr) {
                let i: usize = 0;
                while (i < _.groups_len) : (i += 1) {
                    new_slice[i] = unsafe { old_ptr[i] };
                }
                unsafe { std.heap.c_allocator.free(old_ptr[0.._.groups_cap]); }
            }
            _.groups_ptr = new_slice.ptr;
            _.groups_cap = new_cap;
        }
        const idx = _.groups_len;
        if (_.groups_ptr != null) {
            let ptr = _.groups_ptr.?;
            unsafe {
                ptr[idx] = Group{
                    kind: kind,
                    entries_ptr: null,
                    entries_len: 0,
                    entries_cap: 0,
                    active_count: 0,
                };
            }
            _.groups_len += 1;
        }
        return idx;
    }

    fn remove(*_, first: usize, id: u64): Slot? {
        if (_.groups_ptr != null) {
            let ptr = _.groups_ptr.?;
            let i = first;
            while (i < _.groups_len) : (i += 1) {
                if (slot := unsafe { ptr[i].remove(id) }) {
                    if (unsafe { ptr[i].isEmpty() }) {
                        unsafe { ptr[i].~init(); }
                        let j = i;
                        while (j + 1 < _.groups_len) : (j += 1) {
                            unsafe { ptr[j] = ptr[j + 1]; }
                        }
                        _.groups_len -= 1;
                    }
                    return slot;
                }
            }
        }
        return null;
    }

    ~init() {
        if (ptr := _.groups_ptr) {
            let i: usize = 0;
            while (i < _.groups_len) : (i += 1) {
                unsafe { ptr[i].~init(); }
            }
            unsafe { std.heap.c_allocator.free(ptr[0.._.groups_cap]); }
            _.groups_ptr = null;
            _.groups_len = 0;
            _.groups_cap = 0;
        }
    }
}

/// Core DOM `EventTarget` payload.
pub struct EventTarget {
    context: WeakDomContext = WeakDomContext{},
    overrides: Overrides = Overrides.none(),
    has_listeners_data: bool = false,
    listeners_data: Listeners = Listeners{},

    static fn new(move context: WeakDomContext, overrides: Overrides): EventTarget {
        return EventTarget{
            context: move context,
            overrides: overrides,
            has_listeners_data: false,
            listeners_data: Listeners{},
        };
    }

    static fn inRealm(heap: JsHeap): EventTarget {
        const ctx = WeakDomContext.ofRealm(heap);
        return EventTarget.new(move ctx, Overrides.none());
    }

    /// Returns `null` once the context is destroyed.
    fn getContext(): WeakDomContext? {
        if (_.context.isDestroyed()) return null;
        return _.context.clone();
    }

    fn leaveContext(*_) {
        _.context.clear();
    }

    fn nextListenerId(): u64 {
        if (!_.has_listeners_data) return 0;
        return _.listeners_data.next_id;
    }

    fn asSeenByScript(target: Target, heap: JsHeap): JSObject {
        if (_.overrides.is_global_scope) {
            return unsafe { js_EventTarget__realm_global_object(target, heap) };
        }
        return unsafe { js_EventTarget__as_value(target) };
    }

    fn ensureListeners(*_): *Listeners {
        _.has_listeners_data = true;
        return &_.listeners_data;
    }

    fn count(kind: EventType): usize {
        if (!_.has_listeners_data) return 0;
        const atom = unsafe { js_EventType__atom(kind) };
        if (pos := _.listeners_data.position(atom)) {
            if (ptr := _.listeners_data.groups_ptr) {
                return unsafe { ptr[pos].len() };
            }
        }
        return 0;
    }

    fn hasListeners(heap: JsHeap, name: EventName): bool {
        const kind = unsafe { js_EventName__to_js_string(name, heap) };
        return _.count(kind) > 0;
    }

    // ── values that the object keeps alive ──

    static fn keep(target: Target, heap: JsHeap, value: Callback): Slot! {
        const et = unsafe { js_EventTarget__payload(target) };
        const listeners = unsafe { et.ensureListeners() };
        if (!listeners.first_is_taken) {
            listeners.first_is_taken = true;
            unsafe { js_EventTarget__set_first_kept(target, heap, value); }
            return Slot{ index: 0 };
        }
        const index = listeners.first_free;
        let slots = unsafe { js_EventTarget__other_kept(target, heap) };
        if (slots == null || index >= unsafe { js_Slots__count(slots) }) {
            slots = EventTarget.grow(target, heap, slots)?;
        }
        const existing = unsafe { js_Slots__get(slots, index) };
        let next_i32: i32 = 0;
        if (existing != null && unsafe { js_JsLocal__as_int32(existing, &next_i32) }) {
            listeners.first_free = @bitCast(next_i32);
        } else {
            listeners.first_free = index + 1;
        }
        listeners.others_taken += 1;
        unsafe { js_Slots__set(slots, heap, index, value); }
        return Slot{ index: index + 1 };
    }

    static fn grow(target: Target, heap: JsHeap, full: SlotsHandle): SlotsHandle! {
        const cur_count: u32 = if (full != null) unsafe { js_Slots__count(full) } else 0;
        const doubled = cur_count * 2;
        const target_count = if (doubled > FEW_SLOTS) doubled else FEW_SLOTS;
        const slots = unsafe { js_JsHeap__try_create_slots(heap, target_count) };
        if (slots == null) return error.OutOfMemory;
        let idx: u32 = 0;
        while (idx < cur_count) : (idx += 1) {
            const val = unsafe { js_Slots__get(full, idx) };
            if (val != null) {
                unsafe { js_Slots__set(slots, heap, idx, val); }
            }
        }
        unsafe { js_EventTarget__set_other_kept(target, heap, slots); }
        return slots;
    }

    static fn kept(target: Target, heap: JsHeap, slot: Slot): Callback {
        let raw: JsLocal = null;
        if (slot.index == 0) {
            raw = unsafe { js_EventTarget__first_kept(target, heap) };
        } else {
            const slots = unsafe { js_EventTarget__other_kept(target, heap) };
            if (slots == null) return @as(Callback, null);
            raw = unsafe { js_Slots__get(slots, slot.index - 1) };
        }
        if (raw == null) return @as(Callback, null);
        return unsafe { js_JsLocal__downcast_object(raw) };
    }

    static fn keepInstead(target: Target, heap: JsHeap, slot: Slot, value: Callback) {
        if (slot.index == 0) {
            unsafe { js_EventTarget__set_first_kept(target, heap, value); }
            return;
        }
        const slots = unsafe { js_EventTarget__other_kept(target, heap) };
        if (slots != null) {
            unsafe { js_Slots__set(slots, heap, slot.index - 1, value); }
        }
    }

    static fn releaseSlot(target: Target, heap: JsHeap, slot: Slot) {
        const et = unsafe { js_EventTarget__payload(target) };
        const listeners = unsafe { et.ensureListeners() };
        if (slot.index == 0) {
            listeners.first_is_taken = false;
            unsafe { js_EventTarget__clear_first_kept(target); }
            return;
        }
        const slots = unsafe { js_EventTarget__other_kept(target, heap) };
        if (slots == null) return;
        if (listeners.others_taken > 0) {
            listeners.others_taken -= 1;
        }
        if (listeners.others_taken == 0 && unsafe { js_Slots__count(slots) } > FEW_SLOTS) {
            listeners.first_free = 0;
            unsafe { js_EventTarget__clear_other_kept(target); }
            return;
        }
        const idx = slot.index - 1;
        const prev_free = listeners.first_free;
        listeners.first_free = idx;
        const free_as_i32: i32 = @bitCast(prev_free);
        const encoded = unsafe { js_JsLocal__int32(free_as_i32) };
        unsafe { js_Slots__set(slots, heap, idx, encoded); }
    }

    // ── listeners ──

    fn didChange(target: Target, heap: JsHeap, change: Change) {
        if (cb := _.overrides.did_change_listeners) {
            cb(target, heap, change);
        }
    }

    fn add(
        *_,
        target: Target,
        heap: JsHeap,
        kind: EventType,
        callback: Callback,
        flags: u8,
        signal: JsWrapper,
    )! {
        if (signal != null && unsafe { js_AbortSignal__is_aborted(signal) }) {
            return;
        }
        const listeners = _.ensureListeners();
        const identity: u8 = flags & (FLAG_CAPTURE | FLAG_ATTRIBUTE);
        const atom = unsafe { js_EventType__atom(kind) };
        const group_opt = listeners.position(atom);
        if (g := group_opt) {
            if (ptr := listeners.groups_ptr) {
                if (unsafe { ptr[g].find(callback, identity) } != null) {
                    return;
                }
            }
        }
        const addr = unsafe { js_JsLocal__address(callback) };
        if (addr == 0) return;
        const slot = EventTarget.keep(target, heap, callback)?;
        const id = listeners.next_id;
        listeners.next_id += 1;
        const removal = if (signal != null)
            unsafe { js_AbortSignal__remove_listener_when_aborted(signal, heap, target, id) }
        else
            null;
        if ((flags & FLAG_CAPTURE) != 0) {
            listeners.has_had_capture = true;
        }
        if (g := group_opt) {
            if (ptr := listeners.groups_ptr) {
                unsafe { ptr[g].push(id, addr, slot, flags, removal)?; }
            }
        } else {
            const wtf_kind = unsafe { js_EventType__to_atom(kind) };
            const new_idx = listeners.addGroup(wtf_kind)?;
            if (ptr := listeners.groups_ptr) {
                unsafe { ptr[new_idx].push(id, addr, slot, flags, removal)?; }
            }
        }
        _.didChange(target, heap, Change.added(kind));
    }

    fn remove(*_, target: Target, heap: JsHeap, id: u64) {
        _.removeFrom(target, heap, 0, id);
    }

    fn removeFrom(*_, target: Target, heap: JsHeap, group_idx: usize, id: u64) {
        if (!_.has_listeners_data) return;
        if (slot := _.listeners_data.remove(group_idx, id)) {
            EventTarget.releaseSlot(target, heap, slot);
            _.didChange(target, heap, Change.removed());
        }
    }

    static fn removeAllListeners(target: Target, heap: JsHeap) {
        const et = unsafe { js_EventTarget__payload(target) };
        if (!unsafe { et.has_listeners_data }) return;
        if (unsafe { et.listeners_data.groups_len == 0 }) return;
        if (gptr := unsafe { et.listeners_data.groups_ptr }) {
            const glen = unsafe { et.listeners_data.groups_len };
            unsafe { et.listeners_data.groups_len = 0; }
            let i: usize = 0;
            while (i < glen) : (i += 1) {
                if (eptr := unsafe { gptr[i].entries_ptr }) {
                    const elen = unsafe { gptr[i].entries_len };
                    let j: usize = 0;
                    while (j < elen) : (j += 1) {
                        if (unsafe { eptr[j].active }) {
                            EventTarget.releaseSlot(target, heap, unsafe { eptr[j].slot });
                        }
                    }
                }
                unsafe { gptr[i].~init(); }
            }
        }
        unsafe { et.didChange(target, heap, Change.removed()); }
    }

    fn findEventHandler(kind: EventType): FoundHandler? {
        if (!_.has_listeners_data) return null;
        const atom = unsafe { js_EventType__atom(kind) };
        if (pos := _.listeners_data.position(atom)) {
            if (ptr := _.listeners_data.groups_ptr) {
                return unsafe { ptr[pos].findAttributeHandler() };
            }
        }
        return null;
    }

    /// Getter of `on<name>`.
    static fn eventHandler(target: Target, heap: JsHeap, name: EventName): JsLocal {
        const et = unsafe { js_EventTarget__payload(target) };
        const kind = unsafe { js_EventName__to_js_string(name, heap) };
        if (found := unsafe { et.findEventHandler(kind) }) {
            if (unsafe { et.getContext() } != null) {
                const cb = EventTarget.kept(target, heap, found.slot);
                if (cb != null) return cb;
            }
        }
        return unsafe { js_JsLocal__null() };
    }

    /// Setter of `on<name>`.
    static fn setEventHandler(target: Target, heap: JsHeap, name: EventName, value: JsLocal)! {
        const et = unsafe { js_EventTarget__payload(target) };
        const kind = unsafe { js_EventName__to_js_string(name, heap) };
        const existing = unsafe { et.findEventHandler(kind) };
        const new_cb = unsafe { js_JsLocal__downcast_object(value) };
        if (found := existing) {
            if (new_cb == null) {
                unsafe { et.remove(target, heap, found.id); }
            } else {
                EventTarget.keepInstead(target, heap, found.slot, new_cb);
                const new_addr = unsafe { js_JsLocal__address(new_cb) };
                if (new_addr != 0) {
                    const atom = unsafe { js_EventType__atom(kind) };
                    if (pos := unsafe { et.listeners_data.position(atom) }) {
                        if (ptr := unsafe { et.listeners_data.groups_ptr }) {
                            unsafe { ptr[pos].updateCallback(found.id, new_addr); }
                        }
                    }
                }
            }
        } else if (new_cb != null) {
            unsafe { et.add(target, heap, kind, new_cb, FLAG_ATTRIBUTE, null)?; }
        }
    }

    // ── dispatch ──

    static fn dispatch(target: Target, cx: JsScope, event: JsWrapper): bool {
        const et = unsafe { js_EventTarget__payload(target) };
        if (override_fn := unsafe { et.overrides.dispatch }) {
            return override_fn(target, cx, event);
        }
        return EventTarget.fire(target, cx, event);
    }

    static fn fire(target: Target, cx: JsScope, event: JsWrapper): bool {
        let progress = Progress{};
        return EventTarget.fireFrom(target, cx, event, *progress);
    }

    static fn fireFrom(
        target: Target,
        cx: JsScope,
        event: JsWrapper,
        progress: *Progress,
    ): bool {
        const heap = unsafe { js_JsScope__heap(cx) };
        const et = unsafe { js_EventTarget__payload(target) };
        const script_target = unsafe { et.asSeenByScript(target, heap) };
        unsafe { js_Event__begin_dispatch(event, heap, script_target); }
        if (progress.is_propagation_stopped) {
            unsafe { js_Event__stop_immediate_propagation(event); }
        }
        let ok = EventTarget.invoke(
            target,
            cx,
            event,
            FLAG_CAPTURE,
            &progress.has_capture,
            &progress.capture,
        );
        if (ok) {
            ok = EventTarget.invoke(
                target,
                cx,
                event,
                0,
                &progress.has_bubble,
                &progress.bubble,
            );
        }
        progress.is_propagation_stopped = unsafe { js_Event__is_immediate_propagation_stopped(event) };
        unsafe { js_Event__end_dispatch(event); }
        return ok;
    }

    static fn invoke(
        target: Target,
        cx: JsScope,
        event: JsWrapper,
        phase: u8,
        has_cursor: *bool,
        cursor: *Cursor,
    ): bool {
        const et = unsafe { js_EventTarget__payload(target) };
        if (!unsafe { et.has_listeners_data }) return true;
        if (phase == FLAG_CAPTURE && !unsafe { et.listeners_data.has_had_capture }) return true;
        const ctx_opt = unsafe { et.getContext() };
        let ctx: WeakDomContext = undefined;
        if (c := ctx_opt) {
            ctx = move c;
        } else {
            return true;
        }
        const heap = unsafe { js_JsScope__heap(cx) };
        const kind = unsafe { js_Event__kind(event, heap) };
        const atom = unsafe { js_EventType__atom(kind) };
        if (!has_cursor.*) {
            cursor.* = Cursor.upTo(unsafe { et.listeners_data.next_id });
            has_cursor.* = true;
        }
        let group_idx: usize = 0;
        while (next_item := unsafe { et.listeners_data.next(atom, &group_idx, cursor) }) {
            const flags = next_item.flags;
            if ((flags & FLAG_CAPTURE) != phase) continue;
            if (unsafe { js_Event__is_immediate_propagation_stopped(event) }
                && (flags & FLAG_RESISTS_STOP_PROPAGATION) == 0)
            {
                continue;
            }
            const callback = EventTarget.kept(target, heap, next_item.slot);
            if (callback == null) continue;
            if ((flags & FLAG_ONCE) != 0) {
                unsafe { et.removeFrom(target, heap, group_idx, next_item.id); }
            }
            const is_passive = (flags & FLAG_PASSIVE) != 0;
            if (is_passive) {
                unsafe { js_Event__set_in_passive_listener(event, true); }
            }
            const ok = callListener(cx, ctx.raw, callback, flags, event);
            if (is_passive) {
                unsafe { js_Event__set_in_passive_listener(event, false); }
            }
            if (!ok) return false;
        }
        return true;
    }

    // ── bindings ──

    static fn constructor(heap: JsHeap, structure: JsStructure): Target {
        let ctx = WeakDomContext.current(heap);
        return unsafe { js_EventTarget__create(structure, heap, ctx.intoRaw()) };
    }

    static fn globalScopeFor(heap: JsHeap, receiver: JsLocal): Target {
        const realm = unsafe { js_JsHeap__realm_of_global_receiver(heap, receiver) };
        if (realm == null) return @as(Target, null);
        return unsafe { js_GlobalScope__target(realm) };
    }

    static fn globalScopeExposedAs(heap: JsHeap, receiver: JsLocal): Target {
        if (unsafe { js_JsLocal__is_undefined_or_null(receiver) }) {
            unsafe { js_JsHeap__note_global_stood_in_for_events(heap); }
        }
        return EventTarget.globalScopeFor(heap, receiver);
    }

    fn addEventListener(
        *_,
        target: Target,
        cx: JsScope,
        kind: EventType,
        listener: ListenerToAdd,
        options: OptionsToAdd,
    )! {
        if (listener.kind != .Object) {
            const given: string = if (listener.kind == .Null) "null" else "undefined";
            const heap = unsafe { js_JsScope__heap(cx) };
            const script_target = _.asSeenByScript(target, heap);
            warnOfMissingListener(cx, script_target, kind, given)?;
            return;
        }
        const heap = unsafe { js_JsScope__heap(cx) };
        _.addWithOptions(target, heap, kind, listener.callback, options)?;
    }

    fn addWithOptions(
        *_,
        target: Target,
        heap: JsHeap,
        kind: EventType,
        callback: Callback,
        options: OptionsToAdd,
    )! {
        let flags: u8 = 0;
        if (options.capture) flags |= FLAG_CAPTURE;
        if (options.once) flags |= FLAG_ONCE;
        if (options.passive) flags |= FLAG_PASSIVE;
        if (options.resist_stop_propagation) flags |= FLAG_RESISTS_STOP_PROPAGATION;
        _.add(target, heap, kind, callback, flags, options.signal)?;
    }

    fn removeEventListener(
        *_,
        target: Target,
        heap: JsHeap,
        kind: EventType,
        callback: Callback,
        options: OptionsToRemove,
    ) {
        if (callback == null || !_.has_listeners_data) return;
        const flags: u8 = if (options.capture) FLAG_CAPTURE else 0;
        const atom = unsafe { js_EventType__atom(kind) };
        if (group_idx := _.listeners_data.position(atom)) {
            if (ptr := _.listeners_data.groups_ptr) {
                if (id := unsafe { ptr[group_idx].find(callback, flags) }) {
                    _.removeFrom(target, heap, group_idx, id);
                }
            }
        }
    }

    fn dispatchEvent(*_, target: Target, cx: JsScope, event: JsWrapper): bool! {
        if (unsafe { js_Event__is_being_dispatched(event) }) {
            alreadyBeingDispatched(cx, event);
            return error.EventRecursion;
        }
        if (_.getContext() == null) {
            return false;
        }
        unsafe { js_Event__set_untrusted(event); }
        if (!EventTarget.dispatch(target, cx, event)) {
            return error.Stopped;
        }
        return unsafe { js_Event__get_return_value(event) };
    }

    fn hasListenersFor(cx: JsScope, kind_val: JsLocal): JsLocal! {
        const kind = unsafe { js_JsLocal__to_atom_string(kind_val, cx) };
        if (kind == null) return error.JsException;
        return unsafe { js_JsLocal__boolean(_.count(kind) > 0) };
    }

    fn fireMessageEvent(target: Target, cx: JsScope, kind_val: JsLocal, data: JsLocal)! {
        const kind = unsafe { js_JsLocal__to_atom_string(kind_val, cx) };
        if (kind == null) return error.JsException;
        const heap = unsafe { js_JsScope__heap(cx) };
        const event = unsafe { js_MessageEvent__create_of_type(heap, kind, data) };
        if (!EventTarget.dispatch(target, cx, event)) {
            return error.Stopped;
        }
    }

    static fn listenersForInspector(heap: JsHeap, value: JsLocal): JsLocal! {
        const realm = unsafe { js_JsHeap__realm_of_global_object(heap, value) };
        const target = if (realm != null)
            unsafe { js_GlobalScope__target(realm) }
        else
            unsafe { js_JsLocal__as_event_target_wrapper(value) };
        if (target == null) {
            return unsafe { js_JsLocal__undefined() };
        }
        const et = unsafe { js_EventTarget__payload(target) };
        if (!unsafe { et.has_listeners_data }
            || unsafe { et.listeners_data.groups_len == 0 }
            || unsafe { et.getContext() } == null)
        {
            return unsafe { js_JsLocal__null() };
        }
        const by_type = unsafe { js_JsHeap__create_empty_object(heap) };
        if (gptr := unsafe { et.listeners_data.groups_ptr }) {
            const glen = unsafe { et.listeners_data.groups_len };
            let i: usize = 0;
            while (i < glen) : (i += 1) {
                const active_len = unsafe { gptr[i].active_count };
                const arr = unsafe { js_JsHeap__create_empty_array(heap, active_len) };
                let out_idx: usize = 0;
                if (eptr := unsafe { gptr[i].entries_ptr }) {
                    const elen = unsafe { gptr[i].entries_len };
                    let j: usize = 0;
                    while (j < elen) : (j += 1) {
                        if (!unsafe { eptr[j].active }) continue;
                        const cb = EventTarget.kept(target, heap, unsafe { eptr[j].slot });
                        if (cb == null) continue;
                        const flags = unsafe { eptr[j].flags };
                        const desc = unsafe {
                            js_JsHeap__create_inspector_listener(
                                heap,
                                cb,
                                (flags & FLAG_CAPTURE) != 0,
                                (flags & FLAG_PASSIVE) != 0,
                                (flags & FLAG_ONCE) != 0,
                            )
                        };
                        unsafe { js_JsHeap__array_push(heap, arr, out_idx, desc); }
                        out_idx += 1;
                    }
                }
                const kind_key = unsafe { gptr[i].kind };
                if (!unsafe { js_JsHeap__object_set_wtf(heap, by_type, kind_key, arr) }) {
                    return error.JsException;
                }
            }
        }
        return by_type;
    }
}

/// https://dom.spec.whatwg.org/#concept-event-listener-inner-invoke
pub fn callListener(
    cx: JsScope,
    context: WeakDomContextHandle,
    listener: Callback,
    flags: u8,
    event: JsWrapper,
): bool {
    if (context == null || unsafe { Bun__WeakDomContext__is_js_execution_forbidden(context) }) {
        return true;
    }
    const realm_cx = unsafe { js_JsScope__in_realm_of(cx, listener) };
    if (realm_cx == null) return true;

    const heap = unsafe { js_JsScope__heap(realm_cx) };
    let func = unsafe { js_JsLocal__as_callable(listener) };
    let receiver: JsLocal = null;
    if (func != null) {
        receiver = unsafe { js_Event__current_target(event, heap) };
    } else {
        if ((flags & FLAG_ATTRIBUTE) != 0) return true;
        let prop_val: JsLocal = null;
        if (!unsafe { js_Object__get_handle_event(listener, realm_cx, &prop_val) }) {
            return unsafe { js_JsScope__report(realm_cx, prop_val) };
        }
        const method = unsafe { js_JsLocal__as_callable(prop_val) };
        if (method == null) {
            const msg = "'handleEvent' property of event listener should be callable";
            const err_val = unsafe { js_JsHeap__type_error(heap, msg.ptr, msg.len) };
            return unsafe { js_JsScope__report(realm_cx, err_val) };
        }
        func = method;
        receiver = listener;
    }

    let result: JsLocal = null;
    if (!unsafe { js_Listener__invoke_in_context(context, realm_cx, func, receiver, event, &result) }) {
        return false;
    }
    if (result == null) return true;

    const obj = unsafe { js_JsLocal__downcast_object(result) };
    if (obj != null) {
        if (!reportIfItRejects(realm_cx, obj)) {
            return false;
        }
        return true;
    }
    if ((flags & FLAG_ATTRIBUTE) != 0 && unsafe { js_JsLocal__is_false(result) }) {
        unsafe { js_Event__prevent_default(event); }
    }
    return true;
}

/// `addCatch` of Node's `lib/internal/event_target.js`.
pub fn reportIfItRejects(cx: JsScope, result: JSObject): bool {
    let then_val: JsLocal = null;
    if (!unsafe { js_Object__get_then(result, cx, &then_val) }) {
        return unsafe { js_JsScope__report(cx, then_val) };
    }
    const then_fn = unsafe { js_JsLocal__as_callable(then_val) };
    if (then_fn == null) return true;
    const global = unsafe { js_JsScope__global(cx) };
    const on_rejected = unsafe { js_Function__create_report_rejection_next_tick(global) };
    return unsafe { js_Object__call_then(then_fn, cx, result, on_rejected) };
}

pub fn reportRejectionOnNextTick(cx: JsScope, reason: JsLocal)! {
    const global = unsafe { js_JsScope__default_realm_global(cx) };
    const js_reason = unsafe { js_JsLocal__to_js(reason) };
    if (!unsafe { js_Function__call_report_rejection_next_tick(global, js_reason) }) {
        return error.JsException;
    }
}

pub fn reportRejection(cx: JsScope, reason: JsLocal): bool {
    return unsafe { js_JsScope__report(cx, reason) };
}

pub fn warnOfMissingListener(cx: JsScope, target: JSObject, kind: EventType, given: string)! {
    if (!unsafe { js_Global__warn_missing_listener(cx, target, kind, given.ptr, given.len) }) {
        return error.JsException;
    }
}

pub fn alreadyBeingDispatched(cx: JsScope, event: JsWrapper) {
    unsafe { js_Global__throw_event_recursion(cx, event); }
}

/// `getEventListeners` of `node:events`.
pub fn getEventListeners(cx: JsScope, target_val: JsLocal, kind: EventType): JSArray! {
    const heap = unsafe { js_JsScope__heap(cx) };
    const target = unsafe { js_JsLocal__as_event_target_wrapper(target_val) };
    if (target == null) {
        const msg = "ERR_INVALID_ARG_TYPE: first argument must be of type EventEmitter";
        * = unsafe { js_JsHeap__error_invalid_arg_type(heap, msg.ptr, msg.len) };
        return error.InvalidArgType;
    }
    const et = unsafe { js_EventTarget__payload(target) };
    const atom = unsafe { js_EventType__atom(kind) };
    if (!unsafe { et.has_listeners_data }) {
        return unsafe { js_JsHeap__create_empty_array(heap, 0) };
    }
    if (pos := unsafe { et.listeners_data.position(atom) }) {
        if (gptr := unsafe { et.listeners_data.groups_ptr }) {
            const count = unsafe { gptr[pos].active_count };
            const arr = unsafe { js_JsHeap__create_empty_array(heap, count) };
            let out_idx: usize = 0;
            if (eptr := unsafe { gptr[pos].entries_ptr }) {
                const elen = unsafe { gptr[pos].entries_len };
                let j: usize = 0;
                while (j < elen) : (j += 1) {
                    if (!unsafe { eptr[j].active }) continue;
                    const cb = EventTarget.kept(target, heap, unsafe { eptr[j].slot });
                    if (cb != null) {
                        unsafe { js_JsHeap__array_push(heap, arr, out_idx, cb); }
                        out_idx += 1;
                    }
                }
            }
            return arr;
        }
    }
    return unsafe { js_JsHeap__create_empty_array(heap, 0) };
}

/// `listenerCount` of `node:events`.
pub fn countEventListeners(cx: JsScope, target_val: JsLocal, kind_val: JsLocal): u32?! {
    const target = unsafe { js_JsLocal__as_event_target_wrapper(target_val) };
    if (target == null) return null;
    const kind = unsafe { js_JsLocal__to_atom_string(kind_val, cx) };
    if (kind == null) return error.JsException;
    const et = unsafe { js_EventTarget__payload(target) };
    return @intCast(unsafe { et.count(kind) });
}
