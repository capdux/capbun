// Source: bun-v1.5.0 src/jsc/webcore/CloseEvent.rs | Eco: bun-only

//! https://websockets.spec.whatwg.org/#the-closeevent-interface

pub type JsHeap = *!?;
pub type JsLocal = *!?;
pub type JsStructure = *!?;
pub type JsWrapper = *!?;
pub type EventType = *!?;

pub struct CloseEventInit {
    bubbles: bool = false,
    cancelable: bool = false,
    composed: bool = false,
    was_clean: bool = false,
    code: u16 = 0,
    reason: JsLocal = null,
}

pub @c {
    fn js_CloseEvent__create_trusted(heap: JsHeap, was_clean: bool, code: u16): JsWrapper;
    fn js_CloseEvent__create_untrusted(
        structure: JsStructure,
        heap: JsHeap,
        bubbles: bool,
        cancelable: bool,
        composed: bool,
        was_clean: bool,
        code: u16,
    ): JsWrapper;
    fn js_CloseEvent__base(wrapper: JsWrapper): JsWrapper;
    fn js_CloseEvent__set_reason(wrapper: JsWrapper, heap: JsHeap, reason: JsLocal);
    fn js_Event__fill(event: JsWrapper, heap: JsHeap, kind: EventType);
    fn js_EventName__close_to_js_string(heap: JsHeap): EventType;
    fn js_JsHeap__empty_string(heap: JsHeap): JsLocal;
}

pub struct CloseEvent {
    was_clean: bool = false,
    code: u16 = 0,

    /// One that native code fires.
    static fn create(
        heap: JsHeap,
        was_clean: bool,
        code: u16,
        reason: JsLocal,
    ): JsWrapper {
        const wrapper = unsafe { js_CloseEvent__create_trusted(heap, was_clean, code) };
        const base = unsafe { js_CloseEvent__base(wrapper) };
        unsafe {
            js_Event__fill(base, heap, js_EventName__close_to_js_string(heap));
            js_CloseEvent__set_reason(wrapper, heap, reason);
        }
        return base;
    }

    static fn constructor(
        heap: JsHeap,
        structure: JsStructure,
        kind: EventType,
        init_opts: CloseEventInit,
    ): JsWrapper {
        const wrapper = unsafe {
            js_CloseEvent__create_untrusted(
                structure,
                heap,
                init_opts.bubbles,
                init_opts.cancelable,
                init_opts.composed,
                init_opts.was_clean,
                init_opts.code,
            )
        };
        const base = unsafe { js_CloseEvent__base(wrapper) };
        unsafe { js_Event__fill(base, heap, kind); }
        const reason = if (init_opts.reason != null) init_opts.reason else unsafe { js_JsHeap__empty_string(heap) };
        unsafe { js_CloseEvent__set_reason(wrapper, heap, reason); }
        return wrapper;
    }

    fn getWasClean(): bool {
        return _.was_clean;
    }

    fn getCode(): u16 {
        return _.code;
    }
}
