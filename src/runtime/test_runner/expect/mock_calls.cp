// Source: bun-v1.5.0 src/runtime/test_runner/expect/mock_calls.rs | Eco: bun-only

//! Mock call matchers for `expect(fn)`: call count, argument matching, and call ordering.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type ExpectHandle = *!?;
pub type MatcherHandle = *!?;
pub type ArrayIterHandle = *!?;
pub type JSValue = i64;

pub const JSVALUE_UNDEFINED: JSValue = 10;

pub const NO_PARAMS: string = "";
pub const EXPECTED: string = "<green>expected<r>";
pub const ARGUMENTS: string = "<green>...expected<r>";
pub const NTH_ARGUMENTS: string = "<green>n<r>, <green>...expected<r>";

pub err JsError {
    Thrown,
}

pub enum Order: u8 {
    Before = 0,
    After = 1,
}

@c pub struct RawBytes {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct MatcherStart {
    handle: MatcherHandle,
    received: JSValue,
    ok: bool,
}

pub @c {
    fn JSMockFunction__getCalls(global: JSGlobalObjectPtr, mock: JSValue, out_val: *JSValue!): bool;

    fn Bun__MockCalls__isArray(value: JSValue): bool;
    fn Bun__MockCalls__getLength(value: JSValue, global: JSGlobalObjectPtr, out_len: *u64!): bool;
    fn Bun__MockCalls__getIndex(value: JSValue, global: JSGlobalObjectPtr, index: u32, out_val: *JSValue!): bool;
    fn Bun__MockCalls__jestDeepEquals(a: JSValue, b: JSValue, global: JSGlobalObjectPtr, out_eq: *bool!): bool;
    fn Bun__MockCalls__createArrayFromSlice(global: JSGlobalObjectPtr, ptr: ([*]const JSValue!)?, len: usize, out_arr: *JSValue!): bool;
    fn Bun__MockCalls__toNumber(value: JSValue, global: JSGlobalObjectPtr, out_num: *f64!): bool;
    fn Bun__MockCalls__isUndefined(value: JSValue): bool;
    fn Bun__MockCalls__toBoolean(value: JSValue): bool;

    fn Bun__MockCalls__arrayIterNew(value: JSValue, global: JSGlobalObjectPtr, out_len: *u32!): ArrayIterHandle;
    fn Bun__MockCalls__arrayIterNext(iter: ArrayIterHandle, out_has: *bool!, out_val: *JSValue!): bool;
    fn Bun__MockCalls__arrayIterDrop(iter: ArrayIterHandle);

    fn Bun__MockCalls__start(
        expect: ExpectHandle,
        this_val: JSValue,
        cx: JsScopeHandle,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        params_ptr: ([*]const u8!)?,
        params_len: usize,
        out: *MatcherStart!,
    );
    fn Bun__MockCalls__dropMatcher(m: MatcherHandle);
    fn Bun__MockCalls__matcherGlobal(m: MatcherHandle): JSGlobalObjectPtr;
    fn Bun__MockCalls__matcherNot(m: MatcherHandle): bool;
    fn Bun__MockCalls__matcherPasses(m: MatcherHandle, matched: bool): bool;
    fn Bun__MockCalls__matcherPass(m: MatcherHandle): JSValue;
    fn Bun__MockCalls__matcherFail(m: MatcherHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__MockCalls__matcherFailSigned(m: MatcherHandle, signed_not: bool, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__MockCalls__matcherFailDiff(m: MatcherHandle, expected: JSValue, received: JSValue);
    fn Bun__MockCalls__matcherShow(m: MatcherHandle, value: JSValue, out: *RawBytes!);
    fn Bun__MockCalls__freeBytes(ptr: ([*]const u8!)?, len: usize);

    fn Bun__MockCalls__throwNotAMock(global: JSGlobalObjectPtr, with_ptr: ([*]const u8!)?, with_len: usize, value: JSValue);
    fn Bun__MockCalls__throwMessage(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__MockCalls__noArgument(m: MatcherHandle, expected: JSValue): bool;
    fn Bun__MockCalls__timesArgument(m: MatcherHandle, expected: JSValue, out_times: *u32!): bool;
    fn Bun__MockCalls__nthArgument(
        m: MatcherHandle,
        nth: JSValue,
        msg1_ptr: ([*]const u8!)?,
        msg1_len: usize,
        msg2_ptr: ([*]const u8!)?,
        msg2_len: usize,
        out_nth: *u32!,
    ): bool;
    fn Bun__MockCalls__failNotCalled(m: MatcherHandle, expected: JSValue);
    fn Bun__MockCalls__failCalledLess(m: MatcherHandle, count: u32, nth: u32, suffix_ptr: ([*]const u8!)?, suffix_len: usize);
    fn Bun__MockCalls__stateArray(
        global: JSGlobalObjectPtr,
        mock: JSValue,
        prop_ptr: ([*]const u8!)?,
        prop_len: usize,
        with_ptr: ([*]const u8!)?,
        with_len: usize,
        out_val: *JSValue!,
    ): bool;
    fn Bun__MockCalls__formatDiff(global: JSGlobalObjectPtr, call: JSValue, expected: JSValue, is_not: bool, out: *RawBytes!): bool;
    fn Bun__MockCalls__formatCallsList(global: JSGlobalObjectPtr, calls: JSValue, out: *RawBytes!): bool;
}

/// RAII guard for heap-allocated formatted byte slices from runtime FFI.
struct BytesGuard {
    raw: RawBytes = RawBytes{ ptr: null, len: 0 },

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
            unsafe { Bun__MockCalls__freeBytes(p, n); }
        }
    }
}

/// RAII guard for JS array iteration.
struct ArrayIter {
    handle: ArrayIterHandle = null,
    len: u32 = 0,

    static fn open(value: JSValue, global: JSGlobalObjectPtr): ArrayIter!JsError {
        let len: u32 = 0;
        const h = unsafe { Bun__MockCalls__arrayIterNew(value, global, &len) };
        if (h == null) return error.Thrown;
        return ArrayIter{ handle: h, len: len };
    }

    fn next(*_): (JSValue?)!JsError {
        let has = false;
        let val: JSValue = JSVALUE_UNDEFINED;
        const ok = unsafe { Bun__MockCalls__arrayIterNext(_.handle, &has, &val) };
        if (!ok) return error.Thrown;
        if (!has) return null;
        return val;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__MockCalls__arrayIterDrop(h); }
        }
    }
}

/// RAII guard for an active matcher invocation.
pub struct MatcherGuard {
    handle: MatcherHandle = null,
    global: JSGlobalObjectPtr = null,
    received: JSValue = JSVALUE_UNDEFINED,

    static fn start(
        expect: ExpectHandle,
        this_val: JSValue,
        cx: JsScopeHandle,
        name: string,
        params: string,
    ): MatcherGuard!JsError {
        let res = MatcherStart{ handle: null, received: JSVALUE_UNDEFINED, ok: false };
        unsafe {
            Bun__MockCalls__start(
                expect,
                this_val,
                cx,
                if (name.len == 0) null else name.ptr,
                name.len,
                if (params.len == 0) null else params.ptr,
                params.len,
                &res,
            );
        }
        if (!res.ok || res.handle == null) return error.Thrown;
        const g = unsafe { Bun__MockCalls__matcherGlobal(res.handle) };
        return MatcherGuard{ handle: res.handle, global: g, received: res.received };
    }

    fn isNot(): bool {
        return unsafe { Bun__MockCalls__matcherNot(_.handle) };
    }

    fn notWord(): string {
        return if (_.isNot()) "not " else "";
    }

    fn passes(matched: bool): bool {
        return unsafe { Bun__MockCalls__matcherPasses(_.handle, matched) };
    }

    fn pass(): JSValue {
        return unsafe { Bun__MockCalls__matcherPass(_.handle) };
    }

    fn fail(msg: string): JsError {
        unsafe { Bun__MockCalls__matcherFail(_.handle, if (msg.len == 0) null else msg.ptr, msg.len); }
        return error.Thrown;
    }

    fn failSigned(signed_not: bool, msg: string): JsError {
        unsafe { Bun__MockCalls__matcherFailSigned(_.handle, signed_not, if (msg.len == 0) null else msg.ptr, msg.len); }
        return error.Thrown;
    }

    fn failDiff(expected: JSValue, received: JSValue): JsError {
        unsafe { Bun__MockCalls__matcherFailDiff(_.handle, expected, received); }
        return error.Thrown;
    }

    fn show(value: JSValue): BytesGuard {
        let guard = BytesGuard{};
        unsafe { Bun__MockCalls__matcherShow(_.handle, value, &guard.raw); }
        return move guard;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__MockCalls__dropMatcher(h); }
        }
    }
}

struct CallsInfo {
    calls: JSValue,
    count: u32,
}

fn callsOf(global: JSGlobalObjectPtr, mock: JSValue): JSValue!JsError {
    let val: JSValue = JSVALUE_UNDEFINED;
    if (!unsafe { JSMockFunction__getCalls(global, mock, &val) }) return error.Thrown;
    return val;
}

fn getLength(global: JSGlobalObjectPtr, value: JSValue): u64!JsError {
    let len: u64 = 0;
    if (!unsafe { Bun__MockCalls__getLength(value, global, &len) }) return error.Thrown;
    return len;
}

fn getIndex(global: JSGlobalObjectPtr, value: JSValue, index: u32): JSValue!JsError {
    let item: JSValue = JSVALUE_UNDEFINED;
    if (!unsafe { Bun__MockCalls__getIndex(value, global, index, &item) }) return error.Thrown;
    return item;
}

fn createArrayFromSlice(global: JSGlobalObjectPtr, items: []const JSValue): JSValue!JsError {
    let arr: JSValue = JSVALUE_UNDEFINED;
    const ptr: ([*]const JSValue!)? = if (items.len == 0) null else items.ptr;
    if (!unsafe { Bun__MockCalls__createArrayFromSlice(global, ptr, items.len, &arr) }) return error.Thrown;
    return arr;
}

fn throwNotAMock(global: JSGlobalObjectPtr, with_str: string, value: JSValue): JsError {
    unsafe {
        Bun__MockCalls__throwNotAMock(
            global,
            if (with_str.len == 0) null else with_str.ptr,
            with_str.len,
            value,
        );
    }
    return error.Thrown;
}

fn throwNotACall(global: JSGlobalObjectPtr): JsError {
    const msg = "Internal error: expected mock call item to be an array of arguments.";
    unsafe { Bun__MockCalls__throwMessage(global, msg.ptr, msg.len); }
    return error.Thrown;
}

fn numberOfCalls(m: MatcherGuard, mock: JSValue): u64!JsError {
    const calls = callsOf(m.global, mock)?;
    if (unsafe { Bun__MockCalls__isArray(calls) }) {
        return getLength(m.global, calls);
    }
    return throwNotAMock(m.global, "", mock);
}

fn getCalls(m: MatcherGuard, mock: JSValue): CallsInfo!JsError {
    const calls = callsOf(m.global, mock)?;
    if (!unsafe { Bun__MockCalls__isArray(calls) }) {
        const shown = m.show(mock);
        let buf: [1024]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Matcher error: <red>received<r> value must be a mock function\nReceived: {s}",
            .{ shown.slice() },
        ) catch "Matcher error: <red>received<r> value must be a mock function";
        return m.failSigned(false, msg);
    }
    const len = getLength(m.global, calls)?;
    return CallsInfo{ calls: calls, count: u32(len) };
}

fn hasArguments(
    global: JSGlobalObjectPtr,
    call: JSValue?,
    expected: []const JSValue,
    not_a_mock_target: JSValue?,
): bool!JsError {
    let call_val: JSValue = JSVALUE_UNDEFINED;
    if (c := call) {
        call_val = c;
    } else {
        return false;
    }
    if (!unsafe { Bun__MockCalls__isArray(call_val) }) {
        if (mock := not_a_mock_target) {
            return throwNotAMock(global, " with calls", mock);
        }
        return throwNotACall(global);
    }
    let arguments = ArrayIter.open(call_val, global)?;
    if (usize(arguments.len) != expected.len) {
        return false;
    }
    for (exp of expected) {
        const next_opt = arguments.next()?;
        if (argument := next_opt) {
            let eq = false;
            if (!unsafe { Bun__MockCalls__jestDeepEquals(argument, exp, global, &eq) }) return error.Thrown;
            if (!eq) return false;
        }
    }
    return true;
}

fn listCalls(global: JSGlobalObjectPtr, calls: JSValue): BytesGuard!JsError {
    let guard = BytesGuard{};
    if (!unsafe { Bun__MockCalls__formatCallsList(global, calls, &guard.raw) }) return error.Thrown;
    return move guard;
}

fn failNumberOfCalls(m: MatcherGuard, relation: string, expected: u32, count: u64): JsError {
    let buf: [256]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "Expected number of calls: {s}<green>{d}<r>\nReceived number of calls: <red>{d}<r>\n",
        .{ relation, expected, count },
    ) catch "Expected number of calls mismatch";
    return m.fail(msg);
}

fn calledTimes(m: MatcherGuard, count: u64, times: u32): JSValue!JsError {
    if (m.passes(count == u64(times))) return m.pass();
    return failNumberOfCalls(m, m.notWord(), times, count);
}

fn firstInvocation(global: JSGlobalObjectPtr, mock: JSValue): (f64?)!JsError {
    let order_arr: JSValue = JSVALUE_UNDEFINED;
    const prop = "invocationCallOrder";
    const with_s = " with calls";
    if (!unsafe { Bun__MockCalls__stateArray(global, mock, prop.ptr, prop.len, with_s.ptr, with_s.len, &order_arr) }) {
        return error.Thrown;
    }
    if (getLength(global, order_arr)? == 0) return null;
    const first = getIndex(global, order_arr, 0)?;
    let num: f64 = 0.0;
    if (!unsafe { Bun__MockCalls__toNumber(first, global, &num) }) return error.Thrown;
    return num;
}

fn formatInvocation(buf: []u8, invocation: f64?): string {
    if (id := invocation) {
        return std.fmt.bufPrint(buf, "invocation {d}", .{ id }) catch "(invocation)";
    }
    return "(no calls)";
}

fn calledInOrder(m: MatcherGuard, mock: JSValue, other: JSValue, must_be_called: JSValue, order: Order): JSValue!JsError {
    * = getCalls(m, mock)?;
    const other_calls = callsOf(m.global, other)?;
    if (!unsafe { Bun__MockCalls__isArray(other_calls) }) {
        const shown = m.show(other);
        let buf: [1024]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Matcher error: <green>expected<r> value must be a mock function\nExpected: {s}",
            .{ shown.slice() },
        ) catch "Matcher error: <green>expected<r> value must be a mock function";
        return m.fail(msg);
    }
    const received = firstInvocation(m.global, mock)?;
    const expected = firstInvocation(m.global, other)?;
    const word = switch (order) {
        .Before => "before",
        .After => "after",
    };
    const first = switch (order) {
        .Before => received,
        .After => expected,
    };
    const second = switch (order) {
        .Before => expected,
        .After => received,
    };
    let matched = false;
    if (f := first) {
        if (s := second) {
            matched = f < s;
        } else {
            matched = false;
        }
    } else {
        matched = !unsafe { Bun__MockCalls__isUndefined(must_be_called) } && !unsafe { Bun__MockCalls__toBoolean(must_be_called) };
    }
    if (m.passes(matched)) return m.pass();

    let rec_buf: [64]u8 = undefined;
    let exp_buf: [64]u8 = undefined;
    const rec_str = formatInvocation(rec_buf[0..], received);
    const exp_str = formatInvocation(exp_buf[0..], expected);
    let buf: [512]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "Expected the first call of <red>received<r> {s}to be {s} the first call of <green>expected<r>\n\nFirst call of received: <red>{s}<r>\nFirst call of expected: <green>{s}<r>\n",
        .{ m.notWord(), word, rec_str, exp_str },
    ) catch "Expected call order mismatch";
    return m.fail(msg);
}

pub struct ExpectMockCalls {
    handle: ExpectHandle,

    fn toHaveBeenCalled(this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toHaveBeenCalled", NO_PARAMS)?;
        const count = numberOfCalls(m, m.received)?;
        if (!unsafe { Bun__MockCalls__noArgument(m.handle, expected) }) return error.Thrown;
        if (m.passes(count > 0)) return m.pass();
        if (m.isNot()) return failNumberOfCalls(m, "", 0, count);
        return failNumberOfCalls(m, ">= ", 1, count);
    }

    fn toHaveBeenCalledOnce(this_val: JSValue, cx: JsScopeHandle): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toHaveBeenCalledOnce", EXPECTED)?;
        return calledTimes(m, numberOfCalls(m, m.received)?, 1);
    }

    fn toHaveBeenCalledTimes(this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toHaveBeenCalledTimes", EXPECTED)?;
        const count = numberOfCalls(m, m.received)?;
        let times: u32 = 0;
        if (!unsafe { Bun__MockCalls__timesArgument(m.handle, expected, &times) }) return error.Thrown;
        return calledTimes(m, count, times);
    }

    fn toHaveBeenCalledWith(this_val: JSValue, cx: JsScopeHandle, expected: []const JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toHaveBeenCalledWith", ARGUMENTS)?;
        const info = getCalls(m, m.received)?;
        let matched = false;
        let items = ArrayIter.open(info.calls, m.global)?;
        while (!matched) {
            const next_opt = items.next()?;
            if (call := next_opt) {
                matched = hasArguments(m.global, call, expected, null)?;
            } else {
                break;
            }
        }
        if (m.passes(matched)) return m.pass();

        const expected_arr = createArrayFromSlice(m.global, expected)?;
        if (m.isNot()) {
            const shown = m.show(expected_arr);
            let buf: [1024]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected mock function not to have been called with: <green>{s}<r>\nBut it was.",
                .{ shown.slice() },
            ) catch "Expected mock function not to have been called with expected arguments";
            return m.fail(msg);
        }
        if (info.count == 0) {
            unsafe { Bun__MockCalls__failNotCalled(m.handle, expected_arr); }
            return error.Thrown;
        }
        if (info.count == 1) {
            return m.failDiff(expected_arr, getIndex(m.global, info.calls, 0)?);
        }
        const shown = m.show(expected_arr);
        const listed = listCalls(m.global, info.calls)?;
        let buf: [2048]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "    <green>Expected<r>: {s}\n    <red>Received<r>:\n{s}\n\n    Number of calls: {d}\n",
            .{ shown.slice(), listed.slice(), info.count },
        ) catch "Expected mock function call arguments mismatch";
        return m.fail(msg);
    }

    fn toHaveBeenCalledExactlyOnceWith(this_val: JSValue, cx: JsScopeHandle, expected: []const JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toHaveBeenCalledExactlyOnceWith", ARGUMENTS)?;
        const info = getCalls(m, m.received)?;
        let call: JSValue? = null;
        if (info.count == 1) {
            call = getIndex(m.global, info.calls, 0)?;
        }
        const matched = hasArguments(m.global, call, expected, null)?;
        if (m.passes(matched)) return m.pass();

        const expected_arr = createArrayFromSlice(m.global, expected)?;
        if (m.isNot()) {
            const shown = m.show(expected_arr);
            let buf: [1024]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected mock function not to have been called exactly once with: <green>{s}<r>\nBut it was.",
                .{ shown.slice() },
            ) catch "Expected mock function not to have been called exactly once with expected arguments";
            return m.fail(msg);
        }
        if (c := call) {
            return m.failDiff(expected_arr, c);
        }
        if (info.count == 0) {
            unsafe { Bun__MockCalls__failNotCalled(m.handle, expected_arr); }
            return error.Thrown;
        }
        const shown = m.show(expected_arr);
        const listed = listCalls(m.global, info.calls)?;
        let buf: [2048]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "    <green>Expected<r>: {s}\n    <red>Received<r>:\n{s}\n\n    Expected number of calls: <green>1<r>\n    Received number of calls: <red>{d}<r>\n",
            .{ shown.slice(), listed.slice(), info.count },
        ) catch "Expected mock function to be called exactly once with expected arguments";
        return m.fail(msg);
    }

    fn toHaveBeenLastCalledWith(this_val: JSValue, cx: JsScopeHandle, expected: []const JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toHaveBeenLastCalledWith", ARGUMENTS)?;
        const info = getCalls(m, m.received)?;
        let call: JSValue? = null;
        if (info.count > 0) {
            call = getIndex(m.global, info.calls, info.count - 1)?;
        }
        const matched = hasArguments(m.global, call, expected, m.received)?;
        if (m.passes(matched)) return m.pass();

        const expected_arr = createArrayFromSlice(m.global, expected)?;
        if (m.isNot()) {
            const shown = m.show(expected_arr);
            let buf: [1024]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected last call not to be with: <green>{s}<r>\nBut it was.",
                .{ shown.slice() },
            ) catch "Expected last call not to be with expected arguments";
            return m.fail(msg);
        }
        if (c := call) {
            return m.failDiff(expected_arr, c);
        }
        unsafe { Bun__MockCalls__failNotCalled(m.handle, expected_arr); }
        return error.Thrown;
    }

    fn toHaveBeenNthCalledWith(this_val: JSValue, cx: JsScopeHandle, nth_val: JSValue, expected: []const JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toHaveBeenNthCalledWith", NTH_ARGUMENTS)?;
        const info = getCalls(m, m.received)?;
        const msg1 = "requires a positive integer as the first argument";
        const msg2 = "first argument must be a positive integer";
        let nth: u32 = 0;
        if (!unsafe { Bun__MockCalls__nthArgument(m.handle, nth_val, msg1.ptr, msg1.len, msg2.ptr, msg2.len, &nth) }) {
            return error.Thrown;
        }
        let call: JSValue? = null;
        if (nth <= info.count) {
            call = getIndex(m.global, info.calls, nth - 1)?;
        }
        const matched = hasArguments(m.global, call, expected, null)?;
        if (m.passes(matched)) return m.pass();

        const expected_arr = createArrayFromSlice(m.global, expected)?;
        if (m.isNot()) {
            const shown = m.show(expected_arr);
            let buf: [1024]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected call #{d} not to be with: <green>{s}<r>\nBut it was.",
                .{ nth, shown.slice() },
            ) catch "Expected nth call not to be with expected arguments";
            return m.fail(msg);
        }
        if (c := call) {
            let diff = BytesGuard{};
            if (!unsafe { Bun__MockCalls__formatDiff(m.global, c, expected_arr, false, &diff.raw) }) {
                return error.Thrown;
            }
            let buf: [2048]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Call #{d}:\n{s}\n",
                .{ nth, diff.slice() },
            ) catch "Call diff mismatch";
            return m.fail(msg);
        }
        unsafe { Bun__MockCalls__failCalledLess(m.handle, info.count, nth, null, 0); }
        return error.Thrown;
    }

    fn toHaveBeenCalledBefore(this_val: JSValue, cx: JsScopeHandle, other: JSValue, must_be_called: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toHaveBeenCalledBefore", EXPECTED)?;
        return calledInOrder(m, m.received, other, must_be_called, .Before);
    }

    fn toHaveBeenCalledAfter(this_val: JSValue, cx: JsScopeHandle, other: JSValue, must_be_called: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toHaveBeenCalledAfter", EXPECTED)?;
        return calledInOrder(m, m.received, other, must_be_called, .After);
    }
}
