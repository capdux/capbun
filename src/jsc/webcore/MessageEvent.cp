// Source: bun-v1.5.0 src/jsc/webcore/MessageEvent.rs | Eco: bun-only

//! https://html.spec.whatwg.org/multipage/comms.html#the-messageevent-interface

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsLocal = i64;
pub type JsString = *!?;
pub type JsObject = *!?;
pub type JsArray = *!?;
pub type JsStructure = *!?;
pub type JsNewTarget = *!?;
pub type JsWrapper = *!?;
pub type JsEvent = *!?;
pub type JsPort = *!?;
pub type EventType = *!?;
pub type JsError = *!?;
pub type RawMarkedList = *!?;

pub type OpaquePtr = *!?;
pub type BoolPtr = *bool!;

pub type PortAtFn = *const fn (OpaquePtr, usize, BoolPtr): JsLocal;
pub type IterItemFn = *const fn (OpaquePtr, JsScope, JsLocal): JsError;
pub type SeqFilterFn = *const fn (OpaquePtr, JsLocal, BoolPtr): JsLocal;
pub type SeqPushFn = *const fn (OpaquePtr, JsLocal);

pub const NULL_WRAPPER: JsWrapper = null;
pub const NULL_ARRAY: JsArray = null;
pub const NULL_PORT: JsPort = null;
pub const NULL_ERR: JsError = null;

pub enum EventName: u8 {
    message = 0,
    message_error = 1,
}

pub struct MessageEventInit {
    bubbles: bool = false,
    cancelable: bool = false,
    composed: bool = false,
    data: JsLocal = 0,
    origin: JsString = null,
    last_event_id: JsString = null,
}

pub @c {
    fn js_MessageEvent__create_trusted(heap: JsHeap): JsWrapper;
    fn js_MessageEvent__create_with_structure(
        structure: JsStructure,
        heap: JsHeap,
        bubbles: bool,
        cancelable: bool,
        composed: bool,
    ): JsWrapper;
    fn js_MessageEvent__base(wrapper: JsWrapper): JsEvent;
    fn js_MessageEvent__realm(wrapper: JsWrapper, heap: JsHeap): JsHeap;
    fn js_MessageEvent__set_data(wrapper: JsWrapper, heap: JsHeap, data: JsLocal);
    fn js_MessageEvent__set_origin(wrapper: JsWrapper, heap: JsHeap, origin: JsString);
    fn js_MessageEvent__set_last_event_id(wrapper: JsWrapper, heap: JsHeap, id: JsString);
    fn js_MessageEvent__set_source(wrapper: JsWrapper, heap: JsHeap, source: JsPort);
    fn js_MessageEvent__clear_source(wrapper: JsWrapper);
    fn js_MessageEvent__ports(wrapper: JsWrapper, heap: JsHeap): JsArray;
    fn js_MessageEvent__set_ports(wrapper: JsWrapper, heap: JsHeap, ports: JsArray);
    fn js_MessageEvent__clear_ports(wrapper: JsWrapper);

    fn js_Event__fill(event: JsEvent, heap: JsHeap, kind: EventType);
    fn js_Event__is_being_dispatched(event: JsEvent): bool;
    fn js_Event__init_event(
        event: JsEvent,
        heap: JsHeap,
        kind: EventType,
        bubbles: bool,
        cancelable: bool,
    );
    fn js_EventName__to_js_string(heap: JsHeap, name: u8): EventType;

    fn js_JsNewTarget__structure(new_target: JsNewTarget, cx: JsScope, out_err: *JsError!): JsStructure;
    fn js_JsScope__heap(cx: JsScope): JsHeap;
    fn js_JsHeap__empty_string(heap: JsHeap): JsString;
    fn js_JsHeap__create_frozen_port_array(
        realm: JsHeap,
        ctx: *!?,
        port_at: PortAtFn,
        out_err: *JsError!,
    ): JsArray;
    fn js_JsHeap__type_error(heap: JsHeap, msg_ptr: [*]const u8!, msg_len: usize): JsError;

    fn js_JsLocal__null(): JsLocal;
    fn js_JsLocal__is_undefined(value: JsLocal): bool;
    fn js_JsLocal__is_undefined_or_null(value: JsLocal): bool;
    fn js_JsLocal__downcast_object(value: JsLocal): JsObject;
    fn js_JsLocal__as_message_port(value: JsLocal): JsPort;

    fn js_JSObject__get_named(
        cx: JsScope,
        obj: JsObject,
        name_ptr: [*]const u8!,
        name_len: usize,
        out_err: *JsError!,
    ): JsLocal;
    fn js_JSObject__get_iterator(cx: JsScope, obj: JsObject, out_err: *JsError!): JsObject;
    fn js_JSObject__try_for_each_with(
        cx: JsScope,
        iterable: JsObject,
        method: JsObject,
        ctx: *!?,
        cb: IterItemFn,
        out_err: *JsError!,
    ): bool;

    fn js_TransferList__for_each_in_sequence(
        cx: JsScope,
        seq: JsLocal,
        ctx: *!?,
        filter_cb: SeqFilterFn,
        each_cb: SeqPushFn,
        out_err: *JsError!,
    ): bool;

    fn js_MessageEvent__not_a_port_error(
        cx: JsScope,
        member_ptr: [*]const u8!,
        member_len: usize,
        port_index: usize,
        has_index: bool,
        value: JsLocal,
    ): JsError;
    fn js_MessageEvent__ports_not_iterable_error(cx: JsScope, value: JsLocal): JsError;

    fn js_MarkedList__create(heap: JsHeap): RawMarkedList;
    fn js_MarkedList__destroy(list: RawMarkedList);
    fn js_MarkedList__len(list: RawMarkedList): usize;
    fn js_MarkedList__push(list: RawMarkedList, value: JsLocal);
    fn js_MarkedList__get(list: RawMarkedList, index: usize, out_found: *bool!): JsLocal;
}

/// RAII wrapper around JSC's GC-marked `JsLocal` list for `MessageEvent` ports.
pub struct MarkedPortList {
    raw: RawMarkedList = null,

    static fn create(heap: JsHeap): MarkedPortList {
        return MarkedPortList{ raw: unsafe { js_MarkedList__create(heap) } };
    }

    fn len(): usize {
        if (_.raw == null) return 0;
        return unsafe { js_MarkedList__len(_.raw) };
    }

    fn push(*_, value: JsLocal) {
        if (_.raw != null) {
            unsafe { js_MarkedList__push(_.raw, value); }
        }
    }

    fn get(index: usize, out_found: *bool!): JsLocal {
        if (_.raw == null) {
            unsafe { out_found.* = false; }
            return 0;
        }
        return unsafe { js_MarkedList__get(_.raw, index, out_found) };
    }

    fn rawHandle(): RawMarkedList {
        return _.raw;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { js_MarkedList__destroy(_.raw); }
            _.raw = null;
        }
    }
}

fn orNull(value: JsLocal): JsLocal {
    if (unsafe { js_JsLocal__is_undefined(value) }) {
        return unsafe { js_JsLocal__null() };
    }
    return value;
}

fn isPort(value: JsLocal): bool {
    return unsafe { js_JsLocal__as_message_port(value) } != null;
}

fn emptyPortAt(_ctx: *!?, _index: usize, out_found: *bool!): JsLocal {
    unsafe { out_found.* = false; }
    return 0;
}

fn markedListPortAt(ctx: *!?, index: usize, out_found: *bool!): JsLocal {
    if (ctx == null) {
        unsafe { out_found.* = false; }
        return 0;
    }
    return unsafe { js_MarkedList__get(ctx, index, out_found) };
}

fn readPortsCallback(ctx: *!?, cx: JsScope, item: JsLocal): JsError {
    if (!isPort(item)) {
        const idx = unsafe { js_MarkedList__len(ctx) };
        const member = "ports";
        return unsafe {
            js_MessageEvent__not_a_port_error(cx, member.ptr, member.len, idx, true, item)
        };
    }
    unsafe { js_MarkedList__push(ctx, item); }
    return NULL_ERR;
}

fn initPortFilter(_ctx: *!?, item: JsLocal, out_keep: *bool!): JsLocal {
    const keep = isPort(item);
    unsafe { out_keep.* = keep; }
    return item;
}

fn initPortPush(ctx: *!?, item: JsLocal) {
    unsafe { js_MarkedList__push(ctx, item); }
}

fn readPorts(
    cx: JsScope,
    options: JsObject,
    ports: *MarkedPortList,
    out_err: *JsError!,
): bool {
    const key = "ports";
    let err_out: JsError = null;
    const value = unsafe { js_JSObject__get_named(cx, options, key.ptr, key.len, &err_out) };
    if (err_out != null) {
        unsafe { out_err.* = err_out; }
        return false;
    }
    if (unsafe { js_JsLocal__is_undefined(value) }) {
        return true;
    }
    const iterable = unsafe { js_JsLocal__downcast_object(value) };
    if (iterable != null) {
        const method = unsafe { js_JSObject__get_iterator(cx, iterable, &err_out) };
        if (err_out != null) {
            unsafe { out_err.* = err_out; }
            return false;
        }
        if (method != null) {
            const ok = unsafe {
                js_JSObject__try_for_each_with(
                    cx,
                    iterable,
                    method,
                    ports.rawHandle(),
                    &readPortsCallback,
                    &err_out,
                )
            };
            if (!ok || err_out != null) {
                unsafe { out_err.* = err_out; }
                return false;
            }
            return true;
        }
    }
    unsafe { out_err.* = js_MessageEvent__ports_not_iterable_error(cx, value); }
    return false;
}

fn readSource(
    cx: JsScope,
    options: JsObject,
    out_err: *JsError!,
): JsPort {
    const key = "source";
    let err_out: JsError = null;
    const source = unsafe { js_JSObject__get_named(cx, options, key.ptr, key.len, &err_out) };
    if (err_out != null) {
        unsafe { out_err.* = err_out; }
        return NULL_PORT;
    }
    if (unsafe { js_JsLocal__is_undefined_or_null(source) } || isPort(source)) {
        return unsafe { js_JsLocal__as_message_port(source) };
    }
    unsafe {
        out_err.* = js_MessageEvent__not_a_port_error(cx, key.ptr, key.len, 0, false, source);
    }
    return NULL_PORT;
}

pub struct MessageEvent {
    /// One that native code fires.
    static fn create(heap: JsHeap, name: EventName, data: JsLocal): JsWrapper {
        const kind = unsafe { js_EventName__to_js_string(heap, @intFromEnum(name)) };
        return MessageEvent.createOfType(heap, kind, data);
    }

    static fn createOfType(heap: JsHeap, kind: EventType, data: JsLocal): JsWrapper {
        const wrapper = unsafe { js_MessageEvent__create_trusted(heap) };
        const base = unsafe { js_MessageEvent__base(wrapper) };
        unsafe {
            js_Event__fill(base, heap, kind);
            js_MessageEvent__set_data(wrapper, heap, data);
        }
        return wrapper;
    }

    static fn setOrigin(wrapper: JsWrapper, heap: JsHeap, origin: JsString) {
        unsafe { js_MessageEvent__set_origin(wrapper, heap, origin); }
    }

    static fn describe(
        wrapper: JsWrapper,
        heap: JsHeap,
        data: JsLocal,
        origin: JsString,
        last_event_id: JsString,
        source: JsPort,
    ) {
        const empty = unsafe { js_JsHeap__empty_string(heap) };
        const effective_origin = if (origin != null) origin else empty;
        const effective_id = if (last_event_id != null) last_event_id else empty;
        unsafe {
            js_MessageEvent__set_data(wrapper, heap, orNull(data));
            js_MessageEvent__set_origin(wrapper, heap, effective_origin);
            js_MessageEvent__set_last_event_id(wrapper, heap, effective_id);
        }
        if (source != null) {
            unsafe { js_MessageEvent__set_source(wrapper, heap, source); }
        } else {
            unsafe { js_MessageEvent__clear_source(wrapper); }
        }
    }

    /// Up to the first index that has none.
    static fn listPorts(
        realm: JsHeap,
        ctx: *!?,
        port_at: PortAtFn,
        out_err: *JsError!,
    ): JsArray {
        return unsafe { js_JsHeap__create_frozen_port_array(realm, ctx, port_at, out_err) };
    }

    static fn setPorts(wrapper: JsWrapper, heap: JsHeap, ports: JsArray) {
        unsafe { js_MessageEvent__set_ports(wrapper, heap, ports); }
    }

    /// An empty array is made when it is asked for.
    static fn setListedPorts(
        wrapper: JsWrapper,
        heap: JsHeap,
        ports: *const MarkedPortList,
        out_err: *JsError!,
    ): bool {
        unsafe { js_MessageEvent__clear_ports(wrapper); }
        if (ports.len() > 0) {
            const realm = unsafe { js_MessageEvent__realm(wrapper, heap) };
            let err_out: JsError = null;
            const arr = MessageEvent.listPorts(realm, ports.rawHandle(), &markedListPortAt, &err_out);
            if (err_out != null) {
                unsafe { out_err.* = err_out; }
                return false;
            }
            unsafe { js_MessageEvent__set_ports(wrapper, heap, arr); }
        }
        return true;
    }

    static fn constructor(
        cx: JsScope,
        new_target: JsNewTarget,
        kind: EventType,
        init_dict: MessageEventInit,
        options: JsLocal,
        out_err: *JsError!,
    ): JsWrapper {
        const heap = unsafe { js_JsScope__heap(cx) };
        let ports = MarkedPortList.create(heap);
        let source: JsPort = null;
        const opt_obj = unsafe { js_JsLocal__downcast_object(options) };
        if (opt_obj != null) {
            if (!readPorts(cx, opt_obj, *ports, out_err)) {
                return NULL_WRAPPER;
            }
            let src_err: JsError = null;
            source = readSource(cx, opt_obj, &src_err);
            if (src_err != null) {
                unsafe { out_err.* = src_err; }
                return NULL_WRAPPER;
            }
        }
        let struct_err: JsError = null;
        const structure = unsafe { js_JsNewTarget__structure(new_target, cx, &struct_err) };
        if (struct_err != null) {
            unsafe { out_err.* = struct_err; }
            return NULL_WRAPPER;
        }
        const wrapper = unsafe {
            js_MessageEvent__create_with_structure(
                structure,
                heap,
                init_dict.bubbles,
                init_dict.cancelable,
                init_dict.composed,
            )
        };
        const base = unsafe { js_MessageEvent__base(wrapper) };
        unsafe { js_Event__fill(base, heap, kind); }
        MessageEvent.describe(
            wrapper,
            heap,
            init_dict.data,
            init_dict.origin,
            init_dict.last_event_id,
            source,
        );
        if (!MessageEvent.setListedPorts(wrapper, heap, &ports, out_err)) {
            return NULL_WRAPPER;
        }
        return wrapper;
    }

    static fn getPorts(wrapper: JsWrapper, heap: JsHeap, out_err: *JsError!): JsArray {
        const existing = unsafe { js_MessageEvent__ports(wrapper, heap) };
        if (existing != null) {
            return existing;
        }
        const realm = unsafe { js_MessageEvent__realm(wrapper, heap) };
        let err_out: JsError = null;
        const ports = MessageEvent.listPorts(realm, null, &emptyPortAt, &err_out);
        if (err_out != null) {
            unsafe { out_err.* = err_out; }
            return NULL_ARRAY;
        }
        unsafe { js_MessageEvent__set_ports(wrapper, heap, ports); }
        return ports;
    }

    static fn initMessageEvent(
        wrapper: JsWrapper,
        cx: JsScope,
        kind: EventType,
        bubbles: bool,
        cancelable: bool,
        data: JsLocal,
        origin: JsString,
        last_event_id: JsString,
        source: JsLocal,
        listed_ports: JsLocal,
        out_err: *JsError!,
    ): bool {
        const heap = unsafe { js_JsScope__heap(cx) };
        if (!unsafe { js_JsLocal__is_undefined_or_null(source) } && !isPort(source)) {
            const msg = "Type error";
            unsafe { out_err.* = js_JsHeap__type_error(heap, msg.ptr, msg.len); }
            return false;
        }
        let ports = MarkedPortList.create(heap);
        if (!unsafe { js_JsLocal__is_undefined(listed_ports) }) {
            let seq_err: JsError = null;
            const ok = unsafe {
                js_TransferList__for_each_in_sequence(
                    cx,
                    listed_ports,
                    ports.rawHandle(),
                    &initPortFilter,
                    &initPortPush,
                    &seq_err,
                )
            };
            if (!ok || seq_err != null) {
                unsafe { out_err.* = seq_err; }
                return false;
            }
        }
        const base = unsafe { js_MessageEvent__base(wrapper) };
        if (unsafe { js_Event__is_being_dispatched(base) }) {
            return true;
        }
        unsafe { js_Event__init_event(base, heap, kind, bubbles, cancelable); }
        const port_source = unsafe { js_JsLocal__as_message_port(source) };
        MessageEvent.describe(wrapper, heap, data, origin, last_event_id, port_source);
        return MessageEvent.setListedPorts(wrapper, heap, &ports, out_err);
    }
}
