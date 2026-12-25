// Source: bun-v1.5.0 src/runtime/test_runner/test_context_around.rs | Eco: bun-only

//! `aroundEach` and `aroundAll`. The runner calls every callback from its own loop, so a hook runs in two entries.
//! The setup entry calls the hook and ends when the hook calls `runTest()`. The teardown entry resolves the promise
//! that `runTest()` returned, then waits for the hook to finish.

pub type JSGlobalObjectHandle = *!?;
pub type JSValueHandle = u64;
pub type JSPromiseHandle = *!?;
pub type JsScopeHandle = *!?;
pub type BunTestHandle = *!?;
pub type BunTestWeakHandle = *!?;
pub type ExecutionSequenceHandle = *!?;
pub type RefDataValueHandle = u64;
pub type EntryHandle = *!?;
pub type ScopeChainHandle = *!?;
pub type AroundHookHandle = *!?;
pub type CallbackFnPtr = *!?;

pub const JS_UNDEFINED: JSValueHandle = 0;

pub enum Around: u8 {
    Each = 0,
    All = 1,

    fn hookName(): []const u8 {
        return switch (_) {
            .Each => "aroundEach",
            .All => "aroundAll",
        };
    }

    fn callbackName(): []const u8 {
        return switch (_) {
            .Each => "runTest",
            .All => "runSuite",
        };
    }

    /// Vitest's `makeAroundHookTimeoutError`
    fn timeoutError(global: JSGlobalObjectHandle, phase: AroundPhase, timeout: u32): JSValueHandle! {
        const err_name = switch (phase) {
            .SetUp => "AroundHookSetupError",
            .TearDown => "AroundHookTeardownError",
        };
        const phase_name = switch (phase) {
            .SetUp => "setup",
            .TearDown => "teardown",
        };
        let buf: [256]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "The {s} phase of \"{s}\" hook timed out after {d}ms.",
            .{ phase_name, _.hookName(), timeout },
        ) catch "Around hook timed out.";
        return namedError(global, err_name, msg);
    }
}

pub enum AroundPhase: u8 {
    SetUp = 0,
    TearDown = 1,
}

pub enum State: u8 {
    SettingUp = 0,
    /// The hook called `runTest()`.
    Called = 1,
    /// The setup entry ended before the hook called `runTest()`.
    Abandoned = 2,
}

pub enum DeferredKind: u8 {
    Around = 0,
}

pub err AroundHookError {
    JsException,
}

@c pub struct JsCallResult {
    ok: bool,
    value: JSValueHandle,
}

@c pub struct SettledResult {
    is_err: bool,
    err_value: JSValueHandle,
}

pub @c {
    fn Bun__AroundHook__setUpCallback(): CallbackFnPtr;
    fn Bun__AroundHook__runCallback(): CallbackFnPtr;
    fn Bun__AroundHook__onFulfilledCallback(): CallbackFnPtr;
    fn Bun__AroundHook__onRejectedCallback(): CallbackFnPtr;
    fn Bun__AroundHook__tearDownCallback(): CallbackFnPtr;
    fn Bun__AroundHook__adoptAsyncContextCallback(): CallbackFnPtr;

    fn Bun__Around__scopeGlobal(cx: JsScopeHandle): JSGlobalObjectHandle;
    fn Bun__Around__createError(global: JSGlobalObjectHandle, msg_ptr: ([*]const u8!)?, msg_len: usize): JSValueHandle;
    fn Bun__Around__putErrorName(global: JSGlobalObjectHandle, err_val: JSValueHandle, name_ptr: ([*]const u8!)?, name_len: usize): bool;
    fn Bun__Around__throwTypeError(global: JSGlobalObjectHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__Around__takeException(global: JSGlobalObjectHandle): JSValueHandle;

    fn Bun__Around__asPendingPromise(val: JSValueHandle): JSPromiseHandle;
    fn Bun__Around__promiseCreate(global: JSGlobalObjectHandle): JSValueHandle;
    fn Bun__Around__promiseResolve(promise: JSPromiseHandle, global: JSGlobalObjectHandle, val: JSValueHandle): bool;
    fn Bun__Around__promiseReject(promise: JSPromiseHandle, global: JSGlobalObjectHandle, err_val: JSValueHandle): bool;
    fn Bun__Around__promiseSetHandled(promise: JSPromiseHandle);
    fn Bun__Around__promiseRejected(global: JSGlobalObjectHandle, err_val: JSValueHandle): JSValueHandle;

    fn Bun__Around__jsFunctionCreate(global: JSGlobalObjectHandle, name_ptr: ([*]const u8!)?, name_len: usize, cb: CallbackFnPtr, arg_count: u32): JSValueHandle;
    fn Bun__Around__bound(global: JSGlobalObjectHandle, this_val: JSValueHandle, name_ptr: ([*]const u8!)?, name_len: usize, arg_count: u32, cb: CallbackFnPtr): JsCallResult;
    fn Bun__Around__jsValueIsObject(val: JSValueHandle): bool;
    fn Bun__Around__jsValueGetCallableThen(val: JSValueHandle, global: JSGlobalObjectHandle): JsCallResult;
    fn Bun__Around__jsValueCall(callee: JSValueHandle, global: JSGlobalObjectHandle, this_val: JSValueHandle, args_ptr: ([*]const JSValueHandle!)?, args_len: usize): JsCallResult;
    fn Bun__Around__withAsyncContextIfNeeded(val: JSValueHandle, global: JSGlobalObjectHandle): JSValueHandle;
    fn Bun__Around__withoutAsyncContext(val: JSValueHandle): JSValueHandle;

    fn Bun__AroundHook__toJs(hook: *AroundHook!, global: JSGlobalObjectHandle): JSValueHandle;
    fn Bun__AroundHook__fromJs(val: JSValueHandle): (*AroundHook!)?;
    fn Bun__AroundHook__readyGetCached(this_val: JSValueHandle): JSValueHandle;
    fn Bun__AroundHook__readySetCached(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__AroundHook__doneGetCached(this_val: JSValueHandle): JSValueHandle;
    fn Bun__AroundHook__doneSetCached(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__AroundHook__releaseGetCached(this_val: JSValueHandle): JSValueHandle;
    fn Bun__AroundHook__releaseSetCached(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__AroundHook__contextGetCached(this_val: JSValueHandle): JSValueHandle;
    fn Bun__AroundHook__contextSetCached(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__AroundHook__outerAsyncContextGetCached(this_val: JSValueHandle): JSValueHandle;
    fn Bun__AroundHook__outerAsyncContextSetCached(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__TestContext__asyncContextGetCached(context: JSValueHandle): JSValueHandle;
    fn Bun__TestContext__asyncContextSetCached(context: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);

    fn Bun__BunTest__downgrade(buntest: BunTestHandle): BunTestWeakHandle;
    fn Bun__BunTest__weakUpgrade(weak: BunTestWeakHandle): BunTestHandle;
    fn Bun__BunTest__weakRelease(weak: BunTestWeakHandle);
    fn Bun__BunTest__strongRelease(buntest: BunTestHandle);
    fn Bun__BunTest__hasValidExecutionSequence(buntest: BunTestHandle, entry: RefDataValueHandle): bool;
    fn Bun__BunTest__sequenceOf(buntest: BunTestHandle, entry: RefDataValueHandle): ExecutionSequenceHandle;
    fn Bun__ExecutionSequence__contextGet(seq: ExecutionSequenceHandle): JSValueHandle;
    fn Bun__ExecutionSequence__defer(seq: ExecutionSequenceHandle, buntest: BunTestHandle, kind: u8, cb: JSValueHandle, timeout: u32);
    fn Bun__ExecutionSequence__activeEntryGet(seq: ExecutionSequenceHandle): EntryHandle;
    fn Bun__BunTest__enterAroundAll(buntest: BunTestHandle, entry: EntryHandle, tear_down: JSValueHandle, async_context: JSValueHandle);
    fn Bun__ScopeChain__findAsyncContext(scopes: ScopeChainHandle): JSValueHandle;
}

fn ptrOrNull(s: []const u8): ([*]const u8!)? {
    return if (s.len == 0) null else s.ptr;
}

fn namedError(global: JSGlobalObjectHandle, name: []const u8, message: []const u8): JSValueHandle! {
    const err_val = unsafe { Bun__Around__createError(global, ptrOrNull(message), message.len) };
    if (!unsafe { Bun__Around__putErrorName(global, err_val, ptrOrNull(name), name.len) }) {
        return error.JsException;
    }
    return err_val;
}

fn pending(promise_val: JSValueHandle): JSPromiseHandle {
    const empty_p: JSPromiseHandle = null;
    if (promise_val == JS_UNDEFINED) return empty_p;
    return unsafe { Bun__Around__asPendingPromise(promise_val) };
}

/// RAII strong reference guard for an upgraded `BunTestPtr`.
pub struct BunTestGuard {
    handle: BunTestHandle = null,

    fn isPresent(): bool {
        return _.handle != null;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__BunTest__strongRelease(h); }
        }
    }
}

/// One call of a hook: each attempt of a test has its own.
pub struct AroundHook {
    buntest: BunTestWeakHandle = null,
    set_up_entry: RefDataValueHandle = 0,
    around: Around = .Each,
    timeout: u32 = 0,
    state: State = .SettingUp,

    static fn create(
        global: JSGlobalObjectHandle,
        buntest: BunTestHandle,
        set_up_entry: RefDataValueHandle,
        around: Around,
        timeout: u32,
    ): JSValueHandle {
        let hook = AroundHook{
            buntest: unsafe { Bun__BunTest__downgrade(buntest) },
            set_up_entry: set_up_entry,
            around: around,
            timeout: timeout,
            state: .SettingUp,
        };
        const js_val = unsafe { Bun__AroundHook__toJs(&hook, global) };
        // Ownership of weak handle transferred to JS wrapper.
        hook.buntest = null;
        return js_val;
    }

    /// The setup entry's callback. Its arguments are what `create()` returned, the hook, and the hook's last two arguments.
    static fn setUpFunction(global: JSGlobalObjectHandle): JSValueHandle {
        return unsafe {
            Bun__Around__jsFunctionCreate(
                global,
                null,
                0,
                Bun__AroundHook__setUpCallback(),
                4,
            )
        };
    }

    static fn ofCall(global: JSGlobalObjectHandle, this_value: JSValueHandle): (*AroundHook!)! {
        if (ptr := unsafe { Bun__AroundHook__fromJs(this_value) }) {
            return ptr;
        }
        const msg = "Expected this to be an around hook";
        unsafe { Bun__Around__throwTypeError(global, ptrOrNull(msg), msg.len); }
        return error.JsException;
    }

    /// The setup entry's file, while that entry waits for `runTest()`.
    fn settingUp(*_): BunTestGuard {
        if (_.state != .SettingUp) {
            return BunTestGuard{ handle: null };
        }
        const upgraded = unsafe { Bun__BunTest__weakUpgrade(_.buntest) };
        if (upgraded != null) {
            if (unsafe { Bun__BunTest__hasValidExecutionSequence(upgraded, _.set_up_entry) }) {
                return BunTestGuard{ handle: upgraded };
            }
            unsafe { Bun__BunTest__strongRelease(upgraded); }
        }
        // The entry timed out, or its file is over.
        _.state = .Abandoned;
        return BunTestGuard{ handle: null };
    }

    fn start(
        *_,
        this_value: JSValueHandle,
        global: JSGlobalObjectHandle,
        hook: JSValueHandle,
        context: JSValueHandle,
        suite: JSValueHandle,
    )! {
        const cb_name = _.around.callbackName();
        const run_res = unsafe {
            Bun__Around__bound(
                global,
                this_value,
                ptrOrNull(cb_name),
                cb_name.len,
                0,
                Bun__AroundHook__runCallback(),
            )
        };
        if (!run_res.ok) return error.JsException;

        const call_args: [3]JSValueHandle = [run_res.value, context, suite];
        const returned_res = unsafe {
            Bun__Around__jsValueCall(hook, global, JS_UNDEFINED, &call_args[0], 3)
        };
        if (!returned_res.ok) return error.JsException;
        const returned = returned_res.value;

        let then_val: JSValueHandle = JS_UNDEFINED;
        if (unsafe { Bun__Around__jsValueIsObject(returned) }) {
            const then_res = unsafe { Bun__Around__jsValueGetCallableThen(returned, global) };
            if (!then_res.ok) return error.JsException;
            then_val = then_res.value;
        }

        if (then_val != JS_UNDEFINED) {
            const on_ful = unsafe {
                Bun__Around__bound(
                    global,
                    this_value,
                    null,
                    0,
                    1,
                    Bun__AroundHook__onFulfilledCallback(),
                )
            };
            if (!on_ful.ok) return error.JsException;
            const on_rej = unsafe {
                Bun__Around__bound(
                    global,
                    this_value,
                    null,
                    0,
                    1,
                    Bun__AroundHook__onRejectedCallback(),
                )
            };
            if (!on_rej.ok) return error.JsException;
            const reactions: [2]JSValueHandle = [on_ful.value, on_rej.value];
            const then_call = unsafe {
                Bun__Around__jsValueCall(then_val, global, returned, &reactions[0], 2)
            };
            if (!then_call.ok) return error.JsException;
            return;
        }

        _.onSettled(this_value, global, SettledResult{ is_err: false, err_value: JS_UNDEFINED })?;
    }

    /// The hook returned or threw, or the promise it returned settled.
    fn onSettled(
        *_,
        this_value: JSValueHandle,
        global: JSGlobalObjectHandle,
        result: SettledResult,
    )! {
        const waiting = _.settingUp();
        if (waiting.isPresent()) {
            _.state = .Abandoned;
            let err_val: JSValueHandle = JS_UNDEFINED;
            if (result.is_err) {
                err_val = result.err_value;
            } else {
                const target = if (_.around == .Each) "test" else "suite";
                let buf: [256]u8 = undefined;
                const msg = std.fmt.bufPrint(
                    buf[0..],
                    "The `{s}()` callback was not called in the `{s}` hook. Make sure to call `{s}()` to run the {s}.",
                    .{ _.around.callbackName(), _.around.hookName(), _.around.callbackName(), target },
                ) catch "Around hook callback was not called.";
                err_val = namedError(global, "AroundHookSetupError", msg)?;
            }
            const ready = pending(unsafe { Bun__AroundHook__readyGetCached(this_value) });
            if (ready != null) {
                if (!unsafe { Bun__Around__promiseReject(ready, global, err_val) }) {
                    return error.JsException;
                }
            }
            return;
        }

        // Only set once the hook has called `runTest()`.
        const done = pending(unsafe { Bun__AroundHook__doneGetCached(this_value) });
        if (done == null) return;
        if (!result.is_err) {
            if (!unsafe { Bun__Around__promiseResolve(done, global, JS_UNDEFINED) }) {
                return error.JsException;
            }
        } else {
            // The teardown entry reports it.
            unsafe { Bun__Around__promiseSetHandled(done); }
            if (!unsafe { Bun__Around__promiseReject(done, global, result.err_value) }) {
                return error.JsException;
            }
        }
    }

    ~init() {
        if (_.buntest != null) {
            const w = _.buntest;
            _.buntest = null;
            unsafe { Bun__BunTest__weakRelease(w); }
        }
    }
}

pub fn setUp(
    cx: JsScopeHandle,
    around_hook: JSValueHandle,
    hook: JSValueHandle,
    context: JSValueHandle,
    suite: JSValueHandle,
): JSValueHandle! {
    const global = unsafe { Bun__Around__scopeGlobal(cx) };
    const hook_ptr = unsafe { Bun__AroundHook__fromJs(around_hook) };
    if (hook_ptr == null) {
        const msg = "Expected the first argument to be an around hook";
        unsafe { Bun__Around__throwTypeError(global, ptrOrNull(msg), msg.len); }
        return error.JsException;
    }
    const ready = unsafe { Bun__Around__promiseCreate(global) };
    unsafe { Bun__AroundHook__readySetCached(around_hook, global, ready); }
    const start_ok = unsafe { hook_ptr.?.start(around_hook, global, hook, context, suite) };
    start_ok catch {
        const exc = unsafe { Bun__Around__takeException(global) };
        unsafe {
            hook_ptr.?.onSettled(
                around_hook,
                global,
                SettledResult{ is_err: true, err_value: exc },
            )?;
        }
    };
    return ready;
}

pub fn onFulfilled(cx: JsScopeHandle, this_value: JSValueHandle)! {
    const global = unsafe { Bun__Around__scopeGlobal(cx) };
    const hook_ptr = AroundHook.ofCall(global, this_value)?;
    unsafe {
        hook_ptr.onSettled(
            this_value,
            global,
            SettledResult{ is_err: false, err_value: JS_UNDEFINED },
        )?;
    }
}

pub fn onRejected(cx: JsScopeHandle, this_value: JSValueHandle, reason: JSValueHandle)! {
    const global = unsafe { Bun__Around__scopeGlobal(cx) };
    const hook_ptr = AroundHook.ofCall(global, this_value)?;
    unsafe {
        hook_ptr.onSettled(
            this_value,
            global,
            SettledResult{ is_err: true, err_value: reason },
        )?;
    }
}

/// `runTest()` or `runSuite()`
pub fn run(cx: JsScopeHandle, this_value: JSValueHandle): JSValueHandle! {
    const global = unsafe { Bun__Around__scopeGlobal(cx) };
    const hook_ptr = AroundHook.ofCall(global, this_value)?;
    const hook_name = unsafe { hook_ptr.around.hookName() };
    const callback_name = unsafe { hook_ptr.around.callbackName() };
    const buntest_guard = unsafe { hook_ptr.settingUp() };
    let sequence: ExecutionSequenceHandle = null;
    if (buntest_guard.isPresent()) {
        sequence = unsafe { Bun__BunTest__sequenceOf(buntest_guard.handle, hook_ptr.set_up_entry) };
    }
    if (!buntest_guard.isPresent() || sequence == null) {
        let buf: [256]u8 = undefined;
        let err_val: JSValueHandle = JS_UNDEFINED;
        if (unsafe { hook_ptr.state } == .Abandoned) {
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Cannot call {s}() after the setup phase of the {s} hook has ended",
                .{ callback_name, hook_name },
            ) catch "Cannot call around hook callback after setup ended";
            err_val = unsafe { Bun__Around__createError(global, ptrOrNull(msg), msg.len) };
        } else {
            const msg = std.fmt.bufPrint(
                buf[0..],
                "The `{s}()` callback was called multiple times in the `{s}` hook. The callback can only be called once per hook.",
                .{ callback_name, hook_name },
            ) catch "Around hook callback called multiple times";
            err_val = namedError(global, "AroundHookMultipleCallsError", msg)?;
        }
        return unsafe { Bun__Around__promiseRejected(global, err_val) };
    }

    const tear_down_res = unsafe {
        Bun__Around__bound(
            global,
            this_value,
            null,
            0,
            0,
            Bun__AroundHook__tearDownCallback(),
        )
    };
    if (!tear_down_res.ok) return error.JsException;
    const tear_down_fn = tear_down_res.value;
    const async_context = captureAsyncContext(global);

    switch (unsafe { hook_ptr.around }) {
        .Each => {
            const ctx = unsafe { Bun__ExecutionSequence__contextGet(sequence) };
            if (ctx != JS_UNDEFINED) {
                const outer = unsafe { Bun__TestContext__asyncContextGetCached(ctx) };
                unsafe {
                    Bun__AroundHook__contextSetCached(this_value, global, ctx);
                    Bun__AroundHook__outerAsyncContextSetCached(this_value, global, outer);
                    Bun__TestContext__asyncContextSetCached(ctx, global, async_context);
                    Bun__ExecutionSequence__defer(
                        sequence,
                        buntest_guard.handle,
                        @intFromEnum(DeferredKind.Around),
                        tear_down_fn,
                        hook_ptr.timeout,
                    );
                }
            }
        },
        .All => {
            const entry = unsafe { Bun__ExecutionSequence__activeEntryGet(sequence) };
            if (entry != null) {
                unsafe {
                    Bun__BunTest__enterAroundAll(
                        buntest_guard.handle,
                        entry,
                        tear_down_fn,
                        async_context,
                    );
                }
            }
        },
    }

    unsafe { hook_ptr.state = .Called; }
    const rel = unsafe { Bun__Around__promiseCreate(global) };
    unsafe {
        Bun__AroundHook__releaseSetCached(this_value, global, rel);
        Bun__AroundHook__doneSetCached(this_value, global, Bun__Around__promiseCreate(global));
    }
    const ready = pending(unsafe { Bun__AroundHook__readyGetCached(this_value) });
    if (ready != null) {
        if (!unsafe { Bun__Around__promiseResolve(ready, global, JS_UNDEFINED) }) {
            return error.JsException;
        }
    }
    return rel;
}

/// The teardown entry's callback.
pub fn tearDown(cx: JsScopeHandle, this_value: JSValueHandle): JSValueHandle! {
    const global = unsafe { Bun__Around__scopeGlobal(cx) };
    * = AroundHook.ofCall(global, this_value)?;
    const ctx = unsafe { Bun__AroundHook__contextGetCached(this_value) };
    if (ctx != JS_UNDEFINED) {
        const outer = unsafe { Bun__AroundHook__outerAsyncContextGetCached(this_value) };
        unsafe { Bun__TestContext__asyncContextSetCached(ctx, global, outer); }
    }
    const rel = pending(unsafe { Bun__AroundHook__releaseGetCached(this_value) });
    if (rel != null) {
        if (!unsafe { Bun__Around__promiseResolve(rel, global, JS_UNDEFINED) }) {
            return error.JsException;
        }
    }
    return unsafe { Bun__AroundHook__doneGetCached(this_value) };
}

/// Returns its argument, bound to the async context it's called in.
pub fn adoptAsyncContext(cx: JsScopeHandle, callback: JSValueHandle): JSValueHandle {
    const global = unsafe { Bun__Around__scopeGlobal(cx) };
    return unsafe { Bun__Around__withAsyncContextIfNeeded(callback, global) };
}

/// Remembers the current async context, for `inAsyncContext()`.
fn captureAsyncContext(global: JSGlobalObjectHandle): JSValueHandle {
    const fn_val = unsafe {
        Bun__Around__jsFunctionCreate(
            global,
            null,
            0,
            Bun__AroundHook__adoptAsyncContextCallback(),
            1,
        )
    };
    return unsafe { Bun__Around__withAsyncContextIfNeeded(fn_val, global) };
}

/// `callback`, bound to the async context that `captured` remembers instead of the one it was registered in.
pub fn inAsyncContext(
    global: JSGlobalObjectHandle,
    captured: JSValueHandle,
    callback: JSValueHandle,
): JSValueHandle! {
    const unwrapped = unsafe { Bun__Around__withoutAsyncContext(callback) };
    const args: [1]JSValueHandle = [unwrapped];
    const res = unsafe { Bun__Around__jsValueCall(captured, global, JS_UNDEFINED, &args[0], 1) };
    if (!res.ok) return error.JsException;
    return res.value;
}

/// The async context of the innermost `runTest()` or `runSuite()` call that a callback runs inside of.
pub fn capturedAsyncContext(context: JSValueHandle, scopes: ScopeChainHandle): JSValueHandle {
    if (context != JS_UNDEFINED) {
        const ctx_async = unsafe { Bun__TestContext__asyncContextGetCached(context) };
        if (ctx_async != JS_UNDEFINED) return ctx_async;
    }
    return unsafe { Bun__ScopeChain__findAsyncContext(scopes) };
}
