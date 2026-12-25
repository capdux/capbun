// Source: bun-v1.5.0 src/runtime/test_runner/expect/getState.rs | Eco: bun-only

//! `expect.getState()`, `expect.setState()`, and `ExpectMatcherContext` state accessors.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type BunTestHandle = *!?;
pub type ExecutionEntryHandle = *!?;
pub type ExecutionSequenceHandle = *!?;
pub type ExpectHandle = *!?;
pub type PropIterHandle = *!?;
pub type JSValue = i64;

pub const JSVALUE_UNDEFINED: JSValue = 0x0a;
pub const JSVALUE_NULL: JSValue = 0x02;

pub err JsError {
    JSError,
}

pub enum ExpectAssertionsKind: u8 {
    NotSet = 0,
    AtLeastOne = 1,
    Exact = 2,
}

@c pub struct ExpectAssertionsRaw {
    kind: u8,
    count: u32,
}

@c pub struct OwnedBytes {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct OptValueOut {
    has_value: bool,
    value: JSValue,
}

@c pub struct PropEntryOut {
    has_entry: bool,
    key_ptr: ([*]const u8!)?,
    key_len: usize,
    value: JSValue,
}

/// Opaque representation of `Option<RefDataValue>` (`has_test == false` means the running test).
@c pub struct TestRef {
    has_test: bool,
    raw_kind: u8,
    raw_id: u64,
    entry_data: *!?,
}

pub @c {
    fn Bun__JsScope__global(cx: JsScopeHandle): JSGlobalObjectPtr;
    fn Bun__ExpectMatcherUtils__singleton(global: JSGlobalObjectPtr): JSValue;
    fn Bun__ExpectMatcherUtils__stateGetCached(utils: JSValue, out: *OptValueOut!);
    fn Bun__ExpectMatcherUtils__stateSetCached(utils: JSValue, global: JSGlobalObjectPtr, state: JSValue);

    fn Bun__BunTest__cloneActiveStrong(): BunTestHandle;
    fn Bun__BunTest__dropStrong(handle: BunTestHandle);
    fn Bun__BunTest__filePath(handle: BunTestHandle, out: *OwnedBytes!);
    fn Bun__BunTest__currentSequence(handle: BunTestHandle, test_ref: *const TestRef!): ExecutionSequenceHandle;
    fn Bun__BunTest__fullTestName(
        handle: BunTestHandle,
        entry: ExecutionEntryHandle,
        sep_ptr: ([*]const u8!)?,
        sep_len: usize,
        with_empty_names: bool,
        out: *OwnedBytes!,
    );
    fn Bun__BunTest__freeBytes(ptr: ([*]const u8!)?, len: usize);

    fn Bun__ExecutionSequence__expectCallCountGet(seq: ExecutionSequenceHandle): u32;
    fn Bun__ExecutionSequence__expectCallCountSet(seq: ExecutionSequenceHandle, count: u32);
    fn Bun__ExecutionSequence__expectAssertionsGet(seq: ExecutionSequenceHandle, out: *ExpectAssertionsRaw!);
    fn Bun__ExecutionSequence__expectAssertionsSet(seq: ExecutionSequenceHandle, raw: ExpectAssertionsRaw);
    fn Bun__ExecutionSequence__testEntry(seq: ExecutionSequenceHandle, buntest: BunTestHandle): ExecutionEntryHandle;
    fn Bun__ExecutionEntry__isVitest(entry: ExecutionEntryHandle): bool;

    fn Bun__Expect__parentExecutionTest(parent: ExpectHandle, active: BunTestHandle, out: *TestRef!): bool;

    fn Bun__String__createUtf8ForJs(
        global: JSGlobalObjectPtr,
        ptr: ([*]const u8!)?,
        len: usize,
        out: *JSValue!,
    ): bool;

    fn Bun__JSValue__createEmptyObject(global: JSGlobalObjectPtr, capacity: usize): JSValue;
    fn Bun__JSValue__createEmptyArray(global: JSGlobalObjectPtr, len: usize, out: *JSValue!): bool;
    fn Bun__JSValue__fromU32(val: u32): JSValue;
    fn Bun__JSValue__fromBool(val: bool): JSValue;
    fn Bun__JSValue__isUint32AsAnyInt(val: JSValue): bool;
    fn Bun__JSValue__toU32(val: JSValue): u32;
    fn Bun__JSValue__isUndefinedOrNull(val: JSValue): bool;
    fn Bun__JSValue__toBoolean(val: JSValue): bool;
    fn Bun__JSValue__isObject(val: JSValue): bool;
    fn Bun__JSValue__putAscii(obj: JSValue, global: JSGlobalObjectPtr, key_ptr: ([*]const u8!)?, key_len: usize, val: JSValue);
    fn Bun__JSValue__putMayBeIndex(
        obj: JSValue,
        global: JSGlobalObjectPtr,
        key_ptr: ([*]const u8!)?,
        key_len: usize,
        val: JSValue,
    ): bool;

    fn Bun__JSPropIter__initWithValues(global: JSGlobalObjectPtr, obj: JSValue, out: *PropIterHandle!): bool;
    fn Bun__JSPropIter__next(iter: PropIterHandle, out: *PropEntryOut!): bool;
    fn Bun__JSPropIter__deinit(iter: PropIterHandle);

    fn Bun__Expect__throwMessage(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__Expect__throwInvalidArgumentTypeValue(
        global: JSGlobalObjectPtr,
        arg_ptr: ([*]const u8!)?,
        arg_len: usize,
        ty_ptr: ([*]const u8!)?,
        ty_len: usize,
        val: JSValue,
    );
}

/// RAII guard for heap bytes returned from test-runner FFI helpers.
pub struct OwnedBytesGuard {
    raw: OwnedBytes = OwnedBytes{ ptr: null, len: 0 },

    fn slice(): string {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            _.raw.ptr = null;
            _.raw.len = 0;
            unsafe { Bun__BunTest__freeBytes(p, n); }
        }
    }
}

/// RAII guard for a strong `BunTest` reference.
struct BunTestGuard {
    handle: BunTestHandle = null,

    static fn cloneActive(): BunTestGuard? {
        const h = unsafe { Bun__BunTest__cloneActiveStrong() };
        if (h == null) return null;
        return BunTestGuard{ handle: h };
    }

    fn sequence(test_ref: TestRef): ExecutionSequenceHandle {
        return unsafe { Bun__BunTest__currentSequence(_.handle, &test_ref) };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__BunTest__dropStrong(h); }
        }
    }
}

/// RAII guard for `JSPropertyIterator`.
struct PropIterGuard {
    handle: PropIterHandle = null,

    static fn init(global: JSGlobalObjectPtr, obj: JSValue): PropIterGuard!JsError {
        let h: PropIterHandle = null;
        if (!unsafe { Bun__JSPropIter__initWithValues(global, obj, &h) }) {
            return error.JSError;
        }
        return PropIterGuard{ handle: h };
    }

    fn next(*_): (PropEntryOut?)!JsError {
        let out = PropEntryOut{ has_entry: false, key_ptr: null, key_len: 0, value: 0 };
        if (!unsafe { Bun__JSPropIter__next(_.handle, &out) }) {
            return error.JSError;
        }
        if (!out.has_entry) return null;
        return out;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__JSPropIter__deinit(h); }
        }
    }
}

pub fn noneTestRef(): TestRef {
    return TestRef{ has_test: false, raw_kind: 0, raw_id: 0, entry_data: null };
}

/// `with_empty_names` keeps `describe("")` blocks in the name, which only Jest's snapshot format does.
pub fn fullTestName(
    buntest: BunTestHandle,
    entry: ExecutionEntryHandle,
    separator: string,
    with_empty_names: bool,
): OwnedBytesGuard {
    let out = OwnedBytesGuard{};
    unsafe {
        Bun__BunTest__fullTestName(
            buntest,
            entry,
            if (separator.len == 0) null else separator.ptr,
            separator.len,
            with_empty_names,
            &out.raw,
        );
    }
    return out;
}

fn assertionCalls(test_ref: TestRef): u32 {
    const opt_bt = BunTestGuard.cloneActive();
    const bt = opt_bt ?? return 0;
    const seq = bt.sequence(test_ref);
    if (seq == null) return 0;
    return unsafe { Bun__ExecutionSequence__expectCallCountGet(seq) };
}

fn expectedAssertionsNumber(test_ref: TestRef): u32? {
    const opt_bt = BunTestGuard.cloneActive();
    const bt = opt_bt ?? return null;
    const seq = bt.sequence(test_ref);
    if (seq == null) return null;
    let raw = ExpectAssertionsRaw{ kind: 0, count: 0 };
    unsafe { Bun__ExecutionSequence__expectAssertionsGet(seq, &raw); }
    if (raw.kind == @intFromEnum(ExpectAssertionsKind.Exact)) {
        return raw.count;
    }
    return null;
}

fn isExpectingAssertions(test_ref: TestRef): bool {
    const opt_bt = BunTestGuard.cloneActive();
    const bt = opt_bt ?? return false;
    const seq = bt.sequence(test_ref);
    if (seq == null) return false;
    let raw = ExpectAssertionsRaw{ kind: 0, count: 0 };
    unsafe { Bun__ExecutionSequence__expectAssertionsGet(seq, &raw); }
    return raw.kind == @intFromEnum(ExpectAssertionsKind.AtLeastOne);
}

fn createUtf8ForJs(global: JSGlobalObjectPtr, bytes: string): JSValue!JsError {
    let out: JSValue = 0;
    if (!unsafe { Bun__String__createUtf8ForJs(global, if (bytes.len == 0) null else bytes.ptr, bytes.len, &out) }) {
        return error.JSError;
    }
    return out;
}

fn currentTestName(global: JSGlobalObjectPtr, test_ref: TestRef): JSValue!JsError {
    const opt_bt = BunTestGuard.cloneActive();
    const bt = opt_bt ?? return JSVALUE_UNDEFINED;
    const seq = bt.sequence(test_ref);
    if (seq == null) return JSVALUE_UNDEFINED;
    const entry = unsafe { Bun__ExecutionSequence__testEntry(seq, bt.handle) };
    if (entry == null) return JSVALUE_UNDEFINED;
    const sep: string = if (unsafe { Bun__ExecutionEntry__isVitest(entry) }) " > " else " ";
    const name = fullTestName(bt.handle, entry, sep, false);
    return createUtf8ForJs(global, name.slice());
}

fn testPath(global: JSGlobalObjectPtr): JSValue!JsError {
    const opt_bt = BunTestGuard.cloneActive();
    const bt = opt_bt ?? return JSVALUE_UNDEFINED;
    let raw = OwnedBytes{ ptr: null, len: 0 };
    unsafe { Bun__BunTest__filePath(bt.handle, &raw); }
    let out: JSValue = 0;
    if (!unsafe { Bun__String__createUtf8ForJs(global, raw.ptr, raw.len, &out) }) {
        return error.JSError;
    }
    return out;
}

fn toCount(global: JSGlobalObjectPtr, name: string, value: JSValue): u32!JsError {
    if (!unsafe { Bun__JSValue__isUint32AsAnyInt(value) }) {
        const expected_ty: string = "non-negative integer";
        unsafe {
            Bun__Expect__throwInvalidArgumentTypeValue(
                global,
                name.ptr,
                name.len,
                expected_ty.ptr,
                expected_ty.len,
                value,
            );
        }
        return error.JSError;
    }
    return unsafe { Bun__JSValue__toU32(value) };
}

fn putAscii(obj: JSValue, global: JSGlobalObjectPtr, key: string, val: JSValue) {
    unsafe { Bun__JSValue__putAscii(obj, global, key.ptr, key.len, val); }
}

enum ExpectedAssertionsUpdate: u8 {
    Unchanged = 0,
    Clear = 1,
    SetExact = 2,
}

pub struct Expect {
    /// One object per global, so properties that `setState` or a caller adds persist between calls.
    static fn stateObject(global: JSGlobalObjectPtr): JSValue {
        const utils = unsafe { Bun__ExpectMatcherUtils__singleton(global) };
        let out = OptValueOut{ has_value: false, value: 0 };
        unsafe { Bun__ExpectMatcherUtils__stateGetCached(utils, &out); }
        if (out.has_value) return out.value;
        const state = unsafe { Bun__JSValue__createEmptyObject(global, 6) };
        unsafe { Bun__ExpectMatcherUtils__stateSetCached(utils, global, state); }
        return state;
    }

    static fn getState(cx: JsScopeHandle): JSValue!JsError {
        return Expect.getStateIn(unsafe { Bun__JsScope__global(cx) }, noneTestRef());
    }

    static fn getStateIn(global: JSGlobalObjectPtr, test_ref: TestRef): JSValue!JsError {
        const state = Expect.stateObject(global);
        putAscii(state, global, "assertionCalls", unsafe { Bun__JSValue__fromU32(assertionCalls(test_ref)) });
        const test_name = currentTestName(global, test_ref)?;
        putAscii(state, global, "currentTestName", test_name);
        const exp_num = expectedAssertionsNumber(test_ref);
        let exp_val = JSVALUE_NULL;
        if (n := exp_num) {
            exp_val = unsafe { Bun__JSValue__fromU32(n) };
        }
        putAscii(state, global, "expectedAssertionsNumber", exp_val);
        putAscii(state, global, "isExpectingAssertions", unsafe { Bun__JSValue__fromBool(isExpectingAssertions(test_ref)) });
        let suppressed: JSValue = 0;
        if (!unsafe { Bun__JSValue__createEmptyArray(global, 0, &suppressed) }) {
            return error.JSError;
        }
        putAscii(state, global, "suppressedErrors", suppressed);
        const path_val = testPath(global)?;
        putAscii(state, global, "testPath", path_val);
        return state;
    }

    static fn setState(cx: JsScopeHandle, state: JSValue): void!JsError {
        return Expect.setStateIn(unsafe { Bun__JsScope__global(cx) }, state, noneTestRef());
    }

    static fn setStateIn(global: JSGlobalObjectPtr, partial: JSValue, test_ref: TestRef): void!JsError {
        if (!unsafe { Bun__JSValue__isObject(partial) }) {
            const arg_name: string = "state";
            const expected_ty: string = "object";
            unsafe {
                Bun__Expect__throwInvalidArgumentTypeValue(
                    global,
                    arg_name.ptr,
                    arg_name.len,
                    expected_ty.ptr,
                    expected_ty.len,
                    partial,
                );
            }
            return error.JSError;
        }

        const state = Expect.stateObject(global);
        let has_assertion_calls = false;
        let assertion_calls_val: u32 = 0;
        let exp_update = ExpectedAssertionsUpdate.Unchanged;
        let exp_exact_val: u32 = 0;
        let has_expecting = false;
        let expecting_val = false;

        let iter = PropIterGuard.init(global, partial)?;
        while (true) {
            const opt_entry = iter.next()?;
            const entry = opt_entry ?? break;
            let key: string = "";
            if (p := entry.key_ptr) {
                key = unsafe { p[0..entry.key_len] };
            }
            if (std.mem.eql(u8, key, "assertionCalls")) {
                assertion_calls_val = toCount(global, "state.assertionCalls", entry.value)?;
                has_assertion_calls = true;
            } else if (std.mem.eql(u8, key, "expectedAssertionsNumber")) {
                if (unsafe { Bun__JSValue__isUndefinedOrNull(entry.value) }) {
                    exp_update = .Clear;
                } else {
                    exp_exact_val = toCount(global, "state.expectedAssertionsNumber", entry.value)?;
                    exp_update = .SetExact;
                }
            } else if (std.mem.eql(u8, key, "isExpectingAssertions")) {
                expecting_val = unsafe { Bun__JSValue__toBoolean(entry.value) };
                has_expecting = true;
            } else {
                if (!unsafe { Bun__JSValue__putMayBeIndex(state, global, entry.key_ptr, entry.key_len, entry.value) }) {
                    return error.JSError;
                }
            }
        }

        if (!has_assertion_calls && exp_update == .Unchanged && !has_expecting) {
            return;
        }

        let applied = false;
        const opt_bt = BunTestGuard.cloneActive();
        if (bt := opt_bt) {
            const seq = bt.sequence(test_ref);
            if (seq != null) {
                applied = true;
                if (has_assertion_calls) {
                    unsafe { Bun__ExecutionSequence__expectCallCountSet(seq, assertion_calls_val); }
                }
                let cur = ExpectAssertionsRaw{ kind: 0, count: 0 };
                unsafe { Bun__ExecutionSequence__expectAssertionsGet(seq, &cur); }
                if (exp_update == .SetExact) {
                    cur = ExpectAssertionsRaw{ kind: @intFromEnum(ExpectAssertionsKind.Exact), count: exp_exact_val };
                    unsafe { Bun__ExecutionSequence__expectAssertionsSet(seq, cur); }
                } else if (exp_update == .Clear && cur.kind == @intFromEnum(ExpectAssertionsKind.Exact)) {
                    cur = ExpectAssertionsRaw{ kind: @intFromEnum(ExpectAssertionsKind.NotSet), count: 0 };
                    unsafe { Bun__ExecutionSequence__expectAssertionsSet(seq, cur); }
                }

                unsafe { Bun__ExecutionSequence__expectAssertionsGet(seq, &cur); }
                if (has_expecting) {
                    if (expecting_val && cur.kind == @intFromEnum(ExpectAssertionsKind.NotSet)) {
                        cur = ExpectAssertionsRaw{ kind: @intFromEnum(ExpectAssertionsKind.AtLeastOne), count: 0 };
                        unsafe { Bun__ExecutionSequence__expectAssertionsSet(seq, cur); }
                    } else if (!expecting_val && cur.kind == @intFromEnum(ExpectAssertionsKind.AtLeastOne)) {
                        cur = ExpectAssertionsRaw{ kind: @intFromEnum(ExpectAssertionsKind.NotSet), count: 0 };
                        unsafe { Bun__ExecutionSequence__expectAssertionsSet(seq, cur); }
                    }
                }
            }
        }
        if (!applied) {
            const msg: string = "expect.setState() cannot set the assertion counters in the describe phase, in concurrent tests, between tests, or after test execution has completed";
            unsafe { Bun__Expect__throwMessage(global, msg.ptr, msg.len); }
            return error.JSError;
        }
    }
}

pub struct ExpectMatcherContext {
    parent: ExpectHandle = null,

    /// The test that called `expect()`. A test context's `expect` knows it even among concurrent tests.
    fn testRef(): TestRef {
        if (_.parent == null) return noneTestRef();
        const opt_bt = BunTestGuard.cloneActive();
        const bt = opt_bt ?? return noneTestRef();
        let out = noneTestRef();
        if (unsafe { Bun__Expect__parentExecutionTest(_.parent, bt.handle, &out) }) {
            return out;
        }
        return noneTestRef();
    }

    fn getAssertionCalls(): u32 {
        return assertionCalls(_.testRef());
    }

    fn getCurrentTestName(cx: JsScopeHandle): JSValue!JsError {
        return currentTestName(unsafe { Bun__JsScope__global(cx) }, _.testRef());
    }

    fn getExpectedAssertionsNumber(): u32? {
        return expectedAssertionsNumber(_.testRef());
    }

    fn getIsExpectingAssertions(): bool {
        return isExpectingAssertions(_.testRef());
    }

    fn getSuppressedErrors(cx: JsScopeHandle): JSValue!JsError {
        const global = unsafe { Bun__JsScope__global(cx) };
        let arr: JSValue = 0;
        if (!unsafe { Bun__JSValue__createEmptyArray(global, 0, &arr) }) {
            return error.JSError;
        }
        return arr;
    }

    fn getTestPath(cx: JsScopeHandle): JSValue!JsError {
        return testPath(unsafe { Bun__JsScope__global(cx) });
    }
}
