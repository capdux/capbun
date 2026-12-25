// Source: bun-v1.5.0 src/runtime/server/BunRequest.rs | Eco: bun-only

//! The `Request` of a route of `Bun.serve()`.

pub type JSGlobalObjectPtr = *!?;
pub type JsHeapPtr = *!?;
pub type JsScopePtr = *!?;
pub type JsThreadPtr = *!?;
pub type JSObjectPtr = *!?;
pub type JSValue = i64;
pub type BunRequestObjectPtr = *!?;
pub type RequestPtr = *!?;
pub type RequestContextPtr = *!?;
pub type HeadersPtr = *!?;
pub type CookieMapPtr = *!?;
pub type CookieMapObjPtr = *!?;
pub type PropertyNamesPtr = *!?;
pub type MarkedValuesPtr = *!?;
pub type IdentifierPtr = *!?;
pub type StringImplPtr = *!?;
pub type WrapperGuardPtr = *!?;

pub const JS_VALUE_UNDEFINED: JSValue = 0x0a;

pub err BunRequestError {
    JsException,
    OutOfMemory,
}

pub @c {
    fn Bun__JsHeap__fromGlobal(global: JSGlobalObjectPtr): JsHeapPtr;
    fn Bun__JsScope__heap(cx: JsScopePtr): JsHeapPtr;
    fn Bun__JsScope__global(cx: JsScopePtr): JSGlobalObjectPtr;
    fn Bun__JsScope__jsThread(cx: JsScopePtr): JsThreadPtr;

    fn Bun__GlobalScope__requestParamsPrototype(heap: JsHeapPtr): JSObjectPtr;
    fn Bun__JsHeap__createObjectWithPrototype(heap: JsHeapPtr, prototype: JSObjectPtr): JSObjectPtr;

    fn Bun__JSObject__keys(params: JSObjectPtr, cx: JsScopePtr): PropertyNamesPtr;
    fn Bun__PropertyNames__len(names: PropertyNamesPtr): usize;
    fn Bun__PropertyNames__nameAt(names: PropertyNamesPtr, index: usize): StringImplPtr;
    fn Bun__PropertyNames__identifierAt(names: PropertyNamesPtr, index: usize): IdentifierPtr;
    fn Bun__PropertyNames__drop(names: PropertyNamesPtr);

    fn Bun__MarkedValues__create(): MarkedValuesPtr;
    fn Bun__MarkedValues__tryPush(values: MarkedValuesPtr, val: JSValue): bool;
    fn Bun__MarkedValues__get(values: MarkedValuesPtr, index: usize, out_val: *JSValue!): bool;
    fn Bun__MarkedValues__drop(values: MarkedValuesPtr);

    fn Bun__JSObject__getByImpl(
        obj: JSObjectPtr,
        cx: JsScopePtr,
        name: StringImplPtr,
        out_val: *JSValue!,
    ): bool;
    fn Bun__JSObject__putByIdentifier(
        obj: JSObjectPtr,
        heap: JsHeapPtr,
        ident: IdentifierPtr,
        val: JSValue,
    ): bool;

    fn Bun__BunRequest__downcast(heap: JsHeapPtr, value: JSValue): BunRequestObjectPtr;
    fn Bun__BunRequest__params(request: BunRequestObjectPtr, heap: JsHeapPtr): JSObjectPtr;
    fn Bun__BunRequest__setParams(request: BunRequestObjectPtr, heap: JsHeapPtr, params: JSObjectPtr);
    fn Bun__BunRequest__cookies(request: BunRequestObjectPtr, heap: JsHeapPtr): CookieMapObjPtr;
    fn Bun__BunRequest__setCookies(request: BunRequestObjectPtr, heap: JsHeapPtr, cookies: CookieMapObjPtr);
    fn Bun__BunRequest__create(heap: JsHeapPtr, request: RequestPtr): BunRequestObjectPtr;
    fn Bun__BunRequest__guard(object: BunRequestObjectPtr): WrapperGuardPtr;
    fn Bun__BunRequest__toJs(object: BunRequestObjectPtr): JSValue;
    fn Bun__BunRequest__getHeaders(
        object: BunRequestObjectPtr,
        cx: JsScopePtr,
        out_headers: *HeadersPtr!,
    ): bool;

    fn Bun__JSObject__toJs(obj: JSObjectPtr): JSValue;
    fn Bun__CookieMapObj__toJs(cookies: CookieMapObjPtr): JSValue;
    fn Bun__CookieMapObj__sharePayload(cookies: CookieMapObjPtr): CookieMapPtr;
    fn Bun__CookieMapObj__duplicateIntoJs(cookies: CookieMapObjPtr, heap: JsHeapPtr): CookieMapObjPtr;
    fn Bun__CookieMap__fromHeadersIntoJs(headers: HeadersPtr, heap: JsHeapPtr): CookieMapObjPtr;
    fn Bun__CookieMap__release(cookies: CookieMapPtr);

    fn Bun__Request__retain(req: RequestPtr);
    fn Bun__Request__release(req: RequestPtr);
    fn Bun__Request__calculateEstimatedByteSize(req: RequestPtr);
    fn Bun__Request__setCookies(req: RequestPtr, cookies: CookieMapPtr);
    fn Bun__Request__throwIfBodyUnusable(req: RequestPtr, global: JSGlobalObjectPtr): bool;
    fn Bun__Request__clone(req: RequestPtr, thread: JsThreadPtr): RequestPtr;
    fn Bun__Request__syncClonedBodyStreamCaches(
        req: RequestPtr,
        src_val: JSValue,
        dst_val: JSValue,
        global: JSGlobalObjectPtr,
    );

    fn Bun__WrapperGuard__setJsRefWeak(guard: WrapperGuardPtr);
    fn Bun__WrapperGuard__checkBodyStreamRef(guard: WrapperGuardPtr, global: JSGlobalObjectPtr);
    fn Bun__WrapperGuard__drop(guard: WrapperGuardPtr);
}

/// RAII owner for a `PropertyNameArray` returned by `JSObject::keys`.
pub struct PropertyNamesGuard {
    ptr: PropertyNamesPtr = null,

    fn len(): usize {
        if (_.ptr == null) return 0;
        return unsafe { Bun__PropertyNames__len(_.ptr) };
    }

    fn nameAt(index: usize): StringImplPtr {
        return unsafe { Bun__PropertyNames__nameAt(_.ptr, index) };
    }

    fn identifierAt(index: usize): IdentifierPtr {
        return unsafe { Bun__PropertyNames__identifierAt(_.ptr, index) };
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__PropertyNames__drop(p); }
        }
    }
}

/// RAII scope guard for `MarkedValues` (GC-rooted JSValue list).
pub struct MarkedValuesGuard {
    ptr: MarkedValuesPtr = null,

    static fn create(): MarkedValuesGuard {
        return MarkedValuesGuard{ ptr: unsafe { Bun__MarkedValues__create() } };
    }

    fn tryPush(*_, val: JSValue): bool {
        if (_.ptr == null) return false;
        return unsafe { Bun__MarkedValues__tryPush(_.ptr, val) };
    }

    fn get(index: usize): JSValue? {
        if (_.ptr == null) return null;
        let out: JSValue = JS_VALUE_UNDEFINED;
        const ok = unsafe { Bun__MarkedValues__get(_.ptr, index, &out) };
        if (!ok) return null;
        return out;
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__MarkedValues__drop(p); }
        }
    }
}

/// Owned `RefPtr<Request>` handle with deterministic RAII release.
pub struct RequestRef {
    ptr: RequestPtr = null,

    static fn fromRaw(ptr: RequestPtr): RequestRef {
        return RequestRef{ ptr: ptr };
    }

    fn takeRaw(*_): RequestPtr {
        const p = _.ptr;
        _.ptr = null;
        return p;
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__Request__release(p); }
        }
    }
}

/// RAII `WrapperGuard<'a, Request>` returned when wrapping a `Request` as a `BunRequest`.
pub struct RequestWrapperGuard {
    ptr: WrapperGuardPtr = null,

    fn setJsRefWeak() {
        if (_.ptr != null) {
            unsafe { Bun__WrapperGuard__setJsRefWeak(_.ptr); }
        }
    }

    fn checkBodyStreamRef(global: JSGlobalObjectPtr) {
        if (_.ptr != null) {
            unsafe { Bun__WrapperGuard__checkBodyStreamRef(_.ptr, global); }
        }
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__WrapperGuard__drop(p); }
        }
    }
}

fn createEmptyParams(heap: JsHeapPtr): JSObjectPtr {
    const prototype = unsafe { Bun__GlobalScope__requestParamsPrototype(heap) };
    return unsafe { Bun__JsHeap__createObjectWithPrototype(heap, prototype) };
}

fn copyParams(cx: JsScopePtr, params: JSObjectPtr): JSObjectPtr!BunRequestError {
    const names_ptr = unsafe { Bun__JSObject__keys(params, cx) };
    if (names_ptr == null) return error.JsException;
    const names = PropertyNamesGuard{ ptr: names_ptr };
    let values = MarkedValuesGuard.create();
    const count = names.len();
    let i: usize = 0;
    while (i < count) : (i += 1) {
        let val: JSValue = JS_VALUE_UNDEFINED;
        const ok = unsafe { Bun__JSObject__getByImpl(params, cx, names.nameAt(i), &val) };
        if (!ok) return error.JsException;
        if (!values.tryPush(val)) return error.OutOfMemory;
    }
    const heap = unsafe { Bun__JsScope__heap(cx) };
    const prototype = unsafe { Bun__GlobalScope__requestParamsPrototype(heap) };
    const copy = unsafe { Bun__JsHeap__createObjectWithPrototype(heap, prototype) };
    let j: usize = 0;
    while (j < count) : (j += 1) {
        if (val := values.get(j)) {
            const put_ok = unsafe {
                Bun__JSObject__putByIdentifier(copy, heap, names.identifierAt(j), val)
            };
            if (!put_ok) return error.JsException;
        } else {
            break;
        }
    }
    return copy;
}

/// Extract the `params` property of a `BunRequest` JSValue if `value` is a `BunRequest`.
pub fn paramsOf(global: JSGlobalObjectPtr, value: JSValue): JSValue? {
    const heap = unsafe { Bun__JsHeap__fromGlobal(global) };
    const request = unsafe { Bun__BunRequest__downcast(heap, value) };
    if (request == null) return null;
    const params = unsafe { Bun__BunRequest__params(request, heap) };
    if (params == null) return JS_VALUE_UNDEFINED;
    return unsafe { Bun__JSObject__toJs(params) };
}

/// `Request` methods for `BunRequest` wrapping, params, cookies, and cloning.
pub struct BunRequest {
    req: RequestPtr = null,

    static fn intoBunRequest(move req: RequestRef, heap: JsHeapPtr): BunRequestObjectPtr {
        const raw = req.ptr;
        if (raw != null) {
            unsafe { Bun__Request__calculateEstimatedByteSize(raw); }
        }
        let owned = move req;
        return unsafe { Bun__BunRequest__create(heap, owned.takeRaw()) };
    }

    static fn wrapForRoute(
        move req: RequestRef,
        heap: JsHeapPtr,
        params: JSObjectPtr,
    ): RequestWrapperGuard {
        const object = BunRequest.intoBunRequest(move req, heap);
        unsafe { Bun__BunRequest__setParams(object, heap, params); }
        return RequestWrapperGuard{ ptr: unsafe { Bun__BunRequest__guard(object) } };
    }

    /// A page gets its parameters as a prop.
    static fn wrapForBake(move req: RequestRef, global: JSGlobalObjectPtr): RequestWrapperGuard {
        const heap = unsafe { Bun__JsHeap__fromGlobal(global) };
        const empty = createEmptyParams(heap);
        return BunRequest.wrapForRoute(move req, heap, empty);
    }

    fn getParams(obj: BunRequestObjectPtr, heap: JsHeapPtr): JSObjectPtr {
        const existing = unsafe { Bun__BunRequest__params(obj, heap) };
        if (existing != null) return existing;
        const params = createEmptyParams(heap);
        unsafe { Bun__BunRequest__setParams(obj, heap, params); }
        return params;
    }

    fn getCookies(obj: BunRequestObjectPtr, cx: JsScopePtr): JSValue!BunRequestError {
        const heap = unsafe { Bun__JsScope__heap(cx) };
        const existing = unsafe { Bun__BunRequest__cookies(obj, heap) };
        if (existing != null) {
            return unsafe { Bun__CookieMapObj__toJs(existing) };
        }
        let headers: HeadersPtr = null;
        const got_headers = unsafe { Bun__BunRequest__getHeaders(obj, cx, &headers) };
        if (!got_headers) return error.JsException;
        if (headers == null) return JS_VALUE_UNDEFINED;
        const cookies = unsafe { Bun__CookieMap__fromHeadersIntoJs(headers, heap) };
        if (cookies == null) return error.JsException;
        unsafe { Bun__BunRequest__setCookies(obj, heap, cookies); }
        const shared = unsafe { Bun__CookieMapObj__sharePayload(cookies) };
        if (_.req != null) {
            unsafe { Bun__Request__setCookies(_.req, shared); }
        } else if (shared != null) {
            unsafe { Bun__CookieMap__release(shared); }
        }
        return unsafe { Bun__CookieMapObj__toJs(cookies) };
    }

    fn cloneWithParams(obj: BunRequestObjectPtr, cx: JsScopePtr): JSValue!BunRequestError {
        const global = unsafe { Bun__JsScope__global(cx) };
        const heap = unsafe { Bun__JsScope__heap(cx) };
        const thread = unsafe { Bun__JsScope__jsThread(cx) };
        if (unsafe { !Bun__Request__throwIfBodyUnusable(_.req, global) }) {
            return error.JsException;
        }
        const cloned_raw = unsafe { Bun__Request__clone(_.req, thread) };
        if (cloned_raw == null) return error.JsException;
        const clone = BunRequest.intoBunRequest(RequestRef.fromRaw(cloned_raw), heap);
        const guard = RequestWrapperGuard{ ptr: unsafe { Bun__BunRequest__guard(clone) } };
        guard.setJsRefWeak();
        guard.checkBodyStreamRef(global);
        unsafe {
            Bun__Request__syncClonedBodyStreamCaches(
                _.req,
                Bun__BunRequest__toJs(obj),
                Bun__BunRequest__toJs(clone),
                global,
            );
        }
        const params = unsafe { Bun__BunRequest__params(obj, heap) };
        if (params != null) {
            const copied = copyParams(cx, params)?;
            unsafe { Bun__BunRequest__setParams(clone, heap, copied); }
        }
        const cookies = unsafe { Bun__BunRequest__cookies(obj, heap) };
        if (cookies != null) {
            const dup = unsafe { Bun__CookieMapObj__duplicateIntoJs(cookies, heap) };
            unsafe { Bun__BunRequest__setCookies(clone, heap, dup); }
        }
        return unsafe { Bun__BunRequest__toJs(clone) };
    }
}
