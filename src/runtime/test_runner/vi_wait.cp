// Source: bun-v1.5.0 src/runtime/test_runner/vi_wait.rs | Eco: bun-only

//! Vitest-compatible `vi.waitFor`, `vi.waitUntil`, and `expect.poll` timer driver.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopePtr = *!?;
pub type JsThreadPtr = *!?;
pub type VirtualMachinePtr = *!?;
pub type RunningEntryHandle = *!?;
pub type EventLoopTimerHandle = *!?;
pub type AbortHandlePtr = *!?;
pub type KeepAliveHandle = *!?;
pub type StrongCellHandle = *!?;
pub type ScopeGuardHandle = *!?;
pub type ContextGuardHandle = *!?;
pub type JSValue = i64;

pub const JSHostFn = *const fn (global: JSGlobalObjectPtr, call_frame: *!?) callconv(.c) JSValue;
pub const JSVALUE_UNDEFINED: JSValue = 10;
pub const MAX_DELAY_MS: f64 = 2147483647.0;
pub const DEFAULT_INTERVAL_MS: u32 = 50;
pub const DEFAULT_TIMEOUT_MS: u32 = 1000;

pub err JsError {
    PendingException,
    Terminated,
}

pub enum Kind: u8 {
    For = 0,
    Until = 1,
    /// `expect.poll()`. On timeout, the last error gets the timeout error as its `cause`.
    Poll = 2,

    fn timeoutMessage(): string {
        if (_ == Kind.For) return "Timed out in waitFor!";
        if (_ == Kind.Until) return "Timed out in waitUntil!";
        return "Matcher did not succeed in time.";
    }
}

@c pub struct Timespec {
    sec: i64 = 0,
    nsec: i64 = 0,

    static fn epoch(): Timespec {
        return Timespec{ sec: 0, nsec: 0 };
    }

    static fn nowRealTime(): Timespec {
        let ts = Timespec{};
        unsafe { Bun__Timespec__nowForceRealTime(&ts); }
        return ts;
    }

    fn addMs(ms: i64): Timespec {
        let out = Timespec{};
        unsafe { Bun__Timespec__addMs(_, ms, &out); }
        return out;
    }

    fn isLessThan(other: Timespec): bool {
        if (_.sec != other.sec) return _.sec < other.sec;
        return _.nsec < other.nsec;
    }
}

pub @c {
    fn ExpectDeferred__setCauseIfNone(global: JSGlobalObjectPtr, err_val: JSValue, cause: JSValue);

    fn Bun__ViWait__waitFor(global: JSGlobalObjectPtr, call_frame: *!?): JSValue;
    fn Bun__ViWait__waitUntil(global: JSGlobalObjectPtr, call_frame: *!?): JSValue;
    fn Bun__ViWait__onFulfilled(global: JSGlobalObjectPtr, call_frame: *!?): JSValue;
    fn Bun__ViWait__onRejected(global: JSGlobalObjectPtr, call_frame: *!?): JSValue;

    fn Bun__Timespec__nowForceRealTime(out: *Timespec!);
    fn Bun__Timespec__addMs(ts: Timespec, ms: i64, out: *Timespec!);

    fn Bun__Jest__runningTestFile(out_gen: *u32!): bool;
    fn Bun__RunningEntry__isRunning(entry: RunningEntryHandle): bool;
    fn Bun__RunningEntry__drop(entry: RunningEntryHandle);

    fn Bun__JsScope__global(cx: JsScopePtr): JSGlobalObjectPtr;
    fn Bun__JsScope__jsThread(cx: JsScopePtr): JsThreadPtr;
    fn Bun__JSGlobalObject__jsThreadOfCaller(global: JSGlobalObjectPtr): JsThreadPtr;
    fn Bun__JsThread__global(cx: JsThreadPtr): JSGlobalObjectPtr;
    fn Bun__JsThread__context(cx: JsThreadPtr): *!?;

    fn Bun__JSValue__isCallable(val: JSValue): bool;
    fn Bun__JSValue__isNumber(val: JSValue): bool;
    fn Bun__JSValue__isObject(val: JSValue): bool;
    fn Bun__JSValue__isUndefined(val: JSValue): bool;
    fn Bun__JSValue__isEmpty(val: JSValue): bool;
    fn Bun__JSValue__toBoolean(val: JSValue): bool;
    fn Bun__JSValue__toNumber(val: JSValue, global: JSGlobalObjectPtr, out_num: *f64!): bool;
    fn Bun__JSValue__getProp(
        val: JSValue,
        global: JSGlobalObjectPtr,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        out_found: *bool!,
        out_val: *JSValue!,
    ): bool;
    fn Bun__JSValue__call(
        callee: JSValue,
        global: JSGlobalObjectPtr,
        this_val: JSValue,
        args_ptr: ([*]const JSValue!)?,
        args_len: usize,
        out_val: *JSValue!,
    ): bool;
    fn Bun__JSValue__withAsyncContextIfNeeded(val: JSValue, global: JSGlobalObjectPtr): JSValue;
    fn Bun__JSValue__ensureStillAlive(val: JSValue);
    fn Bun__JSValue__putProp(
        obj: JSValue,
        global: JSGlobalObjectPtr,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        val: JSValue,
    );

    fn Bun__JSFunction__createBound(
        global: JSGlobalObjectPtr,
        host_fn: JSHostFn,
        this_val: JSValue,
        out_fn: *JSValue!,
    ): bool;
    fn Bun__JSFunction__create(
        global: JSGlobalObjectPtr,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        func: JSHostFn,
        arity: u32,
    ): JSValue;

    fn Bun__JSPromise__create(global: JSGlobalObjectPtr): JSValue;
    fn Bun__JSPromise__resolve(promise: JSValue, global: JSGlobalObjectPtr, value: JSValue): bool;
    fn Bun__JSPromise__reject(promise: JSValue, global: JSGlobalObjectPtr, reason: JSValue): bool;

    fn Bun__JSGlobalObject__createError(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize): JSValue;
    fn Bun__JSGlobalObject__throwInvalidArgTypeValue(
        global: JSGlobalObjectPtr,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        expected_ptr: ([*]const u8!)?,
        expected_len: usize,
        val: JSValue,
    );
    fn Bun__JSGlobalObject__throwInvalidArgTypeOneOf(
        global: JSGlobalObjectPtr,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        expected_ptr: ([*]const u8!)?,
        expected_len: usize,
        val: JSValue,
    );
    fn Bun__JSGlobalObject__throwValue(global: JSGlobalObjectPtr, val: JSValue);
    fn Bun__JSGlobalObject__hasPendingTermination(global: JSGlobalObjectPtr): bool;
    fn Bun__JSGlobalObject__takeExceptionAsError(global: JSGlobalObjectPtr): JSValue;
    fn Bun__JSGlobalObject__checkTerminationSlow(global: JSGlobalObjectPtr): bool;

    fn Bun__ViWait__toJs(wait: *ViWait!, global: JSGlobalObjectPtr): JSValue;
    fn Bun__ViWait__fromJs(val: JSValue): (*ViWait!)?;
    fn Bun__ViWait__callbackSetCached(this_val: JSValue, global: JSGlobalObjectPtr, cb: JSValue);
    fn Bun__ViWait__callbackGetCached(this_val: JSValue, out_val: *JSValue!): bool;
    fn Bun__ViWait__promiseSetCached(this_val: JSValue, global: JSGlobalObjectPtr, promise: JSValue);
    fn Bun__ViWait__promiseGetCached(this_val: JSValue, out_val: *JSValue!): bool;
    fn Bun__ViWait__timeoutErrorSetCached(this_val: JSValue, global: JSGlobalObjectPtr, err_val: JSValue);
    fn Bun__ViWait__timeoutErrorGetCached(this_val: JSValue, out_val: *JSValue!): bool;
    fn Bun__ViWait__lastErrorSetCached(this_val: JSValue, global: JSGlobalObjectPtr, err_val: JSValue);
    fn Bun__ViWait__lastErrorGetCached(this_val: JSValue, out_val: *JSValue!): bool;

    fn Bun__EventLoopTimer__initPausedViWait(): EventLoopTimerHandle;
    fn Bun__EventLoopTimer__update(timer: EventLoopTimerHandle, next: *const Timespec!);
    fn Bun__EventLoopTimer__next(timer: EventLoopTimerHandle, out: *Timespec!);
    fn Bun__EventLoopTimer__disarm(timer: EventLoopTimerHandle);
    fn Bun__EventLoopTimer__drop(timer: EventLoopTimerHandle);

    fn Bun__AbortHandle__create(): AbortHandlePtr;
    fn Bun__AbortHandle__armOwner(handle: AbortHandlePtr, owner: *ViWait!, ctx: *!?);
    fn Bun__AbortHandle__leave(handle: AbortHandlePtr);
    fn Bun__AbortHandle__contextId(handle: AbortHandlePtr, out_id: *u64!): bool;
    fn Bun__AbortHandle__drop(handle: AbortHandlePtr);

    fn Bun__KeepAlive__create(): KeepAliveHandle;
    fn Bun__KeepAlive__ref(ka: KeepAliveHandle);
    fn Bun__KeepAlive__unref(ka: KeepAliveHandle);
    fn Bun__KeepAlive__drop(ka: KeepAliveHandle);

    fn Bun__StrongCell__create(): StrongCellHandle;
    fn Bun__StrongCell__set(cell: StrongCellHandle, val: JSValue, global: JSGlobalObjectPtr);
    fn Bun__StrongCell__get(cell: StrongCellHandle, out_val: *JSValue!): bool;
    fn Bun__StrongCell__isSome(cell: StrongCellHandle): bool;
    fn Bun__StrongCell__clear(cell: StrongCellHandle);
    fn Bun__StrongCell__drop(cell: StrongCellHandle);

    /// Status: 0 = Ok(empty), 1 = Ok(thrown), 2 = Stop::Vm, 3 = Stop::Ticks
    fn Bun__FakeTimers__advanceByMs(global: JSGlobalObjectPtr, ms: f64, out_thrown: *JSValue!): u8;

    fn Bun__VM__global(vm: VirtualMachinePtr): JSGlobalObjectPtr;
    fn Bun__VM__enterEventLoopScope(vm: VirtualMachinePtr): ScopeGuardHandle;
    fn Bun__VM__leaveEventLoopScope(guard: ScopeGuardHandle);
    fn Bun__VM__enterContext(vm: VirtualMachinePtr, ctx_id: u64): ContextGuardHandle;
    fn Bun__VM__leaveContext(guard: ContextGuardHandle);
}

struct EventLoopScopeGuard {
    handle: ScopeGuardHandle = null,

    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__VM__leaveEventLoopScope(h); }
        }
    }
}

struct ContextScopeGuard {
    handle: ContextGuardHandle = null,

    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__VM__leaveContext(h); }
        }
    }
}

fn runningTestFile(): u32? {
    let gen: u32 = 0;
    if (unsafe { Bun__Jest__runningTestFile(&gen) }) return gen;
    return null;
}

/// Like `setTimeout`, a delay outside `1..=i32::MAX` becomes 1 ms.
pub fn clampDelay(ms: f64): u32 {
    if (ms >= 1.0 && ms <= MAX_DELAY_MS) {
        return @as(u32, @intFromFloat(ms));
    }
    return 1;
}

pub fn delayMs(global: JSGlobalObjectPtr, has_value: bool, value: JSValue, default_ms: u32): u32!JsError {
    if (!has_value) return default_ms;
    let ms: f64 = 0.0;
    if (!unsafe { Bun__JSValue__toNumber(value, global, &ms) }) {
        return error.PendingException;
    }
    return clampDelay(ms);
}

/// A fake clock moves by the interval as given, so 0 stays 0. The real timer waits 1 ms.
pub fn intervalMs(global: JSGlobalObjectPtr, has_value: bool, value: JSValue): u32!JsError {
    if (!has_value) return DEFAULT_INTERVAL_MS;
    let ms: f64 = 0.0;
    if (!unsafe { Bun__JSValue__toNumber(value, global, &ms) }) {
        return error.PendingException;
    }
    if (ms == 0.0) return 0;
    return clampDelay(ms);
}

fn thrownValue(global: JSGlobalObjectPtr): JSValue!JsError {
    if (unsafe { Bun__JSGlobalObject__hasPendingTermination(global) }) {
        return error.Terminated;
    }
    return unsafe { Bun__JSGlobalObject__takeExceptionAsError(global) };
}

pub struct ViWait {
    kind: Kind = Kind.For,
    interval_ms: u32 = DEFAULT_INTERVAL_MS,
    deadline: Timespec = Timespec.epoch(),
    callback_pending: bool = false,
    has_test_file: bool = false,
    test_file: u32 = 0,
    test: RunningEntryHandle = null,
    timer: EventLoopTimerHandle = null,
    abort_handle: AbortHandlePtr = null,
    keep_alive: KeepAliveHandle = null,
    root: StrongCellHandle = null,

    static fn start(
        cx: JsScopePtr,
        callback: JSValue,
        options: JSValue,
        kind: Kind,
    ): JSValue!JsError {
        const global = unsafe { Bun__JsScope__global(cx) };
        if (!unsafe { Bun__JSValue__isCallable(callback) }) {
            const name = "callback";
            const expected = "function";
            unsafe {
                Bun__JSGlobalObject__throwInvalidArgTypeValue(
                    global,
                    name.ptr,
                    name.len,
                    expected.ptr,
                    expected.len,
                    callback,
                );
            }
            return error.PendingException;
        }

        let has_interval = false;
        let interval_val: JSValue = JSVALUE_UNDEFINED;
        let has_timeout = false;
        let timeout_val: JSValue = JSVALUE_UNDEFINED;

        if (unsafe { Bun__JSValue__isNumber(options) }) {
            has_timeout = true;
            timeout_val = options;
        } else if (unsafe { Bun__JSValue__isObject(options) }) {
            const k_int = "interval";
            if (!unsafe { Bun__JSValue__getProp(options, global, k_int.ptr, k_int.len, &has_interval, &interval_val) }) {
                return error.PendingException;
            }
            const k_to = "timeout";
            if (!unsafe { Bun__JSValue__getProp(options, global, k_to.ptr, k_to.len, &has_timeout, &timeout_val) }) {
                return error.PendingException;
            }
        } else if (!unsafe { Bun__JSValue__isUndefined(options) }) {
            const name = "options";
            const expected = "number or object";
            unsafe {
                Bun__JSGlobalObject__throwInvalidArgTypeOneOf(
                    global,
                    name.ptr,
                    name.len,
                    expected.ptr,
                    expected.len,
                    options,
                );
            }
            return error.PendingException;
        }

        const int_ms = intervalMs(global, has_interval, interval_val)?;
        const to_ms = delayMs(global, has_timeout, timeout_val, DEFAULT_TIMEOUT_MS)?;
        const thread = unsafe { Bun__JsScope__jsThread(cx) };
        return ViWait.begin(thread, kind, callback, int_ms, to_ms, null);
    }

    static fn pollMatcher(
        global: JSGlobalObjectPtr,
        attempt: JSValue,
        interval_ms: u32,
        timeout_ms: u32,
        test: RunningEntryHandle,
    ): JSValue!JsError {
        const thread = unsafe { Bun__JSGlobalObject__jsThreadOfCaller(global) };
        return ViWait.begin(thread, Kind.Poll, attempt, interval_ms, timeout_ms, test);
    }

    static fn begin(
        cx: JsThreadPtr,
        kind: Kind,
        callback: JSValue,
        interval_ms: u32,
        timeout_ms: u32,
        test: RunningEntryHandle,
    ): JSValue!JsError {
        const global = unsafe { Bun__JsThread__global(cx) };
        const promise = unsafe { Bun__JSPromise__create(global) };
        const file_opt = runningTestFile();
        let wait = ViWait{
            kind: kind,
            interval_ms: interval_ms,
            deadline: Timespec.epoch(),
            callback_pending: false,
            has_test_file: file_opt != null,
            test_file: file_opt ?? 0,
            test: test,
            timer: unsafe { Bun__EventLoopTimer__initPausedViWait() },
            abort_handle: unsafe { Bun__AbortHandle__create() },
            keep_alive: unsafe { Bun__KeepAlive__create() },
            root: unsafe { Bun__StrongCell__create() },
        };
        const this_value = unsafe { Bun__ViWait__toJs(&wait, global) };
        // Ownership of `wait` handles transferred into JS wrapper; clear local pointers.
        wait.test = null;
        wait.timer = null;
        wait.abort_handle = null;
        wait.keep_alive = null;
        wait.root = null;

        const wrapped_cb = unsafe { Bun__JSValue__withAsyncContextIfNeeded(callback, global) };
        unsafe {
            Bun__ViWait__callbackSetCached(this_value, global, wrapped_cb);
            Bun__ViWait__promiseSetCached(this_value, global, promise);
            const msg = kind.timeoutMessage();
            const err_inst = Bun__JSGlobalObject__createError(global, msg.ptr, msg.len);
            Bun__ViWait__timeoutErrorSetCached(this_value, global, err_inst);
        }

        const ptr_opt = unsafe { Bun__ViWait__fromJs(this_value) };
        const w = ptr_opt ?? return promise;
        unsafe {
            Bun__StrongCell__set(w.root, this_value, global);
            Bun__KeepAlive__ref(w.keep_alive);
            Bun__AbortHandle__armOwner(w.abort_handle, w, Bun__JsThread__context(cx));
        }

        let poll_failed = false;
        unsafe { w.poll(global, this_value, true) catch { poll_failed = true; }; }
        if (poll_failed) {
            const thrown = thrownValue(global) catch |te| {
                unsafe { w.finish(); }
                return te;
            };
            unsafe { w.settle(global, this_value, false, thrown)?; }
        }

        if (unsafe { w.isPending() }) {
            const now = Timespec.nowRealTime();
            unsafe {
                w.deadline = now.addMs(@as(i64, timeout_ms));
                w.arm(now);
            }
        }
        return promise;
    }

    fn isPending(): bool {
        if (_.root == null) return false;
        return unsafe { Bun__StrongCell__isSome(_.root) };
    }

    fn arm(*_, now: Timespec) {
        const step: u32 = if (_.interval_ms > 1) _.interval_ms else 1;
        const next_poll = now.addMs(@as(i64, step));
        const next = if (next_poll.isLessThan(_.deadline)) next_poll else _.deadline;
        unsafe { Bun__EventLoopTimer__update(_.timer, &next); }
    }

    /// Idempotent. The wrapper may be collected afterwards.
    fn finish(*_) {
        if (_.timer != null) unsafe { Bun__EventLoopTimer__disarm(_.timer); }
        if (_.abort_handle != null) unsafe { Bun__AbortHandle__leave(_.abort_handle); }
        if (_.keep_alive != null) unsafe { Bun__KeepAlive__unref(_.keep_alive); }
        if (_.root != null) unsafe { Bun__StrongCell__clear(_.root); }
    }

    fn settle(*_, global: JSGlobalObjectPtr, this_value: JSValue, is_ok: bool, val: JSValue): void!JsError {
        if (!_.isPending()) return;
        _.finish();
        let promise: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__ViWait__promiseGetCached(this_value, &promise) }) return;
        const ok = if (is_ok)
            unsafe { Bun__JSPromise__resolve(promise, global, val) }
        else
            unsafe { Bun__JSPromise__reject(promise, global, val) };
        if (!ok) return error.PendingException;
    }

    fn onValue(*_, global: JSGlobalObjectPtr, this_value: JSValue, value: JSValue): void!JsError {
        if (_.kind == Kind.Until && !unsafe { Bun__JSValue__toBoolean(value) }) return;
        return _.settle(global, this_value, true, value);
    }

    fn onError(*_, global: JSGlobalObjectPtr, this_value: JSValue, err_val: JSValue): void!JsError {
        if (_.kind == Kind.For || _.kind == Kind.Poll) {
            unsafe { Bun__ViWait__lastErrorSetCached(this_value, global, err_val); }
            return;
        }
        return _.settle(global, this_value, false, err_val);
    }

    fn runCallback(*_, global: JSGlobalObjectPtr, this_value: JSValue): (JSValue?)!JsError {
        let callback: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__ViWait__callbackGetCached(this_value, &callback) }) return null;
        let result: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__JSValue__call(callback, global, JSVALUE_UNDEFINED, null, 0, &result) }) {
            return error.PendingException;
        }
        if (!unsafe { Bun__JSValue__isObject(result) } || unsafe { Bun__JSValue__isCallable(result) }) {
            return result;
        }
        let has_then = false;
        let then_fn: JSValue = JSVALUE_UNDEFINED;
        const k_then = "then";
        if (!unsafe { Bun__JSValue__getProp(result, global, k_then.ptr, k_then.len, &has_then, &then_fn) }) {
            return error.PendingException;
        }
        if (!has_then || !unsafe { Bun__JSValue__isCallable(then_fn) }) {
            return result;
        }
        let on_ful: JSValue = JSVALUE_UNDEFINED;
        let on_rej: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__JSFunction__createBound(global, Bun__ViWait__onFulfilled, this_value, &on_ful) }) {
            return error.PendingException;
        }
        if (!unsafe { Bun__JSFunction__createBound(global, Bun__ViWait__onRejected, this_value, &on_rej) }) {
            return error.PendingException;
        }
        const reactions: [2]JSValue = [on_ful, on_rej];
        _.callback_pending = true;
        let ignored: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__JSValue__call(then_fn, global, result, &reactions[0], 2, &ignored) }) {
            _.callback_pending = false;
            return error.PendingException;
        }
        return null;
    }

    fn poll(*_, global: JSGlobalObjectPtr, this_value: JSValue, is_first: bool): void!JsError {
        if (_.kind != Kind.Poll || !(is_first || _.callback_pending)) {
            let thrown: JSValue = JSVALUE_UNDEFINED;
            const status = unsafe { Bun__FakeTimers__advanceByMs(global, @as(f64, @floatFromInt(_.interval_ms)), &thrown) };
            if (status == 1) {
                unsafe { Bun__JSGlobalObject__throwValue(global, thrown); }
                return error.PendingException;
            }
            if (status == 2) return error.PendingException;
            if (status == 3) return _.settle(global, this_value, false, thrown);
        }
        if (_.callback_pending || !_.isPending()) return;
        const cb_res = _.runCallback(global, this_value) catch {
            const tv = thrownValue(global)?;
            return _.onError(global, this_value, tv);
        };
        if (val := cb_res) {
            return _.onValue(global, this_value, val);
        }
    }

    static fn callbackSettled(
        global: JSGlobalObjectPtr,
        this_value: JSValue,
        settled_with: JSValue,
        is_fulfilled: bool,
    ): void!JsError {
        const ptr_opt = unsafe { Bun__ViWait__fromJs(this_value) };
        const w = ptr_opt ?? return;
        if (unsafe { w.callback_pending }) {
            unsafe { w.callback_pending = false; }
            if (is_fulfilled) {
                return unsafe { w.onValue(global, this_value, settled_with) };
            }
            return unsafe { w.onError(global, this_value, settled_with) };
        }
    }

    fn timeOut(*_, global: JSGlobalObjectPtr, this_value: JSValue): void!JsError {
        let timeout_error: JSValue = JSVALUE_UNDEFINED;
        * = unsafe { Bun__ViWait__timeoutErrorGetCached(this_value, &timeout_error) };
        let last_err: JSValue = JSVALUE_UNDEFINED;
        const has_last = unsafe { Bun__ViWait__lastErrorGetCached(this_value, &last_err) }
            && unsafe { Bun__JSValue__toBoolean(last_err) };
        if (!has_last) {
            return _.settle(global, this_value, false, timeout_error);
        }
        if (_.kind == Kind.Poll) {
            unsafe { ExpectDeferred__setCauseIfNone(global, last_err, timeout_error); }
            if (unsafe { Bun__JSGlobalObject__checkTerminationSlow(global) }) {
                _.finish();
                return error.Terminated;
            }
        }
        return _.settle(global, this_value, false, last_err);
    }

    fn onTimerFire(*_, now: Timespec, vm: VirtualMachinePtr): void!JsError {
        let this_value: JSValue = JSVALUE_UNDEFINED;
        if (_.root == null || !unsafe { Bun__StrongCell__get(_.root, &this_value) }) return;

        const cur_file = runningTestFile();
        let same_file = !_.has_test_file;
        if (cf := cur_file) {
            same_file = _.has_test_file && _.test_file == cf;
        }
        const test_stopped = _.test != null && !unsafe { Bun__RunningEntry__isRunning(_.test) };
        if (!same_file || test_stopped) {
            _.finish();
            return;
        }

        const global = unsafe { Bun__VM__global(vm) };
        const loop_guard = EventLoopScopeGuard{ handle: unsafe { Bun__VM__enterEventLoopScope(vm) } };
        let ctx_id: u64 = 0;
        const has_ctx = _.abort_handle != null && unsafe { Bun__AbortHandle__contextId(_.abort_handle, &ctx_id) };
        const ctx_guard = ContextScopeGuard{
            handle: if (has_ctx) unsafe { Bun__VM__enterContext(vm, ctx_id) } else null,
        };
        * = loop_guard.handle;
        * = ctx_guard.handle;

        let next_ts = Timespec.epoch();
        unsafe { Bun__EventLoopTimer__next(_.timer, &next_ts); }
        let res_err = false;
        if (next_ts.isLessThan(_.deadline)) {
            _.poll(global, this_value, false) catch { res_err = true; };
        } else {
            _.timeOut(global, this_value) catch { res_err = true; };
        }
        if (_.isPending()) {
            _.arm(now);
        }
        unsafe { Bun__JSValue__ensureStillAlive(this_value); }
        if (res_err) return error.PendingException;
    }

    static fn onAbort(owner: (*ViWait!)?) {
        if (w := owner) {
            unsafe { w.finish(); }
        }
    }

    ~init() {
        _.finish();
        if (t := _.test) { _.test = null; unsafe { Bun__RunningEntry__drop(t); } }
        if (tm := _.timer) { _.timer = null; unsafe { Bun__EventLoopTimer__drop(tm); } }
        if (ah := _.abort_handle) { _.abort_handle = null; unsafe { Bun__AbortHandle__drop(ah); } }
        if (ka := _.keep_alive) { _.keep_alive = null; unsafe { Bun__KeepAlive__drop(ka); } }
        if (rc := _.root) { _.root = null; unsafe { Bun__StrongCell__drop(rc); } }
    }
}

pub fn waitFor(cx: JsScopePtr, callback: JSValue, options: JSValue): JSValue!JsError {
    return ViWait.start(cx, callback, options, Kind.For);
}

pub fn waitUntil(cx: JsScopePtr, callback: JSValue, options: JSValue): JSValue!JsError {
    return ViWait.start(cx, callback, options, Kind.Until);
}

pub fn onFulfilled(cx: JsScopePtr, this_value: JSValue, value: JSValue): void!JsError {
    const global = unsafe { Bun__JsScope__global(cx) };
    return ViWait.callbackSettled(global, this_value, value, true);
}

pub fn onRejected(cx: JsScopePtr, this_value: JSValue, reason: JSValue): void!JsError {
    const global = unsafe { Bun__JsScope__global(cx) };
    return ViWait.callbackSettled(global, this_value, reason, false);
}

pub fn putFns(global: JSGlobalObjectPtr, vi: JSValue) {
    const wf_name = "waitFor";
    const wu_name = "waitUntil";
    unsafe {
        const wf = Bun__JSFunction__create(global, wf_name.ptr, wf_name.len, Bun__ViWait__waitFor, 1);
        Bun__JSValue__putProp(vi, global, wf_name.ptr, wf_name.len, wf);
        const wu = Bun__JSFunction__create(global, wu_name.ptr, wu_name.len, Bun__ViWait__waitUntil, 1);
        Bun__JSValue__putProp(vi, global, wu_name.ptr, wu_name.len, wu);
    }
}
