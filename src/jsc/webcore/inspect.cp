// Source: bun-v1.5.0 src/jsc/webcore/inspect.rs | Eco: bun-only

//! For the methods that `util.inspect` calls.

pub type JsScope = *!?;
pub type JsHeap = *!?;
pub type JsGlobal = *!?;
pub type JsLocal = *!?;
pub type JsObject = *!?;
pub type JsString = *!?;
pub type WTFStringHandle = *!?;

pub err InspectError {
    JsException,
    OutOfMemory,
}

pub enum Inherited: u8 {
    Own = 0,
    Include = 1,
}

pub struct DepthOutcome {
    ok: bool = true,
    has_depth: bool = false,
    value: f64 = 0.0,
}

pub type DepthCallback = *const fn (JsScope, JsObject): DepthOutcome;

pub @c {
    fn js_JsScope__heap(cx: JsScope): JsHeap;
    fn js_JsScope__global(cx: JsScope): JsGlobal;
    fn js_JsScope__util_inspect_function(cx: JsScope, out_fn: *JsLocal!): bool;

    fn js_JsHeap__create_empty_object(heap: JsHeap): JsObject;
    fn js_JsHeap__adopt_string(heap: JsHeap, str_handle: WTFStringHandle): JsString;

    fn js_JsLocal__undefined(): JsLocal;
    fn js_JsLocal__null(): JsLocal;
    fn js_JsLocal__number(val: f64): JsLocal;
    fn js_JsLocal__is_undefined_or_null(val: JsLocal): bool;
    fn js_JsLocal__as_callable(val: JsLocal): JsLocal;
    fn js_JsLocal__as_string(val: JsLocal): JsString;
    fn js_JsLocal__downcast_object(val: JsLocal): JsObject;
    fn js_JsLocal__to_number(val: JsLocal, global: JsGlobal, out_num: *f64!): bool;
    fn js_JsLocal__to_wtf_string(val: JsLocal, cx: JsScope, out_str: *WTFStringHandle!): bool;
    fn js_JsLocal__call(
        callee: JsLocal,
        cx: JsScope,
        this_arg: JsLocal,
        args: *const JsLocal!,
        argc: usize,
        out_val: *JsLocal!,
    ): bool;

    fn js_JSString__is_empty(s: JsString): bool;
    fn js_JSObject__own_constructor(obj: JsObject, cx: JsScope, out_val: *JsLocal!): bool;
    fn js_JSObject__prototype(obj: JsObject, cx: JsScope, out_proto: *JsObject!): bool;
    fn js_JSObject__get_builtin_name(obj: JsObject, cx: JsScope, out_val: *JsLocal!): bool;
    fn js_JSObject__get_named(
        obj: JsObject,
        cx: JsScope,
        name_ptr: *const u8!,
        name_len: usize,
        out_val: *JsLocal!,
    ): bool;
    fn js_JSObject__copy_enumerable_properties(
        obj: JsObject,
        cx: JsScope,
        inherited: u8,
        out_copy: *JsObject!,
    ): bool;
    fn js_JSObject__put_bytes(
        obj: JsObject,
        global: JsGlobal,
        key_ptr: *const u8!,
        key_len: usize,
        val: JsLocal,
    );

    fn Bun__WTFString__from_latin1(ptr: *const u8!, len: usize, out_str: *WTFStringHandle!): bool;
    fn Bun__WTFString__concat3_latin1_sep(
        first: WTFStringHandle,
        sep_ptr: *const u8!,
        sep_len: usize,
        second: WTFStringHandle,
        out_str: *WTFStringHandle!,
    ): bool;
    fn Bun__WTFString__deref(str_handle: WTFStringHandle);
}

/// Owned `WTFString` handle deterministically released in `~init()`.
pub struct WTFString {
    raw: WTFStringHandle = null,

    static fn fromLatin1(bytes: string): WTFString!InspectError {
        let out_raw: WTFStringHandle = null;
        const ok = unsafe { Bun__WTFString__from_latin1(bytes.ptr, bytes.len, &out_raw) };
        if (!ok) return error.OutOfMemory;
        return WTFString{ raw: out_raw };
    }

    static fn concatWithSep(
        first: WTFStringHandle,
        sep: string,
        second: WTFStringHandle,
    ): WTFString!InspectError {
        let out_raw: WTFStringHandle = null;
        const ok = unsafe {
            Bun__WTFString__concat3_latin1_sep(first, sep.ptr, sep.len, second, &out_raw)
        };
        if (!ok) return error.OutOfMemory;
        return WTFString{ raw: out_raw };
    }

    fn intoRaw(*_): WTFStringHandle {
        const ptr = _.raw;
        _.raw = null;
        return ptr;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__WTFString__deref(_.raw); }
            _.raw = null;
        }
    }
}

/// As `getConstructorName` of Node's lib/internal/util/inspect.js.
pub fn constructorName(
    cx: JsScope,
    object: JsObject,
    fallback: string,
): WTFString!InspectError {
    let next: JsObject = object;
    while (next != null) {
        let ctor: JsLocal = null;
        if (!unsafe { js_JSObject__own_constructor(next, cx, &ctor) }) {
            return error.JsException;
        }
        if (ctor != null) {
            const callable = unsafe { js_JsLocal__as_callable(ctor) };
            if (callable != null) {
                let name_val: JsLocal = null;
                if (!unsafe { js_JSObject__get_builtin_name(callable, cx, &name_val) }) {
                    return error.JsException;
                }
                const name_str = unsafe { js_JsLocal__as_string(name_val) };
                if (name_str != null && !unsafe { js_JSString__is_empty(name_str) }) {
                    let wtf_raw: WTFStringHandle = null;
                    if (!unsafe { js_JsLocal__to_wtf_string(name_str, cx, &wtf_raw) }) {
                        return error.JsException;
                    }
                    return WTFString{ raw: wtf_raw };
                }
            }
        }
        let proto: JsObject = null;
        if (!unsafe { js_JSObject__prototype(next, cx, &proto) }) {
            return error.JsException;
        }
        next = proto;
    }
    return WTFString.fromLatin1(fallback)?;
}

/// `{ ...options, depth }`, with what `options` inherits. `depth_cb` is called between the two.
pub fn optionsWithDepth(
    cx: JsScope,
    options: JsLocal,
    depth_cb: DepthCallback,
): JsLocal!InspectError {
    const opts_obj = unsafe { js_JsLocal__downcast_object(options) };
    let copy: JsObject = null;
    let has_depth: bool = false;
    let depth_num: f64 = 0.0;

    if (opts_obj == null) {
        const heap = unsafe { js_JsScope__heap(cx) };
        copy = unsafe { js_JsHeap__create_empty_object(heap) };
    } else {
        if (!unsafe {
            js_JSObject__copy_enumerable_properties(opts_obj, cx, @intFromEnum(Inherited.Include), &copy)
        }) {
            return error.JsException;
        }
        const outcome = unsafe { depth_cb(cx, opts_obj) };
        if (!outcome.ok) return error.JsException;
        has_depth = outcome.has_depth;
        depth_num = outcome.value;
    }

    const depth_val = if (has_depth) unsafe { js_JsLocal__number(depth_num) } else unsafe { js_JsLocal__null() };
    const global = unsafe { js_JsScope__global(cx) };
    const key = "depth";
    unsafe { js_JSObject__put_bytes(copy, global, key.ptr, key.len, depth_val); }
    return copy;
}

fn decrementDepth(cx: JsScope, options: JsObject): DepthOutcome {
    const key = "depth";
    let depth_val: JsLocal = null;
    if (!unsafe { js_JSObject__get_named(options, cx, key.ptr, key.len, &depth_val) }) {
        return DepthOutcome{ ok: false };
    }
    if (unsafe { js_JsLocal__is_undefined_or_null(depth_val) }) {
        return DepthOutcome{ ok: true, has_depth: false };
    }
    const global = unsafe { js_JsScope__global(cx) };
    let num: f64 = 0.0;
    if (!unsafe { js_JsLocal__to_number(depth_val, global, &num) }) {
        return DepthOutcome{ ok: false };
    }
    return DepthOutcome{ ok: true, has_depth: true, value: num - 1.0 };
}

/// As `customInspect` of Node's lib/internal/webstreams/util.js, once `depth` has been looked at.
pub fn namedData(
    cx: JsScope,
    name: WTFStringHandle,
    data: JsLocal,
    options: JsLocal,
): JsString!InspectError {
    const next_options = optionsWithDepth(cx, options, &decrementDepth)?;
    let inspect_fn: JsLocal = null;
    if (!unsafe { js_JsScope__util_inspect_function(cx, &inspect_fn) }) {
        return error.JsException;
    }
    let args: [2]JsLocal = [ data, next_options ];
    let inspected_val: JsLocal = null;
    if (!unsafe {
        js_JsLocal__call(inspect_fn, cx, js_JsLocal__undefined(), &args[0], 2, &inspected_val)
    }) {
        return error.JsException;
    }
    let inspected_raw: WTFStringHandle = null;
    if (!unsafe { js_JsLocal__to_wtf_string(inspected_val, cx, &inspected_raw) }) {
        return error.JsException;
    }
    const inspected = WTFString{ raw: inspected_raw };
    let text = WTFString.concatWithSep(name, " ", inspected.raw)?;
    const heap = unsafe { js_JsScope__heap(cx) };
    return unsafe { js_JsHeap__adopt_string(heap, text.intoRaw()) };
}
