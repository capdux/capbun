// Source: bun-v1.5.0 src/runtime/test_runner/test_context.rs | Eco: bun-only

//! Vitest's test context. A test shares one with its hooks, and keeps it across retries and repeats.

pub type JSGlobalObjectHandle = *!?;
pub type JSValueHandle = u64;
pub type JsScopeHandle = *!?;
pub type JsLocalHandle = u64;
pub type BunTestHandle = *!?;
pub type BunTestWeakHandle = *!?;
pub type ExecutionSequenceHandle = *!?;
pub type BaseScopeHandle = *!?;
pub type TestEntryHandle = *!?;
pub type DescribeScopeHandle = *!?;
pub type CallbackFnPtr = *!?;
pub type AbortSignalHandle = *!?;

pub const JS_UNDEFINED: JSValueHandle = 0;
pub const JS_TRUE: JSValueHandle = 7;
pub const JS_FALSE: JSValueHandle = 6;
pub const SCOPE_ID_ROOT: u32 = 0;
pub const TEXT_LEFT_OUT: string = "cannot inspect callback parameter because its source text is unavailable";

pub err TestContextError {
    JsException,
}

/// Runs after an attempt's hooks, in variant order. Within a kind, the last registered runs first.
pub enum Deferred: u8 {
    /// A function `beforeEach` returned.
    Teardown = 0,
    Fixture = 1,
    OnTestFinished = 2,
    OnTestFailed = 3,
    /// The rest of an `aroundEach` hook. Everything above runs before `runTest()` resolves.
    Around = 4,
    /// A fixture set up for an `aroundEach` hook.
    AroundFixture = 5,
}

pub enum ScopeMode: u8 {
    Normal = 0,
    Skip = 1,
    Todo = 2,
    FilteredOut = 3,
    Failing = 4,
    Fails = 5,
}

pub enum Only: u8 {
    No = 0,
    Yes = 1,
}

pub enum Phase: u8 {
    Collection = 0,
    Execution = 1,
    Done = 2,
}

pub enum ExecutionResult: u8 {
    Pass = 0,
    Fail = 1,
    Skip = 2,
    Todo = 3,
    Timeout = 4,
}

pub enum CallbackMode: u8 {
    Require = 0,
    Optional = 1,
}

pub enum FunctionKind: u8 {
    Test = 0,
    Hook = 1,
    VitestHook = 2,
}

pub enum CommonAbortReason: u8 {
    Timeout = 0,
}

pub enum ContextParameterKind: u8 {
    Absent = 0,
    TextLeftOut = 1,
    Properties = 2,
    RestProperty = 3,
    OtherSome = 4,
    OtherNone = 5,
}

@c pub struct JsCallResult {
    ok: bool = false,
    value: JSValueHandle = 0,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
}

@c pub struct StateData {
    valid: bool = false,
    group_index: usize = 0,
    sequence_index: usize = 0,
    entry: u32 = 0,
    attempt: u32 = 0,
}

@c pub struct ParsedHookArgs {
    ok: bool = false,
    has_callback: bool = false,
    callback: JSValueHandle = 0,
    timeout: u32 = 0,
}

@c pub struct TestTaskInfo {
    valid: bool = false,
    file_id: u32 = 0,
    name: RawSlice = RawSlice{},
    base: BaseScopeHandle = null,
    has_parent: bool = false,
    parent_id: u32 = 0,
    mode: u8 = 0,
    concurrent: bool = false,
    timeout: u32 = 0,
    retry_count: u32 = 0,
    repeat_count: u32 = 0,
}

@c pub struct ContextParamInfo {
    kind: u8 = 0,
    /// Pre-formatted comma-separated quoted property names (for Properties) or raw parameter text (for OtherSome).
    text: RawBytes = RawBytes{},
    empty_properties: bool = false,
}

pub @c {
    fn Bun__TestContext__allocFixtures(cap: usize): ([*]usize!)?;
    fn Bun__TestContext__reallocFixtures(ptr: ([*]usize!)?, old_cap: usize, new_cap: usize): ([*]usize!)?;
    fn Bun__TestContext__freeFixtures(ptr: ([*]usize!)?, cap: usize);
    fn Bun__TestContext__freeBytes(ptr: ([*]u8!)?, len: usize);

    fn Bun__TestContext__scopeGlobal(cx: JsScopeHandle): JSGlobalObjectHandle;
    fn Bun__TestContext__throwMsg(global: JSGlobalObjectHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__TestContext__throwTypeError(global: JSGlobalObjectHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__TestContext__createError(global: JSGlobalObjectHandle, msg_ptr: ([*]const u8!)?, msg_len: usize): JSValueHandle;
    fn Bun__TestContext__createStaticString(global: JSGlobalObjectHandle, ptr: ([*]const u8!)?, len: usize): JsCallResult;
    fn Bun__TestContext__createUtf8String(global: JSGlobalObjectHandle, ptr: ([*]const u8!)?, len: usize): JsCallResult;

    fn Bun__TestContext__createEmptyObject(global: JSGlobalObjectHandle, capacity: usize): JSValueHandle;
    fn Bun__TestContext__createEmptyObjectNullProto(global: JSGlobalObjectHandle): JSValueHandle;
    fn Bun__TestContext__createEmptyArray(global: JSGlobalObjectHandle, len: usize): JsCallResult;
    fn Bun__TestContext__put(obj: JSValueHandle, global: JSGlobalObjectHandle, key_ptr: ([*]const u8!)?, key_len: usize, val: JSValueHandle);
    fn Bun__TestContext__putNonEnumerable(obj: JSValueHandle, global: JSGlobalObjectHandle, key_ptr: ([*]const u8!)?, key_len: usize, val: JSValueHandle);
    fn Bun__TestContext__get(obj: JSValueHandle, global: JSGlobalObjectHandle, key_ptr: ([*]const u8!)?, key_len: usize, out_found: *bool!): JsCallResult;
    fn Bun__TestContext__arrayPush(arr: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle): bool;
    fn Bun__TestContext__fromU32(v: u32): JSValueHandle;
    fn Bun__TestContext__fromBool(v: bool): JSValueHandle;
    fn Bun__TestContext__toError(val: JSValueHandle, out_is_err: *bool!): JSValueHandle;
    fn Bun__TestContext__isException(val: JSValueHandle, global: JSGlobalObjectHandle): bool;
    fn Bun__TestContext__isObjectOrSymbol(val: JSValueHandle): bool;
    fn Bun__TestContext__isObject(val: JSValueHandle): bool;
    fn Bun__TestContext__isString(val: JSValueHandle): bool;
    fn Bun__TestContext__isUndefined(val: JSValueHandle): bool;
    fn Bun__TestContext__toBunStringJs(val: JSValueHandle, global: JSGlobalObjectHandle): JsCallResult;
    fn Bun__TestContext__setPrototypeDirect(obj: JSValueHandle, proto: JSValueHandle, global: JSGlobalObjectHandle): bool;
    fn Bun__TestContext__expectGetConstructor(global: JSGlobalObjectHandle): JSValueHandle;

    fn Bun__TestContext__jsFunctionCreateAndBind(
        global: JSGlobalObjectHandle,
        this_val: JSValueHandle,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        length: u32,
        func: CallbackFnPtr,
        bound_args_ptr: ([*]const JSValueHandle!)?,
        bound_args_len: usize,
    ): JsCallResult;
    fn Bun__TestContext__jsFunctionCreate(
        global: JSGlobalObjectHandle,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        length: u32,
        func: CallbackFnPtr,
    ): JSValueHandle;

    fn Bun__TestContext__cbExpect(): CallbackFnPtr;
    fn Bun__TestContext__cbAssertions(): CallbackFnPtr;
    fn Bun__TestContext__cbHasAssertions(): CallbackFnPtr;
    fn Bun__TestContext__cbGetState(): CallbackFnPtr;
    fn Bun__TestContext__cbSetState(): CallbackFnPtr;
    fn Bun__TestContext__cbSoft(): CallbackFnPtr;
    fn Bun__TestContext__cbPoll(): CallbackFnPtr;
    fn Bun__TestContext__cbSkip(): CallbackFnPtr;
    fn Bun__TestContext__cbDeferHook(): CallbackFnPtr;
    fn Bun__TestContext__cbAnnotate(): CallbackFnPtr;
    fn Bun__TestContext__cbGetCurrentTest(): CallbackFnPtr;
    fn Bun__TestContext__cbRejectWithThis(): CallbackFnPtr;

    fn Bun__TestContext__toJs(ctx: *TestContext!, global: JSGlobalObjectHandle): JSValueHandle;
    fn Bun__TestContext__ofCall(this_val: JsLocalHandle): (*TestContext!)?;
    fn Bun__TestContext__resultGetCached(this_val: JSValueHandle, out_found: *bool!): JSValueHandle;
    fn Bun__TestContext__resultSetCached(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__TestContext__errorsGetCached(this_val: JSValueHandle, out_found: *bool!): JSValueHandle;
    fn Bun__TestContext__errorsSetCached(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__TestContext__annotationsGetCached(this_val: JSValueHandle, out_found: *bool!): JSValueHandle;
    fn Bun__TestContext__annotationsSetCached(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__TestContext__signalGetCached(this_val: JSValueHandle, out_found: *bool!): JSValueHandle;
    fn Bun__TestContext__signalSetCached(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);

    fn Bun__TestContext__abortSignalCreate(global: JSGlobalObjectHandle): JSValueHandle;
    fn Bun__TestContext__abortSignalFromJs(val: JSValueHandle): AbortSignalHandle;
    fn Bun__TestContext__abortSignalTrigger(sig: AbortSignalHandle, global: JSGlobalObjectHandle, reason: u8);
    fn Bun__TestContext__promiseResolved(global: JSGlobalObjectHandle, val: JSValueHandle): JSValueHandle;
    fn Bun__TestContext__promiseRejected(global: JSGlobalObjectHandle, err_val: JSValueHandle): JSValueHandle;

    fn Bun__TestContext__buntestDowngrade(strong: BunTestHandle): BunTestWeakHandle;
    fn Bun__TestContext__buntestWeakDrop(weak: BunTestWeakHandle);
    fn Bun__TestContext__buntestUpgrade(weak: BunTestWeakHandle): BunTestHandle;
    fn Bun__TestContext__buntestStrongDrop(strong: BunTestHandle);
    fn Bun__TestContext__buntestCloneActiveStrong(): BunTestHandle;

    fn Bun__TestContext__getSequence(buntest: BunTestHandle, group_idx: usize, seq_idx: usize): ExecutionSequenceHandle;
    fn Bun__TestContext__isRunning(buntest: BunTestHandle, seq: ExecutionSequenceHandle, this_val: JSValueHandle): bool;
    fn Bun__TestContext__sequenceActiveEntry(seq: ExecutionSequenceHandle): u32;
    fn Bun__TestContext__sequenceAttempt(seq: ExecutionSequenceHandle): u32;
    fn Bun__TestContext__sequenceIsBeforeRunTest(seq: ExecutionSequenceHandle, buntest: BunTestHandle): bool;
    fn Bun__TestContext__sequenceDefer(seq: ExecutionSequenceHandle, buntest: BunTestHandle, when: u8, cb: JSValueHandle, timeout: u32);
    fn Bun__TestContext__sequenceIsTimeout(seq: ExecutionSequenceHandle): bool;
    fn Bun__TestContext__sequenceSetResult(seq: ExecutionSequenceHandle, res: u8);
    fn Bun__TestContext__sequenceSyncResultInfo(
        seq: ExecutionSequenceHandle,
        buntest: BunTestHandle,
        out_state: *RawSlice!,
        out_retry: *u32!,
        out_repeat: *u32!,
    ): bool;
    fn Bun__TestContext__sequenceTaskInfo(seq: ExecutionSequenceHandle, buntest: BunTestHandle): TestTaskInfo;

    fn Bun__TestContext__parseHookArgs(
        global: JSGlobalObjectHandle,
        first: JsLocalHandle,
        second: JsLocalHandle,
        third: JsLocalHandle,
        sig_ptr: ([*]const u8!)?,
        sig_len: usize,
    ): ParsedHookArgs;

    fn Bun__TestContext__expectCallIn(global: JSGlobalObjectHandle, received: JSValueHandle, msg: JSValueHandle, state: StateData): JsCallResult;
    fn Bun__TestContext__expectSoftIn(global: JSGlobalObjectHandle, received: JSValueHandle, msg: JSValueHandle, state: StateData): JsCallResult;
    fn Bun__TestContext__expectPollIn(global: JSGlobalObjectHandle, cb: JSValueHandle, opts: JSValueHandle, state: StateData): JsCallResult;
    fn Bun__TestContext__expectAssertionsIn(global: JSGlobalObjectHandle, count: JSValueHandle, state: StateData): bool;
    fn Bun__TestContext__expectHasAssertionsIn(global: JSGlobalObjectHandle, state: StateData): bool;
    fn Bun__TestContext__expectGetStateIn(global: JSGlobalObjectHandle, state: StateData): JsCallResult;
    fn Bun__TestContext__expectSetStateIn(global: JSGlobalObjectHandle, merge: JSValueHandle, state: StateData): bool;
    fn Bun__TestContext__captureCallSite(global: JSGlobalObjectHandle): JSValueHandle;

    fn Bun__TestContext__getCurrentTestContext(global: JSGlobalObjectHandle, buntest: BunTestHandle, out_found: *bool!): JSValueHandle;
    fn Bun__TestContext__scopeMode(base: BaseScopeHandle): u8;
    fn Bun__TestContext__scopeOnly(base: BaseScopeHandle): u8;
    fn Bun__TestContext__putFullNames(global: JSGlobalObjectHandle, task: JSValueHandle, buntest: BunTestHandle, base: BaseScopeHandle): bool;
    fn Bun__TestContext__suiteTask(global: JSGlobalObjectHandle, buntest: BunTestHandle, scope_id: u32): JsCallResult;
    fn Bun__TestContext__contextParameterOf(callback: JSValueHandle, context_index: usize): ContextParamInfo;
}

/// Owned byte buffer returned by FFI with deterministic RAII release.
struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len] };
        }
        return "";
    }

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__TestContext__freeBytes(p, n); }
        }
    }
}

/// Owned fixture definition ID list with deterministic RAII cleanup.
struct FixtureList {
    ptr: ([*]usize!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn contains(def: usize): bool {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                if (unsafe { p[i] } == def) return true;
            }
        }
        return false;
    }

    fn push(*_, def: usize) {
        if (_.len >= _.cap) {
            const new_cap: usize = if (_.cap == 0) 4 else _.cap * 2;
            const next = if (p := _.ptr)
                unsafe { Bun__TestContext__reallocFixtures(p, _.cap, new_cap) }
            else
                unsafe { Bun__TestContext__allocFixtures(new_cap) };
            if (next == null) return;
            _.ptr = next;
            _.cap = new_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = def; }
            _.len += 1;
        }
    }

    fn remove(*_, def: usize) {
        if (_.ptr != null) {
            let p = _.ptr.?;
            let write_idx: usize = 0;
            let read_idx: usize = 0;
            while (read_idx < _.len) : (read_idx += 1) {
                const v = unsafe { p[read_idx] };
                if (v != def) {
                    unsafe { p[write_idx] = v; }
                    write_idx += 1;
                }
            }
            _.len = write_idx;
        }
    }

    ~init() {
        if (p := _.ptr) {
            if (_.cap > 0) {
                unsafe { Bun__TestContext__freeFixtures(p, _.cap); }
            }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

/// RAII guard for a strong `BunTest` reference upgraded from `BunTestWeakHandle`.
struct StrongBunTest {
    handle: BunTestHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__TestContext__buntestStrongDrop(h); }
        }
    }
}

pub fn bound(
    global: JSGlobalObjectHandle,
    this_value: JSValueHandle,
    name: string,
    length: u32,
    func: CallbackFnPtr,
): JSValueHandle! {
    const res = unsafe {
        Bun__TestContext__jsFunctionCreateAndBind(global, this_value, name.ptr, name.len, length, func, null, 0)
    };
    if (!res.ok) return TestContextError.JsException;
    return res.value;
}

fn ascii(global: JSGlobalObjectHandle, text: string): JSValueHandle! {
    const res = unsafe { Bun__TestContext__createStaticString(global, text.ptr, text.len) };
    if (!res.ok) return TestContextError.JsException;
    return res.value;
}

fn utf8Js(global: JSGlobalObjectHandle, text: []const u8): JSValueHandle! {
    const res = unsafe { Bun__TestContext__createUtf8String(global, text.ptr, text.len) };
    if (!res.ok) return TestContextError.JsException;
    return res.value;
}

fn putProp(obj: JSValueHandle, global: JSGlobalObjectHandle, key: string, val: JSValueHandle) {
    unsafe { Bun__TestContext__put(obj, global, key.ptr, key.len, val); }
}

pub struct TestContext {
    buntest: BunTestWeakHandle = null,
    group_index: usize = 0,
    sequence_index: usize = 0,
    fixtures: FixtureList = FixtureList{},

    /// Vitest passes the context where Jest passes `done`, so a Jest-style `done()` call lands here.
    fn callInstance(cx: JsScopeHandle): JSValueHandle! {
        const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
        const msg = "done() callback is deprecated, use promise instead";
        unsafe { Bun__TestContext__throwMsg(global, msg.ptr, msg.len); }
        return TestContextError.JsException;
    }

    static fn create(
        global: JSGlobalObjectHandle,
        buntest: BunTestHandle,
        group_index: usize,
        sequence_index: usize,
    ): JSValueHandle {
        let ctx = TestContext{
            buntest: unsafe { Bun__TestContext__buntestDowngrade(buntest) },
            group_index: group_index,
            sequence_index: sequence_index,
            fixtures: FixtureList{},
        };
        return unsafe { Bun__TestContext__toJs(&ctx, global) };
    }

    fn hasFixture(definition: usize): bool {
        return _.fixtures.contains(definition);
    }

    fn addFixture(*_, definition: usize) {
        _.fixtures.push(definition);
    }

    fn removeFixture(*_, definition: usize) {
        _.fixtures.remove(definition);
    }

    static fn ofCall(global: JSGlobalObjectHandle, this_value: JsLocalHandle): (*TestContext!)! {
        if (ptr := unsafe { Bun__TestContext__ofCall(this_value) }) {
            return ptr;
        }
        const msg = "Expected this to be a test context";
        unsafe { Bun__TestContext__throwTypeError(global, msg.ptr, msg.len); }
        return TestContextError.JsException;
    }

    fn sequence(buntest: BunTestHandle): ExecutionSequenceHandle {
        return unsafe { Bun__TestContext__getSequence(buntest, _.group_index, _.sequence_index) };
    }

    fn running(buntest: BunTestHandle, this_value: JSValueHandle): ExecutionSequenceHandle {
        const nil_seq: ExecutionSequenceHandle = null;
        const seq = _.sequence(buntest);
        if (seq == null) return nil_seq;
        if (!unsafe { Bun__TestContext__isRunning(buntest, seq, this_value) }) return nil_seq;
        return seq;
    }

    static fn throwFinished(global: JSGlobalObjectHandle, name: string) {
        let buf: [128]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Cannot call {s}() after its test has finished",
            .{ name },
        ) catch "Cannot call method after its test has finished";
        unsafe { Bun__TestContext__throwMsg(global, msg.ptr, msg.len); }
    }

    /// Lets `expect()` attribute a call to this test even when other tests run concurrently.
    fn stateData(this_value: JSValueHandle): StateData {
        const strong = StrongBunTest{ handle: unsafe { Bun__TestContext__buntestUpgrade(_.buntest) } };
        if (strong.handle == null) return StateData{};
        const seq = _.running(strong.handle, this_value);
        if (seq == null) return StateData{};
        return StateData{
            valid: true,
            group_index: _.group_index,
            sequence_index: _.sequence_index,
            entry: unsafe { Bun__TestContext__sequenceActiveEntry(seq) },
            attempt: unsafe { Bun__TestContext__sequenceAttempt(seq) },
        };
    }

    /// Returns false if the test has finished.
    fn deferFixture(this_value: JSValueHandle, tear_down: JSValueHandle, timeout: u32): bool {
        const strong = StrongBunTest{ handle: unsafe { Bun__TestContext__buntestUpgrade(_.buntest) } };
        if (strong.handle == null) return false;
        const seq = _.running(strong.handle, this_value);
        if (seq == null) return false;
        const before = unsafe { Bun__TestContext__sequenceIsBeforeRunTest(seq, strong.handle) };
        const when = if (before) Deferred.AroundFixture else Deferred.Fixture;
        unsafe { Bun__TestContext__sequenceDefer(seq, strong.handle, u8(when), tear_down, timeout); }
        return true;
    }

    static fn result(this_value: JSValueHandle, global: JSGlobalObjectHandle): JSValueHandle {
        let found: bool = false;
        const cached = unsafe { Bun__TestContext__resultGetCached(this_value, &found) };
        if (found) return cached;
        const obj = unsafe { Bun__TestContext__createEmptyObject(global, 4) };
        unsafe { Bun__TestContext__resultSetCached(this_value, global, obj); }
        return obj;
    }

    static fn syncResult(
        this_value: JSValueHandle,
        global: JSGlobalObjectHandle,
        buntest: BunTestHandle,
        seq: ExecutionSequenceHandle,
    )! {
        let found: bool = false;
        const res_obj = unsafe { Bun__TestContext__resultGetCached(this_value, &found) };
        if (!found) return;
        let state_raw = RawSlice{};
        let retry_count: u32 = 0;
        let repeat_count: u32 = 0;
        if (!unsafe { Bun__TestContext__sequenceSyncResultInfo(seq, buntest, &state_raw, &retry_count, &repeat_count) }) {
            return;
        }
        const state_str = if (state_raw.ptr != null) unsafe { state_raw.ptr.?[0..state_raw.len] } else "";
        putProp(res_obj, global, "state", ascii(global, state_str)?);
        putProp(res_obj, global, "retryCount", unsafe { Bun__TestContext__fromU32(retry_count) });
        putProp(res_obj, global, "repeatCount", unsafe { Bun__TestContext__fromU32(repeat_count) });
    }

    static fn recordError(this_value: JSValueHandle, global: JSGlobalObjectHandle, thrown_in: JSValueHandle)! {
        let found: bool = false;
        let errors = unsafe { Bun__TestContext__errorsGetCached(this_value, &found) };
        if (!found) {
            const arr_res = unsafe { Bun__TestContext__createEmptyArray(global, 0) };
            if (!arr_res.ok) return TestContextError.JsException;
            errors = arr_res.value;
            unsafe { Bun__TestContext__errorsSetCached(this_value, global, errors); }
            putProp(TestContext.result(this_value, global), global, "errors", errors);
        }
        let is_err: bool = false;
        const converted = unsafe { Bun__TestContext__toError(thrown_in, &is_err) };
        let thrown = thrown_in;
        if (is_err) {
            thrown = converted;
        } else if (unsafe { Bun__TestContext__isException(thrown_in, global) }) {
            return;
        }
        if (unsafe { Bun__TestContext__isObjectOrSymbol(thrown) }) {
            if (!unsafe { Bun__TestContext__arrayPush(errors, global, thrown) }) {
                return TestContextError.JsException;
            }
            return;
        }
        const err_obj = unsafe { Bun__TestContext__createEmptyObject(global, 1) };
        const str_res = unsafe { Bun__TestContext__toBunStringJs(thrown, global) };
        if (!str_res.ok) return TestContextError.JsException;
        putProp(err_obj, global, "message", str_res.value);
        if (!unsafe { Bun__TestContext__arrayPush(errors, global, err_obj) }) {
            return TestContextError.JsException;
        }
    }

    static fn abortSignal(this_value: JSValueHandle, global: JSGlobalObjectHandle) {
        let found: bool = false;
        const sig_val = unsafe { Bun__TestContext__signalGetCached(this_value, &found) };
        if (!found) return;
        const sig = unsafe { Bun__TestContext__abortSignalFromJs(sig_val) };
        if (sig != null) {
            unsafe { Bun__TestContext__abortSignalTrigger(sig, global, u8(CommonAbortReason.Timeout)); }
        }
    }

    fn getTask(this_value: JSValueHandle, cx: JsScopeHandle): JSValueHandle! {
        const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
        const strong = StrongBunTest{ handle: unsafe { Bun__TestContext__buntestUpgrade(_.buntest) } };
        if (strong.handle == null) return JS_UNDEFINED;
        const seq = _.sequence(strong.handle);
        if (seq == null) return JS_UNDEFINED;
        const info = unsafe { Bun__TestContext__sequenceTaskInfo(seq, strong.handle) };
        if (!info.valid) return JS_UNDEFINED;

        const name_slice = if (info.name.ptr != null) unsafe { info.name.ptr.?[0..info.name.len] } else "";
        const task = unsafe { Bun__TestContext__createEmptyObject(global, 16) };
        let id_buf: [64]u8 = undefined;
        const id_str = std.fmt.bufPrint(
            id_buf[0..],
            "{d}_{d}_{d}",
            .{ info.file_id, _.group_index, _.sequence_index },
        ) catch "";
        putProp(task, global, "id", utf8Js(global, id_str)?);
        putProp(task, global, "type", ascii(global, "test")?);
        putProp(task, global, "name", utf8Js(global, name_slice)?);
        if (!unsafe { Bun__TestContext__putFullNames(global, task, strong.handle, info.base) }) {
            return TestContextError.JsException;
        }
        putProp(task, global, "mode", ascii(global, modeOf(info.base))?);
        putProp(task, global, "file", suiteTask(global, strong.handle, SCOPE_ID_ROOT)?);
        if (info.has_parent && info.parent_id != SCOPE_ID_ROOT) {
            putProp(task, global, "suite", suiteTask(global, strong.handle, info.parent_id)?);
        }
        if (info.mode == u8(ScopeMode.Fails)) {
            putProp(task, global, "fails", JS_TRUE);
        }
        if (info.concurrent) {
            putProp(task, global, "concurrent", JS_TRUE);
        }
        putProp(task, global, "timeout", unsafe { Bun__TestContext__fromU32(info.timeout) });
        putProp(task, global, "retry", unsafe { Bun__TestContext__fromU32(info.retry_count) });
        putProp(task, global, "repeats", unsafe { Bun__TestContext__fromU32(info.repeat_count) });
        putProp(task, global, "meta", unsafe { Bun__TestContext__createEmptyObjectNullProto(global) });
        putProp(task, global, "annotations", TestContext.annotations(this_value, global)?);
        putProp(task, global, "result", TestContext.result(this_value, global));
        const ctx_key = "context";
        unsafe { Bun__TestContext__putNonEnumerable(task, global, ctx_key.ptr, ctx_key.len, this_value); }
        TestContext.syncResult(this_value, global, strong.handle, seq)?;
        return task;
    }

    static fn annotations(this_value: JSValueHandle, global: JSGlobalObjectHandle): JSValueHandle! {
        let found: bool = false;
        const cached = unsafe { Bun__TestContext__annotationsGetCached(this_value, &found) };
        if (found) return cached;
        const arr_res = unsafe { Bun__TestContext__createEmptyArray(global, 0) };
        if (!arr_res.ok) return TestContextError.JsException;
        unsafe { Bun__TestContext__annotationsSetCached(this_value, global, arr_res.value); }
        return arr_res.value;
    }

    fn getSignal(this_value: JSValueHandle, cx: JsScopeHandle): JSValueHandle! {
        const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
        const signal = unsafe { Bun__TestContext__abortSignalCreate(global) };
        const strong = StrongBunTest{ handle: unsafe { Bun__TestContext__buntestUpgrade(_.buntest) } };
        if (strong.handle != null) {
            const seq = _.running(strong.handle, this_value);
            if (seq != null && unsafe { Bun__TestContext__sequenceIsTimeout(seq) }) {
                unsafe { Bun__TestContext__signalSetCached(this_value, global, signal); }
                TestContext.abortSignal(this_value, global);
            }
        }
        return signal;
    }

    fn getExpect(this_value: JSValueHandle, cx: JsScopeHandle): JSValueHandle! {
        const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
        const expect_fn = bound(global, this_value, "expect", 1, unsafe { Bun__TestContext__cbExpect() })?;
        const ctor = unsafe { Bun__TestContext__expectGetConstructor(global) };
        if (!unsafe { Bun__TestContext__setPrototypeDirect(expect_fn, ctor, global) }) {
            return TestContextError.JsException;
        }
        putProp(expect_fn, global, "assertions", bound(global, this_value, "assertions", 1, unsafe { Bun__TestContext__cbAssertions() })?);
        putProp(expect_fn, global, "hasAssertions", bound(global, this_value, "hasAssertions", 0, unsafe { Bun__TestContext__cbHasAssertions() })?);
        putProp(expect_fn, global, "getState", bound(global, this_value, "getState", 0, unsafe { Bun__TestContext__cbGetState() })?);
        putProp(expect_fn, global, "setState", bound(global, this_value, "setState", 1, unsafe { Bun__TestContext__cbSetState() })?);
        putProp(expect_fn, global, "soft", bound(global, this_value, "soft", 1, unsafe { Bun__TestContext__cbSoft() })?);
        putProp(expect_fn, global, "poll", bound(global, this_value, "poll", 1, unsafe { Bun__TestContext__cbPoll() })?);
        return expect_fn;
    }

    fn getSkip(this_value: JSValueHandle, cx: JsScopeHandle): JSValueHandle! {
        const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
        return bound(global, this_value, "skip", 2, unsafe { Bun__TestContext__cbSkip() });
    }

    fn getOnTestFinished(this_value: JSValueHandle, cx: JsScopeHandle): JSValueHandle! {
        const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
        return TestContext.deferHookFunction(global, this_value, "onTestFinished", false);
    }

    fn getOnTestFailed(this_value: JSValueHandle, cx: JsScopeHandle): JSValueHandle! {
        const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
        return TestContext.deferHookFunction(global, this_value, "onTestFailed", true);
    }

    fn getAnnotate(this_value: JSValueHandle, cx: JsScopeHandle): JSValueHandle! {
        const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
        return bound(global, this_value, "annotate", 3, unsafe { Bun__TestContext__cbAnnotate() });
    }

    static fn deferHookFunction(
        global: JSGlobalObjectHandle,
        this_value: JSValueHandle,
        name: string,
        only_if_failed: bool,
    ): JSValueHandle! {
        let bound_args: [1]JSValueHandle = [unsafe { Bun__TestContext__fromBool(only_if_failed) }];
        const res = unsafe {
            Bun__TestContext__jsFunctionCreateAndBind(
                global,
                this_value,
                name.ptr,
                name.len,
                2,
                Bun__TestContext__cbDeferHook(),
                bound_args[0..1].ptr,
                1,
            )
        };
        if (!res.ok) return TestContextError.JsException;
        return res.value;
    }

    static fn deferCall(
        global: JSGlobalObjectHandle,
        this_value: JsLocalHandle,
        first: JsLocalHandle,
        second: JsLocalHandle,
        third: JsLocalHandle,
        when: Deferred,
        name: string,
        signature: string,
    )! {
        const parsed = unsafe {
            Bun__TestContext__parseHookArgs(global, first, second, third, signature.ptr, signature.len)
        };
        if (!parsed.ok) return TestContextError.JsException;
        const ctx = TestContext.ofCall(global, this_value)?;
        const strong = StrongBunTest{ handle: unsafe { Bun__TestContext__buntestUpgrade(ctx.buntest) } };
        if (strong.handle != null) {
            const seq = unsafe { ctx.running(strong.handle, this_value) };
            if (seq != null) {
                if (parsed.has_callback) {
                    unsafe { Bun__TestContext__sequenceDefer(seq, strong.handle, u8(when), parsed.callback, parsed.timeout); }
                }
                return;
            }
        }
        TestContext.throwFinished(global, name);
        return TestContextError.JsException;
    }

    ~init() {
        if (_.buntest != null) {
            const w = _.buntest;
            _.buntest = null;
            unsafe { Bun__TestContext__buntestWeakDrop(w); }
        }
    }
}

pub fn expect(cx: JsScopeHandle, this_value: JsLocalHandle, received: JsLocalHandle, message: JsLocalHandle): JSValueHandle! {
    const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
    const ctx = TestContext.ofCall(global, this_value)?;
    const state = unsafe { ctx.stateData(this_value) };
    const res = unsafe { Bun__TestContext__expectCallIn(global, received, message, state) };
    if (!res.ok) return TestContextError.JsException;
    return res.value;
}

pub fn soft(cx: JsScopeHandle, this_value: JsLocalHandle, received: JsLocalHandle, message: JsLocalHandle): JSValueHandle! {
    const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
    const ctx = TestContext.ofCall(global, this_value)?;
    const state = unsafe { ctx.stateData(this_value) };
    const res = unsafe { Bun__TestContext__expectSoftIn(global, received, message, state) };
    if (!res.ok) return TestContextError.JsException;
    return res.value;
}

pub fn poll(cx: JsScopeHandle, this_value: JsLocalHandle, callback: JsLocalHandle, options: JsLocalHandle): JSValueHandle! {
    const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
    const ctx = TestContext.ofCall(global, this_value)?;
    const state = unsafe { ctx.stateData(this_value) };
    const res = unsafe { Bun__TestContext__expectPollIn(global, callback, options, state) };
    if (!res.ok) return TestContextError.JsException;
    return res.value;
}

pub fn assertions(cx: JsScopeHandle, this_value: JsLocalHandle, count: JsLocalHandle)! {
    const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
    const ctx = TestContext.ofCall(global, this_value)?;
    const state = unsafe { ctx.stateData(this_value) };
    if (!unsafe { Bun__TestContext__expectAssertionsIn(global, count, state) }) {
        return TestContextError.JsException;
    }
}

pub fn hasAssertions(cx: JsScopeHandle, this_value: JsLocalHandle)! {
    const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
    const ctx = TestContext.ofCall(global, this_value)?;
    const state = unsafe { ctx.stateData(this_value) };
    if (!unsafe { Bun__TestContext__expectHasAssertionsIn(global, state) }) {
        return TestContextError.JsException;
    }
}

pub fn getState(cx: JsScopeHandle, this_value: JsLocalHandle): JSValueHandle! {
    const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
    const ctx = TestContext.ofCall(global, this_value)?;
    const state = unsafe { ctx.stateData(this_value) };
    const res = unsafe { Bun__TestContext__expectGetStateIn(global, state) };
    if (!res.ok) return TestContextError.JsException;
    return res.value;
}

pub fn setState(cx: JsScopeHandle, this_value: JsLocalHandle, state_to_merge: JsLocalHandle)! {
    const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
    const ctx = TestContext.ofCall(global, this_value)?;
    const state = unsafe { ctx.stateData(this_value) };
    if (!unsafe { Bun__TestContext__expectSetStateIn(global, state_to_merge, state) }) {
        return TestContextError.JsException;
    }
}

/// `skip(note?)` or `skip(condition, note?)`. As in Vitest, only a literal `false` condition doesn't skip.
pub fn skip(cx: JsScopeHandle, this_value: JsLocalHandle, condition: JsLocalHandle, note_in: JsLocalHandle)! {
    const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
    if (condition == JS_FALSE) return;
    const ctx = TestContext.ofCall(global, this_value)?;
    const strong = StrongBunTest{ handle: unsafe { Bun__TestContext__buntestUpgrade(ctx.buntest) } };
    if (strong.handle != null) {
        const seq = unsafe { ctx.running(strong.handle, this_value) };
        if (seq != null) {
            unsafe { Bun__TestContext__sequenceSetResult(seq, u8(ExecutionResult.Skip)); }
            const res_obj = TestContext.result(this_value, global);
            putProp(res_obj, global, "pending", JS_TRUE);
            const note = if (unsafe { Bun__TestContext__isString(condition) }) condition else note_in;
            if (!unsafe { Bun__TestContext__isUndefined(note) }) {
                putProp(res_obj, global, "note", note);
            }
            TestContext.syncResult(this_value, global, strong.handle, seq)?;
            const msg = "test is skipped; abort execution";
            unsafe { Bun__TestContext__throwMsg(global, msg.ptr, msg.len); }
            return TestContextError.JsException;
        }
    }
    TestContext.throwFinished(global, "skip");
    return TestContextError.JsException;
}

pub fn deferHook(
    cx: JsScopeHandle,
    this_value: JsLocalHandle,
    only_if_failed: bool,
    first: JsLocalHandle,
    second: JsLocalHandle,
    third: JsLocalHandle,
)! {
    const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
    if (only_if_failed) {
        TestContext.deferCall(global, this_value, first, second, third, Deferred.OnTestFailed, "onTestFailed", "onTestFailed()")?;
    } else {
        TestContext.deferCall(global, this_value, first, second, third, Deferred.OnTestFinished, "onTestFinished", "onTestFinished()")?;
    }
}

pub fn annotate(
    cx: JsScopeHandle,
    this_value: JsLocalHandle,
    message: JsLocalHandle,
    kind_in: JsLocalHandle,
    attachment_in: JsLocalHandle,
): JSValueHandle! {
    const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
    const ctx = TestContext.ofCall(global, this_value)?;
    const strong = StrongBunTest{ handle: unsafe { Bun__TestContext__buntestUpgrade(ctx.buntest) } };
    let is_running: bool = false;
    if (strong.handle != null) {
        is_running = unsafe { ctx.running(strong.handle, this_value) } != null;
    }
    if (!is_running) {
        TestContext.throwFinished(global, "annotate");
        return TestContextError.JsException;
    }
    let kind = kind_in;
    let attachment = attachment_in;
    if (unsafe { Bun__TestContext__isObject(kind_in) }) {
        kind = JS_UNDEFINED;
        attachment = kind_in;
    }
    const annotation = unsafe { Bun__TestContext__createEmptyObject(global, 3) };
    putProp(annotation, global, "message", message);
    const kind_val = if (unsafe { Bun__TestContext__isUndefined(kind) }) ascii(global, "notice")? else kind;
    putProp(annotation, global, "type", kind_val);
    if (!unsafe { Bun__TestContext__isUndefined(attachment) }) {
        putProp(annotation, global, "attachment", attachment);
    }
    const anns = TestContext.annotations(this_value, global)?;
    if (!unsafe { Bun__TestContext__arrayPush(anns, global, annotation) }) {
        return TestContextError.JsException;
    }
    return unsafe { Bun__TestContext__promiseResolved(global, annotation) };
}

/// `TestRunner.getCurrentTest()`: the running test's `task`.
pub fn getCurrentTest(cx: JsScopeHandle): JSValueHandle! {
    const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
    const strong = StrongBunTest{ handle: unsafe { Bun__TestContext__buntestCloneActiveStrong() } };
    if (strong.handle == null) return JS_UNDEFINED;
    let found_ctx: bool = false;
    const context_val = unsafe { Bun__TestContext__getCurrentTestContext(global, strong.handle, &found_ctx) };
    if (!found_ctx) return JS_UNDEFINED;
    let found_prop: bool = false;
    const key = "task";
    const res = unsafe { Bun__TestContext__get(context_val, global, key.ptr, key.len, &found_prop) };
    if (!res.ok) return TestContextError.JsException;
    if (!found_prop) return JS_UNDEFINED;
    return res.value;
}

/// Of Vitest's `TestRunner`, only what test code calls.
pub fn createTestRunner(global: JSGlobalObjectHandle): JSValueHandle {
    const runner = unsafe { Bun__TestContext__createEmptyObject(global, 1) };
    const fn_name = "getCurrentTest";
    const fn_val = unsafe {
        Bun__TestContext__jsFunctionCreate(global, fn_name.ptr, fn_name.len, 0, Bun__TestContext__cbGetCurrentTest())
    };
    putProp(runner, global, "getCurrentTest", fn_val);
    return runner;
}

fn modeOf(base: BaseScopeHandle): string {
    const m: ScopeMode = @enumFromInt(unsafe { Bun__TestContext__scopeMode(base) });
    const only: Only = @enumFromInt(unsafe { Bun__TestContext__scopeOnly(base) });
    return switch (m) {
        .Skip, .FilteredOut => "skip",
        .Todo => "todo",
        .Normal, .Failing, .Fails => if (only == Only.Yes) "only" else "run",
    };
}

pub fn suiteTask(global: JSGlobalObjectHandle, buntest: BunTestHandle, scope_id: u32): JSValueHandle! {
    const res = unsafe { Bun__TestContext__suiteTask(global, buntest, scope_id) };
    if (!res.ok) return TestContextError.JsException;
    return res.value;
}

/// Rejects rather than throws, so the report shows the error's own stack and not the `throw` site's.
pub fn rejectWithThis(cx: JsScopeHandle, this_value: JsLocalHandle): JSValueHandle {
    const global = unsafe { Bun__TestContext__scopeGlobal(cx) };
    return unsafe { Bun__TestContext__promiseRejected(global, this_value) };
}

/// Only an extended `test`'s hooks have fixtures. Any other callback that destructures one fails when the hook runs.
/// `context_index` is 1 for `aroundAll`, whose first parameter is `runSuite`.
pub fn suiteHook(
    global: JSGlobalObjectHandle,
    name: string,
    callback: JSValueHandle,
    context_index: usize,
    has_fixtures: bool,
): JSValueHandle! {
    const ordinal = if (context_index == 0) "first" else "second";
    let hint_buf: [256]u8 = undefined;
    const hint = if (context_index == 0)
        std.fmt.bufPrint(hint_buf[0..], "The suite is the second argument: {s}(({{}}, suite) => {{}})", .{ name }) catch ""
    else
        std.fmt.bufPrint(hint_buf[0..], "The suite is the third argument: {s}((runSuite, {{}}, suite) => {{}})", .{ name }) catch "";

    const info = unsafe { Bun__TestContext__contextParameterOf(callback, context_index) };
    const text_owned = OwnedBytes{ ptr: info.text.ptr, len: info.text.len };
    const kind: ContextParameterKind = @enumFromInt(info.kind);

    let msg_buf: [512]u8 = undefined;
    let err_msg: []const u8 = "";
    if (kind == ContextParameterKind.Absent) {
        return callback;
    } else if (kind == ContextParameterKind.TextLeftOut) {
        if (!has_fixtures) return callback;
        err_msg = std.fmt.bufPrint(msg_buf[0..], "{s}(): {s}", .{ name, TEXT_LEFT_OUT }) catch "";
    } else if (kind == ContextParameterKind.Properties) {
        if (has_fixtures || info.empty_properties) return callback;
        err_msg = std.fmt.bufPrint(
            msg_buf[0..],
            "{s}() has no fixtures for its callback, which destructures {s}. {s}",
            .{ name, text_owned.slice(), hint },
        ) catch "";
    } else if (kind == ContextParameterKind.RestProperty) {
        err_msg = std.fmt.bufPrint(
            msg_buf[0..],
            "{s}() has no fixtures for its callback, which destructures a rest property. {s}",
            .{ name, hint },
        ) catch "";
    } else if (kind == ContextParameterKind.OtherSome) {
        err_msg = std.fmt.bufPrint(
            msg_buf[0..],
            "{s}() expects the {s} parameter of its callback to be an object destructuring pattern, received \"{s}\". {s}",
            .{ name, ordinal, text_owned.slice(), hint },
        ) catch "";
    } else {
        err_msg = std.fmt.bufPrint(
            msg_buf[0..],
            "{s}() expects the {s} parameter of its callback to be an object destructuring pattern. {s}",
            .{ name, ordinal, hint },
        ) catch "";
    }
    const err_val = unsafe { Bun__TestContext__createError(global, err_msg.ptr, err_msg.len) };
    return rejecting(global, err_val);
}

pub fn rejecting(global: JSGlobalObjectHandle, error_val: JSValueHandle): JSValueHandle! {
    let args: [1]JSValueHandle = [unsafe { Bun__TestContext__captureCallSite(global) }];
    const empty = "";
    const res = unsafe {
        Bun__TestContext__jsFunctionCreateAndBind(
            global,
            error_val,
            empty.ptr,
            0,
            0,
            Bun__TestContext__cbRejectWithThis(),
            args[0..1].ptr,
            1,
        )
    };
    if (!res.ok) return TestContextError.JsException;
    return res.value;
}
