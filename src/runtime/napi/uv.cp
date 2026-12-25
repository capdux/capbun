// Source: bun-v1.5.0 src/runtime/napi/uv.rs | Eco: bun-only

//! Implements the event loop part of libuv's API for N-API addons:
//! `uv_default_loop`, the `uv_async_t`, `uv_idle_t`, `uv_prepare_t`, `uv_check_t`
//! and `uv_timer_t` handles, `uv_queue_work`, and the `uv_handle_t` functions.
//! Every other `uv_*` symbol is a crash stub (`uv_stubs.cp`) or needs no loop
//! (`uv-polyfills.c`, `uv_windows.cp`). Bun doesn't run a libuv loop, so these
//! functions run on the VM's event loop, following libuv's ABI and threading rules.

import builtin from "builtin";

pub type RawVoidPtr = *!?;
pub type VirtualMachinePtr = *!?;
pub type JSGlobalObjectPtr = *!?;
pub type RuntimeStatePtr = *!?;
pub type VmHandlePtr = *!?;
pub type VmTicketPtr = *!?;
pub type EventLoopScopeHandle = *!?;
pub type MutexHandle = *!?;
pub type HANDLE = *!?;

pub const IS_WINDOWS: bool = builtin.os.tag == .windows;

// libuv error codes matching `bun_sys::UV_E`.
pub const UV_E_INVAL: c_int = 4071;
pub const UV_E_BUSY: c_int = 4082;
pub const UV_E_CANCELED: c_int = 4081;

pub const UV_EINVAL: c_int = -UV_E_INVAL;
pub const UV_EBUSY: c_int = -UV_E_BUSY;
pub const UV_ECANCELED: c_int = -UV_E_CANCELED;

// Indexes into uv.h's `UV_HANDLE_TYPE_MAP` and `UV_REQ_TYPE_MAP`.
pub const UV_ASYNC: c_uint = 1;
pub const UV_CHECK: c_uint = 2;
pub const UV_IDLE: c_uint = 6;
pub const UV_PREPARE: c_uint = 9;
pub const UV_TIMER: c_uint = 13;
pub const UV_WORK: c_uint = 7;

// Same `flags` value as libuv (src/uv-common.h).
pub const UV_HANDLE_CLOSING: c_uint = 0x01;

// `sizeof` and `offsetof` values of the 64-bit headers. `uv-polyfills.c` asserts the same values.
pub const LAYOUT_HANDLE_SIZE: usize = 96;
pub const LAYOUT_ASYNC_CB_OFFSET: usize = if (IS_WINDOWS) 208 else 96;
pub const LAYOUT_ASYNC_SIZE: usize = if (IS_WINDOWS) 224 else 128;
pub const LAYOUT_WATCHER_CB_OFFSET: usize = if (IS_WINDOWS) 112 else 96;
pub const LAYOUT_WATCHER_SIZE: usize = 120;
pub const LAYOUT_TIMER_CB_OFFSET: usize = if (IS_WINDOWS) 152 else 96;
pub const LAYOUT_TIMER_SIZE: usize = if (IS_WINDOWS) 160 else 152;
pub const LAYOUT_REQ_SIZE: usize = if (IS_WINDOWS) 112 else 64;
pub const LAYOUT_WORK_SIZE: usize = if (IS_WINDOWS) 176 else 128;

// RefState bit flags.
pub const REF_STATE_ACTIVE: u8 = 1;
pub const REF_STATE_REFERENCED: u8 = 2;

// EventLoopTimerState constants.
pub const EVENT_LOOP_TIMER_PAUSED: u8 = 0;
pub const EVENT_LOOP_TIMER_ACTIVE: u8 = 1;
pub const EVENT_LOOP_TIMER_TAG_UV_TIMER: u8 = 7;

// INVALID_HANDLE_VALUE on Windows (`-1isize as *mut c_void`).
pub const INVALID_HANDLE_ADDR: usize = @bitCast(@as(isize, -1));

// Platform-conditional array lengths (named constants required by CP array syntax).
const WIN_LOOP_RESERVED_LEN: usize = if (IS_WINDOWS) 6 else 0;
const WIN_LOOP_IOCP_LEN: usize = if (IS_WINDOWS) 1 else 0;
const WIN_ASYNC_RESERVED_LEN: usize = if (IS_WINDOWS) 14 else 0;
const WIN_WATCHER_RESERVED_LEN: usize = if (IS_WINDOWS) 2 else 0;
const UNIX_TIMER_CB_LEN: usize = if (!IS_WINDOWS) 1 else 0;
const WIN_TIMER_RESERVED_LEN: usize = if (IS_WINDOWS) 5 else 0;
const WIN_TIMER_CB_LEN: usize = if (IS_WINDOWS) 1 else 0;
const WIN_REQ_PRIVATE_LEN: usize = if (IS_WINDOWS) 6 else 0;

pub enum DispatchState: u8 {
    /// No dispatch task is queued.
    Idle = 0,
    /// A dispatch task is queued, or the running one will queue another.
    Pending = 1,
}

pub enum WorkState: u32 {
    /// In the thread pool's queue. `uv_cancel` can still cancel it.
    Queued = 0,
    /// `work_cb` has started or finished, so it's too late to cancel.
    Running = 1,
    /// `uv_cancel` canceled it, so `after_work_cb` gets `UV_ECANCELED`.
    Cancelled = 2,
}

pub err JsCallError {
    Thrown,
}

// Callback function pointer types (nullable aliases split per CP_PITFALLS).
pub const UvAsyncCbFn = *const fn (*UvAsync!) callconv(.c) void;
pub type UvAsyncCb = UvAsyncCbFn?;

/// `uv_idle_cb`, `uv_prepare_cb` and `uv_check_cb` all have this signature.
pub const UvWatcherCbFn = *const fn (*UvWatcher!) callconv(.c) void;
pub type UvWatcherCb = UvWatcherCbFn?;

pub const UvTimerCbFn = *const fn (*UvTimer!) callconv(.c) void;
pub type UvTimerCb = UvTimerCbFn?;

pub const UvCloseCbFn = *const fn (*UvHandle!) callconv(.c) void;
pub type UvCloseCb = UvCloseCbFn?;

pub const UvWorkCbFn = *const fn (*UvWork!) callconv(.c) void;
pub type UvWorkCb = UvWorkCbFn?;

pub const UvAfterWorkCbFn = *const fn (*UvWork!, c_int) callconv(.c) void;
pub type UvAfterWorkCb = UvAfterWorkCbFn?;

pub const WorkPoolRunFn = *const fn (*UvWork!, VmTicketPtr) callconv(.c) void;

pub @c {
    /// Returns null while the GC is sweeping. `HandleScopeImpl__close` accepts null.
    fn HandleScopeImpl__open(global: JSGlobalObjectPtr): RawVoidPtr;
    fn HandleScopeImpl__close(global: JSGlobalObjectPtr, scope: RawVoidPtr);

    fn Bun__Uv__alloc(size: usize, alignment: usize): RawVoidPtr;
    fn Bun__Uv__realloc(ptr: RawVoidPtr, old_size: usize, new_size: usize, alignment: usize): RawVoidPtr;
    fn Bun__Uv__free(ptr: RawVoidPtr, size: usize, alignment: usize);

    fn Bun__Uv__mutexCreate(): MutexHandle;
    fn Bun__Uv__mutexDestroy(m: MutexHandle);
    fn Bun__Uv__mutexLock(m: MutexHandle);
    fn Bun__Uv__mutexUnlock(m: MutexHandle);

    fn Bun__Uv__vmGet(): VirtualMachinePtr;
    fn Bun__Uv__vmGetOrNull(): VirtualMachinePtr;
    fn Bun__Uv__vmGetMainThread(): VirtualMachinePtr;
    fn Bun__Uv__vmGlobal(vm: VirtualMachinePtr): JSGlobalObjectPtr;
    fn Bun__Uv__vmScriptAllowed(vm: VirtualMachinePtr): bool;
    fn Bun__Uv__vmClosed(vm: VirtualMachinePtr): bool;
    fn Bun__Uv__vmWorkerRefIsSome(vm: VirtualMachinePtr): bool;
    fn Bun__Uv__vmRuntimeState(vm: VirtualMachinePtr): RuntimeStatePtr;
    fn Bun__Uv__vmRefKeepAlive(vm: VirtualMachinePtr);
    fn Bun__Uv__vmUnrefKeepAlive(vm: VirtualMachinePtr);
    fn Bun__Uv__vmEnterEventLoopScope(vm: VirtualMachinePtr): EventLoopScopeHandle;
    fn Bun__Uv__vmExitEventLoopScope(scope: EventLoopScopeHandle);

    fn Bun__Uv__vmHandleAddKeepAlive(handle: VmHandlePtr, delta: i32);
    fn Bun__Uv__vmHandlePostLoopDispatch(handle: VmHandlePtr): bool;
    fn Bun__Uv__vmHandlePostHandleCloseWithoutWaking(handle: VmHandlePtr): bool;
    fn Bun__Uv__vmHandleWake(handle: VmHandlePtr);
    fn Bun__Uv__vmHandleScriptAllowed(handle: VmHandlePtr): bool;
    fn Bun__Uv__vmHandleTryTicket(handle: VmHandlePtr): VmTicketPtr;
    fn Bun__Uv__vmTicketPostWorkDone(ticket: VmTicketPtr, req: *UvWork!);

    fn Bun__Uv__globalHasException(global: JSGlobalObjectPtr): bool;
    fn Bun__Uv__reportErrorOrTerminate(global: JSGlobalObjectPtr): bool;

    fn Bun__Uv__runtimeStateGet(): RuntimeStatePtr;
    fn Bun__Uv__runtimeStateTryGet(): RuntimeStatePtr;
    fn Bun__Uv__runtimeStateUvLoop(state: RuntimeStatePtr): (*UvLoop!)?;
    fn Bun__Uv__runtimeStateFromUvLoop(loop_ptr: *UvLoop!): RuntimeStatePtr;
    fn Bun__Uv__runtimeStateTimerUpdate(state: RuntimeStatePtr, timer: *const EventLoopTimerRaw!, due_ms: i64);
    fn Bun__Uv__runtimeStateTimerRemove(state: RuntimeStatePtr, timer: *const EventLoopTimerRaw!);

    fn Bun__Uv__timespecNowRealTimeMs(): i64;
    fn Bun__Uv__timespecMsFromNowRealTime(delta_ms: i64): i64;

    fn Bun__Uv__workPoolSchedule(req: *UvWork!, ticket: VmTicketPtr, run_fn: WorkPoolRunFn);
    fn Bun__Uv__workJobSchedule(vm: VirtualMachinePtr, req: *UvWork!);

    fn Bun__Uv__scopedLogPtr(tag_ptr: [*]const u8!, tag_len: usize, ptr: RawVoidPtr);
    fn Bun__Uv__scopedLogWork(ptr: RawVoidPtr, status: c_int);
    fn Bun__Uv__threadYield();
    fn Bun__Uv__rtlDllShutdownInProgress(): bool;

    fn Bun__crash_handler__unsupportedUvFunction(name_ptr: [*]const u8!, name_len: usize): noreturn;
    fn Bun__core__keepSymbol(ptr: RawVoidPtr);
}

// ──────────────────────────────────────────────────────────────────────────
// RAII Guards (CallbackScope, EventLoopScope, Mutex, Owned Vectors)
// ──────────────────────────────────────────────────────────────────────────

/// Holds a handle scope open while an addon's callback runs on the JS thread.
struct CallbackScope {
    global: JSGlobalObjectPtr = null,
    scope: RawVoidPtr = null,

    static fn open(global: JSGlobalObjectPtr): CallbackScope {
        return CallbackScope{
            global: global,
            scope: unsafe { HandleScopeImpl__open(global) },
        };
    }

    ~init() {
        if (_.global != null) {
            unsafe { HandleScopeImpl__close(_.global, _.scope); }
            _.global = null;
            _.scope = null;
        }
    }
}

/// Holds an event loop scope open while an addon watcher or timer callback runs.
struct EventLoopScopeGuard {
    scope: EventLoopScopeHandle = null,

    static fn enter(vm: VirtualMachinePtr): EventLoopScopeGuard {
        return EventLoopScopeGuard{
            scope: unsafe { Bun__Uv__vmEnterEventLoopScope(vm) },
        };
    }

    ~init() {
        if (_.scope != null) {
            unsafe { Bun__Uv__vmExitEventLoopScope(_.scope); }
            _.scope = null;
        }
    }
}

/// RAII mutex lock guard.
struct MutexLockGuard {
    mutex: MutexHandle = null,

    static fn acquire(m: MutexHandle): MutexLockGuard {
        if (m != null) {
            unsafe { Bun__Uv__mutexLock(m); }
        }
        return MutexLockGuard{ mutex: m };
    }

    ~init() {
        if (_.mutex != null) {
            unsafe { Bun__Uv__mutexUnlock(_.mutex); }
            _.mutex = null;
        }
    }
}

/// Tracks whether a handle keeps the loop alive. Like in libuv, it does while it's
/// both started (`uv_is_active`) and ref'd (`uv_has_ref`, the default).
@c pub struct RefState {
    bits: u8 = REF_STATE_REFERENCED,

    static fn init(): RefState {
        return RefState{ bits: REF_STATE_REFERENCED };
    }

    fn has(flag: u8): bool {
        const cur = @atomicLoad(u8, &_.bits, .seq_cst);
        return (cur & flag) != 0;
    }

    /// Returns the change of the loop's keep-alive count (`-1`, `0`, or `+1`).
    fn set(*_, flag: u8, value: bool): i32 {
        while (true) {
            const old = @atomicLoad(u8, &_.bits, .seq_cst);
            const next: u8 = if (value) (old | flag) else (old & ~flag);
            const res = @cmpxchgStrong(u8, &_.bits, old, next, .seq_cst, .seq_cst);
            if (res == null) {
                const both = REF_STATE_ACTIVE | REF_STATE_REFERENCED;
                const old_count: i32 = if (old == both) 1 else 0;
                const new_count: i32 = if (next == both) 1 else 0;
                return new_count - old_count;
            }
        }
        return 0;
    }
}

/// Owned dynamic array of opaque handle pointers with deterministic `~init()`.
@c pub struct HandlePtrVec {
    items: ([*]RawVoidPtr!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn push(*_, ptr: RawVoidPtr) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const elem_size = @sizeOf(RawVoidPtr);
            const raw = if (_.items == null)
                unsafe { Bun__Uv__alloc(new_cap * elem_size, @alignOf(RawVoidPtr)) }
            else
                unsafe { Bun__Uv__realloc(@ptrCast(_.items.?), _.cap * elem_size, new_cap * elem_size, @alignOf(RawVoidPtr)) };
            if (raw == null) return;
            _.items = unsafe { @ptrCast(@alignCast(raw.?)) };
            _.cap = new_cap;
        }
        unsafe { _.items.?[_.len] = ptr; }
        _.len += 1;
    }

    fn prepend(*_, ptr: RawVoidPtr) {
        _.push(ptr);
        if (_.len <= 1 || _.items == null) return;
        let i = _.len - 1;
        while (i > 0) : (i -= 1) {
            unsafe { _.items.?[i] = _.items.?[i - 1]; }
        }
        unsafe { _.items.?[0] = ptr; }
    }

    fn pop(*_): *!? {
        if (_.len == 0 || _.items == null) return null;
        _.len -= 1;
        return unsafe { _.items.?[_.len] };
    }

    fn retainNotEqual(*_, target: RawVoidPtr) {
        if (_.len == 0 || _.items == null) return;
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.len) : (read_idx += 1) {
            const cur = unsafe { _.items.?[read_idx] };
            if (cur != target) {
                if (write_idx != read_idx) {
                    unsafe { _.items.?[write_idx] = cur; }
                }
                write_idx += 1;
            }
        }
        _.len = write_idx;
    }

    fn reverse(*_) {
        if (_.len <= 1 || _.items == null) return;
        let lo: usize = 0;
        let hi: usize = _.len - 1;
        while (lo < hi) {
            const a = unsafe { _.items.?[lo] };
            const b = unsafe { _.items.?[hi] };
            unsafe {
                _.items.?[lo] = b;
                _.items.?[hi] = a;
            }
            lo += 1;
            hi -= 1;
        }
    }

    ~init() {
        if (items := _.items) {
            if (_.cap > 0) {
                unsafe { Bun__Uv__free(@ptrCast(items), _.cap * @sizeOf(RawVoidPtr), @alignOf(RawVoidPtr)); }
            }
            _.items = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

/// A handle that waits for its `close_cb`.
@c pub struct ClosingEntry {
    handle: (*UvHandle!)? = null,
    close_cb: UvCloseCb = null,
}

/// Owned stack of `ClosingEntry` with deterministic `~init()`.
@c pub struct ClosingVec {
    items: ([*]ClosingEntry!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn push(*_, entry: ClosingEntry) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const elem_size = @sizeOf(ClosingEntry);
            const raw = if (_.items == null)
                unsafe { Bun__Uv__alloc(new_cap * elem_size, @alignOf(ClosingEntry)) }
            else
                unsafe { Bun__Uv__realloc(@ptrCast(_.items.?), _.cap * elem_size, new_cap * elem_size, @alignOf(ClosingEntry)) };
            if (raw == null) return;
            _.items = unsafe { @ptrCast(@alignCast(raw.?)) };
            _.cap = new_cap;
        }
        unsafe { _.items.?[_.len] = entry; }
        _.len += 1;
    }

    fn pop(*_): ClosingEntry? {
        if (_.len == 0 || _.items == null) return null;
        _.len -= 1;
        return unsafe { _.items.?[_.len] };
    }

    ~init() {
        if (items := _.items) {
            if (_.cap > 0) {
                unsafe { Bun__Uv__free(@ptrCast(items), _.cap * @sizeOf(ClosingEntry), @alignOf(ClosingEntry)); }
            }
            _.items = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

fn swapHandleVecs(a: *HandlePtrVec, b: *HandlePtrVec) {
    const tmp_items = a.items;
    const tmp_len = a.len;
    const tmp_cap = a.cap;
    a.items = b.items;
    a.len = b.len;
    a.cap = b.cap;
    b.items = tmp_items;
    b.len = tmp_len;
    b.cap = tmp_cap;
}

fn swapClosingVecs(a: *ClosingVec, b: *ClosingVec) {
    const tmp_items = a.items;
    const tmp_len = a.len;
    const tmp_cap = a.cap;
    a.items = b.items;
    a.len = b.len;
    a.cap = b.cap;
    b.items = tmp_items;
    b.len = tmp_len;
    b.cap = tmp_cap;
}

/// `ExitProcess` ends the other threads wherever they are, and then runs the destructors of addons.
fn hasEndedOtherThreads(): bool {
    if (IS_WINDOWS) {
        return unsafe { Bun__Uv__rtlDllShutdownInProgress() };
    }
    return false;
}

/// Lists handles for a walk whose callbacks add and remove handles.
@c pub struct HandleList {
    mutex: MutexHandle = null,
    listed: HandlePtrVec = HandlePtrVec{},
    walking: HandlePtrVec = HandlePtrVec{},
    /// Saves every iteration of the event loop the lock.
    is_empty_flag: u8 = 1,

    static fn init(): HandleList {
        return HandleList{
            mutex: unsafe { Bun__Uv__mutexCreate() },
            listed: HandlePtrVec{},
            walking: HandlePtrVec{},
            is_empty_flag: 1,
        };
    }

    fn updateEmptyFlag(*_) {
        const empty_val: u8 = if (_.listed.isEmpty()) 1 else 0;
        @atomicStore(u8, &_.is_empty_flag, empty_val, .monotonic);
    }

    fn add(*_, ptr: RawVoidPtr) {
        const guard = MutexLockGuard.acquire(_.mutex);
        * = guard.mutex;
        _.listed.push(ptr);
        _.updateEmptyFlag();
    }

    fn prepend(*_, ptr: RawVoidPtr) {
        const guard = MutexLockGuard.acquire(_.mutex);
        * = guard.mutex;
        _.listed.prepend(ptr);
        _.updateEmptyFlag();
    }

    /// Uses retain because a handle that was initialized twice is in the list twice.
    fn remove(*_, ptr: RawVoidPtr) {
        if (hasEndedOtherThreads()) return;
        const guard = MutexLockGuard.acquire(_.mutex);
        * = guard.mutex;
        _.listed.retainNotEqual(ptr);
        _.walking.retainNotEqual(ptr);
        _.updateEmptyFlag();
    }

    fn isEmpty(): bool {
        return @atomicLoad(u8, &_.is_empty_flag, .monotonic) != 0;
    }

    /// Handles added from here on wait for the next walk.
    fn beginWalk(*_) {
        const guard = MutexLockGuard.acquire(_.mutex);
        * = guard.mutex;
        _.listed.reverse();
        swapHandleVecs(&_.listed, &_.walking);
        _.updateEmptyFlag();
    }

    fn walkNext(*_): *!? {
        const guard = MutexLockGuard.acquire(_.mutex);
        * = guard.mutex;
        const next = _.walking.pop();
        if (next != null) {
            _.listed.push(next);
            _.updateEmptyFlag();
        }
        return next;
    }

    /// Handles only remain here after a termination.
    fn endWalk(*_) {
        const guard = MutexLockGuard.acquire(_.mutex);
        * = guard.mutex;
        while (_.walking.len > 0) {
            const item = _.walking.pop();
            if (item != null) _.listed.push(item);
        }
        _.updateEmptyFlag();
    }

    /// On Windows libuv calls back async handles in the order of sends.
    /// Stable insertion sort over `walking` by age ascending (so pop delivers oldest first).
    fn sortWalkingByAsyncAge(*_, send_order: i32) {
        const guard = MutexLockGuard.acquire(_.mutex);
        * = guard.mutex;
        const n = _.walking.len;
        if (n <= 1 || _.walking.items == null) return;
        let i: usize = 1;
        while (i < n) : (i += 1) {
            const key_ptr = unsafe { _.walking.items.?[i] };
            const key_age = asyncHandleAge(key_ptr, send_order);
            let j: usize = i;
            while (j > 0) {
                const prev_ptr = unsafe { _.walking.items.?[j - 1] };
                if (asyncHandleAge(prev_ptr, send_order) <= key_age) break;
                unsafe { _.walking.items.?[j] = prev_ptr; }
                j -= 1;
            }
            unsafe { _.walking.items.?[j] = key_ptr; }
        }
    }

    ~init() {
        if (_.mutex != null) {
            unsafe { Bun__Uv__mutexDestroy(_.mutex); }
            _.mutex = null;
        }
    }
}

/// Lists the started handles of one watcher type. `walk` is libuv's `uv__run_idle` and friends.
@c pub struct WatcherList {
    started: HandleList = HandleList{},

    static fn init(): WatcherList {
        return WatcherList{ started: HandleList.init() };
    }

    fn isEmpty(): bool {
        return _.started.isEmpty();
    }

    fn walk(*_, vm: VirtualMachinePtr) {
        if (_.isEmpty()) return;
        _.started.beginWalk();
        const global = unsafe { Bun__Uv__vmGlobal(vm) };
        while (true) {
            const raw = _.started.walkNext();
            if (raw == null) break;
            const watcher: *UvWatcher! = unsafe { @ptrCast(@alignCast(raw.?)) };
            const cb = unsafe { watcher.cb };
            if (cb == null) continue;
            {
                const ev_scope = EventLoopScopeGuard.enter(vm);
                const cb_scope = CallbackScope.open(global);
                * = ev_scope.scope;
                * = cb_scope.scope;
                unsafe { cb.?(watcher); }
            }
            if (unsafe { Bun__Uv__globalHasException(global) }) {
                if (!unsafe { Bun__Uv__reportErrorOrTerminate(global) }) {
                    break;
                }
            }
        }
        _.started.endWalk();
    }
}

// ──────────────────────────────────────────────────────────────────────────
// uv_loop_t
// ──────────────────────────────────────────────────────────────────────────

/// The part of the loop that any thread can use.
@c pub struct UvLoopShared {
    handle: VmHandlePtr = null,
    dispatch_state: u8 = 0,
    /// Even. The next send gets the number after it.
    send_order: i32 = 0,
    closing_mutex: MutexHandle = null,
    /// A stack, as in libuv.
    closing: ClosingVec = ClosingVec{},

    static fn init(handle: VmHandlePtr): UvLoopShared {
        return UvLoopShared{
            handle: handle,
            dispatch_state: @intFromEnum(DispatchState.Idle),
            send_order: 0,
            closing_mutex: unsafe { Bun__Uv__mutexCreate() },
            closing: ClosingVec{},
        };
    }

    /// Queues the dispatch task unless one is already queued.
    fn scheduleDispatch(*_) {
        const prev = @atomicRmw(u8, &_.dispatch_state, .Xchg, @intFromEnum(DispatchState.Pending), .seq_cst);
        if (prev == @intFromEnum(DispatchState.Idle)) {
            _.postDispatch();
        }
    }

    fn addKeepAlive(*_, delta: i32) {
        if (delta == 0) return;
        const state = unsafe { Bun__Uv__runtimeStateTryGet() };
        let is_same_thread = false;
        if (state != null) {
            if (cur_loop := unsafe { Bun__Uv__runtimeStateUvLoop(state) }) {
                const self_addr = unsafe { @intFromPtr(_) };
                const cur_addr = unsafe { @intFromPtr(&cur_loop.shared) };
                is_same_thread = self_addr == cur_addr;
            }
        }
        if (!is_same_thread) {
            unsafe { Bun__Uv__vmHandleAddKeepAlive(_.handle, delta); }
        } else if (delta > 0) {
            const vm = unsafe { Bun__Uv__vmGet() };
            unsafe { Bun__Uv__vmRefKeepAlive(vm); }
        } else {
            const vm = unsafe { Bun__Uv__vmGet() };
            unsafe { Bun__Uv__vmUnrefKeepAlive(vm); }
        }
    }

    /// Posts the dispatch task. The state is `Pending`, so no other thread posts one.
    fn postDispatch(*_) {
        const posted = unsafe { Bun__Uv__vmHandlePostLoopDispatch(_.handle) };
        if (!posted) {
            // The VM is gone, so drop the callback like a closed libuv loop does.
            @atomicStore(u8, &_.dispatch_state, @intFromEnum(DispatchState.Idle), .seq_cst);
        }
    }

    ~init() {
        if (_.closing_mutex != null) {
            unsafe { Bun__Uv__mutexDestroy(_.closing_mutex); }
            _.closing_mutex = null;
        }
    }
}

/// Backs `uv_loop_t`. Lives as a field of the VM's `RuntimeState`.
@c pub struct UvLoop {
    /// `uv_loop_t.data`. Only the addon reads and writes it. Must be at offset 0 like in uv.h.
    data: RawVoidPtr = null,
    /// Windows padding + `iocp` at offset 56; unused on POSIX.
    win_reserved: [WIN_LOOP_RESERVED_LEN]usize = [0; WIN_LOOP_RESERVED_LEN],
    win_iocp: [WIN_LOOP_IOCP_LEN]HANDLE = [null; WIN_LOOP_IOCP_LEN],
    shared: UvLoopShared = UvLoopShared{},
    /// Async handles that are initialized and not closed.
    asyncs: HandleList = HandleList{},
    /// The `UvWorkJob`s of this thread.
    work_count: u32 = 0,
    /// libuv calls `async_cb` and `after_work_cb` from its poll, so check handles run right after them.
    is_check_due: bool = false,
    /// Handles taken from `UvLoopShared.closing`.
    closing_batch: ClosingVec = ClosingVec{},
    idles: WatcherList = WatcherList{},
    prepares: WatcherList = WatcherList{},
    checks: WatcherList = WatcherList{},

    static fn init(handle: VmHandlePtr): UvLoop {
        let loop_val = UvLoop{
            data: null,
            shared: UvLoopShared.init(handle),
            asyncs: HandleList.init(),
            work_count: 0,
            is_check_due: false,
            closing_batch: ClosingVec{},
            idles: WatcherList.init(),
            prepares: WatcherList.init(),
            checks: WatcherList.init(),
        };
        if (IS_WINDOWS) {
            loop_val.win_iocp[0] = unsafe { @ptrFromInt(INVALID_HANDLE_ADDR) };
        }
        return loop_val;
    }

    /// Runs the idle handles, then the prepare handles. `auto_tick` calls this before
    /// it polls. Returns true if the poll must not block.
    fn beforePoll(*_, vm: VirtualMachinePtr): bool {
        const check_due = _.is_check_due && !_.checks.isEmpty();
        _.is_check_due = false;
        if (_.idles.isEmpty() && _.prepares.isEmpty()) {
            return check_due;
        }
        if (!unsafe { Bun__Uv__vmScriptAllowed(vm) }) {
            return false;
        }
        _.idles.walk(vm);
        _.prepares.walk(vm);
        return check_due || !_.idles.isEmpty();
    }

    /// Runs the check handles. `auto_tick` calls this after it polls.
    fn afterPoll(*_, vm: VirtualMachinePtr) {
        if (!_.checks.isEmpty() && unsafe { Bun__Uv__vmScriptAllowed(vm) }) {
            _.checks.walk(vm);
        }
    }

    fn watchers(*_, type_: c_uint): *WatcherList! {
        if (type_ == UV_IDLE) return unsafe { &_.idles };
        if (type_ == UV_PREPARE) return unsafe { &_.prepares };
        return unsafe { &_.checks };
    }

    /// Returns `vm`'s loop, or null after `VirtualMachine::drop`.
    static fn ofVm(vm: VirtualMachinePtr): (*UvLoop!)? {
        if (vm == null) return null;
        const state = unsafe { Bun__Uv__vmRuntimeState(vm) };
        if (state == null) return null;
        return unsafe { Bun__Uv__runtimeStateUvLoop(state) };
    }

    /// A handle that a `close_cb` closes comes before the others on Windows and after them on POSIX.
    fn popClosing(*_): ClosingEntry? {
        const guard = MutexLockGuard.acquire(_.shared.closing_mutex);
        * = guard.mutex;
        if (IS_WINDOWS) {
            return _.shared.closing.pop();
        }
        if (_.closing_batch.isEmpty()) {
            swapClosingVecs(&_.closing_batch, &_.shared.closing);
        }
        return _.closing_batch.pop();
    }

    /// Runs the task that `scheduleDispatch` posted.
    fn dispatch(*_, vm: VirtualMachinePtr) {
        // A send during the pass posts the next one ahead of what its thread posts later.
        @atomicStore(u8, &_.shared.dispatch_state, @intFromEnum(DispatchState.Idle), .seq_cst);
        // A stopping VM runs callbacks only while it waits for a `work_cb`, which may wait for them.
        const allowed = unsafe { Bun__Uv__vmScriptAllowed(vm) };
        if (allowed || (_.work_count > 0 && completesWorkAtExit(vm))) {
            const global = unsafe { Bun__Uv__vmGlobal(vm) };
            _.runPass(global);
        }
    }

    /// Calls `async_cb` for every handle that was sent, like libuv's `uv__async_io`.
    fn runPass(*_, global: JSGlobalObjectPtr) {
        _.asyncs.beginWalk();
        const send_order = @atomicLoad(i32, &_.shared.send_order, .seq_cst);
        if (IS_WINDOWS) {
            _.asyncs.sortWalkingByAsyncAge(send_order);
        }
        while (true) {
            const raw = _.asyncs.walkNext();
            if (raw == null) break;
            const async_ptr: *UvAsync! = unsafe { @ptrCast(@alignCast(raw.?)) };
            if (IS_WINDOWS && asyncHandleAge(raw, send_order) < 0) {
                continue;
            }
            const prev_pending = unsafe { @atomicRmw(i32, &async_ptr.pending, .Xchg, 0, .seq_cst) };
            if (prev_pending == 0) continue;
            _.is_check_due = true;
            // Acquire/SeqCst barrier pairs with `uv_async_send`.
            * = @atomicLoad(i32, &_.shared.send_order, .seq_cst);
            unsafe { Bun__Uv__scopedLogPtr("uv_async_t: async_cb".ptr, 20, raw); }
            const cb = unsafe { async_ptr.async_cb };
            if (cb != null) {
                const cb_scope = CallbackScope.open(global);
                * = cb_scope.scope;
                unsafe { cb.?(async_ptr); }
            }
            if (unsafe { Bun__Uv__globalHasException(global) }) {
                if (!unsafe { Bun__Uv__reportErrorOrTerminate(global) }) {
                    // For the handles not reached: a `work_cb` may wait for them.
                    _.shared.scheduleDispatch();
                    break;
                }
            }
        }
        _.asyncs.endWalk();
    }
}

comptime {
    if (@offsetOf(UvLoop, "data") != 0) {
        @compileError("UvLoop.data must be at offset 0");
    }
    if (IS_WINDOWS) {
        if (@offsetOf(UvLoop, "win_iocp") != 56) {
            @compileError("UvLoop.win_iocp must be at offset 56 on Windows");
        }
    }
}

/// Taskable release hook for `UvLoop` dispatch task.
pub fn uvLoopReleaseUnrun() {
    const state = unsafe { Bun__Uv__runtimeStateGet() };
    if (loop_ptr := unsafe { Bun__Uv__runtimeStateUvLoop(state) }) {
        let lp = loop_ptr;
        const vm = unsafe { Bun__Uv__vmGet() };
        unsafe { lp.dispatch(vm); }
    }
}

/// Implements `uv_loop_t* uv_default_loop(void)`. Returns the main thread's loop on
/// every thread, even in a Worker, like Node does.
pub export fn uv_default_loop(): (*UvLoop!)? {
    const vm = unsafe { Bun__Uv__vmGetMainThread() };
    if (vm == null) return null;
    return UvLoop.ofVm(vm);
}

/// Returns `vm`'s loop for `node::GetCurrentEventLoop`, the same one
/// `napi_get_uv_event_loop` returns.
pub export fn Bun__VirtualMachine__uvLoop(vm: VirtualMachinePtr): (*UvLoop!)? {
    return UvLoop.ofVm(vm);
}

// ──────────────────────────────────────────────────────────────────────────
// uv_handle_t / uv_async_t
// ──────────────────────────────────────────────────────────────────────────

/// Matches `UV_HANDLE_FIELDS` + `UV_HANDLE_PRIVATE_FIELDS` (uv.h, uv/unix.h, uv/win.h).
/// Addons read `data`, `loop` and `type`. The rest is private.
@c pub struct UvHandle {
    data: RawVoidPtr = null,
    loop_: (*UvLoop!)? = null,
    type_: c_uint = 0,
    /// In the padding after `type`.
    ref_state: RefState = RefState{},
    /// Replaces `close_cb`, `handle_queue`, `u` and `next_closing` (`endgame_next` on Windows).
    reserved: [8]RawVoidPtr = [null; 8],
    flags: c_uint = 0,

    fn isClosing(): bool {
        return (_.flags & UV_HANDLE_CLOSING) != 0;
    }

    fn isActive(): bool {
        return _.ref_state.has(REF_STATE_ACTIVE);
    }

    fn isInitialized(): bool {
        return _.type_ == UV_ASYNC
            || _.type_ == UV_TIMER
            || _.type_ == UV_IDLE
            || _.type_ == UV_PREPARE
            || _.type_ == UV_CHECK;
    }

    fn setActive(*_, active: bool) {
        const delta = _.ref_state.set(REF_STATE_ACTIVE, active);
        if (lp_opt := _.loop_) {
            let lp = lp_opt;
            unsafe { lp.shared.addKeepAlive(delta); }
        }
    }
}

fn setHandleActive(h: *UvHandle!, active: bool) {
    const delta = unsafe { h.ref_state.set(REF_STATE_ACTIVE, active) };
    if (lp_opt := unsafe { h.loop_ }) {
        let lp = lp_opt;
        unsafe { lp.shared.addKeepAlive(delta); }
    }
}

comptime {
    if (@offsetOf(UvHandle, "data") != 0) @compileError("UvHandle.data offset != 0");
    if (@offsetOf(UvHandle, "loop_") != 8) @compileError("UvHandle.loop_ offset != 8");
    if (@offsetOf(UvHandle, "type_") != 16) @compileError("UvHandle.type_ offset != 16");
    if (@offsetOf(UvHandle, "flags") != 88) @compileError("UvHandle.flags offset != 88");
    if (@sizeOf(UvHandle) != LAYOUT_HANDLE_SIZE) @compileError("UvHandle size != 96");
}

fn initHandleHeader(handle: *UvHandle!, loop_ptr: *UvLoop!, type_: c_uint) {
    unsafe {
        handle.loop_ = loop_ptr;
        handle.type_ = type_;
        handle.ref_state = RefState.init();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            handle.reserved[i] = null;
        }
        handle.flags = 0;
    }
}

/// Matches `struct uv_async_s`. Active from init until close.
@c pub struct UvAsync {
    header: UvHandle = UvHandle{},
    win_reserved: [WIN_ASYNC_RESERVED_LEN]usize = [0; WIN_ASYNC_RESERVED_LEN],
    async_cb: UvAsyncCb = null,
    /// Number of senders past their first `pending` check, like libuv's busy counter.
    /// `uv_close` waits for it to reach 0.
    busy: i32 = 0,
    /// A send sets it to its number, the dispatch pass clears it, and `uv_close` sets it permanently.
    pending: i32 = 0,

    /// Called by `uv_close`, like libuv's `uv__async_spin`. Makes later sends return
    /// at their first check and waits for senders already past it.
    fn stopSends(*_) {
        @atomicStore(i32, &_.pending, 1, .seq_cst);
        let spins: u32 = 0;
        while (@atomicLoad(i32, &_.busy, .seq_cst) != 0) {
            spins += 1;
            if ((spins % 1000) == 0) {
                unsafe { Bun__Uv__threadYield(); }
            } else {
                std.atomic.spinLoopHint();
            }
        }
    }
}

comptime {
    if (@offsetOf(UvAsync, "async_cb") != LAYOUT_ASYNC_CB_OFFSET) {
        @compileError("UvAsync.async_cb offset mismatch");
    }
    if (@sizeOf(UvAsync) > LAYOUT_ASYNC_SIZE) {
        @compileError("UvAsync size exceeds layout");
    }
}

fn asyncHandleAge(raw: RawVoidPtr, send_order: i32): i32 {
    if (raw == null) return -2147483648;
    const async_ptr: *UvAsync! = unsafe { @ptrCast(@alignCast(raw.?)) };
    const pending = unsafe { @atomicLoad(i32, &async_ptr.pending, .seq_cst) };
    if (pending == 0) return -2147483648;
    return send_order -% pending;
}

/// Implements `int uv_async_init(uv_loop_t*, uv_async_t*, uv_async_cb)`.
/// The handle starts active and ref'd, like in libuv.
pub export fn uv_async_init(
    loop_ptr: (*UvLoop!)?,
    handle: (*UvAsync!)?,
    async_cb: UvAsyncCb,
): c_int {
    if (loop_ptr == null || handle == null) return UV_EINVAL;
    let lp = loop_ptr.?;
    let h = handle.?;
    unsafe { Bun__Uv__scopedLogPtr("uv_async_t: uv_async_init".ptr, 25, @ptrCast(h)); }
    initHandleHeader(unsafe { &h.header }, lp, UV_ASYNC);
    unsafe {
        if (IS_WINDOWS) {
            let i: usize = 0;
            while (i < 14) : (i += 1) {
                h.win_reserved[i] = 0;
            }
        }
        h.async_cb = async_cb;
        @atomicStore(i32, &h.busy, 0, .seq_cst);
        @atomicStore(i32, &h.pending, 0, .seq_cst);
        setHandleActive(&h.header, true);
        lp.asyncs.add(@ptrCast(h));
    }
    return 0;
}

/// Implements `int uv_async_send(uv_async_t*)`. Any thread can call this.
/// Sends before the next dispatch coalesce into one callback.
pub export fn uv_async_send(handle: (*UvAsync!)?): c_int {
    if (handle == null) return UV_EINVAL;
    const h = handle.?;
    if (unsafe { h.header.type_ } != UV_ASYNC) return UV_EINVAL;
    let lp = unsafe { h.header.loop_ } ?? return UV_EINVAL;

    // Full fence makes caller's writes visible to the callback even if this send only reads `pending`.
    if (unsafe { @atomicLoad(i32, &h.pending, .seq_cst) } != 0) {
        return 0;
    }
    * = unsafe { @atomicRmw(i32, &h.busy, .Add, 1, .seq_cst) };
    const order = unsafe { @atomicRmw(i32, &lp.shared.send_order, .Add, 2, .seq_cst) } | 1;
    const prev = unsafe { @cmpxchgStrong(i32, &h.pending, 0, order, .seq_cst, .seq_cst) };
    if (prev == null) {
        unsafe { lp.shared.scheduleDispatch(); }
    }
    * = unsafe { @atomicRmw(i32, &h.busy, .Sub, 1, .seq_cst) };
    return 0;
}

// ──────────────────────────────────────────────────────────────────────────
// uv_idle_t / uv_prepare_t / uv_check_t
// ──────────────────────────────────────────────────────────────────────────

/// Matches `struct uv_idle_s`, `uv_prepare_s` and `uv_check_s`, which have the same layout in uv.h.
@c pub struct UvWatcher {
    header: UvHandle = UvHandle{},
    win_reserved: [WIN_WATCHER_RESERVED_LEN]usize = [0; WIN_WATCHER_RESERVED_LEN],
    cb: UvWatcherCb = null,
}

comptime {
    if (@offsetOf(UvWatcher, "cb") != LAYOUT_WATCHER_CB_OFFSET) {
        @compileError("UvWatcher.cb offset mismatch");
    }
    if (@sizeOf(UvWatcher) > LAYOUT_WATCHER_SIZE) {
        @compileError("UvWatcher size exceeds layout");
    }
}

fn uvWatcherInit(loop_ptr: (*UvLoop!)?, handle: (*UvWatcher!)?, type_: c_uint): c_int {
    if (loop_ptr == null || handle == null) return UV_EINVAL;
    const lp = loop_ptr.?;
    const h = handle.?;
    unsafe { Bun__Uv__scopedLogPtr("uv_handle_t: watcher_init".ptr, 25, @ptrCast(h)); }
    initHandleHeader(unsafe { &h.header }, lp, type_);
    unsafe {
        if (IS_WINDOWS) {
            h.win_reserved[0] = 0;
            h.win_reserved[1] = 0;
        }
        h.cb = null;
    }
    return 0;
}

fn uvWatcherStart(handle: (*UvHandle!)?, type_: c_uint, cb: UvWatcherCb): c_int {
    if (handle == null) return UV_EINVAL;
    let h = handle.?;
    if (unsafe { h.type_ } != type_) return UV_EINVAL;
    if (unsafe { h.isActive() } || unsafe { h.isClosing() }) return 0;
    if (cb == null) return UV_EINVAL;
    const w: *UvWatcher! = unsafe { @ptrCast(@alignCast(h)) };
    let lp = unsafe { h.loop_ } ?? return UV_EINVAL;
    unsafe {
        w.cb = cb;
        let list = lp.watchers(type_);
        // The most recently started handle runs first: libuv/libuv#3582
        list.started.prepend(@ptrCast(w));
        setHandleActive(h, true);
    }
    return 0;
}

fn uvWatcherStop(handle: (*UvHandle!)?, type_: c_uint): c_int {
    if (handle == null) return UV_EINVAL;
    const h = handle.?;
    if (unsafe { h.type_ } != type_) return UV_EINVAL;
    stopWatcherUnchecked(h);
    return 0;
}

fn stopWatcherUnchecked(h_in: *UvHandle!) {
    let h = h_in;
    if (!unsafe { h.isActive() }) return;
    if (lp_opt := unsafe { h.loop_ }) {
        let lp = lp_opt;
        unsafe {
            let list = lp.watchers(h.type_);
            list.started.remove(@ptrCast(h));
        }
    }
    setHandleActive(h, false);
}

pub export fn uv_idle_init(loop_ptr: (*UvLoop!)?, handle: (*UvWatcher!)?): c_int {
    return uvWatcherInit(loop_ptr, handle, UV_IDLE);
}

pub export fn uv_idle_start(handle: (*UvHandle!)?, cb: UvWatcherCb): c_int {
    return uvWatcherStart(handle, UV_IDLE, cb);
}

pub export fn uv_idle_stop(handle: (*UvHandle!)?): c_int {
    return uvWatcherStop(handle, UV_IDLE);
}

pub export fn uv_prepare_init(loop_ptr: (*UvLoop!)?, handle: (*UvWatcher!)?): c_int {
    return uvWatcherInit(loop_ptr, handle, UV_PREPARE);
}

pub export fn uv_prepare_start(handle: (*UvHandle!)?, cb: UvWatcherCb): c_int {
    return uvWatcherStart(handle, UV_PREPARE, cb);
}

pub export fn uv_prepare_stop(handle: (*UvHandle!)?): c_int {
    return uvWatcherStop(handle, UV_PREPARE);
}

pub export fn uv_check_init(loop_ptr: (*UvLoop!)?, handle: (*UvWatcher!)?): c_int {
    return uvWatcherInit(loop_ptr, handle, UV_CHECK);
}

pub export fn uv_check_start(handle: (*UvHandle!)?, cb: UvWatcherCb): c_int {
    return uvWatcherStart(handle, UV_CHECK, cb);
}

pub export fn uv_check_stop(handle: (*UvHandle!)?): c_int {
    return uvWatcherStop(handle, UV_CHECK);
}

// ──────────────────────────────────────────────────────────────────────────
// uv_timer_t
// ──────────────────────────────────────────────────────────────────────────

/// Minimal ABI mirror of `EventLoopTimer` linked into the VM timer heap.
@c pub struct EventLoopTimerRaw {
    next_ms: i64 = 0,
    state: u8 = EVENT_LOOP_TIMER_PAUSED,
    tag: u8 = EVENT_LOOP_TIMER_TAG_UV_TIMER,
    _pad: [6]u8 = [0; 6],
    heap_index: usize = 0,
}

/// Links a `uv_timer_t` into the timer heap. `dispatch` recovers it from
/// `event_loop_timer` when the timer fires.
@c pub struct UvTimerNode {
    event_loop_timer: EventLoopTimerRaw = EventLoopTimerRaw{},
    timer: (*UvTimer!)? = null,
    home: RuntimeStatePtr = null,

    /// The VM whose heap links the node. Null after it fired or after VM teardown.
    fn homeState(): *!? {
        if (_.event_loop_timer.state == EVENT_LOOP_TIMER_ACTIVE) {
            return _.home;
        }
        return null;
    }

    /// Called after the heap pops the timer. Stops the timer and re-arms a repeating
    /// one before invoking `timer_cb`, so the callback can stop or close the handle.
    static fn onFire(node: *UvTimerNode!, vm: VirtualMachinePtr): void!JsCallError {
        const timer = unsafe { node.timer } ?? return;
        const delta = unsafe { timer.header.ref_state.set(REF_STATE_ACTIVE, false) };
        const state = unsafe { Bun__Uv__runtimeStateGet() };
        if (lp_opt := unsafe { Bun__Uv__runtimeStateUvLoop(state) }) {
            let lp = lp_opt;
            unsafe { lp.shared.addKeepAlive(delta); }
        }
        const repeat_ms = unsafe { timer.repeat_ms };
        if (repeat_ms != 0) {
            armTimer(timer, repeat_ms);
        }
        unsafe { Bun__Uv__scopedLogPtr("uv_timer_t: timer_cb".ptr, 20, @ptrCast(timer)); }
        const cb = getTimerCb(timer);
        const global = unsafe { Bun__Uv__vmGlobal(vm) };
        if (cb != null) {
            const ev_scope = EventLoopScopeGuard.enter(vm);
            const cb_scope = CallbackScope.open(global);
            * = ev_scope.scope;
            * = cb_scope.scope;
            unsafe { cb.?(timer); }
        }
        if (unsafe { Bun__Uv__globalHasException(global) }) {
            return error.Thrown;
        }
    }
}

/// RAII box helper for allocating and freeing `UvTimerNode` without leaks.
struct TimerNodeAlloc {
    node: (*UvTimerNode!)? = null,

    static fn create(timer: *UvTimer!): TimerNodeAlloc {
        const raw = unsafe { Bun__Uv__alloc(@sizeOf(UvTimerNode), @alignOf(UvTimerNode)) };
        if (raw == null) return TimerNodeAlloc{ node: null };
        const ptr: *UvTimerNode! = unsafe { @ptrCast(@alignCast(raw.?)) };
        unsafe {
            ptr.* = UvTimerNode{
                event_loop_timer: EventLoopTimerRaw{
                    next_ms: 0,
                    state: EVENT_LOOP_TIMER_PAUSED,
                    tag: EVENT_LOOP_TIMER_TAG_UV_TIMER,
                },
                timer: timer,
                home: null,
            };
        }
        return TimerNodeAlloc{ node: ptr };
    }

    fn take(*_): (*UvTimerNode!)? {
        const p = _.node;
        _.node = null;
        return p;
    }

    ~init() {
        if (p := _.node) {
            unsafe { Bun__Uv__free(@ptrCast(p), @sizeOf(UvTimerNode), @alignOf(UvTimerNode)); }
            _.node = null;
        }
    }
}

/// Matches `struct uv_timer_s`. Replaces libuv's heap node and deadlines.
@c pub struct UvTimer {
    header: UvHandle = UvHandle{},
    unix_timer_cb: [UNIX_TIMER_CB_LEN]UvTimerCb = [null; UNIX_TIMER_CB_LEN],
    /// Non-null from init to close. An `EventLoopTimer` is too big for the handle.
    node: (*UvTimerNode!)? = null,
    repeat_ms: u64 = 0,
    win_reserved: [WIN_TIMER_RESERVED_LEN]usize = [0; WIN_TIMER_RESERVED_LEN],
    win_timer_cb: [WIN_TIMER_CB_LEN]UvTimerCb = [null; WIN_TIMER_CB_LEN],
}

comptime {
    if (IS_WINDOWS) {
        if (@offsetOf(UvTimer, "win_timer_cb") != LAYOUT_TIMER_CB_OFFSET) {
            @compileError("UvTimer.win_timer_cb offset mismatch");
        }
    } else {
        if (@offsetOf(UvTimer, "unix_timer_cb") != LAYOUT_TIMER_CB_OFFSET) {
            @compileError("UvTimer.unix_timer_cb offset mismatch");
        }
    }
    if (@sizeOf(UvTimer) > LAYOUT_TIMER_SIZE) {
        @compileError("UvTimer size exceeds layout");
    }
}

fn getTimerCb(timer: *UvTimer!): UvTimerCb {
    if (IS_WINDOWS) {
        return unsafe { timer.win_timer_cb[0] };
    }
    return unsafe { timer.unix_timer_cb[0] };
}

fn setTimerCb(timer: *UvTimer!, cb: UvTimerCb) {
    if (IS_WINDOWS) {
        unsafe { timer.win_timer_cb[0] = cb; }
    } else {
        unsafe { timer.unix_timer_cb[0] = cb; }
    }
}

/// Schedules the timer to fire `timeout_ms` from now and marks it started.
fn armTimer(timer: *UvTimer!, timeout_ms: u64) {
    const node = unsafe { timer.node } ?? return;
    let home = unsafe { node.homeState() };
    if (home == null) {
        * = unsafe { timer.header.ref_state.set(REF_STATE_ACTIVE, false) };
        home = unsafe { Bun__Uv__runtimeStateTryGet() };
        if (home == null) {
            if (lp := unsafe { timer.header.loop_ }) {
                home = unsafe { Bun__Uv__runtimeStateFromUvLoop(lp) };
            }
        }
    }
    if (home == null) return;
    const delta = unsafe { timer.header.ref_state.set(REF_STATE_ACTIVE, true) };
    let home_loop = unsafe { Bun__Uv__runtimeStateUvLoop(home) } ?? return;
    if (!unsafe { Bun__Uv__vmHandleScriptAllowed(home_loop.shared.handle) }) {
        return;
    }
    const max_i64: u64 = 0x7FFF_FFFF_FFFF_FFFF;
    const clamped: i64 = if (timeout_ms > max_i64) @intCast(max_i64) else @intCast(timeout_ms);
    const due_ms = unsafe { Bun__Uv__timespecMsFromNowRealTime(clamped) };
    unsafe {
        node.home = home;
        node.event_loop_timer.next_ms = due_ms;
        Bun__Uv__runtimeStateTimerUpdate(home, &node.event_loop_timer, due_ms);
        // Last, because it wakes the loop of another thread.
        home_loop.shared.addKeepAlive(delta);
    }
}

fn stopTimer(timer: *UvTimer!) {
    const delta = unsafe { timer.header.ref_state.set(REF_STATE_ACTIVE, false) };
    const node = unsafe { timer.node } ?? return;
    const home = unsafe { node.homeState() };
    if (home != null) {
        unsafe { Bun__Uv__runtimeStateTimerRemove(home, &node.event_loop_timer); }
        if (hl := unsafe { Bun__Uv__runtimeStateUvLoop(home) }) {
            let home_loop = hl;
            unsafe { home_loop.shared.addKeepAlive(delta); }
        }
    }
}

fn closeTimer(timer: *UvTimer!) {
    stopTimer(timer);
    if (node := unsafe { timer.node }) {
        unsafe { timer.node = null; }
        // Wrap in RAII guard so `~init()` frees the heap node deterministically.
        const guard = TimerNodeAlloc{ node: node };
        * = guard.node;
    }
}

/// Implements `int uv_timer_init(uv_loop_t*, uv_timer_t*)`.
pub export fn uv_timer_init(loop_ptr: (*UvLoop!)?, handle: (*UvTimer!)?): c_int {
    if (loop_ptr == null || handle == null) return UV_EINVAL;
    const lp = loop_ptr.?;
    const h = handle.?;
    unsafe { Bun__Uv__scopedLogPtr("uv_timer_t: uv_timer_init".ptr, 25, @ptrCast(h)); }
    let node_box = TimerNodeAlloc.create(h);
    if (node_box.node == null) return UV_EINVAL;

    initHandleHeader(unsafe { &h.header }, lp, UV_TIMER);
    setTimerCb(h, null);
    unsafe {
        h.node = node_box.take();
        h.repeat_ms = 0;
        if (IS_WINDOWS) {
            let i: usize = 0;
            while (i < 5) : (i += 1) {
                h.win_reserved[i] = 0;
            }
        }
    }
    return 0;
}

/// Implements `int uv_timer_start(uv_timer_t*, uv_timer_cb, uint64_t timeout, uint64_t repeat)`.
/// Restarts a timer that's already started.
pub export fn uv_timer_start(
    handle: (*UvHandle!)?,
    cb: UvTimerCb,
    timeout_ms: u64,
    repeat_ms: u64,
): c_int {
    if (handle == null) return UV_EINVAL;
    const h = handle.?;
    if (unsafe { h.type_ } != UV_TIMER) return UV_EINVAL;
    if (cb == null || unsafe { h.isClosing() }) return UV_EINVAL;
    const timer: *UvTimer! = unsafe { @ptrCast(@alignCast(h)) };
    setTimerCb(timer, cb);
    unsafe { timer.repeat_ms = repeat_ms; }
    armTimer(timer, timeout_ms);
    return 0;
}

/// Implements `int uv_timer_stop(uv_timer_t*)`.
pub export fn uv_timer_stop(handle: (*UvHandle!)?): c_int {
    if (handle == null) return UV_EINVAL;
    const h = handle.?;
    if (unsafe { h.type_ } != UV_TIMER) return UV_EINVAL;
    const timer: *UvTimer! = unsafe { @ptrCast(@alignCast(h)) };
    stopTimer(timer);
    return 0;
}

/// Implements `int uv_timer_again(uv_timer_t*)`. Restarts a repeating timer.
/// Returns `UV_EINVAL` if the timer was never started.
pub export fn uv_timer_again(handle: (*UvHandle!)?): c_int {
    if (handle == null) return UV_EINVAL;
    const h = handle.?;
    if (unsafe { h.type_ } != UV_TIMER) return UV_EINVAL;
    const timer: *UvTimer! = unsafe { @ptrCast(@alignCast(h)) };
    if (getTimerCb(timer) == null) return UV_EINVAL;
    const repeat_ms = unsafe { timer.repeat_ms };
    if (repeat_ms != 0) {
        armTimer(timer, repeat_ms);
    }
    return 0;
}

/// Implements `void uv_timer_set_repeat(uv_timer_t*, uint64_t)`.
pub export fn uv_timer_set_repeat(handle: (*UvHandle!)?, repeat_ms: u64) {
    if (handle == null) return;
    const h = handle.?;
    if (unsafe { h.type_ } != UV_TIMER) return;
    const timer: *UvTimer! = unsafe { @ptrCast(@alignCast(h)) };
    unsafe { timer.repeat_ms = repeat_ms; }
}

/// Implements `uint64_t uv_timer_get_repeat(const uv_timer_t*)`.
pub export fn uv_timer_get_repeat(handle: (*UvHandle!)?): u64 {
    if (handle == null) return 0;
    const h = handle.?;
    if (unsafe { h.type_ } != UV_TIMER) return 0;
    const timer: *UvTimer! = unsafe { @ptrCast(@alignCast(h)) };
    return unsafe { timer.repeat_ms };
}

/// Implements `uint64_t uv_timer_get_due_in(const uv_timer_t*)`.
/// Returns 0 if the timer is due or not started.
pub export fn uv_timer_get_due_in(handle: (*UvHandle!)?): u64 {
    if (handle == null) return 0;
    const h = handle.?;
    if (unsafe { h.type_ } != UV_TIMER || !unsafe { h.isActive() }) return 0;
    const timer: *UvTimer! = unsafe { @ptrCast(@alignCast(h)) };
    const node = unsafe { timer.node } ?? return 0;
    const due_ms = unsafe { node.event_loop_timer.next_ms };
    const now_ms = unsafe { Bun__Uv__timespecNowRealTimeMs() };
    const diff = due_ms -% now_ms;
    if (diff <= 0) return 0;
    return @intCast(diff);
}

/// Implements `uint64_t uv_now(const uv_loop_t*)`. Returns the timer heap's clock in ms.
pub export fn uv_now(loop_ptr: (*const UvLoop!)?): u64 {
    * = loop_ptr;
    const now_ms = unsafe { Bun__Uv__timespecNowRealTimeMs() };
    if (now_ms <= 0) return 0;
    return @intCast(now_ms);
}

/// Implements `void uv_update_time(uv_loop_t*)`. No-op because `uv_now` isn't cached.
pub export fn uv_update_time(loop_ptr: (*UvLoop!)?) {
    * = loop_ptr;
}

// ──────────────────────────────────────────────────────────────────────────
// uv_handle_t (functions that accept any handle type)
// ──────────────────────────────────────────────────────────────────────────

/// Runs `close_cb` one turn after `uv_close`. The callback usually frees the
/// handle, so don't read it afterwards.
pub fn uvHandleRunClose(global: JSGlobalObjectPtr): void!JsCallError {
    const state = unsafe { Bun__Uv__runtimeStateGet() };
    let lp = unsafe { Bun__Uv__runtimeStateUvLoop(state) } ?? return;
    const entry = unsafe { lp.popClosing() } ?? return;
    if (h := entry.handle) {
        unsafe { Bun__Uv__scopedLogPtr("uv_handle_t: close_cb".ptr, 21, @ptrCast(h)); }
        if (cb := entry.close_cb) {
            const cb_scope = CallbackScope.open(global);
            * = cb_scope.scope;
            unsafe { cb(h); }
        }
    }
    if (unsafe { Bun__Uv__globalHasException(global) }) {
        return error.Thrown;
    }
}

/// Taskable release hook for `UvHandle` close task.
pub fn uvHandleReleaseUnrun() {
    const vm = unsafe { Bun__Uv__vmGet() };
    const global = unsafe { Bun__Uv__vmGlobal(vm) };
    uvHandleRunClose(global) catch {};
}

fn setHandleReferenced(handle: (*UvHandle!)?, referenced: bool) {
    if (handle == null) return;
    const h = handle.?;
    if (!unsafe { h.isInitialized() }) return;
    const delta = unsafe { h.ref_state.set(REF_STATE_REFERENCED, referenced) };
    if (unsafe { h.type_ } == UV_TIMER) {
        const timer: *UvTimer! = unsafe { @ptrCast(@alignCast(h)) };
        if (node := unsafe { timer.node }) {
            const home = unsafe { node.homeState() };
            if (home != null) {
                if (hl := unsafe { Bun__Uv__runtimeStateUvLoop(home) }) {
                    let home_loop = hl;
                    unsafe { home_loop.shared.addKeepAlive(delta); }
                }
            }
        }
        return;
    }
    if (lp_opt := unsafe { h.loop_ }) {
        let lp = lp_opt;
        unsafe { lp.shared.addKeepAlive(delta); }
    }
}

/// Implements `void uv_close(uv_handle_t*, uv_close_cb)`. Stops the handle immediately
/// and runs `close_cb` on a later turn, like libuv does. A second close is a no-op.
pub export fn uv_close(handle: (*UvHandle!)?, close_cb: UvCloseCb) {
    if (handle == null || !unsafe { handle.?.isInitialized() }) {
        unsafe { Bun__crash_handler__unsupportedUvFunction("uv_close".ptr, 8); }
    }
    let h = handle.?;
    if (unsafe { h.isClosing() }) return;
    unsafe { h.flags = h.flags | UV_HANDLE_CLOSING; }
    if (hasEndedOtherThreads()) return;
    unsafe { Bun__Uv__scopedLogPtr("uv_handle_t: uv_close".ptr, 21, @ptrCast(h)); }

    let lp = unsafe { h.loop_ } ?? return;
    {
        // Holds back `close_cb`, which can free the handle, if this is not the loop's thread.
        const guard = MutexLockGuard.acquire(unsafe { lp.shared.closing_mutex });
        * = guard.mutex;
        if (close_cb != null) {
            unsafe {
                lp.shared.closing.push(ClosingEntry{
                    handle: h,
                    close_cb: close_cb,
                });
            }
        }
        // The queued task keeps the loop alive until `close_cb` has run.
        * = unsafe { Bun__Uv__vmHandlePostHandleCloseWithoutWaking(lp.shared.handle) };
        const t = unsafe { h.type_ };
        if (t == UV_ASYNC) {
            let a: *UvAsync! = unsafe { @ptrCast(@alignCast(h)) };
            unsafe {
                a.stopSends();
                lp.asyncs.remove(@ptrCast(a));
            }
            setHandleActive(h, false);
        } else if (t == UV_TIMER) {
            const timer: *UvTimer! = unsafe { @ptrCast(@alignCast(h)) };
            closeTimer(timer);
        } else {
            stopWatcherUnchecked(h);
        }
    }
    unsafe { Bun__Uv__vmHandleWake(lp.shared.handle); }
}

/// Implements `void uv_ref(uv_handle_t*)`. Idempotent. Only matters while active.
pub export fn uv_ref(handle: (*UvHandle!)?) {
    setHandleReferenced(handle, true);
}

/// Implements `void uv_unref(uv_handle_t*)`. Idempotent.
pub export fn uv_unref(handle: (*UvHandle!)?) {
    setHandleReferenced(handle, false);
}

/// Implements `int uv_has_ref(const uv_handle_t*)`.
pub export fn uv_has_ref(handle: (*UvHandle!)?): c_int {
    if (handle == null) return 0;
    const h = handle.?;
    if (!unsafe { h.isInitialized() }) return 0;
    return if (unsafe { h.ref_state.has(REF_STATE_REFERENCED) }) 1 else 0;
}

/// Implements `int uv_is_active(const uv_handle_t*)`.
pub export fn uv_is_active(handle: (*UvHandle!)?): c_int {
    if (handle == null) return 0;
    const h = handle.?;
    if (!unsafe { h.isInitialized() }) return 0;
    return if (unsafe { h.isActive() }) 1 else 0;
}

/// Implements `int uv_is_closing(const uv_handle_t*)`.
pub export fn uv_is_closing(handle: (*UvHandle!)?): c_int {
    if (handle == null) return 0;
    const h = handle.?;
    if (!unsafe { h.isInitialized() }) return 0;
    return if (unsafe { h.isClosing() }) 1 else 0;
}

// ──────────────────────────────────────────────────────────────────────────
// uv_req_t / uv_work_t
// ──────────────────────────────────────────────────────────────────────────

/// Matches `UV_REQ_FIELDS` (uv.h), which every request starts with. Addons read `data` and `type`.
@c pub struct UvReq {
    data: RawVoidPtr = null,
    type_: c_uint = 0,
    reserved: [6]RawVoidPtr = [null; 6],
    /// `UV_REQ_PRIVATE_FIELDS`, which is empty in uv/unix.h.
    win_private: [WIN_REQ_PRIVATE_LEN]usize = [0; WIN_REQ_PRIVATE_LEN],
}

comptime {
    if (@offsetOf(UvReq, "data") != 0) @compileError("UvReq.data offset != 0");
    if (@offsetOf(UvReq, "type_") != 8) @compileError("UvReq.type_ offset != 8");
    if (@sizeOf(UvReq) != LAYOUT_REQ_SIZE) @compileError("UvReq size mismatch");
}

/// Matches `struct uv_work_s`. Addons read `loop_`, `work_cb`, and `after_work_cb`.
@c pub struct UvWork {
    header: UvReq = UvReq{},
    loop_: (*UvLoop!)? = null,
    work_cb: UvWorkCb = null,
    after_work_cb: UvAfterWorkCb = null,
    /// A `WorkState`. The pool thread and `uv_cancel` race to change it from `Queued`.
    state: u32 = 0,
}

comptime {
    if (@offsetOf(UvWork, "loop_") != LAYOUT_REQ_SIZE) @compileError("UvWork.loop_ offset mismatch");
    if (@offsetOf(UvWork, "work_cb") != LAYOUT_REQ_SIZE + 8) @compileError("UvWork.work_cb offset mismatch");
    if (@offsetOf(UvWork, "after_work_cb") != LAYOUT_REQ_SIZE + 16) @compileError("UvWork.after_work_cb offset mismatch");
    if (@sizeOf(UvWork) > LAYOUT_WORK_SIZE) @compileError("UvWork size exceeds layout");
}

/// Otherwise a stopping VM does not call `after_work_cb`, and the addon's request leaks.
fn completesWorkAtExit(vm: VirtualMachinePtr): bool {
    return IS_WINDOWS && unsafe { Bun__Uv__vmWorkerRefIsSome(vm) };
}

/// The request that `uv_queue_work` queued, kept alive by the addon until `after_work_cb` has run.
pub struct WorkRef {
    req: *UvWork!,

    fn run() {
        const queued = @intFromEnum(WorkState.Queued);
        const running = @intFromEnum(WorkState.Running);
        const prev = unsafe { @cmpxchgStrong(u32, &_.req.state, queued, running, .seq_cst, .seq_cst) };
        if (prev == null) {
            if (cb := unsafe { _.req.work_cb }) {
                unsafe { cb(_.req); }
            }
        }
    }

    fn complete(move _, global: JSGlobalObjectPtr): void!JsCallError {
        const running = @intFromEnum(WorkState.Running);
        const prev = unsafe { @atomicRmw(u32, &_.req.state, .Xchg, running, .seq_cst) };
        const status: c_int = if (prev == @intFromEnum(WorkState.Cancelled)) UV_ECANCELED else 0;
        const cb = unsafe { _.req.after_work_cb };
        const req_ptr = _.req;
        unsafe { Bun__Uv__scopedLogWork(@ptrCast(req_ptr), status); }
        const state = unsafe { Bun__Uv__runtimeStateGet() };
        if (lp := unsafe { Bun__Uv__runtimeStateUvLoop(state) }) {
            unsafe { lp.is_check_due = true; }
        }
        // The callback usually frees the request.
        if (cb != null) {
            const cb_scope = CallbackScope.open(global);
            * = cb_scope.scope;
            unsafe { cb.?(req_ptr, status); }
        }
        if (unsafe { Bun__Uv__globalHasException(global) }) {
            return error.Thrown;
        }
    }

    fn releaseWork(move _) {
        const vm = unsafe { Bun__Uv__vmGet() };
        if (completesWorkAtExit(vm)) {
            const global = unsafe { Bun__Uv__vmGlobal(vm) };
            const w = WorkRef{ req: _.req };
            w.complete(global) catch {};
        }
    }

    /// For a thread without a VM, which cannot make a `Job`.
    fn scheduleFor(move _, vm_handle: VmHandlePtr): c_int {
        const ticket = unsafe { Bun__Uv__vmHandleTryTicket(vm_handle) };
        if (ticket == null) return UV_ECANCELED;
        unsafe {
            Bun__Uv__vmHandleAddKeepAlive(vm_handle, 1);
            Bun__Uv__workPoolSchedule(_.req, ticket, @ptrCast(&uvWorkPoolEntry));
        }
        return 0;
    }

    /// Runs on the JS thread when a non-VM `WorkPool` task finishes.
    fn runDone(move _, vm: VirtualMachinePtr): void!JsCallError {
        unsafe { Bun__Uv__vmUnrefKeepAlive(vm); }
        if (!unsafe { Bun__Uv__vmScriptAllowed(vm) }) {
            const w = WorkRef{ req: _.req };
            w.releaseWork();
            return;
        }
        const global = unsafe { Bun__Uv__vmGlobal(vm) };
        const w = WorkRef{ req: _.req };
        return w.complete(global);
    }
}

fn uvWorkPoolEntry(req: *UvWork!, ticket: VmTicketPtr) {
    const work = WorkRef{ req: req };
    work.run();
    unsafe { Bun__Uv__vmTicketPostWorkDone(ticket, req); }
}

/// Taskable release hook for `WorkRef` when VM drops before `runDone`.
pub fn workRefReleaseUnrun(req: *UvWork!) {
    const vm = unsafe { Bun__Uv__vmGet() };
    unsafe { Bun__Uv__vmUnrefKeepAlive(vm); }
    const w = WorkRef{ req: req };
    w.releaseWork();
}

/// `UvWorkJob` off-thread execution hook.
pub export fn Bun__Uv__workJobRun(req: *UvWork!) {
    const w = WorkRef{ req: req };
    w.run();
}

/// `UvWorkJob` completion hook on JS thread.
pub export fn Bun__Uv__workJobThen(req: *UvWork!, global: JSGlobalObjectPtr): bool {
    const state = unsafe { Bun__Uv__runtimeStateGet() };
    if (lp := unsafe { Bun__Uv__runtimeStateUvLoop(state) }) {
        unsafe {
            if (lp.work_count > 0) lp.work_count -= 1;
        }
    }
    const w = WorkRef{ req: req };
    w.complete(global) catch return false;
    return true;
}

/// `UvWorkJob` teardown release hook.
pub export fn Bun__Uv__workJobRelease(req: *UvWork!) {
    const state = unsafe { Bun__Uv__runtimeStateGet() };
    if (lp := unsafe { Bun__Uv__runtimeStateUvLoop(state) }) {
        unsafe {
            if (lp.work_count > 0) lp.work_count -= 1;
        }
    }
    const w = WorkRef{ req: req };
    w.releaseWork();
}

/// Implements `int uv_queue_work(uv_loop_t*, uv_work_t*, uv_work_cb, uv_after_work_cb)`.
/// The request keeps the process alive, like an active request in libuv.
pub export fn uv_queue_work(
    loop_ptr: (*UvLoop!)?,
    req: (*UvWork!)?,
    work_cb: UvWorkCb,
    after_work_cb: UvAfterWorkCb,
): c_int {
    if (loop_ptr == null || req == null || work_cb == null) {
        return UV_EINVAL;
    }
    const lp = loop_ptr.?;
    const r = req.?;
    const vm = unsafe { Bun__Uv__vmGetOrNull() };
    // A finalizer can call this during the GC that destroys the heap.
    if (vm != null && unsafe { Bun__Uv__vmClosed(vm) }) {
        return UV_ECANCELED;
    }
    unsafe { Bun__Uv__scopedLogPtr("uv_work_t: uv_queue_work".ptr, 24, @ptrCast(r)); }
    unsafe {
        r.header.type_ = UV_WORK;
        let i: usize = 0;
        while (i < 6) : (i += 1) {
            r.header.reserved[i] = null;
        }
        if (IS_WINDOWS) {
            let j: usize = 0;
            while (j < 6) : (j += 1) {
                r.header.win_private[j] = 0;
            }
        }
        r.loop_ = lp;
        r.work_cb = work_cb;
        r.after_work_cb = after_work_cb;
        @atomicStore(u32, &r.state, @intFromEnum(WorkState.Queued), .seq_cst);
    }
    if (vm == null) {
        const w = WorkRef{ req: r };
        return w.scheduleFor(unsafe { lp.shared.handle });
    }
    const state = unsafe { Bun__Uv__runtimeStateGet() };
    if (cur_lp := unsafe { Bun__Uv__runtimeStateUvLoop(state) }) {
        unsafe { cur_lp.work_count += 1; }
    }
    unsafe { Bun__Uv__workJobSchedule(vm, r); }
    return 0;
}

/// Implements `int uv_cancel(uv_req_t*)`.
/// Returns `0` if canceled, `UV_EBUSY` if already started, `UV_EINVAL` for non-work requests.
pub export fn uv_cancel(req: (*UvReq!)?): c_int {
    if (req == null) return UV_EINVAL;
    const r = req.?;
    if (unsafe { r.type_ } != UV_WORK) return UV_EINVAL;
    const work: *UvWork! = unsafe { @ptrCast(@alignCast(r)) };
    const queued = @intFromEnum(WorkState.Queued);
    const cancelled = @intFromEnum(WorkState.Cancelled);
    const prev = unsafe { @cmpxchgStrong(u32, &work.state, queued, cancelled, .seq_cst, .seq_cst) };
    if (prev == null) return 0;
    if (prev.? == cancelled) return 0;
    return UV_EBUSY;
}

/// Keeps all exported `uv_*` symbols referenced so dead-code elimination preserves them for N-API addons.
pub fn fixDeadCodeElimination() {
    unsafe {
        Bun__core__keepSymbol(@ptrCast(&uv_async_init));
        Bun__core__keepSymbol(@ptrCast(&uv_async_send));
        Bun__core__keepSymbol(@ptrCast(&uv_cancel));
        Bun__core__keepSymbol(@ptrCast(&uv_check_init));
        Bun__core__keepSymbol(@ptrCast(&uv_check_start));
        Bun__core__keepSymbol(@ptrCast(&uv_check_stop));
        Bun__core__keepSymbol(@ptrCast(&uv_close));
        Bun__core__keepSymbol(@ptrCast(&uv_default_loop));
        Bun__core__keepSymbol(@ptrCast(&uv_has_ref));
        Bun__core__keepSymbol(@ptrCast(&uv_idle_init));
        Bun__core__keepSymbol(@ptrCast(&uv_idle_start));
        Bun__core__keepSymbol(@ptrCast(&uv_idle_stop));
        Bun__core__keepSymbol(@ptrCast(&uv_is_active));
        Bun__core__keepSymbol(@ptrCast(&uv_is_closing));
        Bun__core__keepSymbol(@ptrCast(&uv_now));
        Bun__core__keepSymbol(@ptrCast(&uv_prepare_init));
        Bun__core__keepSymbol(@ptrCast(&uv_prepare_start));
        Bun__core__keepSymbol(@ptrCast(&uv_prepare_stop));
        Bun__core__keepSymbol(@ptrCast(&uv_queue_work));
        Bun__core__keepSymbol(@ptrCast(&uv_ref));
        Bun__core__keepSymbol(@ptrCast(&uv_timer_again));
        Bun__core__keepSymbol(@ptrCast(&uv_timer_get_due_in));
        Bun__core__keepSymbol(@ptrCast(&uv_timer_get_repeat));
        Bun__core__keepSymbol(@ptrCast(&uv_timer_init));
        Bun__core__keepSymbol(@ptrCast(&uv_timer_set_repeat));
        Bun__core__keepSymbol(@ptrCast(&uv_timer_start));
        Bun__core__keepSymbol(@ptrCast(&uv_timer_stop));
        Bun__core__keepSymbol(@ptrCast(&uv_unref));
        Bun__core__keepSymbol(@ptrCast(&uv_update_time));
    }
}
