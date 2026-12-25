// Source: bun-v1.5.0 src/jsc/webcore/message_pipe.rs | Eco: bun-only

//! What two entangled ports share, on whichever threads they are.

pub type JSGlobalObject = *!?;
pub type VirtualMachine = *!?;
pub type VmHandle = *!?;
pub type WeakMessagePort = *!?;
pub type StrongMessagePort = *!?;
pub type Envelope = *!?;
pub type EnvelopeQueueHandle = *!?;
pub type ContextId = u32;

pub const CONTEXT_ID_NONE: ContextId = 0;
pub const TASK_TAG_MESSAGE_PIPE: u32 = 1;
const NULL_VM: VmHandle = null;
const NULL_PORT: StrongMessagePort = null;

pub err PipeError {
    Stopped,
}

/// How messages on an owned side are delivered to its `MessagePort`.
pub enum Delivery: u8 {
    /// The owner is not told of messages.
    CloseOnly = 0,
    /// The next message schedules a drain.
    Idle = 1,
    DrainScheduled = 2,
}

/// Reason why a pipe side was closed.
pub enum Closed: u8 {
    /// The port was collected, which Node never does to one that is entangled.
    Collected = 1,
    ByRequest = 2,
}

/// Event delivered by a `PipeTask` to the owning `MessagePort`.
pub enum News: u8 {
    Messages = 0,
    OtherClosed = 1,
}

/// Intrusive concurrent task node header.
@c pub struct ConcurrentTask {
    next: *!? = null,
}

pub @c {
    fn Bun__VirtualMachine__get(): VirtualMachine;
    fn Bun__VirtualMachine__getOrNull(): VirtualMachine;
    fn Bun__JSGlobalObject__bunVm(global: JSGlobalObject): VirtualMachine;

    fn Bun__VmHandle__fromVm(vm: VirtualMachine): VmHandle;
    fn Bun__VmHandle__clone(handle: VmHandle): VmHandle;
    fn Bun__VmHandle__release(handle: VmHandle);
    fn Bun__VmHandle__matchesVm(handle: VmHandle, vm: VirtualMachine): bool;
    fn Bun__VmHandle__postIntrusive(
        handle: VmHandle,
        task: *PipeTask!,
        node: *ConcurrentTask!,
    ): bool;
    fn Bun__EventLoop__enqueueTaskAfterYield(vm: VirtualMachine, task: *PipeTask!);

    fn Bun__WeakMessagePort__clone(port: WeakMessagePort): WeakMessagePort;
    fn Bun__WeakMessagePort__release(port: WeakMessagePort);
    fn Bun__WeakMessagePort__upgrade(port: WeakMessagePort): StrongMessagePort;
    fn Bun__StrongMessagePort__release(port: StrongMessagePort);
    fn Bun__MessagePort__releaseObjectUnlessNeeded(port: StrongMessagePort);
    fn Bun__MessagePort__otherClosed(port: StrongMessagePort, out_stopped: *bool!);
    fn Bun__MessagePort__drain(
        port: StrongMessagePort,
        yield_ctx: *!?,
        yield_cb: *const fn (*!?),
        out_stopped: *bool!,
    );
    fn Bun__Stopped__throw(global: JSGlobalObject);

    fn Bun__EnvelopeQueue__create(): EnvelopeQueueHandle;
    fn Bun__EnvelopeQueue__destroy(q: EnvelopeQueueHandle);
    fn Bun__EnvelopeQueue__isEmpty(q: EnvelopeQueueHandle): bool;
    fn Bun__EnvelopeQueue__len(q: EnvelopeQueueHandle): usize;
    fn Bun__EnvelopeQueue__pushBack(q: EnvelopeQueueHandle, env: Envelope);
    fn Bun__EnvelopeQueue__prepend(dst: EnvelopeQueueHandle, src: EnvelopeQueueHandle);
    fn Bun__EnvelopeQueue__drainTransferredPorts(
        q: EnvelopeQueueHandle,
        ctx: *!?,
        on_end: *const fn (*!?, *SharedSides!, u8),
    );

    fn Bun__MessagePipe__allocSides(): *!?;
    fn Bun__MessagePipe__freeSides(ptr: *!?);
    fn Bun__MessagePipe__allocTask(): *!?;
    fn Bun__MessagePipe__freeTask(ptr: *!?);
    fn Bun__MessagePipe__allocOrphans(cap: usize): *!?;
    fn Bun__MessagePipe__freeOrphans(ptr: *!?, cap: usize);
}

/// RAII wrapper around an `Envelope` queue; deterministically released in `~init()`.
pub struct EnvelopeQueue {
    raw: EnvelopeQueueHandle = null,

    static fn init(): EnvelopeQueue {
        return EnvelopeQueue{ raw: null };
    }

    fn ensureRaw(*_): EnvelopeQueueHandle {
        if (_.raw == null) {
            _.raw = unsafe { Bun__EnvelopeQueue__create() };
        }
        return _.raw;
    }

    fn isEmpty(): bool {
        if (_.raw == null) return true;
        return unsafe { Bun__EnvelopeQueue__isEmpty(_.raw) };
    }

    fn len(): usize {
        if (_.raw == null) return 0;
        return unsafe { Bun__EnvelopeQueue__len(_.raw) };
    }

    fn pushBack(*_, env: Envelope) {
        const q = _.ensureRaw();
        unsafe { Bun__EnvelopeQueue__pushBack(q, env); }
    }

    fn prepend(*_, move taken: EnvelopeQueue) {
        if (taken.raw == null) return;
        const dst = _.ensureRaw();
        const src = taken.raw;
        taken.raw = null;
        unsafe {
            Bun__EnvelopeQueue__prepend(dst, src);
            Bun__EnvelopeQueue__destroy(src);
        }
    }

    fn swap(*_, other: *EnvelopeQueue) {
        const tmp = _.raw;
        _.raw = other.raw;
        other.raw = tmp;
    }

    fn take(*_): EnvelopeQueue {
        const r = _.raw;
        _.raw = null;
        return EnvelopeQueue{ raw: r };
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__EnvelopeQueue__destroy(_.raw); }
            _.raw = null;
        }
    }
}

/// Who is told that the other end has closed or messages have arrived.
struct Owner {
    port: WeakMessagePort = null,
    vm: VmHandle = null,
    delivery: Delivery = .CloseOnly,

    ~init() {
        if (_.port != null) {
            unsafe { Bun__WeakMessagePort__release(_.port); }
            _.port = null;
        }
        if (_.vm != null) {
            unsafe { Bun__VmHandle__release(_.vm); }
            _.vm = null;
        }
    }
}

/// Per-side protected state holding the inbox queue and optional port owner.
struct State {
    inbox: EnvelopeQueue = EnvelopeQueue.init(),
    owner: Owner? = null,

    fn vmOfOwner(): VmHandle {
        if (o := _.owner) {
            return unsafe { Bun__VmHandle__clone(o.vm) };
        }
        return NULL_VM;
    }

    fn ownerIn(vm: VirtualMachine): StrongMessagePort {
        if (o := _.owner) {
            if (unsafe { Bun__VmHandle__matchesVm(o.vm, vm) }) {
                return unsafe { Bun__WeakMessagePort__upgrade(o.port) };
            }
        }
        return NULL_PORT;
    }

    fn scheduleDrain(*_): VmHandle {
        if (_.owner != null) {
            if (_.owner.?.delivery == .Idle) {
                _.owner.?.delivery = .DrainScheduled;
                return unsafe { Bun__VmHandle__clone(_.owner.?.vm) };
            }
        }
        return NULL_VM;
    }

    fn isDrainScheduled(): bool {
        if (o := _.owner) {
            return o.delivery == .DrainScheduled;
        }
        return false;
    }

    fn endDrain(*_) {
        if (_.owner != null) {
            if (_.owner.?.delivery == .DrainScheduled) {
                _.owner.?.delivery = .Idle;
            }
        }
    }

    fn setOwner(*_, port: WeakMessagePort) {
        if (_.owner == null) {
            const vm = unsafe { Bun__VirtualMachine__get() };
            _.owner = Owner{
                port: unsafe { Bun__WeakMessagePort__clone(port) },
                vm: unsafe { Bun__VmHandle__fromVm(vm) },
                delivery: .CloseOnly,
            };
        }
    }

    /// `taken` goes back to the front of `inbox`, and the current owner is cleared.
    fn release(*_, move taken: EnvelopeQueue) {
        _.owner = null;
        _.inbox.prepend(move taken);
    }

    ~init() {
        _.owner = null;
    }
}

/// One side of an entangled pipe: guarded state plus atomic close flag.
struct Side {
    mutex: std.Thread.Mutex = .{},
    state: State = State{},
    /// A `Closed` discriminant, or `0` while open. Written while `mutex` is locked.
    closed: std.atomic.Value(u8) = std.atomic.Value(u8).init(0),

    fn closedState(): u8 {
        return _.closed.load(.acquire);
    }
}

/// Shared ref-counted pair of sides allocated on the heap and freed when the last `End` drops.
pub struct SharedSides {
    sides: [2]Side,
    ref_count: std.atomic.Value(usize),
}

/// Pair of entangled pipe endpoints returned by `End.pair()`.
pub struct EndPair {
    first: End,
    second: End,
}

/// Small growable stack of orphan `End`s used during iterative deep `close`.
struct OrphanStack {
    ptr: ([*]End!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn push(*_, move end: End) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const raw = unsafe { Bun__MessagePipe__allocOrphans(new_cap) };
            if (raw == null) @panic("Out of memory in OrphanStack");
            let dst: [*]End! = unsafe { @ptrCast(@alignCast(raw.?)) };
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    unsafe {
                        dst[i] = End{ sides: old[i].sides, index: old[i].index };
                        old[i].sides = null;
                    }
                }
                unsafe { Bun__MessagePipe__freeOrphans(@ptrCast(old), _.cap); }
            }
            _.ptr = dst;
            _.cap = new_cap;
        }
        unsafe {
            _.ptr.?[_.len] = End{ sides: end.sides, index: end.index };
        }
        end.sides = null;
        _.len += 1;
    }

    fn pop(*_): End? {
        if (_.len == 0) return null;
        _.len -= 1;
        const p = _.ptr.?;
        const s = unsafe { p[_.len].sides };
        const idx = unsafe { p[_.len].index };
        unsafe { p[_.len].sides = null; }
        return End{ sides: s, index: idx };
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const s = unsafe { p[i].sides };
                const idx = unsafe { p[i].index };
                unsafe { p[i].sides = null; }
                const e = End{ sides: s, index: idx };
                drop(e);
            }
            unsafe { Bun__MessagePipe__freeOrphans(@ptrCast(p), _.cap); }
            _.ptr = null;
            _.cap = 0;
        }
        _.len = 0;
    }
}

/// One port at a time has it, or one `TransferredPort`. Thread-safe via `SharedSides`.
pub struct End {
    sides: (*SharedSides!)? = null,
    index: u8 = 0,

    static fn pair(): EndPair {
        const raw = unsafe { Bun__MessagePipe__allocSides() };
        if (raw == null) @panic("Out of memory allocating SharedSides");
        const shared: *SharedSides! = unsafe { @ptrCast(@alignCast(raw.?)) };
        unsafe {
            shared.sides = [Side{}, Side{}];
            shared.ref_count = std.atomic.Value(usize).init(2);
        }
        return EndPair{
            first: End{ sides: shared, index: 0 },
            second: End{ sides: shared, index: 1 },
        };
    }

    fn clone(): End {
        if (s := _.sides) {
            * = unsafe { s.ref_count.fetchAdd(1, .monotonic) };
            return End{ sides: s, index: _.index };
        }
        return End{ sides: null, index: _.index };
    }

    fn ownSide(): *Side! {
        const idx = (_.index & 1) as usize;
        return unsafe { &_.sides.?.sides[idx] };
    }

    fn otherSide(): *Side! {
        const idx = ((_.index ^ 1) & 1) as usize;
        return unsafe { &_.sides.?.sides[idx] };
    }

    fn otherEnd(): End {
        if (s := _.sides) {
            * = unsafe { s.ref_count.fetchAdd(1, .monotonic) };
            return End{ sides: s, index: _.index ^ 1 };
        }
        return End{ sides: null, index: _.index ^ 1 };
    }

    fn isOtherOpen(): bool {
        return unsafe { _.otherSide().closedState() } == 0;
    }

    fn isOtherClosedByRequest(): bool {
        return unsafe { _.otherSide().closedState() } == @intFromEnum(Closed.ByRequest);
    }

    fn post(*_, to: VmHandle, news: News) {
        const raw = unsafe { Bun__MessagePipe__allocTask() };
        if (raw == null) @panic("Out of memory allocating PipeTask");
        const task: *PipeTask! = unsafe { @ptrCast(@alignCast(raw.?)) };
        unsafe {
            task.end = End{ sides: _.sides, index: _.index };
            task.news = news;
            task.node = ConcurrentTask{ next: null };
        }
        _.sides = null;
        const accepted = unsafe { Bun__VmHandle__postIntrusive(to, task, &task.node) };
        if (!accepted) {
            if (news == .Messages) {
                unsafe { task.end.endDrain(); }
            }
            const end_to_drop = End{ sides: unsafe { task.end.sides }, index: unsafe { task.end.index } };
            unsafe { task.end.sides = null; }
            drop(end_to_drop);
            unsafe { Bun__MessagePipe__freeTask(@ptrCast(task)); }
        }
    }

    /// Sends an `Envelope` to the other end and schedules a drain if idle.
    fn send(envelope: Envelope) {
        const other = _.otherSide();
        unsafe { other.mutex.lock(); }
        if (!_.isOtherOpen()) {
            unsafe { other.mutex.unlock(); }
            return;
        }
        unsafe { other.state.inbox.pushBack(envelope); }
        const to_wake = unsafe { other.state.scheduleDrain() };
        unsafe { other.mutex.unlock(); }
        if (to_wake != null) {
            let target = _.otherEnd();
            target.post(to_wake, .Messages);
            unsafe { Bun__VmHandle__release(to_wake); }
        }
    }

    /// From now on `port` is told of messages. `has_taken`: it has some that it has not dispatched.
    fn attach(port: WeakMessagePort, has_taken: bool) {
        const own = _.ownSide();
        unsafe { own.mutex.lock(); }
        unsafe { own.state.setOwner(port); }
        if (unsafe { own.state.owner != null && own.state.owner.?.delivery == .CloseOnly }) {
            unsafe { own.state.owner.?.delivery = .Idle; }
        }
        const has_messages = has_taken || !unsafe { own.state.inbox.isEmpty() };
        const to_wake = if (has_messages) unsafe { own.state.scheduleDrain() } else null;
        unsafe { own.mutex.unlock(); }
        if (to_wake != null) {
            let dup = _.clone();
            dup.post(to_wake, .Messages);
            unsafe { Bun__VmHandle__release(to_wake); }
        }
        _.tellIfOtherHasClosed();
    }

    /// From now on `port` is told when the other end closes.
    fn watchOther(port: WeakMessagePort) {
        const own = _.ownSide();
        unsafe { own.mutex.lock(); }
        if (unsafe { own.state.owner == null }) {
            unsafe { own.state.setOwner(port); }
            unsafe { own.mutex.unlock(); }
            _.tellIfOtherHasClosed();
            return;
        }
        unsafe { own.mutex.unlock(); }
    }

    fn tellIfOtherHasClosed() {
        if (_.isOtherOpen()) return;
        const own = _.ownSide();
        unsafe { own.mutex.lock(); }
        const vm = unsafe { own.state.vmOfOwner() };
        const cur_vm = unsafe { Bun__VirtualMachine__getOrNull() };
        const on_this_thread = if (cur_vm != null) unsafe { own.state.ownerIn(cur_vm) } else null;
        unsafe { own.mutex.unlock(); }
        if (on_this_thread != null) {
            unsafe {
                Bun__MessagePort__releaseObjectUnlessNeeded(on_this_thread);
                Bun__StrongMessagePort__release(on_this_thread);
            }
        }
        if (vm != null) {
            let dup = _.clone();
            dup.post(vm, .OtherClosed);
            unsafe { Bun__VmHandle__release(vm); }
        }
    }

    /// Swaps all arrived envelopes into `taken`.
    fn takeAll(taken: *EnvelopeQueue) {
        const own = _.ownSide();
        unsafe { own.mutex.lock(); }
        unsafe { own.state.inbox.swap(taken); }
        unsafe { own.mutex.unlock(); }
    }

    /// As `takeAll`. If nothing has arrived, ends drain so the next message schedules a drain.
    fn takeAllOrEndDrain(taken: *EnvelopeQueue) {
        const own = _.ownSide();
        unsafe { own.mutex.lock(); }
        unsafe { own.state.inbox.swap(taken); }
        if (taken.isEmpty()) {
            unsafe { own.state.endDrain(); }
        }
        unsafe { own.mutex.unlock(); }
    }

    fn endDrain() {
        const own = _.ownSide();
        unsafe { own.mutex.lock(); }
        unsafe { own.state.endDrain(); }
        unsafe { own.mutex.unlock(); }
    }

    fn arrived(): usize {
        const own = _.ownSide();
        unsafe { own.mutex.lock(); }
        const n = unsafe { own.state.inbox.len() };
        unsafe { own.mutex.unlock(); }
        return n;
    }

    fn hasSomethingToDrain(): bool {
        const own = _.ownSide();
        unsafe { own.mutex.lock(); }
        const has = unsafe { own.state.isDrainScheduled() || !own.state.inbox.isEmpty() };
        unsafe { own.mutex.unlock(); }
        return has;
    }

    /// Releases ownership so queued messages wait for the next owner.
    fn detach(move taken: EnvelopeQueue): TransferredPort {
        const own = _.ownSide();
        unsafe { own.mutex.lock(); }
        unsafe { own.state.release(move taken); }
        unsafe { own.mutex.unlock(); }
        return TransferredPort{ end: _.clone() };
    }

    /// Drops queued messages and iteratively closes any transferred ports nested inside them.
    fn close(how: Closed, move taken: EnvelopeQueue) {
        let orphans = OrphanStack{};
        _.closeOne(how, move taken, *orphans);
        while (orphan := orphans.pop()) {
            orphan.closeOne(.ByRequest, EnvelopeQueue.init(), *orphans);
        }
    }

    fn closeOne(how: Closed, move taken: EnvelopeQueue, orphans: *OrphanStack) {
        const own = _.ownSide();
        unsafe { own.mutex.lock(); }
        unsafe { own.state.release(move taken); }
        unsafe { own.closed.store(@intFromEnum(how), .release); }
        const dropped = unsafe { own.state.inbox.take() };
        unsafe { own.mutex.unlock(); }
        if (dropped.raw != null) {
            unsafe {
                Bun__EnvelopeQueue__drainTransferredPorts(
                    dropped.raw,
                    @ptrCast(orphans),
                    pipeOnOrphanEndCb,
                );
            }
        }
        drop(dropped);
        const peer = _.otherEnd();
        peer.tellIfOtherHasClosed();
    }

    ~init() {
        if (s := _.sides) {
            _.sides = null;
            const prev = unsafe { s.ref_count.fetchSub(1, .acq_rel) };
            if (prev == 1) {
                unsafe {
                    s.sides[0].state.~init();
                    s.sides[1].state.~init();
                    Bun__MessagePipe__freeSides(@ptrCast(s));
                }
            }
        }
    }
}

fn pipeOnOrphanEndCb(ctx: *!?, sides: *SharedSides!, index: u8) {
    if (ctx == null) return;
    const orphans: *OrphanStack! = unsafe { @ptrCast(@alignCast(ctx.?)) };
    const end = End{ sides: sides, index: index };
    unsafe { orphans.push(move end); }
}

/// A port between two owners. Deterministically closed in `~init()` if it gets no new owner.
pub struct TransferredPort {
    end: End? = null,

    fn intoEnd(*_): End {
        const e = _.end.?;
        _.end = null;
        return e;
    }

    /// It has arrived where script cannot reach it.
    fn abandon(*_) {
        if (_.end != null) {
            const e = _.end.?;
            _.end = null;
            e.close(.Collected, EnvelopeQueue.init());
        }
    }

    fn isEntangledWith(other: *const End): bool {
        if (e := _.end) {
            return e.sides != null && e.sides == other.sides;
        }
        return false;
    }

    ~init() {
        if (_.end != null) {
            const e = _.end.?;
            _.end = null;
            e.close(.ByRequest, EnvelopeQueue.init());
        }
    }
}

struct YieldCtx {
    vm: VirtualMachine,
    task: *PipeTask!,
    requeued: bool,
}

fn pipeYieldCb(raw_ctx: *!?) {
    if (raw_ctx == null) return;
    const yctx: *YieldCtx! = unsafe { @ptrCast(@alignCast(raw_ctx.?)) };
    unsafe {
        if (!yctx.requeued) {
            yctx.requeued = true;
            Bun__EventLoop__enqueueTaskAfterYield(yctx.vm, yctx.task);
        }
    }
}

/// Task posted to the owning VM event loop when messages arrive or the peer closes.
pub struct PipeTask {
    end: End,
    news: News,
    node: ConcurrentTask,

    static fn context(): ContextId {
        return CONTEXT_ID_NONE;
    }

    static fn releaseUnrun(task: *PipeTask!) {
        const end_to_drop = End{ sides: unsafe { task.end.sides }, index: unsafe { task.end.index } };
        unsafe { task.end.sides = null; }
        drop(end_to_drop);
        unsafe { Bun__MessagePipe__freeTask(@ptrCast(task)); }
    }

    static fn run(task: *PipeTask!, global: JSGlobalObject): void ! PipeError {
        const vm = unsafe { Bun__JSGlobalObject__bunVm(global) };
        const own = unsafe { task.end.ownSide() };
        unsafe { own.mutex.lock(); }
        const port = unsafe { own.state.ownerIn(vm) };
        unsafe { own.mutex.unlock(); }
        if (port == null) {
            PipeTask.releaseUnrun(task);
            return;
        }
        let stopped = false;
        let requeued = false;
        if (unsafe { task.news == .OtherClosed }) {
            unsafe { Bun__MessagePort__otherClosed(port, &stopped); }
        } else {
            let yctx = YieldCtx{ vm: vm, task: task, requeued: false };
            unsafe { Bun__MessagePort__drain(port, @ptrCast(&yctx), pipeYieldCb, &stopped); }
            requeued = yctx.requeued;
        }
        unsafe { Bun__StrongMessagePort__release(port); }
        if (!requeued) {
            PipeTask.releaseUnrun(task);
        }
        if (stopped) {
            unsafe { Bun__Stopped__throw(global); }
            return error.Stopped;
        }
    }
}
