// Source: bun-v1.5.0 src/jsc/webcore/envelope.rs | Eco: bun-only

//! Cross-thread `postMessage()` envelope and segmented block queue with deterministic RAII.

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsLocal = i64;
pub type JsArray = *!?;
pub type JsEvent = *!?;
pub type JsMessageEvent = *!?;
pub type WeakDomContext = *!?;
pub type TransferList = *!?;
pub type PipeEnd = *!?;
pub type RawMessage = *!?;
pub type RawTransferredPorts = *!?;
pub type RawMarkedList = *!?;
pub type RawEnvelopeBlock = *!?;

pub const PURPOSE_POST_MESSAGE: u8 = 0;
pub const EVENT_NAME_MESSAGE: u8 = 0;
pub const EVENT_NAME_MESSAGE_ERROR: u8 = 1;

pub type OpaquePtr = *!?;
pub type BoolPtr = *bool!;
pub type PortAtFn = *const fn (OpaquePtr, usize, BoolPtr): JsLocal;

pub err EnvelopeError {
    Thrown,
    TerminationTaken,
    DataClone,
    OutOfMemory,
    Stopped,
}

/// What becomes of the ports that the value does not refer to.
pub enum Others: u8 {
    abandoned = 0,
    listed = 1,
}

pub struct OpenedEnvelope {
    value: JsLocal = 0,
    ports: JsArray = null,
}

@c pub struct RawEnvelope {
    message: RawMessage = null,
    ports: RawTransferredPorts = null,
}

pub @c {
    fn Env__Message__createEmpty(): RawMessage;
    fn Env__Message__destroy(msg: RawMessage);
    fn Env__Message__write(
        msg: RawMessage,
        cx: JsScope,
        value: JsLocal,
        purpose: u8,
        transfer_list: TransferList,
    ): u8;
    fn Env__Message__consume(
        msg: RawMessage,
        heap: JsHeap,
        port_ctx: *!?,
        port_at: PortAtFn?,
        out_value: *JsLocal!,
    ): u8;

    fn Env__TransferredPorts__collectFromTransferList(
        heap: JsHeap,
        transfer_list: TransferList,
    ): RawTransferredPorts;
    fn Env__TransferredPorts__len(ports: RawTransferredPorts): usize;
    fn Env__TransferredPorts__takeAt(ports: RawTransferredPorts, index: usize): PipeEnd;
    fn Env__TransferredPorts__hasEntangledWith(ports: RawTransferredPorts, end: PipeEnd): bool;
    fn Env__TransferredPorts__abandonRemaining(ports: RawTransferredPorts);
    fn Env__TransferredPorts__destroy(ports: RawTransferredPorts);

    fn Env__MessagePort__createAndAsValue(
        heap: JsHeap,
        context: WeakDomContext,
        end: PipeEnd,
    ): JsLocal;

    fn Env__MarkedList__create(heap: JsHeap): RawMarkedList;
    fn Env__MarkedList__destroy(list: RawMarkedList);
    fn Env__MarkedList__pushEmptySlots(list: RawMarkedList, count: usize);
    fn Env__MarkedList__set(list: RawMarkedList, index: usize, value: JsLocal);
    fn Env__MarkedList__get(list: RawMarkedList, index: usize, out_found: *bool!): JsLocal;

    fn Env__MessageEvent__listPorts(
        heap: JsHeap,
        ctx: *!?,
        port_at: PortAtFn,
        out_err_code: *u8!,
    ): JsArray;
    fn Env__MessageEvent__create(heap: JsHeap, name: u8, data: JsLocal): JsMessageEvent;
    fn Env__MessageEvent__setPorts(event: JsMessageEvent, heap: JsHeap, ports: JsArray);
    fn Env__MessageEvent__base(event: JsMessageEvent): JsEvent;

    fn Env__JsScope__heap(cx: JsScope): JsHeap;
    fn Env__JsLocal__null(): JsLocal;
    fn Env__Failure__catch(cx: JsScope, failure_code: u8): bool;

    fn Env__Block__create(capacity: usize): RawEnvelopeBlock;
    fn Env__Block__destroy(block: RawEnvelopeBlock);
    fn Env__Block__len(block: RawEnvelopeBlock): usize;
    fn Env__Block__pushBack(block: RawEnvelopeBlock, item: RawEnvelope);
    fn Env__Block__popFront(block: RawEnvelopeBlock, out_item: *RawEnvelope!): bool;
    fn Env__Block__next(block: RawEnvelopeBlock): RawEnvelopeBlock;
    fn Env__Block__setNext(block: RawEnvelopeBlock, next: RawEnvelopeBlock);
}

fn mapFailureCode(code: u8): EnvelopeError {
    if (code == 1) return EnvelopeError.Thrown;
    if (code == 2) return EnvelopeError.TerminationTaken;
    if (code == 3) return EnvelopeError.DataClone;
    if (code == 4) return EnvelopeError.OutOfMemory;
    return EnvelopeError.Stopped;
}

fn failureCodeOf(e: EnvelopeError): u8 {
    if (e == EnvelopeError.Thrown) return 1;
    if (e == EnvelopeError.TerminationTaken) return 2;
    if (e == EnvelopeError.DataClone) return 3;
    if (e == EnvelopeError.OutOfMemory) return 4;
    return 5;
}

/// RAII wrapper for GC-marked port slots during `Envelope.openWithPorts`.
struct OpenMarkedSlots {
    raw: RawMarkedList = null,

    static fn create(heap: JsHeap, count: usize): OpenMarkedSlots {
        const ptr = unsafe { Env__MarkedList__create(heap) };
        if (ptr != null && count > 0) {
            unsafe { Env__MarkedList__pushEmptySlots(ptr, count); }
        }
        return OpenMarkedSlots{ raw: ptr };
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Env__MarkedList__destroy(_.raw); }
            _.raw = null;
        }
    }
}

struct OpenPortCtx {
    heap: JsHeap,
    context: WeakDomContext,
    ports: RawTransferredPorts,
    objects: RawMarkedList,
}

fn openPortAt(raw_ctx: *!?, index: usize, out_found: *bool!): JsLocal {
    if (raw_ctx == null) {
        unsafe { out_found.* = false; }
        return 0;
    }
    const ctx: *OpenPortCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const end = unsafe { Env__TransferredPorts__takeAt(ctx.ports, index) };
    if (end != null) {
        const port_val = unsafe {
            Env__MessagePort__createAndAsValue(ctx.heap, ctx.context, end)
        };
        unsafe { Env__MarkedList__set(ctx.objects, index, port_val); }
    }
    return unsafe { Env__MarkedList__get(ctx.objects, index, out_found) };
}

/// What `postMessage()` sends. Deterministically frees its message and abandons unconsumed ports.
pub struct Envelope {
    message: RawMessage = null,
    ports: RawTransferredPorts = null,

    static fn create(
        cx: JsScope,
        value: JsLocal,
        transfer_list: TransferList,
    ): Envelope!EnvelopeError {
        let env = Envelope{
            message: unsafe { Env__Message__createEmpty() },
            ports: null,
        };
        if (env.message == null) return EnvelopeError.OutOfMemory;
        const write_code = unsafe {
            Env__Message__write(env.message, cx, value, PURPOSE_POST_MESSAGE, transfer_list)
        };
        if (write_code != 0) {
            return mapFailureCode(write_code);
        }
        if (transfer_list != null) {
            const heap = unsafe { Env__JsScope__heap(cx) };
            env.ports = unsafe {
                Env__TransferredPorts__collectFromTransferList(heap, transfer_list)
            };
        }
        return move env;
    }

    static fn fromRaw(raw: RawEnvelope): Envelope {
        return Envelope{
            message: raw.message,
            ports: raw.ports,
        };
    }

    fn intoRaw(*_): RawEnvelope {
        const raw = RawEnvelope{
            message: _.message,
            ports: _.ports,
        };
        _.message = null;
        _.ports = null;
        return raw;
    }

    fn takePorts(*_): RawTransferredPorts {
        const out = _.ports;
        _.ports = null;
        return out;
    }

    /// It has arrived, and nobody listens.
    fn discard(*_) {
        if (_.ports != null) {
            unsafe {
                Env__TransferredPorts__abandonRemaining(_.ports);
                Env__TransferredPorts__destroy(_.ports);
            }
            _.ports = null;
        }
        if (_.message != null) {
            unsafe { Env__Message__destroy(_.message); }
            _.message = null;
        }
    }

    fn hasPortEntangledWith(end: PipeEnd): bool {
        if (_.ports == null) return false;
        return unsafe { Env__TransferredPorts__hasEntangledWith(_.ports, end) };
    }

    fn hasPorts(): bool {
        if (_.ports == null) return false;
        return unsafe { Env__TransferredPorts__len(_.ports) } > 0;
    }

    /// The value, and the list of all ports.
    fn openWithPorts(
        *_,
        heap: JsHeap,
        context: WeakDomContext,
        others: Others,
    ): OpenedEnvelope!EnvelopeError {
        const port_count = if (_.ports != null) unsafe { Env__TransferredPorts__len(_.ports) } else 0;
        let slots = OpenMarkedSlots.create(heap, port_count);
        let ctx = OpenPortCtx{
            heap: heap,
            context: context,
            ports: _.ports,
            objects: slots.raw,
        };
        let value: JsLocal = 0;
        const consume_code = unsafe {
            Env__Message__consume(_.message, heap, &ctx, &openPortAt, &value)
        };
        if (consume_code != 0) {
            return mapFailureCode(consume_code);
        }
        let list: JsArray = null;
        if (others == Others.listed) {
            let list_err: u8 = 0;
            list = unsafe { Env__MessageEvent__listPorts(heap, &ctx, &openPortAt, &list_err) };
            if (list_err != 0) {
                return mapFailureCode(list_err);
            }
        }
        return OpenedEnvelope{
            value: value,
            ports: list,
        };
    }

    /// The ports belong to `context`.
    fn intoValue(
        *_,
        heap: JsHeap,
        context: WeakDomContext,
    ): JsLocal!EnvelopeError {
        if (!_.hasPorts()) {
            let value: JsLocal = 0;
            const code = unsafe { Env__Message__consume(_.message, heap, null, null, &value) };
            if (code != 0) return mapFailureCode(code);
            return value;
        }
        const opened = _.openWithPorts(heap, context, Others.abandoned)?;
        return opened.value;
    }

    /// As `eventFor`.
    fn intoEvent(
        *_,
        cx: JsScope,
        context: WeakDomContext,
    ): JsEvent!EnvelopeError {
        const heap = unsafe { Env__JsScope__heap(cx) };
        if (!_.hasPorts()) {
            let value: JsLocal = 0;
            const code = unsafe { Env__Message__consume(_.message, heap, null, null, &value) };
            if (code != 0) {
                return messageErrorFor(cx, mapFailureCode(code));
            }
            return eventForOk(heap, value);
        }
        const opened = _.openWithPorts(heap, context, Others.listed) catch e => {
            return messageErrorFor(cx, e);
        };
        const event = unsafe { Env__MessageEvent__create(heap, EVENT_NAME_MESSAGE, opened.value) };
        if (opened.ports != null) {
            unsafe { Env__MessageEvent__setPorts(event, heap, opened.ports); }
        }
        return unsafe { Env__MessageEvent__base(event) };
    }

    ~init() {
        if (_.ports != null) {
            unsafe {
                Env__TransferredPorts__abandonRemaining(_.ports);
                Env__TransferredPorts__destroy(_.ports);
            }
            _.ports = null;
        }
        if (_.message != null) {
            unsafe { Env__Message__destroy(_.message); }
            _.message = null;
        }
    }
}

fn eventForOk(heap: JsHeap, data: JsLocal): JsEvent {
    const event = unsafe { Env__MessageEvent__create(heap, EVENT_NAME_MESSAGE, data) };
    return unsafe { Env__MessageEvent__base(event) };
}

/// `message`, or `messageerror` if there is no `data`.
pub fn eventFor(cx: JsScope, data: JsLocal!EnvelopeError): JsEvent!EnvelopeError {
    const heap = unsafe { Env__JsScope__heap(cx) };
    const value = data catch e => {
        return messageErrorFor(cx, e);
    };
    return eventForOk(heap, value);
}

fn messageErrorFor(cx: JsScope, failure: EnvelopeError): JsEvent!EnvelopeError {
    const caught = unsafe { Env__Failure__catch(cx, failureCodeOf(failure)) };
    if (!caught) {
        return EnvelopeError.Stopped;
    }
    const heap = unsafe { Env__JsScope__heap(cx) };
    const null_val = unsafe { Env__JsLocal__null() };
    const event = unsafe { Env__MessageEvent__create(heap, EVENT_NAME_MESSAGE_ERROR, null_val) };
    return unsafe { Env__MessageEvent__base(event) };
}

fn destroyBlockAndContents(block: RawEnvelopeBlock) {
    if (block == null) return;
    let raw = RawEnvelope{};
    while (unsafe { Env__Block__popFront(block, &raw) }) {
        let env = Envelope.fromRaw(raw);
        env.discard();
    }
    unsafe { Env__Block__destroy(block); }
}

/// Segmented block queue: never moves more than a block to grow, and gives back read blocks.
pub struct Queue {
    first: RawEnvelopeBlock = null,
    others_head: RawEnvelopeBlock = null,
    others_tail: RawEnvelopeBlock = null,
    count: usize = 0,

    static const PER_BLOCK: usize = 32;

    static fn init(): Queue {
        return Queue{
            first: null,
            others_head: null,
            others_tail: null,
            count: 0,
        };
    }

    fn isEmpty(): bool {
        if (_.first == null) return true;
        return unsafe { Env__Block__len(_.first) } == 0;
    }

    fn len(): usize {
        return _.count;
    }

    fn pushBack(*_, move envelope: Envelope)!EnvelopeError {
        const raw = envelope.intoRaw();
        if (_.first == null) {
            const blk = unsafe { Env__Block__create(Queue.PER_BLOCK) };
            if (blk == null) {
                let back = Envelope.fromRaw(raw);
                back.discard();
                return EnvelopeError.OutOfMemory;
            }
            _.first = blk;
        }
        const last = if (_.others_tail != null) _.others_tail else _.first;
        if (unsafe { Env__Block__len(last) } < Queue.PER_BLOCK) {
            unsafe { Env__Block__pushBack(last, raw); }
            _.count += 1;
            return;
        }
        const block = unsafe { Env__Block__create(Queue.PER_BLOCK) };
        if (block == null) {
            let back = Envelope.fromRaw(raw);
            back.discard();
            return EnvelopeError.OutOfMemory;
        }
        unsafe { Env__Block__pushBack(block, raw); }
        if (_.others_tail != null) {
            unsafe { Env__Block__setNext(_.others_tail, block); }
            _.others_tail = block;
        } else {
            _.others_head = block;
            _.others_tail = block;
        }
        _.count += 1;
    }

    fn popFront(*_): Envelope? {
        if (_.first == null) return null;
        const first_len = unsafe { Env__Block__len(_.first) };
        if (first_len == 0) return null;

        if (_.count > 0) _.count -= 1;

        if (first_len == 1 && _.others_head != null) {
            const next = _.others_head;
            _.others_head = unsafe { Env__Block__next(next) };
            unsafe { Env__Block__setNext(next, null); }
            if (_.others_head == null) {
                _.others_tail = null;
            }
            const old_first = _.first;
            _.first = next;
            let raw = RawEnvelope{};
            const ok = unsafe { Env__Block__popFront(old_first, &raw) };
            unsafe { Env__Block__destroy(old_first); }
            if (ok) return Envelope.fromRaw(raw);
            return null;
        }

        let raw = RawEnvelope{};
        if (unsafe { Env__Block__popFront(_.first, &raw) }) {
            return Envelope.fromRaw(raw);
        }
        return null;
    }

    fn prepend(*_, move earlier: Queue) {
        if (earlier.isEmpty()) {
            return;
        }
        const later_first = _.first;
        const later_head = _.others_head;
        const later_tail = _.others_tail;
        const later_count = _.count;
        const later_empty = _.isEmpty();

        _.first = earlier.first;
        _.others_head = earlier.others_head;
        _.others_tail = earlier.others_tail;
        _.count = earlier.count;

        earlier.first = null;
        earlier.others_head = null;
        earlier.others_tail = null;
        earlier.count = 0;

        if (!later_empty && later_first != null) {
            _.count += later_count;
            unsafe { Env__Block__setNext(later_first, later_head); }
            if (_.others_tail != null) {
                unsafe { Env__Block__setNext(_.others_tail, later_first); }
            } else {
                _.others_head = later_first;
            }
            if (later_tail != null) {
                _.others_tail = later_tail;
            } else {
                _.others_tail = later_first;
            }
        } else if (later_first != null) {
            destroyBlockAndContents(later_first);
        }
    }

    fn discardAll(*_) {
        if (_.first != null) {
            destroyBlockAndContents(_.first);
            _.first = null;
        }
        let cur = _.others_head;
        while (cur != null) {
            const next = unsafe { Env__Block__next(cur) };
            destroyBlockAndContents(cur);
            cur = next;
        }
        _.others_head = null;
        _.others_tail = null;
        _.count = 0;
    }

    ~init() {
        _.discardAll();
    }
}
