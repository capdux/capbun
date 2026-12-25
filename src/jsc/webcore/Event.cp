// Source: bun-v1.5.0 src/jsc/webcore/Event.rs | Eco: bun-only

//! https://dom.spec.whatwg.org/#interface-event

pub type JsHeap = *!?;
pub type JsLocal = *!?;
pub type JsStructure = *!?;
pub type JsWrapper = *!?;
pub type EventType = *!?;
pub type JSObject = *!?;
pub type JSArray = *!?;
pub type EventName = u32;

pub const FLAG_BUBBLES: u16 = 1 << 0;
pub const FLAG_CANCELABLE: u16 = 1 << 1;
pub const FLAG_COMPOSED: u16 = 1 << 2;
pub const FLAG_TRUSTED: u16 = 1 << 3;
pub const FLAG_CANCELED: u16 = 1 << 4;
pub const FLAG_PROPAGATION_STOPPED: u16 = 1 << 5;
pub const FLAG_IMMEDIATE_PROPAGATION_STOPPED: u16 = 1 << 6;
pub const FLAG_IN_PASSIVE_LISTENER: u16 = 1 << 7;
pub const FLAG_BEING_DISPATCHED: u16 = 1 << 8;

pub const FLAG_STOPPED: u16 = FLAG_PROPAGATION_STOPPED | FLAG_IMMEDIATE_PROPAGATION_STOPPED;
pub const AT_TARGET: u16 = 2;

pub struct EventInit {
    bubbles: bool = false,
    cancelable: bool = false,
    composed: bool = false,
}

pub @c {
    fn js_Event__create_trusted(heap: JsHeap): JsWrapper;
    fn js_Event__create_untrusted(
        structure: JsStructure,
        heap: JsHeap,
        bubbles: bool,
        cancelable: bool,
        composed: bool,
    ): JsWrapper;
    fn js_Event__set_type(wrapper: JsWrapper, heap: JsHeap, kind: EventType);
    fn js_Event__get_type(wrapper: JsWrapper, heap: JsHeap): EventType;
    fn js_Event__set_target(wrapper: JsWrapper, heap: JsHeap, target: JsLocal);
    fn js_Event__clear_target(wrapper: JsWrapper);
    fn js_Event__set_current_target(wrapper: JsWrapper, heap: JsHeap, target: JsLocal);
    fn js_Event__current_target(wrapper: JsWrapper, heap: JsHeap): JsLocal;
    fn js_Event__clear_current_target(wrapper: JsWrapper);
    fn js_Event__payload(wrapper: JsWrapper): *Event!;
    fn js_Event__create_composed_path_array(
        wrapper: JsWrapper,
        heap: JsHeap,
        has_target: bool,
        target: JsLocal,
    ): JSArray;
    fn js_EventName__to_js_string(name: EventName, heap: JsHeap): EventType;
    fn js_JsLocal__is_undefined(value: JsLocal): bool;
    fn js_JsLocal__null(): JsLocal;
}

/// DOM `Event` payload holding mutable dispatch & propagation flags.
pub struct Event {
    flags: u16 = 0,

    /// For an event that script creates.
    static fn untrusted(bubbles: bool, cancelable: bool, composed: bool): Event {
        let flags: u16 = 0;
        if (bubbles) flags |= FLAG_BUBBLES;
        if (cancelable) flags |= FLAG_CANCELABLE;
        if (composed) flags |= FLAG_COMPOSED;
        return Event{ flags: flags };
    }

    /// For an event that native code fires.
    static fn trusted(): Event {
        return Event{ flags: FLAG_TRUSTED };
    }

    /// One that native code fires.
    static fn create(heap: JsHeap, name: EventName): JsWrapper {
        const wrapper = unsafe { js_Event__create_trusted(heap) };
        const event_type = unsafe { js_EventName__to_js_string(name, heap) };
        Event.fill(wrapper, heap, event_type);
        return wrapper;
    }

    /// Follows the creation of an event of any class.
    static fn fill(wrapper: JsWrapper, heap: JsHeap, event_type: EventType) {
        unsafe { js_Event__set_type(wrapper, heap, event_type); }
    }

    fn has(any_of: u16): bool {
        return (_.flags & any_of) != 0;
    }

    fn setFlag(*_, mask: u16, value: bool) {
        if (value) {
            _.flags |= mask;
        } else {
            _.flags &= ~mask;
        }
    }

    static fn kind(wrapper: JsWrapper, heap: JsHeap): EventType {
        const t = unsafe { js_Event__get_type(wrapper, heap) };
        std.debug.assert(t != null);
        return t;
    }

    static fn currentTarget(wrapper: JsWrapper, heap: JsHeap): JsLocal {
        const target = unsafe { js_Event__current_target(wrapper, heap) };
        if (target != null) return target;
        return unsafe { js_JsLocal__null() };
    }

    fn isBeingDispatched(): bool {
        return _.has(FLAG_BEING_DISPATCHED);
    }

    fn isImmediatePropagationStopped(): bool {
        return _.has(FLAG_IMMEDIATE_PROPAGATION_STOPPED);
    }

    fn setUntrusted(*_) {
        _.setFlag(FLAG_TRUSTED, false);
    }

    fn setInPassiveListener(*_, value: bool) {
        _.setFlag(FLAG_IN_PASSIVE_LISTENER, value);
    }

    static fn beginDispatch(wrapper: JsWrapper, heap: JsHeap, target: JSObject) {
        unsafe {
            js_Event__set_target(wrapper, heap, target);
            js_Event__set_current_target(wrapper, heap, target);
            const ev = js_Event__payload(wrapper);
            ev.setFlag(FLAG_BEING_DISPATCHED, true);
        }
    }

    static fn endDispatch(wrapper: JsWrapper) {
        unsafe {
            js_Event__clear_current_target(wrapper);
            const ev = js_Event__payload(wrapper);
            ev.setFlag(FLAG_STOPPED | FLAG_BEING_DISPATCHED, false);
        }
    }

    static fn constructor(
        heap: JsHeap,
        structure: JsStructure,
        event_type: EventType,
        init_opts: EventInit,
    ): JsWrapper {
        const wrapper = unsafe {
            js_Event__create_untrusted(
                structure,
                heap,
                init_opts.bubbles,
                init_opts.cancelable,
                init_opts.composed,
            )
        };
        Event.fill(wrapper, heap, event_type);
        return wrapper;
    }

    fn getIsTrusted(): bool {
        return _.has(FLAG_TRUSTED);
    }

    fn getEventPhase(): u16 {
        if (_.isBeingDispatched()) return AT_TARGET;
        return 0;
    }

    fn getCancelBubble(): bool {
        return _.has(FLAG_STOPPED);
    }

    fn setCancelBubble(*_, cancel: bool) {
        if (cancel) {
            _.stopPropagation();
        }
    }

    fn getBubbles(): bool {
        return _.has(FLAG_BUBBLES);
    }

    fn getCancelable(): bool {
        return _.has(FLAG_CANCELABLE);
    }

    fn getDefaultPrevented(): bool {
        return _.has(FLAG_CANCELED);
    }

    fn getComposed(): bool {
        return _.has(FLAG_COMPOSED);
    }

    fn getTimeStamp(): f64 {
        return 0.0;
    }

    fn getReturnValue(): bool {
        return !_.has(FLAG_CANCELED);
    }

    fn setReturnValue(*_, value: bool) {
        if (!value) {
            _.preventDefault();
        }
    }

    fn composedPath(wrapper: JsWrapper, heap: JsHeap): JSArray {
        const dispatching = _.isBeingDispatched();
        const target = if (dispatching) Event.currentTarget(wrapper, heap) else null;
        return unsafe { js_Event__create_composed_path_array(wrapper, heap, dispatching, target) };
    }

    fn stopPropagation(*_) {
        _.setFlag(FLAG_PROPAGATION_STOPPED, true);
    }

    fn stopImmediatePropagation(*_) {
        _.setFlag(FLAG_IMMEDIATE_PROPAGATION_STOPPED, true);
    }

    fn preventDefault(*_) {
        if (_.has(FLAG_CANCELABLE) && !_.has(FLAG_IN_PASSIVE_LISTENER)) {
            _.setFlag(FLAG_CANCELED, true);
        }
    }

    fn initEvent(
        *_,
        wrapper: JsWrapper,
        heap: JsHeap,
        event_type: EventType,
        bubbles: bool,
        cancelable: bool,
    ) {
        if (_.isBeingDispatched()) return;
        _.setFlag(FLAG_STOPPED | FLAG_CANCELED | FLAG_TRUSTED, false);
        _.setFlag(FLAG_BUBBLES, bubbles);
        _.setFlag(FLAG_CANCELABLE, cancelable);
        unsafe {
            js_Event__clear_target(wrapper);
            js_Event__set_type(wrapper, heap, event_type);
        }
    }
}

/// What a member of type `any` is that defaults to `null`.
pub fn orNull(value: JsLocal): JsLocal {
    if (unsafe { js_JsLocal__is_undefined(value) }) {
        return unsafe { js_JsLocal__null() };
    }
    return value;
}
