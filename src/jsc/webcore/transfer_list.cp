// Source: bun-v1.5.0 src/jsc/webcore/transfer_list.rs | Eco: bun-only

//! The ways in which script says what to transfer.

pub type JSValue = i64;
pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JSObject = *!?;
pub type JSArray = *!?;
pub type JsError = *!?;
pub type RawMarkedList = *!?;
pub const NO_ERROR: JsError = null;

pub const BUILTIN_ITERATOR: u32 = 1;
pub const BUILTIN_NEXT: u32 = 2;
pub const ERROR_CODE_INVALID_ARG_TYPE: u32 = 1;

pub type ErrorFactoryFn = *const fn (JsHeap): JsError;
pub type SeqConvertFn = *const fn (*!?, JSValue): *!?;
pub type SeqEachFn = *const fn (*!?, *!?);

pub @c {
    fn JSC__JSValue__downcastObject(value: JSValue): JSObject;
    fn JSC__JSValue__downcastArray(value: JSValue): JSArray;
    fn JSC__JSValue__isUndefined(value: JSValue): bool;
    fn JSC__JSValue__isIterable(cx: JsScope, value: JSValue, out_err: *JsError!): bool;
    fn JSC__JSValue__asCallable(value: JSValue): JSObject;
    fn JSC__JSValue__tryForEach(
        cx: JsScope,
        value: JSValue,
        ctx: *!?,
        cb: *const fn (*!?, JsScope, JSValue): JsError,
        out_err: *JsError!,
    ): bool;

    fn JSC__JSArray__isIteratedUnobservably(array: JSArray): bool;
    fn JSC__JSArray__length(array: JSArray): u32;
    fn JSC__JSArray__directElement(array: JSArray, index: u32): JSValue;

    fn JSC__JSObject__getBuiltin(cx: JsScope, obj: JSObject, builtin_id: u32, out_err: *JsError!): JSValue;
    fn JSC__JSObject__getNamed(cx: JsScope, obj: JSObject, name_ptr: [*]const u8!, name_len: usize, out_err: *JsError!): JSValue;
    fn JSC__JSObject__getNamedIfExists(
        cx: JsScope,
        obj: JSObject,
        name_ptr: [*]const u8!,
        name_len: usize,
        out_found: *bool!,
        out_err: *JsError!,
    ): JSValue;
    fn JSC__JSObject__callNoArgs(cx: JsScope, callee: JSObject, this_obj: JSObject, out_err: *JsError!): JSValue;
    fn JSC__JSObject__valueOfIteratorResult(cx: JsScope, res: JSObject, out_done: *bool!, out_err: *JsError!): JSValue;

    fn JSC__JsHeap__typeError(heap: JsHeap, msg_ptr: [*]const u8!, msg_len: usize): JsError;
    fn JSC__JsHeap__invalidArguments(heap: JsHeap, msg_ptr: [*]const u8!, msg_len: usize): JsError;
    fn JSC__JsHeap__errorWithCode(heap: JsHeap, code: u32, msg_ptr: [*]const u8!, msg_len: usize): JsError;
    fn JSC__StructuredClone__invalidTransferableError(heap: JsHeap): JsError;

    fn JSC__MarkedList__create(heap: JsHeap): RawMarkedList;
    fn JSC__MarkedList__destroy(list: RawMarkedList);
    fn JSC__MarkedList__len(list: RawMarkedList): usize;
    fn JSC__MarkedList__push(list: RawMarkedList, obj: JSObject);
    fn JSC__MarkedList__truncate(list: RawMarkedList, new_len: usize);
}

/// RAII wrapper around JSC's GC-marked object list; deterministically released in `~init()`.
pub struct MarkedObjectList {
    raw: RawMarkedList = null,

    static fn create(heap: JsHeap): MarkedObjectList {
        const ptr = unsafe { JSC__MarkedList__create(heap) };
        return MarkedObjectList{ raw: ptr };
    }

    fn len(): usize {
        if (_.raw == null) return 0;
        return unsafe { JSC__MarkedList__len(_.raw) };
    }

    fn push(*_, obj: JSObject) {
        if (_.raw != null) {
            unsafe { JSC__MarkedList__push(_.raw, obj); }
        }
    }

    fn truncate(*_, new_len: usize) {
        if (_.raw != null) {
            unsafe { JSC__MarkedList__truncate(_.raw, new_len); }
        }
    }

    fn rawHandle(): RawMarkedList {
        return _.raw;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { JSC__MarkedList__destroy(_.raw); }
            _.raw = null;
        }
    }
}

/// Returns the raw list handle if non-empty, or `null` when empty.
pub fn unlessEmpty(list: *const MarkedObjectList): *!? {
    if (list.len() > 0) return list.rawHandle();
    return null;
}

pub fn typeError(heap: JsHeap): JsError {
    const msg = "Type error";
    return unsafe { JSC__JsHeap__typeError(heap, msg.ptr, msg.len) };
}

fn invalidTransferableError(heap: JsHeap): JsError {
    return unsafe { JSC__StructuredClone__invalidTransferableError(heap) };
}

/// False, and `list` stays empty, unless it is an array of objects that can be read without running script.
fn readPlainArray(value: JSValue, list: *MarkedObjectList): bool {
    const array = unsafe { JSC__JSValue__downcastArray(value) };
    if (array == null) return false;
    if (!unsafe { JSC__JSArray__isIteratedUnobservably(array) }) return false;

    const length = unsafe { JSC__JSArray__length(array) };
    let index: u32 = 0;
    while (index < length) : (index += 1) {
        const elem = unsafe { JSC__JSArray__directElement(array, index) };
        const obj = unsafe { JSC__JSValue__downcastObject(elem) };
        if (obj == null) {
            list.truncate(0);
            return false;
        }
        list.push(obj);
    }
    return true;
}

/// Validates that `value` can be a WebIDL `sequence<T>`. Returns `null` on success or a `JsError`.
pub fn asSequence(heap: JsHeap, value: JSValue): JsError {
    const obj = unsafe { JSC__JSValue__downcastObject(value) };
    if (obj == null) {
        const msg = "Value is not a sequence";
        return unsafe { JSC__JsHeap__invalidArguments(heap, msg.ptr, msg.len) };
    }
    return NO_ERROR;
}

struct SeqLoopCtx {
    heap: JsHeap,
    user_ctx: *!?,
    convert: SeqConvertFn,
    each: SeqEachFn,
}

fn seqForEachTrampoline(raw_ctx: *!?, cx: JsScope, item: JSValue): JsError {
    * = cx;
    const ctx: *SeqLoopCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const converted = unsafe { ctx.convert(ctx.user_ctx, item) };
    if (converted == null) {
        return typeError(unsafe { ctx.heap });
    }
    unsafe { ctx.each(ctx.user_ctx, converted); }
    return NO_ERROR;
}

pub fn forEachInSequence(
    cx: JsScope,
    heap: JsHeap,
    value: JSValue,
    user_ctx: *!?,
    convert: SeqConvertFn,
    each: SeqEachFn,
): JsError {
    const seq_err = asSequence(heap, value);
    if (seq_err != null) return seq_err;

    let loop_ctx = SeqLoopCtx{
        heap: heap,
        user_ctx: user_ctx,
        convert: convert,
        each: each,
    };
    let out_err: JsError = null;
    * = unsafe {
        JSC__JSValue__tryForEach(
            cx,
            value,
            &loop_ctx,
            &seqForEachTrampoline,
            &out_err,
        )
    };
    return out_err;
}

fn downcastObjAdapter(user_ctx: *!?, item: JSValue): *!? {
    * = user_ctx;
    return unsafe { JSC__JSValue__downcastObject(item) };
}

fn pushObjAdapter(user_ctx: *!?, item: *!?) {
    const list: *MarkedObjectList! = unsafe { @ptrCast(@alignCast(user_ctx)) };
    unsafe { list.push(item); }
}

/// `sequence<object>`
pub fn readSequence(cx: JsScope, heap: JsHeap, value: JSValue, list: *MarkedObjectList): JsError {
    if (readPlainArray(value, list)) return NO_ERROR;
    return forEachInSequence(cx, heap, value, unsafe { list }, &downcastObjAdapter, &pushObjAdapter);
}

fn notIterable(heap: JsHeap, name: string): JsError {
    let buf: [128]u8 = undefined;
    const prefix = "Optional ";
    const suffix = " argument must be an iterable";
    const total = prefix.len + name.len + suffix.len;
    if (total <= buf.len) {
        let pos: usize = 0;
        let i: usize = 0;
        while (i < prefix.len) : (i += 1) {
            buf[pos] = prefix[i];
            pos += 1;
        }
        i = 0;
        while (i < name.len) : (i += 1) {
            buf[pos] = name[i];
            pos += 1;
        }
        i = 0;
        while (i < suffix.len) : (i += 1) {
            buf[pos] = suffix[i];
            pos += 1;
        }
        return unsafe { JSC__JsHeap__errorWithCode(heap, ERROR_CODE_INVALID_ARG_TYPE, &buf, pos) };
    }
    const fallback = "Optional argument must be an iterable";
    return unsafe { JSC__JsHeap__errorWithCode(heap, ERROR_CODE_INVALID_ARG_TYPE, fallback.ptr, fallback.len) };
}

/// `ReadIterable` of Node's src/node_messaging.cc.
fn readIterable(
    cx: JsScope,
    heap: JsHeap,
    value: JSValue,
    name: string,
    error_for_primitive: ErrorFactoryFn,
    list: *MarkedObjectList,
): JsError {
    if (readPlainArray(value, list)) return NO_ERROR;

    const iterable = unsafe { JSC__JSValue__downcastObject(value) };
    if (iterable == null) return notIterable(heap, name);

    let out_err: JsError = null;
    const method_val = unsafe { JSC__JSObject__getBuiltin(cx, iterable, BUILTIN_ITERATOR, &out_err) };
    if (out_err != null) return out_err;
    const method = unsafe { JSC__JSValue__asCallable(method_val) };
    if (method == null) return notIterable(heap, name);

    const iter_val = unsafe { JSC__JSObject__callNoArgs(cx, method, iterable, &out_err) };
    if (out_err != null) return out_err;
    const iterator = unsafe { JSC__JSValue__downcastObject(iter_val) };
    if (iterator == null) return notIterable(heap, name);

    const next_val = unsafe { JSC__JSObject__getBuiltin(cx, iterator, BUILTIN_NEXT, &out_err) };
    if (out_err != null) return out_err;
    const next_fn = unsafe { JSC__JSValue__asCallable(next_val) };
    if (next_fn == null) return notIterable(heap, name);

    while (true) {
        const res_val = unsafe { JSC__JSObject__callNoArgs(cx, next_fn, iterator, &out_err) };
        if (out_err != null) return out_err;
        const result = unsafe { JSC__JSValue__downcastObject(res_val) };
        if (result == null) return notIterable(heap, name);

        let done: bool = false;
        const item = unsafe { JSC__JSObject__valueOfIteratorResult(cx, result, &done, &out_err) };
        if (out_err != null) return out_err;
        if (done) return NO_ERROR;

        const obj = unsafe { JSC__JSValue__downcastObject(item) };
        if (obj == null) return unsafe { error_for_primitive(heap) };
        list.push(obj);
    }
}

fn readMember(
    cx: JsScope,
    heap: JsHeap,
    options: JSObject,
    error_for_primitive: ErrorFactoryFn,
    list: *MarkedObjectList,
): JsError {
    const key = "transfer";
    let out_err: JsError = null;
    const transfer = unsafe { JSC__JSObject__getNamed(cx, options, key.ptr, key.len, &out_err) };
    if (out_err != null) return out_err;
    if (unsafe { JSC__JSValue__isUndefined(transfer) }) return NO_ERROR;
    return readIterable(cx, heap, transfer, "options.transfer", error_for_primitive, list);
}

/// `StructuredSerializeOptions`, which is neither `undefined` nor `null`.
pub fn readOptions(cx: JsScope, heap: JsHeap, options: JSValue, list: *MarkedObjectList): JsError {
    const obj = unsafe { JSC__JSValue__downcastObject(options) };
    if (obj == null) return typeError(heap);
    return readMember(cx, heap, obj, &typeError, list);
}

/// The second argument of `port.postMessage()`.
pub fn readForPort(cx: JsScope, heap: JsHeap, value: JSValue, list: *MarkedObjectList): JsError {
    if (readPlainArray(value, list)) return NO_ERROR;
    const options = unsafe { JSC__JSValue__downcastObject(value) };
    if (options == null) return notIterable(heap, "transferList");

    let out_err: JsError = null;
    const iterable = unsafe { JSC__JSValue__isIterable(cx, value, &out_err) };
    if (out_err != null) return out_err;

    if (iterable) {
        return readIterable(cx, heap, value, "transferList", &invalidTransferableError, list);
    }
    return readMember(cx, heap, options, &invalidTransferableError, list);
}

/// The second argument of `worker.postMessage()`.
pub fn readForWorker(cx: JsScope, heap: JsHeap, value: JSValue, list: *MarkedObjectList): JsError {
    let out_err: JsError = null;
    const iterable = unsafe { JSC__JSValue__isIterable(cx, value, &out_err) };
    if (out_err != null) return out_err;
    if (iterable) return readSequence(cx, heap, value, list);

    const options = unsafe { JSC__JSValue__downcastObject(value) };
    if (options == null) return typeError(heap);

    const key = "transfer";
    let found: bool = false;
    const transfer = unsafe { JSC__JSObject__getNamedIfExists(cx, options, key.ptr, key.len, &found, &out_err) };
    if (out_err != null) return out_err;
    if (found) return readSequence(cx, heap, transfer, list);
    return NO_ERROR;
}

/// The second argument of the global `postMessage()`.
pub fn readForGlobalScope(cx: JsScope, heap: JsHeap, value: JSValue, list: *MarkedObjectList): JsError {
    let out_err: JsError = null;
    const iterable = unsafe { JSC__JSValue__isIterable(cx, value, &out_err) };
    if (out_err != null) return out_err;
    if (iterable) return readSequence(cx, heap, value, list);
    return readOptions(cx, heap, value, list);
}
