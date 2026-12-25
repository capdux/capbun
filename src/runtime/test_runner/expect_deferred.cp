// Source: bun-v1.5.0 src/runtime/test_runner/expect_deferred.rs | Eco: bun-only

//! A matcher that hits a pending promise returns its own promise and re-runs from the top once
//! the pending one settles. The re-run replays the recorded results of earlier user-code calls
//! (`Pass.once`) instead of calling user code again.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopePtr = *!?;
pub type ExpectPtr = *!?;
pub type BunTestPtr = *!?;
pub type BunTestWeakPtr = *!?;
pub type ExecutionSequencePtr = *!?;
pub type StrongHandle = *!?;
pub type StrongVecHandle = *!?;
pub type ExpectDeferredPtr = *!?;
pub type BunStringHandle = *!?;
pub type JSValue = i64;

pub const JSHostFn = *const fn (global: JSGlobalObjectPtr, call_frame: *!?) callconv(.c) JSValue;
pub const MatcherCallbackFn = *const fn (ctx: *!?, cx: JsScopePtr, call: *const MatcherCall!) callconv(.c) JsValueResult;
pub const AskCallbackFn = *const fn (ctx: *!?) callconv(.c) JsValueResult;

pub const JSVALUE_ZERO: JSValue = 0;
pub const JSVALUE_NULL: JSValue = 2;
pub const JSVALUE_UNDEFINED: JSValue = 10;

pub const U32_MAX: u32 = 4294967295;
pub const PASS_RECENT: usize = 4;
pub const PASS_STRIDE: u32 = 4;
pub const MAX_REPLAYS: u32 = 2000;

/// Vitest rejects these too. A throw from the polled function is just retried,
/// and a new snapshot passes on the first try.
pub const NOT_POLLED: [6]string = ["toThrow", "toThrowError", "toMatchSnapshot", "toMatchInlineSnapshot", "toThrowErrorMatchingSnapshot", "toThrowErrorMatchingInlineSnapshot"];

pub err JsError {
    Thrown,
    Terminated,
    OutOfMemory,
}

pub enum JsResultKind: u8 {
    Ok = 0,
    Thrown = 1,
    Terminated = 2,
    OutOfMemory = 3,
}

@c pub struct JsValueResult {
    kind: u8 = 0,
    value: JSValue = JSVALUE_ZERO,
    static fn ok(val: JSValue): JsValueResult { return JsValueResult{ kind: 0, value: val }; }
    static fn thrown(): JsValueResult { return JsValueResult{ kind: 1, value: JSVALUE_ZERO }; }
    static fn terminated(): JsValueResult { return JsValueResult{ kind: 2, value: JSVALUE_ZERO }; }
    fn isOk(): bool { return _.kind == 0; }
    fn isThrown(): bool { return _.kind == 1; }
    fn isTerminated(): bool { return _.kind == 2; }
    fn toError(): JsError {
        if (_.kind == 1) return error.Thrown;
        if (_.kind == 2) return error.Terminated;
        return error.OutOfMemory;
    }
    fn unwrap(): JSValue!JsError { if (_.kind == 0) return _.value; return _.toError(); }
}

pub enum UnwrapMode: u8 {
    LeaveUnhandled = 0,
    MarkHandled = 1,
}

pub enum UnwrappedKind: u8 {
    Pending = 0,
    Fulfilled = 1,
    Rejected = 2,
}

@c pub struct UnwrappedPromise {
    kind: u8 = 0,
    value: JSValue = JSVALUE_ZERO,
}

pub enum PromiseModifier: u8 {
    None = 0,
    Resolves = 1,
    Rejects = 2,
}

@c pub struct Flags {
    bits: u8 = 0,
    static fn notMask(): u8 { return 1; }
    fn isPlain(): bool { return (_.bits & 0xFE) == 0; }
    fn promise(): PromiseModifier {
        const p = (_.bits >> 1) & 0x03;
        if (p == 1) return PromiseModifier.Resolves;
        if (p == 2) return PromiseModifier.Rejects;
        return PromiseModifier.None;
    }
    fn poll(): bool { return (_.bits & 0x08) != 0; }
    fn soft(): bool { return (_.bits & 0x10) != 0; }
    fn maskedNot(): Flags { return Flags{ bits: _.bits & Flags.notMask() }; }
}

pub enum Phase: u8 {
    Collection = 0,
    Execution = 1,
    Done = 2,
}

pub enum RefDataKind: u8 {
    Start = 0,
    Execution = 1,
    Done = 2,
}

@c pub struct RefDataValue {
    kind: u8 = 0,
    group_index: usize = 0,
    has_entry_data: bool = false,
    entry_index: usize = 0,
    static fn start(): RefDataValue { return RefDataValue{ kind: 0, group_index: 0, has_entry_data: false, entry_index: 0 }; }
    static fn done(): RefDataValue { return RefDataValue{ kind: 2, group_index: 0, has_entry_data: false, entry_index: 0 }; }
    static fn executionGroup(group_index: usize): RefDataValue { return RefDataValue{ kind: 1, group_index: group_index, has_entry_data: false, entry_index: 0 }; }
    static fn executionEntry(group_index: usize, entry_index: usize): RefDataValue {
        return RefDataValue{ kind: 1, group_index: group_index, has_entry_data: true, entry_index: entry_index };
    }
    fn isExecution(): bool { return _.kind == 1; }
    fn isExecutionGroup(): bool { return _.kind == 1 && !_.has_entry_data; }
    fn isExecutionEntry(): bool { return _.kind == 1 && _.has_entry_data; }
}

@c pub struct Timespec {
    sec: i64 = 0,
    nsec: i64 = 0,
    static fn epoch(): Timespec { return Timespec{ sec: 0, nsec: 0 }; }
    static fn nowRealTime(): Timespec {
        let ts = Timespec{};
        unsafe { Bun__Timespec__nowForceRealTime(&ts); }
        return ts;
    }
    fn eql(other: Timespec): bool { return _.sec == other.sec && _.nsec == other.nsec; }
    fn isLt(other: Timespec): bool { if (_.sec != other.sec) return _.sec < other.sec; return _.nsec < other.nsec; }
    fn isGt(other: Timespec): bool { if (_.sec != other.sec) return _.sec > other.sec; return _.nsec > other.nsec; }
    fn addMs(ms: i64): Timespec {
        let out = Timespec{};
        unsafe { Bun__Timespec__addMs(_, ms, &out); }
        return out;
    }
}

pub enum StepResultKind: u8 {
    Complete = 0,
    Waiting = 1,
}

@c pub struct StepResult {
    kind: u8 = 0,
    timeout: Timespec = Timespec{},
    static fn complete(): StepResult { return StepResult{ kind: 0, timeout: Timespec.epoch() }; }
    static fn waiting(timeout: Timespec): StepResult { return StepResult{ kind: 1, timeout: timeout }; }
}

@c pub struct CallerSrcLoc {
    source_url: BunStringHandle = null,
    line: u32 = 0,
    column: u32 = 0,
    ~init() {
        if (s := _.source_url) {
            _.source_url = null;
            unsafe { Bun__BunString__deref(s); }
        }
    }
}

pub @c {
    // Core ExpectDeferred C++ bindings
    fn ExpectDeferred__callWhenSettled(global: JSGlobalObjectPtr, promise: JSValue, function: JSValue, deferred: JSValue);
    fn ExpectDeferred__then(global: JSGlobalObjectPtr, promise: JSValue, on_fulfilled: JSValue): JSValue;
    fn ExpectDeferred__takeThrown(global: JSGlobalObjectPtr): JSValue;
    fn ExpectDeferred__isHandled(promise: JSValue): bool;
    fn ExpectDeferred__captureCallSite(global: JSGlobalObjectPtr): JSValue;
    fn ExpectDeferred__continueStackAt(global: JSGlobalObjectPtr, err_val: JSValue, call_site: JSValue);
    fn ExpectDeferred__location(global: JSGlobalObjectPtr, call_site: JSValue, source_url_out: *BunStringHandle!, line_out: *u32!, column_out: *u32!);
    // Generated host callbacks
    fn Bun__ExpectDeferred__onSettled(global: JSGlobalObjectPtr, call_frame: *!?): JSValue;
    fn Bun__ExpectDeferred__pollOnce(global: JSGlobalObjectPtr, call_frame: *!?): JSValue;
    fn Bun__ExpectDeferred__checkPolled(global: JSGlobalObjectPtr, call_frame: *!?): JSValue;
    // Generated ExpectDeferred cached JS slots
    fn Bun__ExpectDeferred__awaitedGetCached(deferred: JSValue, out_val: *JSValue!): bool;
    fn Bun__ExpectDeferred__awaitedSetCached(deferred: JSValue, global: JSGlobalObjectPtr, val: JSValue);
    fn Bun__ExpectDeferred__journalGetCached(deferred: JSValue, out_val: *JSValue!): bool;
    fn Bun__ExpectDeferred__journalSetCached(deferred: JSValue, global: JSGlobalObjectPtr, val: JSValue);
    fn Bun__ExpectDeferred__expectGetCached(deferred: JSValue, out_val: *JSValue!): bool;
    fn Bun__ExpectDeferred__expectSetCached(deferred: JSValue, global: JSGlobalObjectPtr, val: JSValue);
    fn Bun__ExpectDeferred__callGetCached(deferred: JSValue, out_val: *JSValue!): bool;
    fn Bun__ExpectDeferred__callSetCached(deferred: JSValue, global: JSGlobalObjectPtr, val: JSValue);
    fn Bun__ExpectDeferred__promiseGetCached(deferred: JSValue, out_val: *JSValue!): bool;
    fn Bun__ExpectDeferred__promiseSetCached(deferred: JSValue, global: JSGlobalObjectPtr, val: JSValue);
    fn Bun__ExpectDeferred__callSiteGetCached(deferred: JSValue, out_val: *JSValue!): bool;
    fn Bun__ExpectDeferred__callSiteSetCached(deferred: JSValue, global: JSGlobalObjectPtr, val: JSValue);
    fn Bun__ExpectDeferred__toJs(deferred: *ExpectDeferred!, global: JSGlobalObjectPtr): JSValue;
    fn Bun__ExpectDeferred__fromJs(val: JSValue): ExpectDeferredPtr;
    // Expect cached JS slots & Expect methods
    fn Bun__Expect__capturedValueGetCached(expect_val: JSValue, out_val: *JSValue!): bool;
    fn Bun__Expect__capturedValueSetCached(expect_val: JSValue, global: JSGlobalObjectPtr, val: JSValue);
    fn Bun__Expect__resultValueGetCached(expect_val: JSValue, out_val: *JSValue!): bool;
    fn Bun__Expect__resultValueSetCached(expect_val: JSValue, global: JSGlobalObjectPtr, val: JSValue);
    fn Bun__Expect__getFlags(expect: ExpectPtr): u8;
    fn Bun__Expect__setMatcherRan(expect: ExpectPtr, ran: bool);
    fn Bun__Expect__isVitest(expect: ExpectPtr): bool;
    fn Bun__Expect__incrementCallCounter(expect: ExpectPtr);
    fn Bun__Expect__addCallCounter(expect: ExpectPtr, delta: i32);
    fn Bun__Expect__promiseToAwait(global: JSGlobalObjectPtr, val: JSValue, out_promise: *JSValue!): u8;
    fn Bun__Expect__createPrivateCopy(expect: ExpectPtr, global: JSGlobalObjectPtr, flags: u8, with_parent: bool): JSValue;
    fn Bun__Expect__getParentInfo(expect: ExpectPtr, out_weak: *BunTestWeakPtr!, out_phase: *RefDataValue!): bool;
    // Timespec & String
    fn Bun__Timespec__nowForceRealTime(out: *Timespec!);
    fn Bun__Timespec__addMs(ts: Timespec, ms: i64, out: *Timespec!);
    fn Bun__BunString__deref(s: BunStringHandle);
    // Strong & Unclaimed backing storage
    fn Bun__Strong__create(val: JSValue, global: JSGlobalObjectPtr): StrongHandle;
    fn Bun__Strong__get(handle: StrongHandle): JSValue;
    fn Bun__Strong__destroy(handle: StrongHandle);
    fn Bun__UnclaimedVec__create(): StrongVecHandle;
    fn Bun__UnclaimedVec__destroy(vec: StrongVecHandle);
    fn Bun__UnclaimedVec__push(vec: StrongVecHandle, handle: StrongHandle): usize;
    fn Bun__UnclaimedVec__nextCall(vec: StrongVecHandle, index: *usize!, out_val: *JSValue!): bool;
    fn Bun__UnclaimedVec__remove(vec: StrongVecHandle, index: usize);
    // BunTest / ExecutionSequence / ViWait
    fn Bun__BunTestWeak__clone(weak: BunTestWeakPtr): BunTestWeakPtr;
    fn Bun__BunTestWeak__drop(weak: BunTestWeakPtr);
    fn Bun__BunTestWeak__upgrade(weak: BunTestWeakPtr): BunTestPtr;
    fn Bun__BunTest__deref(bt: BunTestPtr);
    fn Bun__BunTest__phase(bt: BunTestPtr): u8;
    fn Bun__BunTest__executionGroupIndex(bt: BunTestPtr): usize;
    fn Bun__BunTest__executionOnStack(bt: BunTestPtr, out_has: *bool!, out_idx: *usize!);
    fn Bun__BunTest__getSequence(bt: BunTestPtr, entry: *const RefDataValue!): ExecutionSequencePtr;
    fn Bun__BunTest__activeGroupPendingMatchers(bt: BunTestPtr): (*u32!)?;
    fn Bun__BunTest__unclaimedPtr(bt: BunTestPtr): (*Unclaimed!)?;
    fn Bun__BunTest__sequencePendingMatchers(seq: ExecutionSequencePtr): (*u32!)?;
    fn Bun__BunTest__sequenceActiveTimeout(bt: BunTestPtr, seq: ExecutionSequencePtr, out_ts: *Timespec!): bool;
    fn Bun__BunTest__sequenceMaybeSkipGet(seq: ExecutionSequencePtr): bool;
    fn Bun__BunTest__sequenceMaybeSkipSet(seq: ExecutionSequencePtr, val: bool);
    fn Bun__BunTest__sequenceCallbackDoneTake(seq: ExecutionSequencePtr): bool;
    fn Bun__BunTest__onUncaughtException(bt: BunTestPtr, global: JSGlobalObjectPtr, has_err: bool, err_val: JSValue, is_rejected: bool, entry: *const RefDataValue!);
    fn Bun__BunTest__addResult(bt: BunTestPtr, entry: *const RefDataValue!);
    fn Bun__BunTest__runNextTick(weak: BunTestWeakPtr, global: JSGlobalObjectPtr, entry: *const RefDataValue!);
    fn Bun__BunTest__defaultTimeoutMs(bt: BunTestPtr): u32;
    fn Bun__ViWait__pollMatcher(global: JSGlobalObjectPtr, attempt: JSValue, interval_ms: u32, timeout_ms: u32, has_entry: bool, entry: *RunningEntry!, out_val: *JSValue!): u8;
    // Runtime TLS matcher pass slot
    fn Bun__RuntimeState__matcherPassGet(): (*const Pass!)?;
    fn Bun__RuntimeState__matcherPassReplace(next: (*const Pass!)?): (*const Pass!)?;
    fn Bun__RuntimeState__matcherPassSet(next: (*const Pass!)?);
    // JSGlobalObject / JSValue / JSPromise / JSFunction / VM
    fn Bun__JsScope__global(cx: JsScopePtr): JSGlobalObjectPtr;
    fn Bun__JSGlobalObject__autoGarbageCollect(global: JSGlobalObjectPtr);
    fn Bun__JSGlobalObject__hasPendingTerminationException(global: JSGlobalObjectPtr): bool;
    fn Bun__JSGlobalObject__takeException(global: JSGlobalObjectPtr, err_kind: u8): JSValue;
    fn Bun__JSGlobalObject__clearException(global: JSGlobalObjectPtr);
    fn Bun__JSGlobalObject__throwValue(global: JSGlobalObjectPtr, val: JSValue): u8;
    fn Bun__JSGlobalObject__throwMessage(global: JSGlobalObjectPtr, ptr: ([*]const u8!)?, len: usize): u8;
    fn Bun__JSGlobalObject__throwMaxReplays(global: JSGlobalObjectPtr, callee: JSValue, max_replays: u32): u8;
    fn Bun__JSGlobalObject__throwPollUnsupported(global: JSGlobalObjectPtr, callee: JSValue): u8;
    fn Bun__JSGlobalObject__createErrorMessage(global: JSGlobalObjectPtr, ptr: ([*]const u8!)?, len: usize): JSValue;
    fn Bun__JSGlobalObject__createFileTimeoutError(global: JSGlobalObjectPtr, timeout_ms: u32): JSValue;
    fn Bun__JSValue__isEmpty(val: JSValue): bool;
    fn Bun__JSValue__isInt32(val: JSValue): bool;
    fn Bun__JSValue__toInt32(val: JSValue): i32;
    fn Bun__JSValue__fromInt32(n: i32): JSValue;
    fn Bun__JSValue__isCallable(val: JSValue): bool;
    fn Bun__JSValue__toError(val: JSValue, out_err: *JSValue!): bool;
    fn Bun__JSValue__asAnyPromise(val: JSValue): JSValue;
    fn Bun__JSValue__asPromise(val: JSValue): JSValue;
    fn Bun__JSValue__unwrapPromise(global: JSGlobalObjectPtr, promise: JSValue, mode: u8, out: *UnwrappedPromise!);
    fn Bun__JSValue__createArrayFromSlice(global: JSGlobalObjectPtr, ptr: ([*]const JSValue!)?, len: usize, out_arr: *JSValue!): u8;
    fn Bun__JSValue__getLength(val: JSValue, global: JSGlobalObjectPtr, out_len: *u64!): u8;
    fn Bun__JSValue__getDirectIndex(val: JSValue, global: JSGlobalObjectPtr, idx: u32, out_val: *JSValue!): u8;
    fn Bun__JSValue__getIndex(val: JSValue, global: JSGlobalObjectPtr, idx: u32, out_val: *JSValue!): u8;
    fn Bun__JSValue__putIndex(val: JSValue, global: JSGlobalObjectPtr, idx: u32, elem: JSValue): u8;
    fn Bun__JSValue__isSameValue(a: JSValue, b: JSValue, global: JSGlobalObjectPtr, out_same: *bool!): u8;
    fn Bun__JSValue__calleeNameMatchesNotPolled(callee: JSValue, global: JSGlobalObjectPtr, name_ptr: ([*]const u8!)?, name_len: usize, out_match: *bool!): u8;
    fn Bun__JSValue__bindWithCalleeName(callee: JSValue, global: JSGlobalObjectPtr, this_val: JSValue, args_ptr: ([*]const JSValue!)?, args_len: usize, out_bound: *JSValue!): u8;
    fn Bun__JSValue__bindEmptyName(func: JSValue, global: JSGlobalObjectPtr, this_val: JSValue, args_ptr: ([*]const JSValue!)?, args_len: usize, out_bound: *JSValue!): u8;
    fn Bun__JSValue__call(callee: JSValue, global: JSGlobalObjectPtr, this_val: JSValue, args_ptr: ([*]const JSValue!)?, args_len: usize, out_val: *JSValue!): u8;
    fn Bun__JSPromise__create(global: JSGlobalObjectPtr): JSValue;
    fn Bun__JSPromise__resolvedValue(global: JSGlobalObjectPtr, val: JSValue): JSValue;
    fn Bun__JSPromise__resolve(promise: JSValue, global: JSGlobalObjectPtr, val: JSValue): u8;
    fn Bun__JSPromise__reject(promise: JSValue, global: JSGlobalObjectPtr, err_val: JSValue): u8;
    fn Bun__JSPromise__rejectAsHandled(promise: JSValue, global: JSGlobalObjectPtr, err_val: JSValue): u8;
    fn Bun__JSFunction__createPrivate(global: JSGlobalObjectPtr, func: JSHostFn): JSValue;
}

fn checkStatus(status: u8)!JsError {
    if (status == 0) return;
    if (status == 1) return error.Thrown;
    if (status == 2) return error.Terminated;
    return error.OutOfMemory;
}

fn throwMsg(global: JSGlobalObjectPtr, msg: string): JsError {
    const status = unsafe { Bun__JSGlobalObject__throwMessage(global, msg.ptr, msg.len) };
    if (status == 2) return error.Terminated;
    if (status == 3) return error.OutOfMemory;
    return error.Thrown;
}

fn throwVal(global: JSGlobalObjectPtr, val: JSValue): JsError {
    const status = unsafe { Bun__JSGlobalObject__throwValue(global, val) };
    if (status == 2) return error.Terminated;
    if (status == 3) return error.OutOfMemory;
    return error.Thrown;
}

/// RAII wrapper for a strong reference to `BunTest` obtained via `weak.upgrade()`.
pub struct BunTestGuard {
    ptr: BunTestPtr = null,
    static fn upgrade(weak: BunTestWeakPtr): BunTestGuard? {
        if (weak == null) return null;
        const p = unsafe { Bun__BunTestWeak__upgrade(weak) };
        if (p == null) return null;
        return BunTestGuard{ ptr: p };
    }
    fn raw(): BunTestPtr { return _.ptr; }
    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__BunTest__deref(p); }
        }
    }
}

/// RAII wrapper for `BunTestPtrWeak` (`std::rc::Weak<BunTest>`).
pub struct BunTestWeakHandle {
    ptr: BunTestWeakPtr = null,
    static fn fromOwned(ptr: BunTestWeakPtr): BunTestWeakHandle { return BunTestWeakHandle{ ptr: ptr }; }
    fn cloneWeak(): BunTestWeakHandle {
        if (_.ptr == null) return BunTestWeakHandle{ ptr: null };
        const cloned = unsafe { Bun__BunTestWeak__clone(_.ptr) };
        return BunTestWeakHandle{ ptr: cloned };
    }
    fn upgrade(): BunTestGuard? { return BunTestGuard.upgrade(_.ptr); }
    fn raw(): BunTestWeakPtr { return _.ptr; }
    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__BunTestWeak__drop(p); }
        }
    }
}

/// What `.resolves` / `.rejects` look at.
pub enum SettledKind: u8 {
    NotAPromise = 0,
    Fulfilled = 1,
    Rejected = 2,
}

@c pub struct Settled {
    kind: u8 = 0,
    value: JSValue = JSVALUE_ZERO,
    static fn notAPromise(): Settled { return Settled{ kind: 0, value: JSVALUE_ZERO }; }
    static fn fulfilled(val: JSValue): Settled { return Settled{ kind: 1, value: val }; }
    static fn rejected(reason: JSValue): Settled { return Settled{ kind: 2, value: reason }; }
    static fn of(global: JSGlobalObjectPtr, promise: JSValue): SettledOrPending {
        if (promise == JSVALUE_ZERO) { return SettledOrPending.settledVal(Settled.notAPromise()); }
        let unwrapped = UnwrappedPromise{};
        unsafe { Bun__JSValue__unwrapPromise(global, promise, 0, &unwrapped); }
        if (unwrapped.kind == 0) { return SettledOrPending.pendingVal(promise); }
        if (unwrapped.kind == 1) { return SettledOrPending.settledVal(Settled.fulfilled(unwrapped.value)); }
        return SettledOrPending.settledVal(Settled.rejected(unwrapped.value));
    }
}

pub struct SettledOrPending {
    is_pending: bool = false,
    settled: Settled = Settled{},
    pending_promise: JSValue = JSVALUE_ZERO,
    static fn settledVal(s: Settled): SettledOrPending { return SettledOrPending{ is_pending: false, settled: s, pending_promise: JSVALUE_ZERO }; }
    static fn pendingVal(p: JSValue): SettledOrPending { return SettledOrPending{ is_pending: true, settled: Settled{}, pending_promise: p }; }
}

/// Enough of a matcher call to repeat it.
@c pub struct MatcherCall {
    expect: ExpectPtr = null,
    this_val: JSValue = JSVALUE_ZERO,
    callee: JSValue = JSVALUE_ZERO,
    args_ptr: ([*]const JSValue!)? = null,
    args_len: usize = 0,
    /// As they were on entry: script that the call runs can read `.not` on the same `expect()`.
    flags: Flags = Flags{},
    /// What `.resolves` / `.rejects` look at.
    settled: Settled = Settled{},
    static fn create(expect: ExpectPtr, this_val: JSValue, callee: JSValue, args_ptr: ([*]const JSValue!)?, args_len: usize): MatcherCall {
        const flags_bits = unsafe { Bun__Expect__getFlags(expect) };
        return MatcherCall{
            expect: expect,
            this_val: this_val,
            callee: callee,
            args_ptr: args_ptr,
            args_len: args_len,
            flags: Flags{ bits: flags_bits },
            settled: Settled.notAPromise(),
        };
    }
    /// The generated thunk of a matcher gets its `self` from this.
    fn expectRef(): ExpectPtr { return _.expect; }
    fn withSettled(s: Settled): MatcherCall {
        return MatcherCall{ expect: _.expect, this_val: _.this_val, callee: _.callee, args_ptr: _.args_ptr, args_len: _.args_len, flags: _.flags, settled: s };
    }
}

/// A test file's deferred matcher calls.
pub struct Unclaimed {
    /// `ExpectDeferred` cells. Finished calls become empty slots so `RunningEntry.unclaimed` indices stay valid.
    calls: StrongVecHandle = null,
    /// A test or hook ended with calls still pending, so `settleEnded` has to run.
    some_ended: bool = false,
    /// Abandoned calls reject with this to unwind their awaiters. `isEndedError` lets the runner drop it unreported.
    ended_error: StrongHandle = null,
    /// Pending calls held by the file itself.
    of_file: u32 = 0,
    /// When the file stops waiting after its tests have run. `EPOCH` means never.
    has_deadline: bool = false,
    deadline: Timespec = Timespec{},
    static fn create(): Unclaimed { return Unclaimed{ calls: null, some_ended: false, ended_error: null, of_file: 0, has_deadline: false, deadline: Timespec.epoch() }; }
    fn ensureCalls(*_): StrongVecHandle {
        if (_.calls == null) { _.calls = unsafe { Bun__UnclaimedVec__create() }; }
        return _.calls;
    }
    fn add(*_, global: JSGlobalObjectPtr, deferred: JSValue): usize {
        const vec = _.ensureCalls();
        const call = unsafe { Bun__Strong__create(deferred, global) };
        return unsafe { Bun__UnclaimedVec__push(vec, call) };
    }
    /// The first unfinished call from `*index` on. Moves `*index` past it.
    fn nextCall(index: *usize): JSValue? {
        if (_.calls == null) return null;
        let idx = index.*;
        let out_val: JSValue = JSVALUE_ZERO;
        const found = unsafe { Bun__UnclaimedVec__nextCall(_.calls, &idx, &out_val) };
        index.* = idx;
        if (found) return out_val;
        return null;
    }
    fn endedError(*_, global: JSGlobalObjectPtr): JSValue {
        if (h := _.ended_error) { return unsafe { Bun__Strong__get(h) }; }
        const msg = "The test that called this matcher has ended";
        const err_val = unsafe { Bun__JSGlobalObject__createErrorMessage(global, msg.ptr, msg.len) };
        const strong = unsafe { Bun__Strong__create(err_val, global) };
        _.ended_error = strong;
        return unsafe { Bun__Strong__get(strong) };
    }
    fn isEndedError(value: JSValue): bool {
        if (h := _.ended_error) {
            const err_val = unsafe { Bun__Strong__get(h) };
            if (value == err_val) return true;
            let as_err: JSValue = JSVALUE_ZERO;
            if (unsafe { Bun__JSValue__toError(value, &as_err) }) { return as_err == err_val; }
        }
        return false;
    }
    fn remove(*_, index: usize) {
        if (_.calls == null) return;
        unsafe { Bun__UnclaimedVec__remove(_.calls, index); }
    }
    fn getOrInitDeadline(*_, timeout_ms: u32, now: Timespec): Timespec {
        if (!_.has_deadline) {
            if (timeout_ms == 0) {
                _.deadline = Timespec.epoch();
            } else { _.deadline = now.addMs(timeout_ms as i64); }
            _.has_deadline = true;
        }
        return _.deadline;
    }
    ~init() {
        if (v := _.calls) {
            _.calls = null;
            unsafe { Bun__UnclaimedVec__destroy(v); }
        }
        if (e := _.ended_error) {
            _.ended_error = null;
            unsafe { Bun__Strong__destroy(e); }
        }
    }
}

/// The test or hook a deferred matcher keeps from ending. Falls back to the concurrent group, then to the file.
pub struct RunningEntry {
    buntest: BunTestWeakHandle = BunTestWeakHandle{},
    /// `Execution` with `has_entry_data: false` is a whole concurrent group. Any other variant is the file.
    entry: RefDataValue = RefDataValue{},
    has_unclaimed: bool = false,
    unclaimed_index: usize = 0,
    static fn of(expect: ExpectPtr): RunningEntry? {
        let weak_raw: BunTestWeakPtr = null;
        let parent_phase = RefDataValue{};
        if (!unsafe { Bun__Expect__getParentInfo(expect, &weak_raw, &parent_phase) }) { return null; }
        const weak_handle = BunTestWeakHandle.fromOwned(weak_raw);
        const bt_opt = weak_handle.upgrade();
        if (bt_guard := bt_opt) {
            const bt = bt_guard.raw();
            let resolved_entry = RefDataValue.done();
            if (parent_phase.isExecutionGroup()) {
                const cur_group = unsafe { Bun__BunTest__executionGroupIndex(bt) };
                if (parent_phase.group_index == cur_group) {
                    let has_on_stack = false;
                    let on_stack_idx: usize = 0;
                    unsafe { Bun__BunTest__executionOnStack(bt, &has_on_stack, &on_stack_idx); }
                    if (has_on_stack) {
                        resolved_entry = RefDataValue.executionEntry(parent_phase.group_index, on_stack_idx);
                    } else { resolved_entry = RefDataValue.executionGroup(parent_phase.group_index); }
                } else { resolved_entry = parent_phase; }
            } else if (parent_phase.isExecution()) { resolved_entry = parent_phase; }
            let running = RunningEntry{ buntest: move weak_handle, entry: resolved_entry, has_unclaimed: false, unclaimed_index: 0 };
            if (running.pendingMatchersPtr(bt) == null) {
                running.entry = RefDataValue.done();
                if (running.pendingMatchersPtr(bt) == null) { return null; }
            }
            return running;
        }
        return null;
    }
    fn sequence(bt: BunTestPtr): *!? {
        if (unsafe { Bun__BunTest__phase(bt) } != 1) { return null; }
        const entry_copy = _.entry;
        return unsafe { Bun__BunTest__getSequence(bt, &entry_copy) };
    }
    fn pendingMatchersPtr(bt: BunTestPtr): (*u32!)? {
        if (_.entry.isExecutionEntry()) {
            const seq = _.sequence(bt);
            if (seq == null) return null;
            return unsafe { Bun__BunTest__sequencePendingMatchers(seq) };
        }
        if (_.entry.isExecutionGroup()) {
            if (unsafe { Bun__BunTest__phase(bt) } != 1) return null;
            if (unsafe { Bun__BunTest__executionGroupIndex(bt) } != _.entry.group_index) return null;
            return unsafe { Bun__BunTest__activeGroupPendingMatchers(bt) };
        }
        if (unsafe { Bun__BunTest__phase(bt) } == 2) return null;
        const unclaimed_ptr = unsafe { Bun__BunTest__unclaimedPtr(bt) };
        if (u := unclaimed_ptr) { return unsafe { &u.of_file }; }
        return null;
    }
    fn isRunning(): bool {
        const bt_opt = _.buntest.upgrade();
        if (bt_guard := bt_opt) { return _.pendingMatchersPtr(bt_guard.raw()) != null; }
        return false;
    }
    /// Checks the clock directly, because the runner only notices a timeout after the microtask queue drains.
    fn hasTimedOut(): bool {
        const bt_opt = _.buntest.upgrade();
        if (bt_guard := bt_opt) {
            const bt = bt_guard.raw();
            const seq = _.sequence(bt);
            if (seq == null) return false;
            let limit = Timespec{};
            if (!unsafe { Bun__BunTest__sequenceActiveTimeout(bt, seq, &limit) }) { return false; }
            if (limit.eql(Timespec.epoch())) return false;
            return limit.isLt(Timespec.nowRealTime());
        }
        return false;
    }
    fn hold(*_, global: JSGlobalObjectPtr, deferred: JSValue) {
        const bt_opt = _.buntest.upgrade();
        if (bt_guard := bt_opt) {
            const bt = bt_guard.raw();
            const pm_opt = _.pendingMatchersPtr(bt);
            if (pm := pm_opt) {
                unsafe { pm.* = pm.* + 1; }
                const unclaimed_opt = unsafe { Bun__BunTest__unclaimedPtr(bt) };
                if (u := unclaimed_opt) {
                    const idx = unsafe { u.add(global, deferred) };
                    _.has_unclaimed = true;
                    _.unclaimed_index = idx;
                }
            }
        }
    }
    /// `failure` is the matcher's error when nothing handles its promise, so it has to be reported here.
    fn release(*_, global: JSGlobalObjectPtr, has_failure: bool, failure: JSValue) {
        const bt_opt = _.buntest.upgrade();
        if (bt_guard := bt_opt) {
            const bt = bt_guard.raw();
            if (_.pendingMatchersPtr(bt) == null) return;
            if (_.has_unclaimed) {
                const unclaimed_opt = unsafe { Bun__BunTest__unclaimedPtr(bt) };
                if (u := unclaimed_opt) { unsafe { u.remove(_.unclaimed_index); } }
                _.has_unclaimed = false;
            }
            if (has_failure) {
                const entry_copy = _.entry;
                unsafe { Bun__BunTest__onUncaughtException(bt, global, true, failure, true, &entry_copy); }
            }
            const pm_opt = _.pendingMatchersPtr(bt);
            if (pm := pm_opt) {
                const prev = unsafe { pm.* };
                const remaining = prev - 1;
                unsafe { pm.* = remaining; }
                const none_left = remaining == 0;
                const seq = _.sequence(bt);
                let has_next = false;
                let next_entry = RefDataValue.start();
                if (seq != null) {
                    const maybe_skip = unsafe { Bun__BunTest__sequenceMaybeSkipGet(seq) };
                    if (none_left || maybe_skip) {
                        if (unsafe { Bun__BunTest__sequenceCallbackDoneTake(seq) }) { has_next = true; next_entry = _.entry; }
                    }
                } else {
                    if (none_left && unsafe { Bun__BunTest__phase(bt) } == 1) { has_next = true; next_entry = RefDataValue.start(); }
                }
                if (has_next) { unsafe { Bun__BunTest__addResult(bt, &next_entry); Bun__BunTest__runNextTick(_.buntest.raw(), global, &next_entry); } }
            }
        }
    }
}

/// Identifies one call into user code, so a replay can check that a recorded answer belongs to the same call.
pub enum Asked: u8 {
    Matcher = 0,
    Promise = 1,
    Call = 2,
    Items = 3,
    Poll = 4,
}

@c pub struct Question {
    asked: u8 = 0,
    /// The callee (a function or an `ExpectCustomAsymmetricMatcher`) when one matcher can call several, else undefined.
    who: JSValue = JSVALUE_UNDEFINED,
    /// The value the call is about, e.g. the received value or the function to call.
    what: JSValue = JSVALUE_UNDEFINED,
}

pub enum Role: u8 {
    Matcher = 0,
    Replaying = 1,
    /// Wraps a function that returns its result to user code synchronously, so nothing under it may defer.
    Barrier = 2,
}

/// RAII guard restoring `Pass.innermost` when leaving the matcher frame.
pub struct EnteredPass {
    outer: (*const Pass!)? = null,
    active: bool = false,
    ~init() {
        if (_.active) {
            _.active = false;
            unsafe { Bun__RuntimeState__matcherPassSet(_.outer); }
        }
    }
}

/// Outcome of `Pass.returnedOrThrown`.
pub struct ThrownOrValue {
    threw: bool = false,
    value: JSValue = JSVALUE_ZERO,
}

/// One run of a matcher body. Must stay on the stack, where the GC's conservative scan keeps its JSValues alive.
pub struct Pass {
    outer: (*const Pass!)? = null,
    role: Role = Role.Matcher,
    /// Number of `once()` calls so far. For `Role.Replaying`, how many were answered from the journal.
    cursor: u32 = 0,
    /// Four bits per `recent` entry: `Asked << 1 | threw`.
    recent_kinds: u32 = 0,
    /// For `Role.Matcher`, a flat array of `[kind, who, what, answer]` records, empty until the matcher has to wait
    /// or `recent` fills up. For `Role.Replaying`, the `ExpectDeferred`.
    journal: JSValue = JSVALUE_ZERO,
    /// `[who, what, answer]` per `once()` call, until `journal` exists (4 entries x 3 values = 12).
    recent: [12]JSValue = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    static fn create(role: Role, journal: JSValue): Pass {
        return Pass{ outer: null, role: role, cursor: 0, recent_kinds: 0, journal: journal, recent: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] };
    }
    static fn ofMatcher(): Pass { return Pass.create(Role.Matcher, JSVALUE_ZERO); }
    static fn replaying(deferred: JSValue): Pass { return Pass.create(Role.Replaying, deferred); }
    static fn barrier(): Pass { return Pass.create(Role.Barrier, JSVALUE_ZERO); }
    fn enter(*_): EnteredPass {
        const prev = unsafe { Bun__RuntimeState__matcherPassReplace(_ as *const Pass!) };
        _.outer = prev;
        return EnteredPass{ outer: prev, active: true };
    }
    /// `null` if no matcher body is running or a barrier is in between, so the caller can't defer.
    static fn current(): (*Pass!)? {
        const ptr_opt = unsafe { Bun__RuntimeState__matcherPassGet() };
        if (p := ptr_opt) {
            const role = unsafe { p.role };
            if (role == Role.Matcher) { return unsafe { @constCast(p) }; }
        }
        return null;
    }
    fn replayingFrame(): (*Pass!)? {
        if (outer_p := _.outer) {
            const role = unsafe { outer_p.role };
            if (role == Role.Replaying) { return unsafe { @constCast(outer_p) }; }
        }
        return null;
    }
    fn replayed(): JSValue? {
        if (frame := _.replayingFrame()) { return unsafe { frame.journal }; }
        return null;
    }
    /// Runs `ask` (user code) on the first pass and records what it returned or threw. Replays get the recording.
    static fn once(global: JSGlobalObjectPtr, question: Question, ask_ctx: *!?, ask_fn: AskCallbackFn): JSValue!JsError {
        return Pass.onceInline(global, question, ask_ctx, ask_fn);
    }
    /// `once()` for the one hot caller, custom matchers.
    static fn onceInline(global: JSGlobalObjectPtr, question: Question, ask_ctx: *!?, ask_fn: AskCallbackFn): JSValue!JsError {
        const pass_opt = Pass.current();
        if (pass_ptr := pass_opt) {
            const at = unsafe { pass_ptr.cursor };
            unsafe { pass_ptr.cursor = at + 1; }
            if (at == 0) {
                const replayed_opt = unsafe { pass_ptr.replayed() };
                if (deferred := replayed_opt) {
                    let cached_journal: JSValue = JSVALUE_ZERO;
                    if (unsafe { Bun__ExpectDeferred__journalGetCached(deferred, &cached_journal) }) { unsafe { pass_ptr.journal = cached_journal; } }
                }
            }
            const cur_journal = unsafe { pass_ptr.journal };
            const journal_empty = unsafe { Bun__JSValue__isEmpty(cur_journal) };
            if ((at as usize) < PASS_RECENT && journal_empty) {
                const answer = unsafe { ask_fn(ask_ctx) };
                const outcome = Pass.returnedOrThrown(global, answer)?;
                const base = (at as usize) * 3;
                unsafe {
                    pass_ptr.recent[base] = question.who;
                    pass_ptr.recent[base + 1] = question.what;
                    pass_ptr.recent[base + 2] = outcome.value;
                    const threw_bit: u32 = if (outcome.threw) 1 else 0;
                    const kind_nibble: u32 = ((question.asked as u32) << 1) | threw_bit;
                    const shift: u5 = @intCast(at * 4);
                    pass_ptr.recent_kinds = pass_ptr.recent_kinds | (kind_nibble << shift);
                }
                return Pass.returnOrThrow(global, outcome.threw, outcome.value);
            }
            return unsafe { pass_ptr.onceInJournal(global, at, question, ask_ctx, ask_fn) };
        }
        const direct = unsafe { ask_fn(ask_ctx) };
        return direct.unwrap();
    }
    static fn returnedOrThrown(global: JSGlobalObjectPtr, answer: JsValueResult): ThrownOrValue!JsError {
        if (answer.isOk()) { return ThrownOrValue{ threw: false, value: answer.value }; }
        if (answer.isThrown()) {
            if (!unsafe { Bun__JSGlobalObject__hasPendingTerminationException(global) }) {
                const ex = unsafe { Bun__JSGlobalObject__takeException(global, 1) };
                return ThrownOrValue{ threw: true, value: ex };
            }
        }
        return answer.toError();
    }
    static fn returnOrThrow(global: JSGlobalObjectPtr, threw: bool, value: JSValue): JSValue!JsError {
        if (threw) { return throwVal(global, value); }
        return value;
    }
    fn getJournal(*_, global: JSGlobalObjectPtr, recorded: u32): JSValue!JsError {
        if (unsafe { Bun__JSValue__isEmpty(_.journal) }) {
            let elements: [16]JSValue = [
                JSVALUE_UNDEFINED, JSVALUE_UNDEFINED, JSVALUE_UNDEFINED, JSVALUE_UNDEFINED,
                JSVALUE_UNDEFINED, JSVALUE_UNDEFINED, JSVALUE_UNDEFINED, JSVALUE_UNDEFINED,
                JSVALUE_UNDEFINED, JSVALUE_UNDEFINED, JSVALUE_UNDEFINED, JSVALUE_UNDEFINED,
                JSVALUE_UNDEFINED, JSVALUE_UNDEFINED, JSVALUE_UNDEFINED, JSVALUE_UNDEFINED,
            ];
            let count: usize = recorded as usize;
            if (count > PASS_RECENT) count = PASS_RECENT;
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const shift: u5 = @intCast(i * 4);
                const kind: i32 = ((_.recent_kinds >> shift) & 0xF) as i32;
                const dst = i * (PASS_STRIDE as usize);
                const src = i * 3;
                elements[dst] = unsafe { Bun__JSValue__fromInt32(kind) };
                elements[dst + 1] = _.recent[src];
                elements[dst + 2] = _.recent[src + 1];
                elements[dst + 3] = _.recent[src + 2];
            }
            const elem_len = count * (PASS_STRIDE as usize);
            let arr: JSValue = JSVALUE_ZERO;
            const st = unsafe { Bun__JSValue__createArrayFromSlice(global, &elements[0], elem_len, &arr) };
            checkStatus(st)?;
            _.journal = arr;
        }
        return _.journal;
    }
    static fn tookAnotherPath(global: JSGlobalObjectPtr): JsError {
        return throwMsg(
            global,
            "The values being compared changed while the matcher waited for a promise, or a getter returns a different value on each read. `await` the matcher before changing them, and compare values that stay the same",
        );
    }
    fn onceInJournal(*_, global: JSGlobalObjectPtr, at: u32, question: Question, ask_ctx: *!?, ask_fn: AskCallbackFn): JSValue!JsError {
        const journal = _.getJournal(global, at)?;
        const index = at * PASS_STRIDE;
        let journal_len: u64 = 0;
        checkStatus(unsafe { Bun__JSValue__getLength(journal, global, &journal_len) })?;
        if ((index as u64) < journal_len) {
            let kind_val: JSValue = JSVALUE_ZERO;
            checkStatus(unsafe { Bun__JSValue__getDirectIndex(journal, global, index, &kind_val) })?;
            let who_val: JSValue = JSVALUE_ZERO;
            checkStatus(unsafe { Bun__JSValue__getDirectIndex(journal, global, index + 1, &who_val) })?;
            let what_val: JSValue = JSVALUE_ZERO;
            checkStatus(unsafe { Bun__JSValue__getDirectIndex(journal, global, index + 2, &what_val) })?;
            let same_what = false;
            checkStatus(unsafe { Bun__JSValue__isSameValue(what_val, question.what, global, &same_what) })?;
            const is_i32 = unsafe { Bun__JSValue__isInt32(kind_val) };
            const kind_i32 = if (is_i32) unsafe { Bun__JSValue__toInt32(kind_val) } else -1;
            if (!is_i32 || (kind_i32 >> 1) != (question.asked as i32) || who_val != question.who || !same_what) { return Pass.tookAnotherPath(global); }
            const threw = (kind_i32 & 1) != 0;
            if (frame := _.replayingFrame()) { unsafe { frame.cursor = at + 1; } }
            let answered: JSValue = JSVALUE_ZERO;
            checkStatus(unsafe { Bun__JSValue__getDirectIndex(journal, global, index + 3, &answered) })?;
            return Pass.returnOrThrow(global, threw, answered);
        }
        const answer = unsafe { ask_fn(ask_ctx) };
        const outcome = Pass.returnedOrThrown(global, answer)?;
        const threw_i32: i32 = if (outcome.threw) 1 else 0;
        const kind_num: i32 = ((question.asked as i32) << 1) | threw_i32;
        const elements: [4]JSValue = [unsafe { Bun__JSValue__fromInt32(kind_num) }, question.who, question.what, outcome.value];
        let k: u32 = 0;
        while (k < 4) : (k += 1) { checkStatus(unsafe { Bun__JSValue__putIndex(journal, global, index + k, elements[k as usize]) })?; }
        return Pass.returnOrThrow(global, outcome.threw, outcome.value);
    }
    static fn settled(global: JSGlobalObjectPtr, question: Question, ask_ctx: *!?, ask_fn: AskCallbackFn): Settled!JsError {
        const val = Pass.once(global, question, ask_ctx, ask_fn)?;
        const promise = unsafe { Bun__JSValue__asAnyPromise(val) };
        const res = Settled.of(global, promise);
        if (res.is_pending) { return Pass.waitFor(global, res.pending_promise); }
        return res.settled;
    }
    /// Throws an `ExpectDeferred`, which makes the running matcher return a promise and re-run once `promise` settles.
    /// `promise` must come from `once()`, so the re-run sees the same one.
    static fn waitFor(global: JSGlobalObjectPtr, promise: JSValue): JsError {
        const pass_opt = Pass.current();
        if (pass_ptr := pass_opt) {
            const cur_cursor = unsafe { pass_ptr.cursor };
            const journal = unsafe { pass_ptr.getJournal(global, cur_cursor) } catch |e| {
                return e;
            };
            const replayed_opt = unsafe { pass_ptr.replayed() };
            let deferred: JSValue = JSVALUE_ZERO;
            if (d := replayed_opt) {
                deferred = d;
            } else { deferred = ExpectDeferred.waiting(global); }
            unsafe { Bun__ExpectDeferred__awaitedSetCached(deferred, global, promise); Bun__ExpectDeferred__journalSetCached(deferred, global, journal); }
            return throwVal(global, deferred);
        }
        return throwMsg(global, "An async matcher only works inside an expect() matcher, which then returns a promise: await expect(received).toEqual(expected)");
    }
}

/// A matcher call waiting on a promise. `Pass.waitFor` throws it and `ExpectDeferredOps.matcherThrew` catches it.
pub struct ExpectDeferred {
    has_held: bool = false,
    held: RunningEntry = RunningEntry{},
    replays: u32 = 0,
    is_abandoned: bool = false,
    static fn waiting(global: JSGlobalObjectPtr): JSValue {
        let cell = ExpectDeferred{
            has_held: false,
            held: RunningEntry{},
            replays: 0,
            is_abandoned: false,
        };
        return unsafe { Bun__ExpectDeferred__toJs(&cell, global) };
    }
    /// Captures the stack as a `JSC::Exception`, which keeps its frames alive.
    static fn captureCallSite(global: JSGlobalObjectPtr): JSValue { return unsafe { ExpectDeferred__captureCallSite(global) }; }
    static fn callSite(global: JSGlobalObjectPtr, expect_val: JSValue): CallerSrcLoc? {
        const pass_opt = Pass.current();
        if (pass_ptr := pass_opt) {
            const replayed_opt = unsafe { pass_ptr.replayed() };
            if (deferred := replayed_opt) {
                let cached_expect: JSValue = JSVALUE_ZERO;
                if (!unsafe { Bun__ExpectDeferred__expectGetCached(deferred, &cached_expect) }) { return null; }
                if (cached_expect != expect_val) { return null; }
                let cached_site: JSValue = JSVALUE_ZERO;
                if (!unsafe { Bun__ExpectDeferred__callSiteGetCached(deferred, &cached_site) }) { return null; }
                let loc = CallerSrcLoc{};
                unsafe { ExpectDeferred__location(global, cached_site, &loc.source_url, &loc.line, &loc.column); }
                return loc;
            }
        }
        return null;
    }
    /// Schedules `call` to re-run once `thrown`'s awaited promise settles. Returns the call's promise.
    static fn deferCall(thrown: JSValue, global: JSGlobalObjectPtr, call: *const MatcherCall!): JSValue!JsError {
        let awaited: JSValue = JSVALUE_ZERO;
        if (!unsafe { Bun__ExpectDeferred__awaitedGetCached(thrown, &awaited) }) { return JSVALUE_UNDEFINED; }
        const when_settled = privateFunction(global, Bun__ExpectDeferred__onSettled);
        let existing_promise: JSValue = JSVALUE_ZERO;
        if (unsafe { Bun__ExpectDeferred__promiseGetCached(thrown, &existing_promise) }) {
            unsafe { ExpectDeferred__callWhenSettled(global, awaited, when_settled, thrown); }
            return existing_promise;
        }
        const promise = unsafe { Bun__JSPromise__create(global) };
        const copy = expectPrivateCopy(global, call);
        unsafe { Bun__ExpectDeferred__expectSetCached(thrown, global, copy); }
        let bound_call: JSValue = JSVALUE_ZERO;
        const bind_st = unsafe {
            Bun__JSValue__bindWithCalleeName(call.callee, global, copy, call.args_ptr, call.args_len, &bound_call)
        };
        checkStatus(bind_st)?;
        unsafe {
            Bun__ExpectDeferred__callSetCached(thrown, global, bound_call);
            Bun__ExpectDeferred__promiseSetCached(thrown, global, promise);
            const site = ExpectDeferred__captureCallSite(global);
            Bun__ExpectDeferred__callSiteSetCached(thrown, global, site);
            ExpectDeferred__callWhenSettled(global, awaited, when_settled, thrown);
        }
        const inst_ptr = unsafe { Bun__ExpectDeferred__fromJs(thrown) };
        if (inst_ptr != null) {
            const inst = unsafe { inst_ptr as *ExpectDeferred! };
            const expect_ptr = unsafe { call.expect };
            const entry_opt = RunningEntry.of(expect_ptr);
            if (entry := entry_opt) {
                let held_entry = move entry;
                held_entry.hold(global, thrown);
                unsafe { inst.held = move held_entry; inst.has_held = true; }
            }
        }
        return promise;
    }
    static fn runAgain(global: JSGlobalObjectPtr, deferred: JSValue)!JsError {
        const inst_ptr = unsafe { Bun__ExpectDeferred__fromJs(deferred) };
        if (inst_ptr == null) return;
        let call_val: JSValue = JSVALUE_ZERO;
        if (!unsafe { Bun__ExpectDeferred__callGetCached(deferred, &call_val) }) return;
        let promise_val: JSValue = JSVALUE_ZERO;
        if (!unsafe { Bun__ExpectDeferred__promiseGetCached(deferred, &promise_val) }) return;
        const inst = unsafe { inst_ptr as *ExpectDeferred! };
        if (unsafe { inst.is_abandoned }) return;
        if (unsafe { inst.has_held }) {
            const is_running = unsafe { inst.held.isRunning() };
            const has_timed_out = is_running && unsafe { inst.held.hasTimedOut() };
            if (!is_running) {
                const bt_opt = unsafe { inst.held.buntest.upgrade() };
                if (bt_guard := bt_opt) { return unsafe { inst.abandon(global, deferred, bt_guard.raw()) }; }
                return unsafe { inst.abandon(global, deferred, null) };
            }
            // The runner is about to time the entry out, and `settleEnded` will then abandon this call.
            if (has_timed_out) return;
        }
        const next_replays = unsafe { inst.replays } + 1;
        unsafe { inst.replays = next_replays; }
        let call_res = JsValueResult{};
        if (next_replays > MAX_REPLAYS) {
            const st = unsafe { Bun__JSGlobalObject__throwMaxReplays(global, call_val, MAX_REPLAYS) };
            call_res = JsValueResult{ kind: st, value: JSVALUE_ZERO };
        } else {
            let recorded: u64 = 0;
            let cached_journal: JSValue = JSVALUE_ZERO;
            if (unsafe { Bun__ExpectDeferred__journalGetCached(deferred, &cached_journal) }) {
                let jlen: u64 = 0;
                checkStatus(unsafe { Bun__JSValue__getLength(cached_journal, global, &jlen) })?;
                recorded = jlen / (PASS_STRIDE as u64);
            }
            let pass = Pass.replaying(deferred);
            const entered = pass.enter();
            * = entered;
            let out_val: JSValue = JSVALUE_ZERO;
            const st = unsafe { Bun__JSValue__call(call_val, global, JSVALUE_UNDEFINED, null, 0, &out_val) };
            const returned_same = st == 0 && out_val == promise_val;
            const is_term = st == 2 || unsafe { Bun__JSGlobalObject__hasPendingTerminationException(global) };
            if ((pass.cursor as u64) >= recorded || returned_same || is_term) {
                call_res = JsValueResult{ kind: st, value: out_val };
            } else {
                // The replay finished without reaching the point where it had waited.
                unsafe { Bun__JSGlobalObject__clearException(global); }
                * = Pass.tookAnotherPath(global);
                call_res = JsValueResult.thrown();
            }
        }
        const settle_promise = unsafe { Bun__JSValue__asPromise(promise_val) };
        if (settle_promise == JSVALUE_ZERO) return;
        if (call_res.isOk() && call_res.value == promise_val) { return; }
        const had_held = unsafe { inst.has_held };
        let taken_held = RunningEntry{};
        if (had_held) {
            taken_held = unsafe { move inst.held };
            unsafe { inst.has_held = false; }
        }
        if (call_res.isOk()) {
            if (had_held) { taken_held.release(global, false, JSVALUE_ZERO); }
            checkStatus(unsafe { Bun__JSPromise__resolve(settle_promise, global, JSVALUE_UNDEFINED) })?;
            return;
        }
        if (call_res.isTerminated() || unsafe { Bun__JSGlobalObject__hasPendingTerminationException(global) }) { return call_res.toError(); }
        const exception = unsafe { Bun__JSGlobalObject__takeException(global, call_res.kind) };
        let err_val = exception;
        let as_err: JSValue = JSVALUE_ZERO;
        if (unsafe { Bun__JSValue__toError(exception, &as_err) }) { err_val = as_err; }
        let cached_site: JSValue = JSVALUE_ZERO;
        if (unsafe { Bun__ExpectDeferred__callSiteGetCached(deferred, &cached_site) }) { unsafe { ExpectDeferred__continueStackAt(global, err_val, cached_site); } }
        if (had_held && !unsafe { ExpectDeferred__isHandled(promise_val) }) {
            taken_held.release(global, true, err_val);
            checkStatus(unsafe { Bun__JSPromise__rejectAsHandled(settle_promise, global, err_val) })?;
            return;
        }
        if (had_held) { taken_held.release(global, false, JSVALUE_ZERO); }
        checkStatus(unsafe { Bun__JSPromise__reject(settle_promise, global, err_val) })?;
    }
    /// Abandons the calls still held by the group (or by the file, if `has_group` is false)
    /// and reports the unhandled ones.
    static fn giveUp(bt: BunTestPtr, global: JSGlobalObjectPtr, has_group: bool, group_index: usize, timeout_ms: u32, use_file_timeout_msg: bool) {
        const unclaimed_opt = unsafe { Bun__BunTest__unclaimedPtr(bt) };
        if (u := unclaimed_opt) {
            let index: usize = 0;
            while (true) {
                const next_opt = unsafe { u.nextCall(&index) };
                if (deferred := next_opt) {
                    const inst_ptr = unsafe { Bun__ExpectDeferred__fromJs(deferred) };
                    if (inst_ptr == null) continue;
                    const inst = unsafe { inst_ptr as *ExpectDeferred! };
                    if (!unsafe { inst.has_held }) continue;
                    const entry = unsafe { inst.held.entry };
                    let is_held = false;
                    if (entry.isExecutionGroup()) {
                        is_held = has_group && entry.group_index == group_index;
                    } else if (entry.isExecutionEntry()) {
                        is_held = false;
                    } else { is_held = !has_group; }
                    if (!is_held) continue;
                    let is_handled = false;
                    let cached_promise: JSValue = JSVALUE_ZERO;
                    if (unsafe { Bun__ExpectDeferred__promiseGetCached(deferred, &cached_promise) }) { is_handled = unsafe { ExpectDeferred__isHandled(cached_promise) }; }
                    unsafe { inst.abandon(global, deferred, bt) catch {}; }
                    if (is_handled) continue;
                    let err_val: JSValue = JSVALUE_ZERO;
                    if (use_file_timeout_msg) {
                        err_val = unsafe { Bun__JSGlobalObject__createFileTimeoutError(global, timeout_ms) };
                    } else {
                        const msg = "An un-awaited matcher in a concurrent test timed out because its promise never settled";
                        err_val = unsafe { Bun__JSGlobalObject__createErrorMessage(global, msg.ptr, msg.len) };
                    }
                    let cached_site: JSValue = JSVALUE_ZERO;
                    if (unsafe { Bun__ExpectDeferred__callSiteGetCached(deferred, &cached_site) }) { unsafe { ExpectDeferred__continueStackAt(global, err_val, cached_site); } }
                    const start_entry = RefDataValue.start();
                    unsafe { Bun__BunTest__onUncaughtException(bt, global, true, err_val, false, &start_entry); }
                } else { break; }
            }
        }
    }
    /// Rejects the promise without re-running the matcher, so awaiters still unwind through their `finally` blocks.
    fn abandon(*_, global: JSGlobalObjectPtr, deferred: JSValue, bt: BunTestPtr)!JsError {
        _.is_abandoned = true;
        const had_held = _.has_held;
        let held_unclaimed = false;
        let held_unclaimed_idx: usize = 0;
        if (had_held) {
            held_unclaimed = _.held.has_unclaimed;
            held_unclaimed_idx = _.held.unclaimed_index;
            _.held = RunningEntry{};
            _.has_held = false;
        }
        if (bt == null) return;
        const unclaimed_opt = unsafe { Bun__BunTest__unclaimedPtr(bt) };
        if (u := unclaimed_opt) {
            if (held_unclaimed) { unsafe { u.remove(held_unclaimed_idx); } }
            let cached_promise: JSValue = JSVALUE_ZERO;
            if (!unsafe { Bun__ExpectDeferred__promiseGetCached(deferred, &cached_promise) }) { return; }
            const promise = unsafe { Bun__JSValue__asPromise(cached_promise) };
            if (promise == JSVALUE_ZERO) return;
            const err_val = unsafe { u.endedError(global) };
            checkStatus(unsafe { Bun__JSPromise__rejectAsHandled(promise, global, err_val) })?;
        }
    }
    static fn settleEnded(bt: BunTestPtr, global: JSGlobalObjectPtr)!JsError {
        const unclaimed_opt = unsafe { Bun__BunTest__unclaimedPtr(bt) };
        if (u := unclaimed_opt) {
            let index: usize = 0;
            while (true) {
                const next_opt = unsafe { u.nextCall(&index) };
                if (deferred := next_opt) {
                    const inst_ptr = unsafe { Bun__ExpectDeferred__fromJs(deferred) };
                    if (inst_ptr == null) continue;
                    const inst = unsafe { inst_ptr as *ExpectDeferred! };
                    if (!unsafe { inst.has_held } || unsafe { inst.held.isRunning() }) { continue; }
                    unsafe { inst.abandon(global, deferred, bt)?; }
                } else { break; }
            }
        }
    }
    static fn groupTimedOut(bt: BunTestPtr, global: JSGlobalObjectPtr, group_index: usize) { ExpectDeferred.giveUp(bt, global, true, group_index, 0, false); }
    /// After a file's tests have run, keeps the file open until the calls it holds finish or time out.
    static fn stepFileEnd(bt: BunTestPtr, global: JSGlobalObjectPtr, now: Timespec): StepResult {
        const unclaimed_opt = unsafe { Bun__BunTest__unclaimedPtr(bt) };
        if (u := unclaimed_opt) {
            if (unsafe { u.of_file } == 0) { return StepResult.complete(); }
            const timeout_ms = unsafe { Bun__BunTest__defaultTimeoutMs(bt) };
            const deadline = unsafe { u.getOrInitDeadline(timeout_ms, now) };
            if (deadline.eql(Timespec.epoch()) || deadline.isGt(now)) { return StepResult.waiting(deadline); }
            unsafe { u.of_file = 0; }
            ExpectDeferred.giveUp(bt, global, false, 0, timeout_ms, true);
        }
        return StepResult.complete();
    }
    ~init() {
        if (_.has_held) {
            _.has_held = false;
            _.held = RunningEntry{};
        }
    }
}

/// Hidden from stack traces.
pub fn privateFunction(global: JSGlobalObjectPtr, func: JSHostFn): JSValue { return unsafe { Bun__JSFunction__createPrivate(global, func) }; }

pub fn onSettled(cx: JsScopePtr, deferred: JSValue)!JsError {
    const global = unsafe { Bun__JsScope__global(cx) };
    ExpectDeferred.runAgain(global, deferred)?;
}

pub fn pollOnce(cx: JsScopePtr, callback: JSValue, check: JSValue): JSValue!JsError {
    const global = unsafe { Bun__JsScope__global(cx) };
    let val: JSValue = JSVALUE_ZERO;
    checkStatus(unsafe { Bun__JSValue__call(callback, global, JSVALUE_UNDEFINED, null, 0, &val) })?;
    let promise: JSValue = JSVALUE_ZERO;
    checkStatus(unsafe { Bun__Expect__promiseToAwait(global, val, &promise) })?;
    if (promise != JSVALUE_ZERO) { return unsafe { ExpectDeferred__then(global, promise, check) }; }
    const args: [1]JSValue = [val];
    let out_val: JSValue = JSVALUE_ZERO;
    checkStatus(unsafe { Bun__JSValue__call(check, global, JSVALUE_UNDEFINED, &args[0], 1, &out_val) })?;
    return out_val;
}

pub fn checkPolled(cx: JsScopePtr, expect_val: JSValue, call: JSValue, value: JSValue): JSValue!JsError {
    const global = unsafe { Bun__JsScope__global(cx) };
    unsafe { Bun__Expect__capturedValueSetCached(expect_val, global, value); }
    let out_val: JSValue = JSVALUE_ZERO;
    checkStatus(unsafe { Bun__JSValue__call(call, global, JSVALUE_UNDEFINED, null, 0, &out_val) })?;
    return out_val;
}

/// Helper context for `Pass.once` inside `expectPollMatcher`.
pub struct StartPollingCtx {
    expect: ExpectPtr = null,
    global: JSGlobalObjectPtr = null,
    call: (*const MatcherCall!)? = null,
}

fn startPollingTrampoline(raw_ctx: *!?): JsValueResult {
    if (raw_ctx == null) return JsValueResult.ok(JSVALUE_UNDEFINED);
    const ctx = unsafe { raw_ctx as *const StartPollingCtx! };
    const expect = unsafe { ctx.expect };
    const global = unsafe { ctx.global };
    const call_opt = unsafe { ctx.call };
    if (call := call_opt) {
        const res = expectStartPolling(expect, global, call) catch |e| {
            if (e == error.Terminated) return JsValueResult.terminated();
            if (e == error.OutOfMemory) return JsValueResult{ kind: 3, value: JSVALUE_ZERO };
            return JsValueResult.thrown();
        };
        return JsValueResult.ok(res);
    }
    return JsValueResult.ok(JSVALUE_UNDEFINED);
}

/// Every matcher runs through here (`Expect::run_matcher`).
pub fn expectRunMatcher(expect: ExpectPtr, cx: JsScopePtr, call: *const MatcherCall!, matcher_ctx: *!?, matcher_fn: MatcherCallbackFn): JSValue!JsError {
    unsafe { Bun__Expect__setMatcherRan(expect, true); }
    const flags = unsafe { call.flags };
    if (!flags.isPlain()) { return expectCallModifiedMatcher(expect, cx, call, matcher_ctx, matcher_fn); }
    let pass = Pass.ofMatcher();
    const entered = pass.enter();
    * = entered;
    const res = unsafe { matcher_fn(matcher_ctx, cx, call) };
    if (res.isOk()) { return res.value; }
    const global = unsafe { Bun__JsScope__global(cx) };
    return expectMatcherFailed(expect, global, call, res.toError());
}

/// Wrapper for `Expect::call_matcher` (runs matcher + triggers `auto_garbage_collect`).
pub fn expectCallMatcher(expect: ExpectPtr, this_val: JSValue, cx: JsScopePtr, callee: JSValue, args_ptr: ([*]const JSValue!)?, args_len: usize, matcher_ctx: *!?, matcher_fn: MatcherCallbackFn): JSValue!JsError {
    const call = MatcherCall.create(expect, this_val, callee, args_ptr, args_len);
    const res = expectRunMatcher(expect, cx, &call, matcher_ctx, matcher_fn);
    const global = unsafe { Bun__JsScope__global(cx) };
    unsafe { Bun__JSGlobalObject__autoGarbageCollect(global); }
    return res;
}

fn expectMatcherFailed(expect: ExpectPtr, global: JSGlobalObjectPtr, call: *const MatcherCall!, err_val: JsError): JSValue!JsError {
    if (err_val == error.Thrown) { return expectMatcherThrew(expect, global, call); }
    return err_val;
}

fn expectCallModifiedMatcher(expect: ExpectPtr, cx: JsScopePtr, call: *const MatcherCall!, matcher_ctx: *!?, matcher_fn: MatcherCallbackFn): JSValue!JsError {
    let pass = Pass.ofMatcher();
    const entered = pass.enter();
    * = entered;
    const global = unsafe { Bun__JsScope__global(cx) };
    const flags = unsafe { call.flags };
    let res_val: JSValue = JSVALUE_ZERO;
    let failed = false;
    let fail_err: JsError = error.Thrown;
    if (flags.promise() != PromiseModifier.None) {
        res_val = expectCallMatcherOnPromise(expect, cx, call, matcher_ctx, matcher_fn) catch |e| {
            failed = true;
            fail_err = e;
            JSVALUE_ZERO
        };
    } else {
        if (flags.poll()) {
            res_val = expectPollMatcher(expect, global, call) catch |e| {
                failed = true;
                fail_err = e;
                JSVALUE_ZERO
            };
        } else {
            const mres = unsafe { matcher_fn(matcher_ctx, cx, call) };
            if (mres.isOk()) {
                res_val = mres.value;
            } else { failed = true; fail_err = mres.toError(); }
        }
        if (failed && fail_err == error.Thrown) {
            failed = false;
            res_val = expectMatcherThrew(expect, global, call) catch |e| {
                failed = true;
                fail_err = e;
                JSVALUE_ZERO
            };
        }
    }
    if (failed) {
        if (fail_err == error.Thrown && flags.soft()) { return expectFailSoftly(expect, global, &pass, flags); }
        return fail_err;
    }
    return res_val;
}

/// For `expect.soft()`. Fails the test with the thrown error but lets it continue.
/// Stays thrown if the test isn't known.
fn expectFailSoftly(expect: ExpectPtr, global: JSGlobalObjectPtr, pass: *const Pass!, flags: Flags): JSValue!JsError {
    const entry_opt = RunningEntry.of(expect);
    if (entry := entry_opt) {
        const bt_opt = entry.buntest.upgrade();
        if (bt_guard := bt_opt) {
            const bt = bt_guard.raw();
            const seq = entry.sequence(bt);
            if (seq == null) return error.Thrown;
            if (unsafe { Bun__JSGlobalObject__hasPendingTerminationException(global) }) { return error.Thrown; }
            const exception = unsafe { Bun__JSGlobalObject__takeException(global, 1) };
            let err_val = exception;
            let as_err: JSValue = JSVALUE_ZERO;
            if (unsafe { Bun__JSValue__toError(exception, &as_err) }) { err_val = as_err; }
            const replayed_opt = unsafe { pass.replayed() };
            if (deferred := replayed_opt) {
                let cached_site: JSValue = JSVALUE_ZERO;
                if (unsafe { Bun__ExpectDeferred__callSiteGetCached(deferred, &cached_site) }) { unsafe { ExpectDeferred__continueStackAt(global, err_val, cached_site); } }
            }
            const maybe_skip = unsafe { Bun__BunTest__sequenceMaybeSkipGet(seq) };
            const entry_val = entry.entry;
            unsafe { Bun__BunTest__onUncaughtException(bt, global, true, err_val, false, &entry_val); Bun__BunTest__sequenceMaybeSkipSet(seq, maybe_skip); }
            if (flags.promise() == PromiseModifier.None) { return JSVALUE_UNDEFINED; }
            return unsafe { Bun__JSPromise__resolvedValue(global, JSVALUE_UNDEFINED) };
        }
    }
    return error.Thrown;
}

fn expectPollMatcher(expect: ExpectPtr, global: JSGlobalObjectPtr, call: *const MatcherCall!): JSValue!JsError {
    unsafe { Bun__Expect__incrementCallCounter(expect); }
    const question = Question{ asked: 4, who: JSVALUE_UNDEFINED, what: JSVALUE_UNDEFINED };
    const ctx = StartPollingCtx{ expect: expect, global: global, call: call };
    const polling_val = Pass.once(global, question, unsafe { &ctx as *!? }, startPollingTrampoline)?;
    const polling = unsafe { Bun__JSValue__asAnyPromise(polling_val) };
    if (polling == JSVALUE_ZERO) { return JSVALUE_UNDEFINED; }
    let unwrapped = UnwrappedPromise{};
    unsafe { Bun__JSValue__unwrapPromise(global, polling, 1, &unwrapped); }
    if (unwrapped.kind == 1) { return unsafe { Bun__JSPromise__resolvedValue(global, JSVALUE_UNDEFINED) }; }
    if (unwrapped.kind == 2) { return throwVal(global, unwrapped.value); }
    return Pass.waitFor(global, polling);
}

fn expectStartPolling(expect: ExpectPtr, global: JSGlobalObjectPtr, call: *const MatcherCall!): JSValue!JsError {
    let i: usize = 0;
    while (i < NOT_POLLED.len) : (i += 1) {
        const name = NOT_POLLED[i];
        let matched = false;
        const st = unsafe {
            Bun__JSValue__calleeNameMatchesNotPolled(call.callee, global, name.ptr, name.len, &matched)
        };
        checkStatus(st)?;
        if (matched) {
            const err_st = unsafe { Bun__JSGlobalObject__throwPollUnsupported(global, call.callee) };
            checkStatus(err_st)?;
            return error.Thrown;
        }
    }
    const this_val = unsafe { call.this_val };
    let func_val: JSValue = JSVALUE_UNDEFINED;
    * = unsafe { Bun__Expect__capturedValueGetCached(this_val, &func_val) };
    let times_val: JSValue = JSVALUE_UNDEFINED;
    * = unsafe { Bun__Expect__resultValueGetCached(this_val, &times_val) };
    let interval_val: JSValue = JSVALUE_ZERO;
    checkStatus(unsafe { Bun__JSValue__getIndex(times_val, global, 0, &interval_val) })?;
    let timeout_val: JSValue = JSVALUE_ZERO;
    checkStatus(unsafe { Bun__JSValue__getIndex(times_val, global, 1, &timeout_val) })?;
    // `with_parent: false` keeps the attempts out of the assertion count. Only `call` is counted.
    const masked_flags = unsafe { call.flags.maskedNot().bits };
    const expect_copy = unsafe { Bun__Expect__createPrivateCopy(expect, global, masked_flags, false) };
    let attempted_call: JSValue = JSVALUE_ZERO;
    checkStatus(unsafe {
        Bun__JSValue__bindEmptyName(call.callee, global, expect_copy, call.args_ptr, call.args_len, &attempted_call)
    })?;
    const check_args: [2]JSValue = [expect_copy, attempted_call];
    const check_fn = privateFunction(global, Bun__ExpectDeferred__checkPolled);
    let check_bound: JSValue = JSVALUE_ZERO;
    checkStatus(unsafe {
        Bun__JSValue__bindEmptyName(check_fn, global, JSVALUE_UNDEFINED, &check_args[0], 2, &check_bound)
    })?;
    const attempt_args: [2]JSValue = [func_val, check_bound];
    const poll_fn = privateFunction(global, Bun__ExpectDeferred__pollOnce);
    let attempt_bound: JSValue = JSVALUE_ZERO;
    checkStatus(unsafe {
        Bun__JSValue__bindEmptyName(poll_fn, global, JSVALUE_UNDEFINED, &attempt_args[0], 2, &attempt_bound)
    })?;
    const interval_ms: u32 = unsafe { Bun__JSValue__toInt32(interval_val) } as u32;
    const timeout_ms: u32 = unsafe { Bun__JSValue__toInt32(timeout_val) } as u32;
    const entry_opt = RunningEntry.of(expect);
    let out_val: JSValue = JSVALUE_ZERO;
    if (entry := entry_opt) {
        let owned_entry = move entry;
        const poll_st = unsafe {
            Bun__ViWait__pollMatcher(global, attempt_bound, interval_ms, timeout_ms, true, &owned_entry, &out_val)
        };
        checkStatus(poll_st)?;
    } else {
        let dummy = RunningEntry{};
        const poll_st = unsafe {
            Bun__ViWait__pollMatcher(global, attempt_bound, interval_ms, timeout_ms, false, &dummy, &out_val)
        };
        checkStatus(poll_st)?;
    }
    return out_val;
}

fn expectCallMatcherOnPromise(expect: ExpectPtr, cx: JsScopePtr, call: *const MatcherCall!, matcher_ctx: *!?, matcher_fn: MatcherCallbackFn): JSValue!JsError {
    const this_val = unsafe { call.this_val };
    const global = unsafe { Bun__JsScope__global(cx) };
    let kept_val: JSValue = JSVALUE_ZERO;
    const has_kept = unsafe { Bun__Expect__resultValueGetCached(this_val, &kept_val) };
    const first_call = !has_kept;
    let promise: JSValue = JSVALUE_ZERO;
    if (has_kept) {
        promise = unsafe { Bun__JSValue__asAnyPromise(kept_val) };
    } else {
        let received: JSValue = JSVALUE_UNDEFINED;
        * = unsafe { Bun__Expect__capturedValueGetCached(this_val, &received) };
        checkStatus(unsafe { Bun__Expect__promiseToAwait(global, received, &promise) })?;
        if (promise == JSVALUE_ZERO && unsafe { Bun__JSValue__isCallable(received) }) {
            let returned: JSValue = JSVALUE_ZERO;
            checkStatus(unsafe { Bun__JSValue__call(received, global, JSVALUE_UNDEFINED, null, 0, &returned) })?;
            checkStatus(unsafe { Bun__Expect__promiseToAwait(global, returned, &promise) })?;
        }
        const stored = if (promise != JSVALUE_ZERO) promise else JSVALUE_NULL;
        unsafe { Bun__Expect__resultValueSetCached(this_val, global, stored); }
    }
    // bun:test checks a settled promise right away and throws, as it always has. Vitest always returns a promise.
    const always_defer = first_call && unsafe { Bun__Expect__isVitest(expect) };
    let outcome = SettledOrPending{};
    if (promise != JSVALUE_ZERO && always_defer) {
        outcome = SettledOrPending.pendingVal(promise);
    } else { outcome = Settled.of(global, promise); }
    let result_val: JSValue = JSVALUE_ZERO;
    let failed = false;
    let fail_err: JsError = error.Thrown;
    if (outcome.is_pending) {
        const deferred = ExpectDeferred.waiting(global);
        unsafe { Bun__ExpectDeferred__awaitedSetCached(deferred, global, outcome.pending_promise); }
        result_val = ExpectDeferred.deferCall(deferred, global, call) catch |e| {
            failed = true;
            fail_err = e;
            JSVALUE_ZERO
        };
    } else {
        const settled_call = unsafe { call.withSettled(outcome.settled) };
        const mres = unsafe { matcher_fn(matcher_ctx, cx, &settled_call) };
        if (mres.isOk()) {
            result_val = unsafe { Bun__JSPromise__resolvedValue(global, JSVALUE_UNDEFINED) };
        } else if (mres.isThrown()) {
            result_val = expectMatcherThrew(expect, global, call) catch |e| {
                failed = true;
                fail_err = e;
                JSVALUE_ZERO
            };
        } else { failed = true; fail_err = mres.toError(); }
    }
    if (first_call) { unsafe { Bun__Expect__resultValueSetCached(this_val, global, JSVALUE_ZERO); } }
    if (failed) return fail_err;
    return result_val;
}

fn expectMatcherThrew(expect: ExpectPtr, global: JSGlobalObjectPtr, call: *const MatcherCall!): JSValue!JsError {
    const thrown = unsafe { ExpectDeferred__takeThrown(global) };
    if (unsafe { Bun__JSValue__isEmpty(thrown) }) { return error.Thrown; }
    // The replay counts this call again.
    unsafe { Bun__Expect__addCallCounter(expect, -1); }
    return ExpectDeferred.deferCall(thrown, global, call);
}

/// The deferred matcher's own Expect, so later chaining can't change its flags.
fn expectPrivateCopy(global: JSGlobalObjectPtr, call: *const MatcherCall!): JSValue {
    const expect = unsafe { call.expect };
    const this_val = unsafe { call.this_val };
    const flags_bits = unsafe { call.flags.bits };
    const copy = unsafe { Bun__Expect__createPrivateCopy(expect, global, flags_bits, true) };
    let received: JSValue = JSVALUE_ZERO;
    if (unsafe { Bun__Expect__capturedValueGetCached(this_val, &received) }) { unsafe { Bun__Expect__capturedValueSetCached(copy, global, received); } }
    let promise: JSValue = JSVALUE_ZERO;
    if (unsafe { Bun__Expect__resultValueGetCached(this_val, &promise) }) { unsafe { Bun__Expect__resultValueSetCached(copy, global, promise); } }
    return copy;
}
