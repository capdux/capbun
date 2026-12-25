// Source: bun-v1.5.0 src/jsc/webcore/CustomEvent.rs | Eco: bun-only

//! https://dom.spec.whatwg.org/#interface-customevent

pub type JsHeap = *!?;
pub type JsLocal = *!?;
pub type JsStructure = *!?;
pub type JsWrapper = *!?;
pub type EventType = *!?;

pub struct CustomEventInit {
    bubbles: bool = false,
    cancelable: bool = false,
    composed: bool = false,
    detail: JsLocal = null,
}

pub struct CustomEventHooks {
    create_untrusted: *const fn (JsStructure, JsHeap, bool, bool, bool): JsWrapper,
    fill_event: *const fn (JsWrapper, JsHeap, EventType),
    set_detail: *const fn (JsWrapper, JsHeap, JsLocal),
    is_being_dispatched: *const fn (JsWrapper): bool,
    init_event: *const fn (JsWrapper, JsHeap, EventType, bool, bool),
    js_null: *const fn (): JsLocal,
}

fn orNull(val: JsLocal, js_null_fn: *const fn (): JsLocal): JsLocal {
    if (val != null) return val;
    return unsafe { js_null_fn() };
}

pub struct CustomEvent {
    static fn constructor(
        heap: JsHeap,
        structure: JsStructure,
        kind: EventType,
        init_opts: CustomEventInit,
        hooks: CustomEventHooks,
    ): JsWrapper {
        const this = unsafe {
            hooks.create_untrusted(structure, heap, init_opts.bubbles, init_opts.cancelable, init_opts.composed)
        };
        unsafe {
            hooks.fill_event(this, heap, kind);
            hooks.set_detail(this, heap, orNull(init_opts.detail, hooks.js_null));
        }
        return this;
    }

    static fn initCustomEvent(
        wrapper: JsWrapper,
        heap: JsHeap,
        kind: EventType,
        bubbles: bool,
        cancelable: bool,
        detail: JsLocal,
        hooks: CustomEventHooks,
    ) {
        if (unsafe { hooks.is_being_dispatched(wrapper) }) return;
        unsafe {
            hooks.init_event(wrapper, heap, kind, bubbles, cancelable);
            hooks.set_detail(wrapper, heap, orNull(detail, hooks.js_null));
        }
    }
}
