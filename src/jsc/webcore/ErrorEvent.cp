// Source: bun-v1.5.0 src/jsc/webcore/ErrorEvent.rs | Eco: bun-only

//! https://html.spec.whatwg.org/multipage/webappapis.html#errorevent

pub type JsHeap = *!?;
pub type JsLocal = *!?;
pub type JsStructure = *!?;
pub type JsWrapper = *!?;
pub type EventType = *!?;

pub struct ErrorEventInit {
    bubbles: bool = false,
    cancelable: bool = false,
    composed: bool = false,
    message: JsLocal = null,
    filename: JsLocal = null,
    lineno: u32 = 0,
    colno: u32 = 0,
    error_val: JsLocal = null,
}

pub @c {
    fn js_ErrorEvent__create_trusted(heap: JsHeap, line: u32, column: u32): JsWrapper;
    fn js_ErrorEvent__create_untrusted(
        structure: JsStructure,
        heap: JsHeap,
        bubbles: bool,
        cancelable: bool,
        composed: bool,
        line: u32,
        column: u32,
    ): JsWrapper;
    fn js_ErrorEvent__base(wrapper: JsWrapper): JsWrapper;
    fn js_ErrorEvent__set_message(wrapper: JsWrapper, heap: JsHeap, message: JsLocal);
    fn js_ErrorEvent__set_filename(wrapper: JsWrapper, heap: JsHeap, filename: JsLocal);
    fn js_ErrorEvent__set_error(wrapper: JsWrapper, heap: JsHeap, error_val: JsLocal);
    fn js_Event__fill(event: JsWrapper, heap: JsHeap, kind: EventType);
    fn js_EventName__error_to_js_string(heap: JsHeap): EventType;
    fn js_JsHeap__empty_string(heap: JsHeap): JsLocal;
    fn js_JsLocal__null(): JsLocal;
}

fn orNull(val: JsLocal): JsLocal {
    if (val != null) return val;
    return unsafe { js_JsLocal__null() };
}

pub struct ErrorEvent {
    line: u32 = 0,
    column: u32 = 0,

    /// One that native code fires.
    static fn create(
        heap: JsHeap,
        message: JsLocal,
        error_val: JsLocal,
    ): JsWrapper {
        const wrapper = unsafe { js_ErrorEvent__create_trusted(heap, 0, 0) };
        const base = unsafe { js_ErrorEvent__base(wrapper) };
        unsafe {
            js_Event__fill(base, heap, js_EventName__error_to_js_string(heap));
            js_ErrorEvent__set_message(wrapper, heap, message);
            js_ErrorEvent__set_error(wrapper, heap, error_val);
        }
        return base;
    }

    static fn constructor(
        heap: JsHeap,
        structure: JsStructure,
        kind: EventType,
        init_opts: ErrorEventInit,
    ): JsWrapper {
        const wrapper = unsafe {
            js_ErrorEvent__create_untrusted(
                structure,
                heap,
                init_opts.bubbles,
                init_opts.cancelable,
                init_opts.composed,
                init_opts.lineno,
                init_opts.colno,
            )
        };
        const base = unsafe { js_ErrorEvent__base(wrapper) };
        unsafe { js_Event__fill(base, heap, kind); }
        const empty = unsafe { js_JsHeap__empty_string(heap) };
        const msg = if (init_opts.message != null) init_opts.message else empty;
        const fname = if (init_opts.filename != null) init_opts.filename else empty;
        unsafe {
            js_ErrorEvent__set_message(wrapper, heap, msg);
            js_ErrorEvent__set_filename(wrapper, heap, fname);
            js_ErrorEvent__set_error(wrapper, heap, orNull(init_opts.error_val));
        }
        return wrapper;
    }

    fn getLineno(): u32 {
        return _.line;
    }

    fn getColno(): u32 {
        return _.column;
    }
}
