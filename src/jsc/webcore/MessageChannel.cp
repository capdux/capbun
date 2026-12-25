// Source: bun-v1.5.0 src/jsc/webcore/MessageChannel.rs | Eco: bun-only

//! https://html.spec.whatwg.org/multipage/web-messaging.html#message-channels

pub type JsHeap = *!?;
pub type JsStructure = *!?;
pub type JsWrapper = *!?;
pub type WeakDomContext = *!?;
pub type PipeEnd = *!?;
pub type MessagePortHandle = *!?;

/// Pair of entangled pipe endpoints returned by `End::pair()`.
pub struct PipePair {
    first: PipeEnd,
    second: PipeEnd,
}

/// Bindgen hooks connecting `MessageChannel` to JSC wrapper/pipe creation.
pub struct MessageChannelHooks {
    create_wrapper: *const fn (JsStructure, JsHeap): JsWrapper,
    current_context: *const fn (JsHeap): WeakDomContext,
    create_pipe_pair: *const fn (): PipePair,
    create_port: *const fn (JsHeap, WeakDomContext, PipeEnd): MessagePortHandle,
    set_port1: *const fn (JsWrapper, JsHeap, MessagePortHandle),
    set_port2: *const fn (JsWrapper, JsHeap, MessagePortHandle),
}

pub struct MessageChannel {
    /// Constructs a `MessageChannel` with two entangled `MessagePort` instances (`port1` & `port2`).
    static fn constructor(
        heap: JsHeap,
        structure: JsStructure,
        hooks: MessageChannelHooks,
    ): JsWrapper {
        const this = unsafe { hooks.create_wrapper(structure, heap) };
        const ctx = unsafe { hooks.current_context(heap) };
        const pair = unsafe { hooks.create_pipe_pair() };
        const p1 = unsafe { hooks.create_port(heap, ctx, pair.first) };
        const p2 = unsafe { hooks.create_port(heap, ctx, pair.second) };
        unsafe {
            hooks.set_port1(this, heap, p1);
            hooks.set_port2(this, heap, p2);
        }
        return this;
    }
}
