// Source: bun-v1.5.0 src/runtime/api/bundle_thread.rs | Eco: bun-only

//! The threads that run the `Bun.build()` calls of the process, one after the other.
//!
//! The plugins of a build may wait for a build in the queue. Once `watch` finds that likely,
//! that one starts on another thread. Even then only the build that has the turn works.

pub type BundleTaskPtr = *!?;
pub type BundleJsPtr = *!?;
pub type TicketHandle = u64;
pub type VmHandle = u64;
pub type VirtualMachinePtr = *!?;
pub type UwsLoopPtr = *!?;
pub type KillSwitchHandle = *!?;
pub type MutexHandle = *!?;
pub type CondHandle = *!?;
pub type Generation = u64;

/// How long the plugins may be silent if a build is likely ahead of one that it needs.
pub const SHORT_PATIENCE_NS: u64 = 100_000_000;
/// The same if that is less likely, the first time.
pub const LONG_PATIENCE_NS: u64 = 1_000_000_000;
pub const WATCH_MIN_PAUSE_NS: u64 = 2_000_000;
pub const WATCH_MAX_PAUSE_NS: u64 = 50_000_000;
pub const WATCHER_STACK_SIZE: u32 = 2 * 1024 * 1024;

@c pub struct ClaimsRaw {
    has_plugins: bool,
    plugins_addr: usize,
    uses_checker: bool,
    waits_in_checker: bool,
}

@c pub struct Order {
    call: u64,
    queued: u64,
    has_patience: bool,
    patience_ns: u64,
}

@c pub struct QueuedBuild {
    task: BundleTaskPtr,
    js_addr: usize,
    ticket: TicketHandle,
    vm: VmHandle,
    order: Order,
}

pub enum Probe: u8 {
    NotSent = 0,
    Sent = 1,
    FoundBusy = 2,
    FoundIdle = 3,
}

pub enum Stuck: u8 {
    No = 0,
    Maybe = 1,
    Yes = 2,
}

pub @c {
    fn Bun__BundleThread__vecAlloc(elem_size: usize, cap: usize): *!?;
    fn Bun__BundleThread__vecFree(ptr: *!?, elem_size: usize, cap: usize);

    fn Bun__BundleThread__stateLock();
    fn Bun__BundleThread__stateUnlock();
    fn Bun__BundleThread__idleSignal();
    fn Bun__BundleThread__idleWait();
    fn Bun__BundleThread__watchSignal();
    fn Bun__BundleThread__watchWait();
    fn Bun__BundleThread__watchTimedWait(timeout_ns: u64): bool;
    fn Bun__BundleThread__turnBroadcast();
    fn Bun__BundleThread__turnWait();

    fn Bun__BundleThread__progressLoad(): u64;
    fn Bun__BundleThread__progressInc(): u64;
    fn Bun__BundleThread__nowNs(): u64;

    fn Bun__BundleThread__seatWaitsLock(seat: *Seat!);
    fn Bun__BundleThread__seatWaitsUnlock(seat: *Seat!);
    fn Bun__BundleThread__seatAlloc(uws_loop: UwsLoopPtr): (*Seat!)?;

    fn Bun__BundleThread__spawnWorker(stack_size: u32): bool;
    fn Bun__BundleThread__spawnWatcher(stack_size: u32): bool;
    fn Bun__BundleThread__workerStackSize(): u32;
    fn Bun__BundleThread__configureNamedThread(name: [*:0]const u8!);

    fn Bun__BundleThread__taskClaims(task: BundleTaskPtr): ClaimsRaw;
    fn Bun__BundleThread__taskJsAddr(task: BundleTaskPtr): usize;
    fn Bun__BundleThread__taskFailToStart(task: BundleTaskPtr, ticket: TicketHandle, err_msg: [*:0]const u8!);
    fn Bun__BundleThread__taskRun(task: BundleTaskPtr, ticket: TicketHandle, seat: *Seat!, generation: Generation);

    fn Bun__BundleThread__vmTicket(vm: VirtualMachinePtr): TicketHandle;
    fn Bun__BundleThread__vmHandle(vm: VirtualMachinePtr): VmHandle;
    fn Bun__BundleThread__vmHasWorkLeftBesides(vm: VirtualMachinePtr, builds: u32): bool;
    fn Bun__BundleThread__vmPostStuckProbe(vm: VmHandle, progress: u64): bool;

    fn Bun__BundleThread__killSwitchCreate(): KillSwitchHandle;
    fn Bun__BundleThread__killSwitchClone(ks: KillSwitchHandle): KillSwitchHandle;
    fn Bun__BundleThread__killSwitchStop(ks: KillSwitchHandle);
    fn Bun__BundleThread__killSwitchDrop(ks: KillSwitchHandle);

    fn Bun__Uws__tryGetLoop(): UwsLoopPtr;
    fn Bun__Uws__wakeupLoop(loop_ptr: UwsLoopPtr);
    fn Bun__Jsc__destroyBytecodeCacheVm();
    fn Bun__Mimalloc__collect(force: bool);
}

/// What a build cannot share with another started build.
pub struct Claims {
    has_plugins: bool = false,
    plugins_addr: usize = 0,
    uses_checker: bool = false,
    waits_in_checker: bool = false,

    static fn of(task: BundleTaskPtr): Claims {
        const raw = unsafe { Bun__BundleThread__taskClaims(task) };
        return Claims{
            has_plugins: raw.has_plugins,
            plugins_addr: raw.plugins_addr,
            uses_checker: raw.uses_checker,
            waits_in_checker: raw.waits_in_checker,
        };
    }

    fn canOverlap(other: Claims): bool {
        const plugins_ok = !_.has_plugins || !other.has_plugins || _.plugins_addr != other.plugins_addr;
        return plugins_ok
            && !(_.waits_in_checker && other.uses_checker)
            && !(other.waits_in_checker && _.uses_checker);
    }
}

/// Per-worker-thread state for the build it currently runs.
@c pub struct Seat {
    cancelled: std.atomic.Value(bool),
    uws_loop: UwsLoopPtr,
    waits_count: u32,
    answers_on_the_way: std.atomic.Value(u32),

    fn addr(): usize {
        return unsafe { @intFromPtr(_) };
    }

    fn hasTurn(): bool {
        const guard = StateLockGuard.acquire();
        * = guard.locked;
        return g_state.turnFront() == _.addr();
    }

    /// A cancelled build goes without: its VM does not wait behind other VMs' builds.
    fn takeTurnLocked() {
        const my_addr = _.addr();
        g_state.turnPushBack(my_addr);
        while (g_state.turnFront() != my_addr) {
            if (_.cancelled.load(.seq_cst)) {
                g_state.turnRemove(my_addr);
                return;
            }
            unsafe { Bun__BundleThread__turnWait(); }
        }
    }

    fn giveUpTurnLocked() {
        g_state.turnRemove(_.addr());
        * = unsafe { Bun__BundleThread__progressInc() };
        if (g_state.turn_len > 0) {
            unsafe { Bun__BundleThread__turnBroadcast(); }
        }
    }

    fn waitBegins(*_) {
        unsafe { Bun__BundleThread__seatWaitsLock(_); }
        _.waits_count += 1;
        const first = _.waits_count == 1;
        unsafe { Bun__BundleThread__seatWaitsUnlock(_); }
        if (first) {
            const guard = StateLockGuard.acquire();
            * = guard.locked;
            _.giveUpTurnLocked();
            g_state.ensureWatcher();
        }
    }

    fn waitEnds(*_) {
        unsafe { Bun__BundleThread__seatWaitsLock(_); }
        _.waits_count -= 1;
        const done = _.waits_count == 0;
        unsafe { Bun__BundleThread__seatWaitsUnlock(_); }
        if (done) {
            const guard = StateLockGuard.acquire();
            * = guard.locked;
            _.takeTurnLocked();
        }
    }

    fn answerSent(*_) {
        * = _.answers_on_the_way.fetchAdd(1, .seq_cst);
        * = unsafe { Bun__BundleThread__progressInc() };
    }

    fn answerTaken(*_) {
        * = _.answers_on_the_way.fetchSub(1, .seq_cst);
    }
}

/// RAII guard for global scheduler state mutex.
struct StateLockGuard {
    locked: bool = false,

    static fn acquire(): StateLockGuard {
        unsafe { Bun__BundleThread__stateLock(); }
        return StateLockGuard{ locked: true };
    }

    fn unlock(*_) {
        if (_.locked) {
            _.locked = false;
            unsafe { Bun__BundleThread__stateUnlock(); }
        }
    }

    ~init() {
        _.unlock();
    }
}

struct Started {
    js_addr: usize,
    content_mappers: KillSwitchHandle,
    seat: *Seat!,
    claims: Claims,
    vm: VmHandle,
    order: Order,
    probe: Probe,
}

/// Owned dynamic array of `QueuedBuild`s for error-path teardown outside the lock.
struct FailedQueue {
    ptr: ([*]QueuedBuild!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn empty(): FailedQueue {
        return FailedQueue{};
    }

    fn push(*_, item: QueuedBuild) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 4 else _.cap * 2;
            const mem = unsafe { Bun__BundleThread__vecAlloc(@sizeOf(QueuedBuild), new_cap) };
            if (mem == null) return;
            let dst: [*]QueuedBuild! = unsafe { @ptrCast(@alignCast(mem.?)) };
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { Bun__BundleThread__vecFree(@ptrCast(old), @sizeOf(QueuedBuild), _.cap); }
            }
            _.ptr = dst;
            _.cap = new_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = item; }
            _.len += 1;
        }
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { Bun__BundleThread__vecFree(@ptrCast(p), @sizeOf(QueuedBuild), _.cap); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

/// Owned list of VM handles to probe outside the lock.
struct VmProbeList {
    ptr: ([*]VmHandle!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn empty(): VmProbeList {
        return VmProbeList{};
    }

    fn contains(vm: VmHandle): bool {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                if (unsafe { p[i] } == vm) return true;
            }
        }
        return false;
    }

    fn pushUnique(*_, vm: VmHandle) {
        if (_.contains(vm)) return;
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 4 else _.cap * 2;
            const mem = unsafe { Bun__BundleThread__vecAlloc(@sizeOf(VmHandle), new_cap) };
            if (mem == null) return;
            let dst: [*]VmHandle! = unsafe { @ptrCast(@alignCast(mem.?)) };
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { Bun__BundleThread__vecFree(@ptrCast(old), @sizeOf(VmHandle), _.cap); }
            }
            _.ptr = dst;
            _.cap = new_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = vm; }
            _.len += 1;
        }
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { Bun__BundleThread__vecFree(@ptrCast(p), @sizeOf(VmHandle), _.cap); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

struct SchedulerState {
    parked_ptr: ([*]u64!)? = null,
    parked_len: usize = 0,
    parked_cap: usize = 0,

    clock: u64 = 0,

    queue_ptr: ([*]QueuedBuild!)? = null,
    queue_len: usize = 0,
    queue_cap: usize = 0,

    started_ptr: ([*]Started!)? = null,
    started_len: usize = 0,
    started_cap: usize = 0,

    turn_ptr: ([*]usize!)? = null,
    turn_len: usize = 0,
    turn_cap: usize = 0,

    idle_threads: u32 = 0,
    has_watcher: bool = false,
    are_started_stuck: Stuck = .No,
    generation: Generation = 0,

    fn tickClock(*_): u64 {
        _.clock += 1;
        return _.clock;
    }

    fn parkedPush(*_, call: u64) {
        if (_.parked_len == _.parked_cap) {
            const new_cap: usize = if (_.parked_cap == 0) 8 else _.parked_cap * 2;
            const mem = unsafe { Bun__BundleThread__vecAlloc(@sizeOf(u64), new_cap) };
            if (mem == null) return;
            let dst: [*]u64! = unsafe { @ptrCast(@alignCast(mem.?)) };
            if (old := _.parked_ptr) {
                let i: usize = 0;
                while (i < _.parked_len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { Bun__BundleThread__vecFree(@ptrCast(old), @sizeOf(u64), _.parked_cap); }
            }
            _.parked_ptr = dst;
            _.parked_cap = new_cap;
        }
        if (_.parked_ptr != null) {
            let p = _.parked_ptr.?;
            unsafe { p[_.parked_len] = call; }
            _.parked_len += 1;
        }
    }

    fn parkedRemove(*_, call: u64) {
        if (_.parked_ptr != null) {
            let p = _.parked_ptr.?;
            let i: usize = 0;
            while (i < _.parked_len) : (i += 1) {
                if (unsafe { p[i] } == call) {
                    const last = _.parked_len - 1;
                    unsafe { p[i] = p[last]; }
                    _.parked_len = last;
                    return;
                }
            }
        }
    }

    fn queuePushBack(*_, item: QueuedBuild) {
        if (_.queue_len == _.queue_cap) {
            const new_cap: usize = if (_.queue_cap == 0) 8 else _.queue_cap * 2;
            const mem = unsafe { Bun__BundleThread__vecAlloc(@sizeOf(QueuedBuild), new_cap) };
            if (mem == null) return;
            let dst: [*]QueuedBuild! = unsafe { @ptrCast(@alignCast(mem.?)) };
            if (old := _.queue_ptr) {
                let i: usize = 0;
                while (i < _.queue_len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { Bun__BundleThread__vecFree(@ptrCast(old), @sizeOf(QueuedBuild), _.queue_cap); }
            }
            _.queue_ptr = dst;
            _.queue_cap = new_cap;
        }
        if (_.queue_ptr != null) {
            let p = _.queue_ptr.?;
            unsafe { p[_.queue_len] = item; }
            _.queue_len += 1;
        }
    }

    fn queueRemoveAt(*_, idx: usize): QueuedBuild {
        let p = _.queue_ptr.?;
        const out = unsafe { p[idx] };
        let i = idx;
        while (i + 1 < _.queue_len) : (i += 1) {
            unsafe { p[i] = p[i + 1]; }
        }
        _.queue_len -= 1;
        return out;
    }

    fn startedPush(*_, item: Started) {
        if (_.started_len == _.started_cap) {
            const new_cap: usize = if (_.started_cap == 0) 4 else _.started_cap * 2;
            const mem = unsafe { Bun__BundleThread__vecAlloc(@sizeOf(Started), new_cap) };
            if (mem == null) return;
            let dst: [*]Started! = unsafe { @ptrCast(@alignCast(mem.?)) };
            if (old := _.started_ptr) {
                let i: usize = 0;
                while (i < _.started_len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { Bun__BundleThread__vecFree(@ptrCast(old), @sizeOf(Started), _.started_cap); }
            }
            _.started_ptr = dst;
            _.started_cap = new_cap;
        }
        if (_.started_ptr != null) {
            let p = _.started_ptr.?;
            unsafe { p[_.started_len] = item; }
            _.started_len += 1;
        }
    }

    fn startedRemoveBySeat(*_, seat_addr: usize) {
        if (_.started_ptr != null) {
            let p = _.started_ptr.?;
            let dst: usize = 0;
            let i: usize = 0;
            while (i < _.started_len) : (i += 1) {
                const it = unsafe { p[i] };
                if (it.seat.addr() == seat_addr) {
                    unsafe { Bun__BundleThread__killSwitchDrop(it.content_mappers); }
                } else {
                    unsafe { p[dst] = it; }
                    dst += 1;
                }
            }
            _.started_len = dst;
        }
    }

    fn turnFront(): usize {
        if (_.turn_len == 0) return 0;
        if (p := _.turn_ptr) return unsafe { p[0] };
        return 0;
    }

    fn turnPushBack(*_, seat_addr: usize) {
        if (_.turn_len == _.turn_cap) {
            const new_cap: usize = if (_.turn_cap == 0) 4 else _.turn_cap * 2;
            const mem = unsafe { Bun__BundleThread__vecAlloc(@sizeOf(usize), new_cap) };
            if (mem == null) return;
            let dst: [*]usize! = unsafe { @ptrCast(@alignCast(mem.?)) };
            if (old := _.turn_ptr) {
                let i: usize = 0;
                while (i < _.turn_len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { Bun__BundleThread__vecFree(@ptrCast(old), @sizeOf(usize), _.turn_cap); }
            }
            _.turn_ptr = dst;
            _.turn_cap = new_cap;
        }
        if (_.turn_ptr != null) {
            let p = _.turn_ptr.?;
            unsafe { p[_.turn_len] = seat_addr; }
            _.turn_len += 1;
        }
    }

    fn turnRemove(*_, seat_addr: usize) {
        if (_.turn_ptr != null) {
            let p = _.turn_ptr.?;
            let dst: usize = 0;
            let i: usize = 0;
            while (i < _.turn_len) : (i += 1) {
                const v = unsafe { p[i] };
                if (v != seat_addr) {
                    unsafe { p[dst] = v; }
                    dst += 1;
                }
            }
            _.turn_len = dst;
        }
    }

    fn canStartQueued(queued: QueuedBuild): bool {
        const claims = Claims.of(queued.task);
        if (sp := _.started_ptr) {
            let i: usize = 0;
            while (i < _.started_len) : (i += 1) {
                const it = unsafe { sp[i] };
                if (!it.claims.canOverlap(claims)) return false;
            }
        }
        return true;
    }

    fn wasOvertaken(queued: QueuedBuild): bool {
        const ord = queued.order;
        if (sp := _.started_ptr) {
            let i: usize = 0;
            while (i < _.started_len) : (i += 1) {
                const it = unsafe { sp[i] };
                if (ord.call < it.order.call && (ord.queued > it.order.queued || _.are_started_stuck == .Maybe)) {
                    return true;
                }
            }
        }
        return false;
    }

    fn likeliestWaitedFor(): usize? {
        if (qp := _.queue_ptr) {
            let i: usize = 0;
            while (i < _.queue_len) : (i += 1) {
                const q = unsafe { qp[i] };
                if (_.wasOvertaken(q) && _.canStartQueued(q)) return i;
            }
            let r = _.queue_len;
            while (r > 0) {
                r -= 1;
                const q = unsafe { qp[r] };
                if (_.canStartQueued(q)) return r;
            }
        }
        return null;
    }

    fn nextIndex(): usize? {
        if (_.started_len == 0) {
            return if (_.queue_len > 0) 0 else null;
        }
        if (_.are_started_stuck == .No) return null;
        return _.likeliestWaitedFor();
    }

    fn takeNext(*_): QueuedBuild? {
        const idx_opt = _.nextIndex();
        _.are_started_stuck = .No;
        if (idx_opt == null) return null;
        const idx = idx_opt.?;
        let next = _.queueRemoveAt(idx);
        if (idx != 0 && !next.order.has_patience) {
            next.order.has_patience = true;
            next.order.patience_ns = LONG_PATIENCE_NS;
        }
        return next;
    }

    fn findThreadForNext(*_): bool {
        if (_.nextIndex() == null) return true;
        if (_.idle_threads == 0) {
            const stack = unsafe { Bun__BundleThread__workerStackSize() };
            if (!unsafe { Bun__BundleThread__spawnWorker(stack) }) return false;
            _.idle_threads = 1;
        }
        unsafe { Bun__BundleThread__idleSignal(); }
        return true;
    }

    fn doStartedWait(): bool {
        if (_.turn_len > 0) return false;
        if (sp := _.started_ptr) {
            let i: usize = 0;
            while (i < _.started_len) : (i += 1) {
                const it = unsafe { sp[i] };
                if (it.seat.answers_on_the_way.load(.seq_cst) != 0) return false;
            }
        }
        return true;
    }

    fn forgetFindings(*_) {
        if (_.started_ptr != null) {
            let sp = _.started_ptr.?;
            let i: usize = 0;
            while (i < _.started_len) : (i += 1) {
                if (unsafe { sp[i].probe } != .Sent) {
                    unsafe { sp[i].probe = .NotSent; }
                }
            }
        }
    }

    fn ensureWatcher(*_) {
        if (!_.has_watcher && _.turn_len == 0 && _.started_len > 0 && _.queue_len > 0) {
            _.has_watcher = unsafe { Bun__BundleThread__spawnWatcher(WATCHER_STACK_SIZE) };
        }
    }
}

let g_state: SchedulerState = SchedulerState{};

fn failNextLocked(guard: *StateLockGuard, err_msg: [*:0]const u8!) {
    if (g_state.are_started_stuck == .Maybe) {
        g_state.are_started_stuck = .No;
    }
    let failed = FailedQueue.empty();
    while (g_state.idle_threads == 0) {
        const next_opt = g_state.takeNext();
        if (next_opt == null) break;
        failed.push(next_opt.?);
    }
    * = unsafe { Bun__BundleThread__progressInc() };
    guard.unlock();
    if (p := failed.ptr) {
        let i: usize = 0;
        while (i < failed.len) : (i += 1) {
            const item = unsafe { p[i] };
            unsafe { Bun__BundleThread__taskFailToStart(item.task, item.ticket, err_msg); }
        }
    }
}

/// Park a `Bun.build()` call waiting for `setup()`, returning its call sequence number.
pub fn park(): u64 {
    const guard = StateLockGuard.acquire();
    * = guard.locked;
    const call = g_state.tickClock();
    g_state.parkedPush(call);
    return call;
}

pub fn unpark(call: u64) {
    const guard = StateLockGuard.acquire();
    * = guard.locked;
    g_state.parkedRemove(call);
}

pub fn enqueue(task: BundleTaskPtr, vm: VirtualMachinePtr, call_opt: u64?) {
    const ticket = unsafe { Bun__BundleThread__vmTicket(vm) };
    const handle = unsafe { Bun__BundleThread__vmHandle(vm) };
    let guard = StateLockGuard.acquire();
    const queued = g_state.tickClock();
    const call = call_opt ?? queued;

    let has_patience = false;
    let patience_ns: u64 = LONG_PATIENCE_NS;
    if (pp := g_state.parked_ptr) {
        let i: usize = 0;
        while (i < g_state.parked_len) : (i += 1) {
            const candidate: u64 = if (unsafe { pp[i] } < call) SHORT_PATIENCE_NS else LONG_PATIENCE_NS;
            if (!has_patience || candidate < patience_ns) {
                has_patience = true;
                patience_ns = candidate;
            }
        }
    }

    g_state.queuePushBack(QueuedBuild{
        task: task,
        js_addr: unsafe { Bun__BundleThread__taskJsAddr(task) },
        ticket: ticket,
        vm: handle,
        order: Order{
            call: call,
            queued: queued,
            has_patience: has_patience,
            patience_ns: patience_ns,
        },
    });
    g_state.ensureWatcher();
    unsafe { Bun__BundleThread__watchSignal(); }
    if (!g_state.findThreadForNext()) {
        failNextLocked(&guard, "Failed to spawn Bundler thread");
    }
}

pub fn takeUnstarted(js: BundleJsPtr): QueuedBuild? {
    const guard = StateLockGuard.acquire();
    * = guard.locked;
    const target = unsafe { @intFromPtr(js) };
    if (qp := g_state.queue_ptr) {
        let r = g_state.queue_len;
        while (r > 0) {
            r -= 1;
            if (unsafe { qp[r].js_addr } == target) {
                return g_state.queueRemoveAt(r);
            }
        }
    }
    return null;
}

pub fn cancelIfStarted(js: BundleJsPtr) {
    const guard = StateLockGuard.acquire();
    * = guard.locked;
    const js_addr = unsafe { @intFromPtr(js) };
    if (sp := g_state.started_ptr) {
        let i: usize = 0;
        while (i < g_state.started_len) : (i += 1) {
            const it = unsafe { sp[i] };
            if (it.js_addr == js_addr) {
                it.seat.cancelled.store(true, .seq_cst);
                unsafe { Bun__BundleThread__killSwitchStop(it.content_mappers); }
                unsafe { Bun__Uws__wakeupLoop(it.seat.uws_loop); }
            }
        }
    }
    unsafe { Bun__BundleThread__turnBroadcast(); }
}

pub fn contentMappersForSeat(seat: *const Seat!): KillSwitchHandle {
    const guard = StateLockGuard.acquire();
    * = guard.locked;
    const seat_addr = unsafe { @intFromPtr(seat) };
    if (sp := g_state.started_ptr) {
        let i: usize = 0;
        while (i < g_state.started_len) : (i += 1) {
            const it = unsafe { sp[i] };
            if (it.seat.addr() == seat_addr) {
                return unsafe { Bun__BundleThread__killSwitchClone(it.content_mappers) };
            }
        }
    }
    return unsafe { Bun__BundleThread__killSwitchCreate() };
}

pub struct StuckBuildsProbe {
    progress: u64,

    fn run(vm: VirtualMachinePtr) {
        const handle = unsafe { Bun__BundleThread__vmHandle(vm) };
        const guard = StateLockGuard.acquire();
        * = guard.locked;
        let builds: u32 = 0;
        if (qp := g_state.queue_ptr) {
            let i: usize = 0;
            while (i < g_state.queue_len) : (i += 1) {
                if (unsafe { qp[i].vm } == handle) builds += 1;
            }
        }
        if (sp := g_state.started_ptr) {
            let i: usize = 0;
            while (i < g_state.started_len) : (i += 1) {
                if (unsafe { sp[i].vm } == handle) builds += 1;
            }
        }
        let found: Probe = .FoundIdle;
        if (unsafe { Bun__BundleThread__progressLoad() } != _.progress) {
            found = .NotSent;
        } else if (unsafe { Bun__BundleThread__vmHasWorkLeftBesides(vm, builds) }) {
            found = .FoundBusy;
        } else {
            unsafe { Bun__BundleThread__watchSignal(); }
            found = .FoundIdle;
        }
        if (g_state.started_ptr != null) {
            let sp = g_state.started_ptr.?;
            let i: usize = 0;
            while (i < g_state.started_len) : (i += 1) {
                if (unsafe { sp[i].vm } == handle) {
                    unsafe { sp[i].probe = found; }
                }
            }
        }
    }
}

pub fn watchMain() {
    unsafe { Bun__BundleThread__configureNamedThread("Bundler Watcher"); }
    let progress = unsafe { Bun__BundleThread__progressLoad() };
    let quiet_since = unsafe { Bun__BundleThread__nowNs() };
    let guard = StateLockGuard.acquire();

    while (true) {
        while (g_state.queue_len == 0) {
            unsafe { Bun__BundleThread__watchWait(); }
        }
        const elapsed = unsafe { Bun__BundleThread__nowNs() } -| quiet_since;
        let pause = elapsed / 4;
        if (pause < WATCH_MIN_PAUSE_NS) pause = WATCH_MIN_PAUSE_NS;
        if (pause > WATCH_MAX_PAUSE_NS) pause = WATCH_MAX_PAUSE_NS;
        * = unsafe { Bun__BundleThread__watchTimedWait(pause) };

        const progress_now = unsafe { Bun__BundleThread__progressLoad() };
        if (progress_now != progress || !g_state.doStartedWait() || g_state.are_started_stuck != .No) {
            progress = progress_now;
            quiet_since = unsafe { Bun__BundleThread__nowNs() };
            g_state.forgetFindings();
            continue;
        }
        if (g_state.likeliestWaitedFor() == null) continue;

        const quiet_for = unsafe { Bun__BundleThread__nowNs() } -| quiet_since;
        let all_idle = true;
        if (sp := g_state.started_ptr) {
            let i: usize = 0;
            while (i < g_state.started_len) : (i += 1) {
                if (unsafe { sp[i].probe } != .FoundIdle) {
                    all_idle = false;
                    break;
                }
            }
        }
        if (all_idle && g_state.started_len > 0) {
            g_state.are_started_stuck = .Yes;
        } else if (quiet_for >= SHORT_PATIENCE_NS * @as(u64, @intCast(g_state.started_len))) {
            if (g_state.started_ptr != null) {
                let sp = g_state.started_ptr.?;
                let i: usize = 0;
                while (i < g_state.started_len) : (i += 1) {
                    const it = unsafe { sp[i] };
                    if (it.order.has_patience
                        && quiet_for >= it.order.patience_ns
                        && (it.probe == .FoundBusy || it.probe == .FoundIdle))
                    {
                        unsafe { sp[i].order.patience_ns = SHORT_PATIENCE_NS; }
                        g_state.are_started_stuck = .Maybe;
                        break;
                    }
                }
            }
        }
        if (g_state.are_started_stuck != .No) {
            if (!g_state.findThreadForNext()) {
                failNextLocked(&guard, "Failed to spawn Bundler thread");
                guard = StateLockGuard.acquire();
            }
            continue;
        }

        let any_sent = false;
        if (sp := g_state.started_ptr) {
            let i: usize = 0;
            while (i < g_state.started_len) : (i += 1) {
                if (unsafe { sp[i].probe } == .Sent) {
                    any_sent = true;
                    break;
                }
            }
        }
        if (!any_sent) g_state.forgetFindings();

        let to_probe = VmProbeList.empty();
        if (g_state.started_ptr != null) {
            let sp = g_state.started_ptr.?;
            let i: usize = 0;
            while (i < g_state.started_len) : (i += 1) {
                if (unsafe { sp[i].probe } == .NotSent) {
                    unsafe { sp[i].probe = .Sent; }
                    to_probe.pushUnique(unsafe { sp[i].vm });
                }
            }
        }
        guard.unlock();
        if (vp := to_probe.ptr) {
            let i: usize = 0;
            while (i < to_probe.len) : (i += 1) {
                * = unsafe { Bun__BundleThread__vmPostStuckProbe(vp[i], progress) };
            }
        }
        guard = StateLockGuard.acquire();
    }
}

struct NextBuild {
    queued: QueuedBuild,
    generation: Generation,
}

fn startNextLocked(seat: *Seat!): NextBuild {
    let next_opt = g_state.takeNext();
    while (next_opt == null) {
        unsafe { Bun__BundleThread__idleWait(); }
        next_opt = g_state.takeNext();
    }
    const next = next_opt.?;
    g_state.idle_threads -= 1;
    g_state.startedPush(Started{
        js_addr: next.js_addr,
        content_mappers: unsafe { Bun__BundleThread__killSwitchCreate() },
        seat: seat,
        claims: Claims.of(next.task),
        vm: next.vm,
        order: next.order,
        probe: .NotSent,
    });
    seat.cancelled.store(false, .seq_cst);
    g_state.generation +|= 1;
    const gen = g_state.generation;
    seat.takeTurnLocked();
    return NextBuild{ queued: next, generation: gen };
}

fn finishAndRelock(seat: *Seat!): StateLockGuard {
    const guard = StateLockGuard.acquire();
    g_state.startedRemoveBySeat(seat.addr());
    seat.giveUpTurnLocked();
    g_state.idle_threads += 1;
    g_state.ensureWatcher();
    return guard;
}

pub fn threadMain() {
    unsafe { Bun__BundleThread__configureNamedThread("Bundler"); }
    const uws_loop = unsafe { Bun__Uws__tryGetLoop() };
    if (uws_loop == null) {
        let guard = StateLockGuard.acquire();
        g_state.idle_threads -= 1;
        failNextLocked(&guard, "Failed to initialize uWS loop");
        return;
    }

    const seat_opt = unsafe { Bun__BundleThread__seatAlloc(uws_loop) };
    if (seat_opt == null) {
        let guard = StateLockGuard.acquire();
        g_state.idle_threads -= 1;
        failNextLocked(&guard, "Failed to allocate Bundler seat");
        return;
    }
    const seat = seat_opt.?;

    let guard = StateLockGuard.acquire();
    while (true) {
        const next = startNextLocked(seat);
        guard.unlock();
        unsafe { Bun__BundleThread__taskRun(next.queued.task, next.queued.ticket, seat, next.generation); }

        guard = finishAndRelock(seat);
        if (g_state.nextIndex() == null) {
            guard.unlock();
            unsafe { Bun__Jsc__destroyBytecodeCacheVm(); }
            unsafe { Bun__Mimalloc__collect(false); }
            guard = StateLockGuard.acquire();
        }
    }
}
