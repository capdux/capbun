// Source: bun-v1.5.0 src/jsc/webcore/worker_threads.rs | Eco: bun-only

//! What script in a worker has to reach its parent, and the native part of `node:worker_threads`.

import * as transfer_list from "./transfer_list.cp";

pub type JSValue = i64;
pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JSObject = *!?;
pub type JsError = *!?;
pub type RawMarkedList = *!?;
pub type MarkedObjectList = transfer_list.MarkedObjectList;

pub type RawWorkerRef = *!?;
pub type RawEnvelope = *!?;
pub type RawMessagePortRef = *!?;
pub type JSHostFn = *const fn (JsScope, *!?): JSValue;

pub const JS_NULL: JSValue = 2;
pub const JS_UNDEFINED: JSValue = 10;
pub const WORKER_KIND_NODE: u8 = 1;
pub const NO_ERROR: JsError = null;

pub @c {
    fn Bun__VirtualMachine__workerRef(): RawWorkerRef;
    fn Bun__Worker__threadId(worker: RawWorkerRef): u32;
    fn Bun__Worker__kind(worker: RawWorkerRef): u8;
    fn Bun__Worker__nameJs(worker: RawWorkerRef, heap: JsHeap): JSValue;
    fn Bun__Worker__sendToParent(worker: RawWorkerRef, envelope: RawEnvelope);
    fn Bun__Worker__takeData(worker: RawWorkerRef): RawEnvelope;

    fn Bun__Envelope__create(
        cx: JsScope,
        message: JSValue,
        tl: RawMarkedList,
        out_err: *JsError!,
    ): RawEnvelope;
    fn Bun__Envelope__intoValue(envelope: RawEnvelope, heap: JsHeap, out_err: *JsError!): JSValue;
    fn Bun__Envelope__destroy(envelope: RawEnvelope);

    fn JSC__JSValue__isUndefinedOrNull(value: JSValue): bool;
    fn JSC__JSValue__getDirectIndex(cx: JsScope, array: JSValue, index: u32, out_err: *JsError!): JSValue;
    fn JSC__JSValue__downcastMap(value: JSValue): JSValue;
    fn JSC__JSValue__fromNumber(val: f64): JSValue;
    fn JSC__JSValue__fromBoolean(val: bool): JSValue;

    fn JSC__JsHeap__createMap(heap: JsHeap): JSValue;
    fn JSC__JsHeap__emptyString(heap: JsHeap): JSValue;
    fn JSC__JsHeap__createArrayFromSlice(heap: JsHeap, ptr: [*]const JSValue!, len: usize, out_err: *JsError!): JSValue;
    fn JSC__JSFunction__create(cx: JsScope, name_ptr: [*]const u8!, name_len: usize, host_fn: JSHostFn, arg_count: u32): JSValue;

    fn Bun__GlobalScope__setEnvironmentData(heap: JsHeap, data: JSValue);
    fn Bun__GlobalScope__setEntryEvaluatedHook(heap: JsHeap, hook: JSObject);
    fn Bun__GlobalScope__setParentPort(heap: JsHeap, port: RawMessagePortRef);
    fn Bun__GlobalScope__setStdioPorts(heap: JsHeap, ports: JSObject);

    fn Bun__MessagePort__asWrapper(value: JSValue): RawMessagePortRef;
    fn Bun__MessagePort__receive(port: RawMessagePortRef, heap: JsHeap, out_has_msg: *bool!, out_err: *JsError!): JSValue;
    fn Bun__MessagePort__isActive(port: RawMessagePortRef): bool;
    fn Bun__BroadcastChannel__asWrapper(value: JSValue): *!?;

    fn JSC__JSObject__markAsUntransferable(heap: JsHeap, obj: JSObject);
    fn JSC__JSObject__isMarkedAsUntransferable(heap: JsHeap, obj: JSObject): bool;
    fn JSC__JSObject__markAsUncloneable(heap: JsHeap, obj: JSObject);

    fn Bun__js_MessagePort__constructor(heap: JsHeap): JSValue;
    fn Bun__js_MessageChannel__constructor(heap: JsHeap): JSValue;
    fn Bun__js_BroadcastChannel__constructor(heap: JsHeap): JSValue;
    fn Bun__js_Worker__constructor(heap: JsHeap): JSValue;

    fn Bun__WorkerThreads__receiveMessageOnPort(cx: JsScope, call_frame: *!?): JSValue;
    fn Bun__WorkerThreads__isMessagePortActive(cx: JsScope, call_frame: *!?): JSValue;
    fn Bun__WorkerThreads__markAsUntransferable(cx: JsScope, call_frame: *!?): JSValue;
    fn Bun__WorkerThreads__isMarkedAsUntransferable(cx: JsScope, call_frame: *!?): JSValue;
    fn Bun__WorkerThreads__markAsUncloneable(cx: JsScope, call_frame: *!?): JSValue;
    fn Bun__WorkerThreads__setEntryEvaluatedHook(cx: JsScope, call_frame: *!?): JSValue;
    fn Bun__WorkerThreads__setParentPort(cx: JsScope, call_frame: *!?): JSValue;
    fn Bun__WorkerThreads__setStdioPorts(cx: JsScope, call_frame: *!?): JSValue;
}

/// RAII handle for an owned message `Envelope`; deterministically destroyed in `~init()` unless moved out.
pub struct OwnedEnvelope {
    raw: RawEnvelope = null,

    fn takeRaw(*_): RawEnvelope {
        const ptr = _.raw;
        _.raw = null;
        return ptr;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__Envelope__destroy(_.raw); }
            _.raw = null;
        }
    }
}

pub struct ValueResult {
    value: JSValue = JS_UNDEFINED,
    err: JsError = null,
}

pub fn postMessage(cx: JsScope, heap: JsHeap, message: JSValue, options: JSValue): JsError {
    const worker = unsafe { Bun__VirtualMachine__workerRef() };
    if (worker == null) return NO_ERROR;

    let out_err: JsError = null;
    let envelope = OwnedEnvelope{};

    if (unsafe { JSC__JSValue__isUndefinedOrNull(options) }) {
        envelope.raw = unsafe { Bun__Envelope__create(cx, message, null, &out_err) };
    } else {
        let list = MarkedObjectList.create(heap);
        const tl_err = transfer_list.readForGlobalScope(cx, heap, options, &list);
        if (tl_err != null) return tl_err;
        const raw_list = transfer_list.unlessEmpty(&list);
        envelope.raw = unsafe { Bun__Envelope__create(cx, message, raw_list, &out_err) };
    }

    if (out_err != null) return out_err;
    unsafe { Bun__Worker__sendToParent(worker, envelope.takeRaw()); }
    return NO_ERROR;
}

fn element(cx: JsScope, array: JSValue, index: u32, out_err: *JsError!): JSValue {
    return unsafe { JSC__JSValue__getDirectIndex(cx, array, index, out_err) };
}

fn createHostFn(cx: JsScope, name: string, host_fn: JSHostFn): JSValue {
    return unsafe { JSC__JSFunction__create(cx, name.ptr, name.len, host_fn, 1) };
}

pub fn binding(cx: JsScope, heap: JsHeap): ValueResult {
    const worker = unsafe { Bun__VirtualMachine__workerRef() };
    let out_err: JsError = null;

    let worker_data: JSValue = JS_NULL;
    let env_data_raw: JSValue = JS_NULL;

    if (worker != null) {
        const raw_pair = unsafe { Bun__Worker__takeData(worker) };
        if (raw_pair != null) {
            let pair_env = OwnedEnvelope{ raw: raw_pair };
            const pair_val = unsafe { Bun__Envelope__intoValue(pair_env.takeRaw(), heap, &out_err) };
            if (out_err != null) return ValueResult{ value: JS_UNDEFINED, err: out_err };

            worker_data = element(cx, pair_val, 0, &out_err);
            if (out_err != null) return ValueResult{ value: JS_UNDEFINED, err: out_err };
            env_data_raw = element(cx, pair_val, 1, &out_err);
            if (out_err != null) return ValueResult{ value: JS_UNDEFINED, err: out_err };
        }
    }

    let environment_data = unsafe { JSC__JSValue__downcastMap(env_data_raw) };
    if (environment_data == 0) {
        environment_data = unsafe { JSC__JsHeap__createMap(heap) };
    }
    unsafe { Bun__GlobalScope__setEnvironmentData(heap, environment_data); }

    let name_val: JSValue = 0;
    if (worker != null) {
        name_val = unsafe { Bun__Worker__nameJs(worker, heap) };
    }
    if (name_val == 0) {
        name_val = unsafe { JSC__JsHeap__emptyString(heap) };
    }

    const thread_id: f64 = if (worker != null) @floatFromInt(unsafe { Bun__Worker__threadId(worker) }) else 0.0;
    const is_node_worker = worker != null && unsafe { Bun__Worker__kind(worker) } == WORKER_KIND_NODE;

    const values: [17]JSValue = [
        worker_data,
        unsafe { JSC__JSValue__fromNumber(thread_id) },
        createHostFn(cx, "receiveMessageOnPort", &Bun__WorkerThreads__receiveMessageOnPort),
        environment_data,
        name_val,
        createHostFn(cx, "isMessagePortActive", &Bun__WorkerThreads__isMessagePortActive),
        createHostFn(cx, "markAsUntransferable", &Bun__WorkerThreads__markAsUntransferable),
        createHostFn(cx, "isMarkedAsUntransferable", &Bun__WorkerThreads__isMarkedAsUntransferable),
        createHostFn(cx, "markAsUncloneable", &Bun__WorkerThreads__markAsUncloneable),
        createHostFn(cx, "setEntryEvaluatedHook", &Bun__WorkerThreads__setEntryEvaluatedHook),
        unsafe { JSC__JSValue__fromBoolean(is_node_worker) },
        createHostFn(cx, "setParentPort", &Bun__WorkerThreads__setParentPort),
        createHostFn(cx, "setStdioPorts", &Bun__WorkerThreads__setStdioPorts),
        unsafe { Bun__js_MessagePort__constructor(heap) },
        unsafe { Bun__js_MessageChannel__constructor(heap) },
        unsafe { Bun__js_BroadcastChannel__constructor(heap) },
        unsafe { Bun__js_Worker__constructor(heap) },
    ];

    const arr = unsafe { JSC__JsHeap__createArrayFromSlice(heap, &values, values.len, &out_err) };
    return ValueResult{ value: arr, err: out_err };
}

pub fn nodeWorkerConstructor(heap: JsHeap): JSValue {
    return unsafe { Bun__js_Worker__constructor(heap) };
}

pub fn receiveMessageOnPort(heap: JsHeap, has_port: bool, port_val: JSValue): ValueResult {
    if (!has_port) {
        const msg = "receiveMessageOnPort needs 1 argument";
        return ValueResult{
            value: JS_UNDEFINED,
            err: unsafe { transfer_list.JSC__JsHeap__typeError(heap, msg.ptr, msg.len) },
        };
    }

    const msg_port = unsafe { Bun__MessagePort__asWrapper(port_val) };
    if (msg_port != null) {
        let has_msg: bool = false;
        let out_err: JsError = null;
        const wrapped = unsafe { Bun__MessagePort__receive(msg_port, heap, &has_msg, &out_err) };
        if (out_err != null) return ValueResult{ value: JS_UNDEFINED, err: out_err };
        if (has_msg) return ValueResult{ value: wrapped, err: null };
        return ValueResult{ value: JS_UNDEFINED, err: null };
    }

    // TODO: support broadcast channels
    if (unsafe { Bun__BroadcastChannel__asWrapper(port_val) } != null) {
        return ValueResult{ value: JS_UNDEFINED, err: null };
    }

    const err_msg = "The \"port\" argument must be a MessagePort instance";
    return ValueResult{
        value: JS_UNDEFINED,
        err: unsafe { transfer_list.JSC__JsHeap__invalidArguments(heap, err_msg.ptr, err_msg.len) },
    };
}

pub fn isMessagePortActive(port: JSValue): bool {
    const msg_port = unsafe { Bun__MessagePort__asWrapper(port) };
    if (msg_port == null) return false;
    return unsafe { Bun__MessagePort__isActive(msg_port) };
}

pub fn markAsUntransferable(heap: JsHeap, value: JSObject) {
    if (value != null) {
        unsafe { JSC__JSObject__markAsUntransferable(heap, value); }
    }
}

pub fn isMarkedAsUntransferable(heap: JsHeap, value: JSObject): bool {
    if (value == null) return false;
    return unsafe { JSC__JSObject__isMarkedAsUntransferable(heap, value) };
}

pub fn markAsUncloneable(heap: JsHeap, value: JSObject) {
    if (value != null) {
        unsafe { JSC__JSObject__markAsUncloneable(heap, value); }
    }
}

pub fn setEntryEvaluatedHook(heap: JsHeap, hook: JSObject) {
    if (hook != null) {
        unsafe { Bun__GlobalScope__setEntryEvaluatedHook(heap, hook); }
    }
}

pub fn setParentPort(heap: JsHeap, port: JSValue) {
    const msg_port = unsafe { Bun__MessagePort__asWrapper(port) };
    if (msg_port != null) {
        unsafe { Bun__GlobalScope__setParentPort(heap, msg_port); }
    }
}

pub fn setStdioPorts(heap: JsHeap, ports: JSObject) {
    if (ports != null) {
        unsafe { Bun__GlobalScope__setStdioPorts(heap, ports); }
    }
}
