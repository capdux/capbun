// Source: bun-v1.5.0 src/jsc/webcore/BroadcastChannel.rs | Eco: bun-only

//! https://html.spec.whatwg.org/multipage/web-messaging.html#broadcasting-to-other-browsing-contexts

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsGlobalObject = *!?;
pub type JsLocal = i64;
pub type JsObject = *!?;
pub type JsString = *!?;
pub type JsStructure = *!?;
pub type JsEvent = *!?;
pub type EventTargetHandle = *!?;
pub type OwnerContextHandle = *!?;
pub type WeakDomContextHandle = *!?;
pub type JsRefHandle = *!?;
pub type KeepAliveHandle = *!?;
pub type WTFStringHandle = *!?;
pub type GroupHandle = *!?;
pub type MemberHandle = *!?;
pub type WeakChannelHandle = *!?;
pub type StrongChannelHandle = *!?;
pub type RawMessageHandle = *!?;
pub type MessageArcHandle = *!?;
pub type BroadcastChannelObject = *!?;
pub type StringBuilderHandle = *!?;

pub const PURPOSE_POST_MESSAGE: u8 = 1;
pub const EVENT_NAME_MESSAGE: u8 = 0;
pub const EVENT_NAME_MESSAGE_ERROR: u8 = 1;
pub const DOM_EXCEPTION_INVALID_STATE: u8 = 11;
pub const TASK_TAG_BROADCAST_MESSAGE: u32 = 1;
pub const CONTEXT_ID_NONE: u64 = 0;

pub err BroadcastError {
    Thrown,
    Stopped,
    InvalidState,
    DataClone,
    OutOfMemory,
}

pub @c {
    fn BC__Group__join(
        name: WTFStringHandle,
        weak_channel: WeakChannelHandle,
        out_id: *u64!,
    ): GroupHandle;
    fn BC__Group__leave(group: GroupHandle, id: u64);
    fn BC__Group__release(group: GroupHandle);
    fn BC__Group__broadcastMessage(
        group: GroupHandle,
        sender_id: u64,
        message: RawMessageHandle,
        has_left: bool,
    );

    fn BC__Member__upgradeOnGlobal(member: MemberHandle, global: JsGlobalObject): StrongChannelHandle;
    fn BC__Member__release(member: MemberHandle);

    fn BC__Message__createEmpty(): RawMessageHandle;
    fn BC__Message__destroy(msg: RawMessageHandle);
    fn BC__Message__write(
        msg: RawMessageHandle,
        cx: JsScope,
        value: JsLocal,
        purpose: u8,
    ): u8;
    fn BC__MessageArc__isUnique(arc: MessageArcHandle): bool;
    fn BC__MessageArc__consume(arc: MessageArcHandle, heap: JsHeap, out_val: *JsLocal!): u8;
    fn BC__MessageArc__read(arc: MessageArcHandle, heap: JsHeap, out_val: *JsLocal!): u8;
    fn BC__MessageArc__release(arc: MessageArcHandle);

    fn BC__StrongChannel__payload(ch: StrongChannelHandle): *BroadcastChannel!;
    fn BC__StrongChannel__release(ch: StrongChannelHandle);

    fn BC__OwnerContext__enterScope(ctx: OwnerContextHandle): JsScope;
    fn BC__OwnerContext__exitScope(ctx: OwnerContextHandle, cx: JsScope);
    fn BC__OwnerContext__isForModuleGraph(ctx: OwnerContextHandle): bool;
    fn BC__OwnerContext__isStopped(ctx: OwnerContextHandle): bool;
    fn BC__OwnerContext__keepEventLoopAliveUntilStopped(ctx: OwnerContextHandle);
    fn BC__OwnerContext__release(ctx: OwnerContextHandle);

    fn BC__JsRef__tryGetWrapper(ref_handle: JsRefHandle, heap: JsHeap): BroadcastChannelObject;
    fn BC__JsRef__keepObjectIf(ref_handle: JsRefHandle, keep: bool);
    fn BC__JsRef__downgrade(ref_handle: JsRefHandle);
    fn BC__JsRef__release(ref_handle: JsRefHandle);

    fn BC__KeepAlive__setActive(ka: KeepAliveHandle, active: bool);
    fn BC__KeepAlive__isActive(ka: KeepAliveHandle): bool;
    fn BC__KeepAlive__release(ka: KeepAliveHandle);

    fn BC__EventTarget__downcastChannel(target: EventTargetHandle): BroadcastChannelObject;
    fn BC__EventTarget__hasListeners(target: EventTargetHandle, heap: JsHeap, event_name: u8): bool;
    fn BC__EventTarget__fire(target: EventTargetHandle, cx: JsScope, event: JsEvent): u8;
    fn BC__EventTarget__eventHandler(
        target: EventTargetHandle,
        heap: JsHeap,
        event_name: u8,
    ): JsLocal;
    fn BC__EventTarget__setEventHandler(
        target: EventTargetHandle,
        heap: JsHeap,
        event_name: u8,
        value: JsLocal,
    ): u8;

    fn BC__Envelope__eventFor(cx: JsScope, data_err: u8, data: JsLocal, out_event: *JsEvent!): u8;

    fn BC__JsScope__heap(cx: JsScope): JsHeap;
    fn BC__JsScope__withAsyncContextFire(
        cx: JsScope,
        stores: JsLocal,
        has_stores: bool,
        target: EventTargetHandle,
        event: JsEvent,
    ): u8;
    fn BC__JsHeap__throwDomException(
        heap: JsHeap,
        code: u8,
        msg_ptr: [*]const u8!,
        msg_len: usize,
    );
    fn BC__JsHeap__throwStopped(global: JsGlobalObject);
    fn BC__JsHeap__createLatin1String(
        heap: JsHeap,
        ptr: [*]const u8!,
        len: usize,
    ): JsString;

    fn BC__js__constructor(
        heap: JsHeap,
        structure: JsStructure,
        name: JsString,
        out_obj: *BroadcastChannelObject!,
    ): u8;
    fn BC__js__payload(obj: BroadcastChannelObject): *BroadcastChannel!;
    fn BC__js__base(obj: BroadcastChannelObject): EventTargetHandle;
    fn BC__js__name(obj: BroadcastChannelObject, heap: JsHeap, out_has: *bool!): JsLocal;
    fn BC__js__asyncContext(obj: BroadcastChannelObject, heap: JsHeap, out_has: *bool!): JsLocal;
    fn BC__js__createForInspect(
        heap: JsHeap,
        name: JsLocal,
        active: bool,
        out_obj: *JsObject!,
    ): u8;

    fn BC__JsLocal__undefined(): JsLocal;
    fn BC__JsLocal__isUndefinedOrNull(val: JsLocal): bool;
    fn BC__JsLocal__number(n: f64): JsLocal;
    fn BC__JsLocal__toNumber(cx: JsScope, val: JsLocal, out_num: *f64!): u8;
    fn BC__JsLocal__toObject(heap: JsHeap, val: JsLocal, out_obj: *JsObject!): u8;
    fn BC__JsObject__copyEnumerableIncludingInherited(
        cx: JsScope,
        obj: JsObject,
        out_copy: *JsObject!,
    ): u8;
    fn BC__JsObject__setNamed(
        cx: JsScope,
        obj: JsObject,
        key_ptr: [*]const u8!,
        key_len: usize,
        val: JsLocal,
    ): u8;
    fn BC__JsScope__utilInspect(
        cx: JsScope,
        described: JsObject,
        options: JsObject,
        out_val: *JsLocal!,
    ): u8;

    fn BC__StringBuilder__create(): StringBuilderHandle;
    fn BC__StringBuilder__destroy(sb: StringBuilderHandle);
    fn BC__StringBuilder__appendLatin1(sb: StringBuilderHandle, ptr: [*]const u8!, len: usize);
    fn BC__StringBuilder__appendJsValueAsString(
        sb: StringBuilderHandle,
        cx: JsScope,
        val: JsLocal,
    ): u8;
    fn BC__StringBuilder__toJsString(
        sb: StringBuilderHandle,
        cx: JsScope,
        out_str: *JsString!,
    ): u8;
}

fn mapBroadcastErr(code: u8): BroadcastError {
    if (code == 1) return BroadcastError.Thrown;
    if (code == 2) return BroadcastError.Stopped;
    if (code == 3) return BroadcastError.InvalidState;
    if (code == 4) return BroadcastError.DataClone;
    return BroadcastError.OutOfMemory;
}

/// RAII handle for an owned structured-clone message before broadcast.
pub struct OwnedMessage {
    raw: RawMessageHandle = null,

    static fn empty(): OwnedMessage {
        return OwnedMessage{ raw: unsafe { BC__Message__createEmpty() } };
    }

    ~init() {
        if (_.raw != null) {
            unsafe { BC__Message__destroy(_.raw); }
            _.raw = null;
        }
    }
}

/// RAII handle for a shared `Arc<Message>` delivered to a channel task.
pub struct OwnedMessageArc {
    raw: MessageArcHandle = null,

    fn isUnique(): bool {
        if (_.raw == null) return false;
        return unsafe { BC__MessageArc__isUnique(_.raw) };
    }

    fn clear(*_) {
        if (_.raw != null) {
            unsafe { BC__MessageArc__release(_.raw); }
            _.raw = null;
        }
    }

    ~init() {
        _.clear();
    }
}

struct OwnedStringBuilder {
    raw: StringBuilderHandle = null,

    static fn init(): OwnedStringBuilder {
        return OwnedStringBuilder{ raw: unsafe { BC__StringBuilder__create() } };
    }

    fn appendLatin1(*_, s: string) {
        unsafe { BC__StringBuilder__appendLatin1(_.raw, s.ptr, s.len); }
    }

    fn appendJsValue(*_, cx: JsScope, val: JsLocal)! {
        const code = unsafe { BC__StringBuilder__appendJsValueAsString(_.raw, cx, val) };
        if (code != 0) return mapBroadcastErr(code);
    }

    fn toJsString(cx: JsScope): JsString! {
        let out_str: JsString = null;
        const code = unsafe { BC__StringBuilder__toJsString(_.raw, cx, &out_str) };
        if (code != 0) return mapBroadcastErr(code);
        return out_str;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { BC__StringBuilder__destroy(_.raw); }
            _.raw = null;
        }
    }
}

/// RAII group membership for an open `BroadcastChannel`.
pub struct Membership {
    group: GroupHandle = null,
    id: u64 = 0,
    left: bool = false,

    static fn join(name: WTFStringHandle, weak_channel: WeakChannelHandle): Membership {
        let id: u64 = 0;
        const group = unsafe { BC__Group__join(name, weak_channel, &id) };
        return Membership{
            group: group,
            id: id,
            left: false,
        };
    }

    fn leave(*_) {
        if (!_.left && _.group != null) {
            _.left = true;
            unsafe { BC__Group__leave(_.group, _.id); }
        }
    }

    /// A task for each peer, so that the channels of a thread get one message after the other.
    fn sendToOthers(move message: OwnedMessage, has_left: bool) {
        if (_.group == null) return;
        let msg = move message;
        const raw = msg.raw;
        msg.raw = null;
        if (raw != null) {
            unsafe { BC__Group__broadcastMessage(_.group, _.id, raw, has_left); }
        }
    }

    ~init() {
        _.leave();
        if (_.group != null) {
            unsafe { BC__Group__release(_.group); }
            _.group = null;
        }
    }
}

/// Cross-thread task delivering a broadcast message to a single channel.
pub struct BroadcastTask {
    to: MemberHandle = null,
    message: OwnedMessageArc = OwnedMessageArc{},
    tag: u32 = TASK_TAG_BROADCAST_MESSAGE,

    /// A listener is called in the context of the channel.
    fn context(): u64 {
        return CONTEXT_ID_NONE;
    }

    fn run(move _, global: JsGlobalObject)! {
        let task = move _;
        const strong = unsafe { BC__Member__upgradeOnGlobal(task.to, global) };
        if (strong == null) return;
        defer unsafe { BC__StrongChannel__release(strong); }
        const ch = unsafe { BC__StrongChannel__payload(strong) };
        const ctx = unsafe { ch.context };
        const cx = unsafe { BC__OwnerContext__enterScope(ctx) };
        if (cx == null) return;
        defer unsafe { BC__OwnerContext__exitScope(ctx, cx); }
        let msg = OwnedMessageArc{ raw: task.message.raw };
        task.message.raw = null;
        const dispatch_res = unsafe { ch.dispatchMessage(cx, move msg) };
        dispatch_res catch e => {
            if (e == BroadcastError.Stopped) {
                unsafe { BC__JsHeap__throwStopped(global); }
                return BroadcastError.Thrown;
            }
            return e;
        };
    }

    ~init() {
        _.message.clear();
        if (_.to != null) {
            unsafe { BC__Member__release(_.to); }
            _.to = null;
        }
    }
}

pub fn didChangeListeners(target: EventTargetHandle, heap: JsHeap) {
    const obj = unsafe { BC__EventTarget__downcastChannel(target) };
    if (obj == null) return;
    const ch = unsafe { BC__js__payload(obj) };
    const has_listener = unsafe { BC__EventTarget__hasListeners(target, heap, EVENT_NAME_MESSAGE) };
    const keep = has_listener && !unsafe { ch.is_closed };
    unsafe { BC__JsRef__keepObjectIf(ch.this_value, keep); }
}

pub struct BroadcastChannel {
    context: OwnerContextHandle = null,
    /// Strong while it is open and has a listener for `message`.
    this_value: JsRefHandle = null,
    membership: Membership = Membership{},
    is_closed: bool = false,
    keep_alive: KeepAliveHandle = null,

    fn dispatchMessage(cx: JsScope, move message: OwnedMessageArc)! {
        let msg = move message;
        const heap = unsafe { BC__JsScope__heap(cx) };
        const obj = unsafe { BC__JsRef__tryGetWrapper(_.this_value, heap) };
        if (obj == null) return;
        let data: JsLocal = 0;
        let data_err: u8 = 0;
        if (msg.isUnique()) {
            data_err = unsafe { BC__MessageArc__consume(msg.raw, heap, &data) };
        } else {
            data_err = unsafe { BC__MessageArc__read(msg.raw, heap, &data) };
        }
        msg.clear();
        let event: JsEvent = null;
        const ev_code = unsafe { BC__Envelope__eventFor(cx, data_err, data, &event) };
        if (ev_code != 0) return mapBroadcastErr(ev_code);
        let has_stores: bool = false;
        const stores = unsafe { BC__js__asyncContext(obj, heap, &has_stores) };
        const target = unsafe { BC__js__base(obj) };
        const fire_code = unsafe { BC__JsScope__withAsyncContextFire(cx, stores, has_stores, target, event) };
        if (fire_code != 0) return mapBroadcastErr(fire_code);
    }

    fn doClose(*_) {
        if (!_.is_closed) {
            _.is_closed = true;
            _.membership.leave();
            if (_.keep_alive != null) {
                unsafe { BC__KeepAlive__setActive(_.keep_alive, false); }
            }
            if (_.this_value != null) {
                unsafe { BC__JsRef__downgrade(_.this_value); }
            }
        }
    }

    fn stop(*_) {
        _.doClose();
    }

    fn contextDestroyed(*_) {
        _.doClose();
    }

    // ── bindings ──

    static fn constructor(
        heap: JsHeap,
        structure: JsStructure,
        name: JsString,
    ): BroadcastChannelObject! {
        let out_obj: BroadcastChannelObject = null;
        const code = unsafe { BC__js__constructor(heap, structure, name, &out_obj) };
        if (code != 0) return mapBroadcastErr(code);
        return out_obj;
    }

    fn postMessage(cx: JsScope, value: JsLocal)! {
        // It is closed a turn of the event loop later.
        if (_.context != null && unsafe { BC__OwnerContext__isForModuleGraph(_.context) } && unsafe { BC__OwnerContext__isStopped(_.context) }) {
            return;
        }
        if (_.is_closed) {
            const heap = unsafe { BC__JsScope__heap(cx) };
            const msg = "This BroadcastChannel is closed";
            unsafe { BC__JsHeap__throwDomException(heap, DOM_EXCEPTION_INVALID_STATE, msg.ptr, msg.len); }
            return BroadcastError.InvalidState;
        }
        let message = OwnedMessage.empty();
        if (message.raw == null) return BroadcastError.OutOfMemory;
        const w_code = unsafe { BC__Message__write(message.raw, cx, value, PURPOSE_POST_MESSAGE) };
        if (w_code != 0) return mapBroadcastErr(w_code);
        // A getter can have closed it.
        _.membership.sendToOthers(move message, _.is_closed);
    }

    fn doRef(this_obj: BroadcastChannelObject): BroadcastChannelObject {
        if (_.keep_alive != null) {
            unsafe { BC__KeepAlive__setActive(_.keep_alive, !_.is_closed); }
        }
        return this_obj;
    }

    fn doUnref(this_obj: BroadcastChannelObject): BroadcastChannelObject {
        if (_.keep_alive != null) {
            unsafe { BC__KeepAlive__setActive(_.keep_alive, false); }
        }
        return this_obj;
    }

    fn inspectCustom(
        this_obj: BroadcastChannelObject,
        cx: JsScope,
        depth: JsLocal,
        options: JsLocal,
    ): JsString! {
        const heap = unsafe { BC__JsScope__heap(cx) };
        let levels_left: f64 = 0.0;
        const d_code = unsafe { BC__JsLocal__toNumber(cx, depth, &levels_left) };
        if (d_code != 0) return mapBroadcastErr(d_code);
        if (levels_left < 0.0) {
            const short_name = "BroadcastChannel";
            return unsafe { BC__JsHeap__createLatin1String(heap, short_name.ptr, short_name.len) };
        }
        let opts_obj: JsObject = null;
        const o_code = unsafe { BC__JsLocal__toObject(heap, options, &opts_obj) };
        if (o_code != 0) return mapBroadcastErr(o_code);
        let opts_copy: JsObject = null;
        const cp_code = unsafe { BC__JsObject__copyEnumerableIncludingInherited(cx, opts_obj, &opts_copy) };
        if (cp_code != 0) return mapBroadcastErr(cp_code);
        const next_depth = if (unsafe { BC__JsLocal__isUndefinedOrNull(depth) })
            depth
        else
            unsafe { BC__JsLocal__number(levels_left - 1.0) };
        const depth_key = "depth";
        const s_code = unsafe { BC__JsObject__setNamed(cx, opts_copy, depth_key.ptr, depth_key.len, next_depth) };
        if (s_code != 0) return mapBroadcastErr(s_code);
        let has_name: bool = false;
        let name_val = unsafe { BC__js__name(this_obj, heap, &has_name) };
        if (!has_name) {
            name_val = unsafe { BC__JsLocal__undefined() };
        }
        let described: JsObject = null;
        const desc_code = unsafe { BC__js__createForInspect(heap, name_val, !_.is_closed, &described) };
        if (desc_code != 0) return mapBroadcastErr(desc_code);
        let inspected: JsLocal = 0;
        const insp_code = unsafe { BC__JsScope__utilInspect(cx, described, opts_copy, &inspected) };
        if (insp_code != 0) return mapBroadcastErr(insp_code);
        let text = OwnedStringBuilder.init();
        text.appendLatin1("BroadcastChannel ");
        text.appendJsValue(cx, inspected)?;
        return text.toJsString(cx);
    }

    fn getOnmessage(this_obj: BroadcastChannelObject, heap: JsHeap): JsLocal {
        return unsafe { BC__EventTarget__eventHandler(BC__js__base(this_obj), heap, EVENT_NAME_MESSAGE) };
    }

    fn setOnmessage(this_obj: BroadcastChannelObject, heap: JsHeap, value: JsLocal)! {
        const code = unsafe { BC__EventTarget__setEventHandler(BC__js__base(this_obj), heap, EVENT_NAME_MESSAGE, value) };
        if (code != 0) return mapBroadcastErr(code);
    }

    fn getOnmessageerror(this_obj: BroadcastChannelObject, heap: JsHeap): JsLocal {
        return unsafe { BC__EventTarget__eventHandler(BC__js__base(this_obj), heap, EVENT_NAME_MESSAGE_ERROR) };
    }

    fn setOnmessageerror(this_obj: BroadcastChannelObject, heap: JsHeap, value: JsLocal)! {
        const code = unsafe { BC__EventTarget__setEventHandler(BC__js__base(this_obj), heap, EVENT_NAME_MESSAGE_ERROR, value) };
        if (code != 0) return mapBroadcastErr(code);
    }

    ~init() {
        // As in Node, whether or not script can reach the channel.
        if (_.keep_alive != null && unsafe { BC__KeepAlive__isActive(_.keep_alive) }) {
            if (_.context != null) {
                unsafe { BC__OwnerContext__keepEventLoopAliveUntilStopped(_.context); }
            }
        }
        _.doClose();
        if (_.keep_alive != null) {
            unsafe { BC__KeepAlive__release(_.keep_alive); }
            _.keep_alive = null;
        }
        if (_.this_value != null) {
            unsafe { BC__JsRef__release(_.this_value); }
            _.this_value = null;
        }
        if (_.context != null) {
            unsafe { BC__OwnerContext__release(_.context); }
            _.context = null;
        }
    }
}
