// Source: bun-v1.5.0 src/runtime/test_runner/expect/mock_results.rs | Eco: bun-only

//! Mock result matchers for `expect(fn)`: return/resolve counts and return/resolve values.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type ExpectHandle = *!?;
pub type MatcherHandle = *!?;
pub type ArrayIterHandle = *!?;
pub type MarkedArgBufHandle = *!?;
pub type JSValue = i64;

pub const JSVALUE_UNDEFINED: JSValue = 10;
pub const NO_PARAMS: string = "";
pub const EXPECTED: string = "<green>expected<r>";
pub const NTH_EXPECTED: string = "<green>n<r>, <green>expected<r>";

pub err JsError {
    Thrown,
}

pub enum ResultType: u8 {
    Return = 0,
    Throw = 1,
    Incomplete = 2,
}

pub enum Kind: u8 {
    Returned = 0,
    Resolved = 1,
}

pub enum Times: u8 {
    AtLeastOnce = 0,
    Exactly = 1,
}

pub union(enum) Outcome {
    value: JSValue,
    err_val: JSValue,
    pending: void,
}

pub union(enum) Call {
    last: void,
    nth: u32,
}

@c pub struct RawBytes {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
}

@c pub struct MatcherStart {
    handle: MatcherHandle = null,
    received: JSValue = JSVALUE_UNDEFINED,
    ok: bool = false,
}

pub @c {
    fn JSMockFunction__getReturns(global: JSGlobalObjectPtr, mock: JSValue, out_val: *JSValue!): bool;

    fn Bun__MockResults__isArray(value: JSValue): bool;
    fn Bun__MockResults__isString(value: JSValue): bool;
    fn Bun__MockResults__getLength(value: JSValue, global: JSGlobalObjectPtr, out_len: *u64!): bool;
    fn Bun__MockResults__getDirectIndex(value: JSValue, global: JSGlobalObjectPtr, index: u32, out_val: *JSValue!): bool;
    fn Bun__MockResults__getIndex(value: JSValue, global: JSGlobalObjectPtr, index: u32, out_val: *JSValue!): bool;
    fn Bun__MockResults__getTypeName(global: JSGlobalObjectPtr, entry: JSValue, out: *RawBytes!, out_has: *bool!): bool;
    fn Bun__MockResults__getValueProp(global: JSGlobalObjectPtr, entry: JSValue, out_val: *JSValue!): bool;
    fn Bun__MockResults__jestDeepEquals(a: JSValue, b: JSValue, global: JSGlobalObjectPtr, out_eq: *bool!): bool;

    fn Bun__MockResults__arrayIterNew(value: JSValue, global: JSGlobalObjectPtr): ArrayIterHandle;
    fn Bun__MockResults__arrayIterNext(iter: ArrayIterHandle, out_has: *bool!, out_val: *JSValue!): bool;
    fn Bun__MockResults__arrayIterDrop(iter: ArrayIterHandle);

    fn Bun__MockResults__markedArgBufNew(): MarkedArgBufHandle;
    fn Bun__MockResults__markedArgBufAppend(buf: MarkedArgBufHandle, val: JSValue);
    fn Bun__MockResults__markedArgBufDrop(buf: MarkedArgBufHandle);

    fn Bun__MockResults__vecAlloc(cap: usize): ([*]JSValue!)?;
    fn Bun__MockResults__vecFree(ptr: ([*]JSValue!)?, cap: usize);

    fn Bun__MockResults__start(
        expect: ExpectHandle,
        this_val: JSValue,
        cx: JsScopeHandle,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        params_ptr: ([*]const u8!)?,
        params_len: usize,
        out: *MatcherStart!,
    );
    fn Bun__MockResults__dropMatcher(m: MatcherHandle);
    fn Bun__MockResults__matcherGlobal(m: MatcherHandle): JSGlobalObjectPtr;
    fn Bun__MockResults__matcherNot(m: MatcherHandle): bool;
    fn Bun__MockResults__matcherPasses(m: MatcherHandle, matched: bool): bool;
    fn Bun__MockResults__matcherPass(m: MatcherHandle): JSValue;
    fn Bun__MockResults__matcherFail(m: MatcherHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__MockResults__matcherShow(m: MatcherHandle, value: JSValue, out: *RawBytes!);
    fn Bun__MockResults__freeBytes(ptr: ([*]const u8!)?, len: usize);

    fn Bun__MockResults__throwNotAMock(global: JSGlobalObjectPtr, with_ptr: ([*]const u8!)?, with_len: usize, value: JSValue);
    fn Bun__MockResults__noArgument(m: MatcherHandle, expected: JSValue): bool;
    fn Bun__MockResults__timesArgument(m: MatcherHandle, expected: JSValue, out_times: *u32!): bool;
    fn Bun__MockResults__nthArgument(
        m: MatcherHandle,
        nth: JSValue,
        msg1_ptr: ([*]const u8!)?,
        msg1_len: usize,
        msg2_ptr: ([*]const u8!)?,
        msg2_len: usize,
        out_nth: *u32!,
    ): bool;
    fn Bun__MockResults__failNotCalled(m: MatcherHandle, expected: JSValue);
    fn Bun__MockResults__failCalledLess(m: MatcherHandle, count: u32, nth: u32, suffix_ptr: ([*]const u8!)?, suffix_len: usize);
    fn Bun__MockResults__stateArray(
        global: JSGlobalObjectPtr,
        mock: JSValue,
        prop_ptr: ([*]const u8!)?,
        prop_len: usize,
        with_ptr: ([*]const u8!)?,
        with_len: usize,
        out_val: *JSValue!,
    ): bool;
    fn Bun__MockResults__formatDiff(global: JSGlobalObjectPtr, received: JSValue, expected: JSValue, out: *RawBytes!): bool;
    fn Bun__MockResults__formatRow(
        global: JSGlobalObjectPtr,
        indent: u32,
        row_index: u32,
        prefix_ptr: ([*]const u8!)?,
        prefix_len: usize,
        has_val: bool,
        value: JSValue,
        out: *RawBytes!,
    ): bool;
}

/// RAII guard for heap-allocated byte slices from FFI.
struct BytesGuard {
    raw: RawBytes = RawBytes{},

    fn slice(): string {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) return unsafe { p[0.._.raw.len] };
        return "";
    }

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            _.raw.ptr = null;
            _.raw.len = 0;
            unsafe { Bun__MockResults__freeBytes(p, n); }
        }
    }
}

/// RAII guard for MatcherHandle.
struct MatcherGuard {
    handle: MatcherHandle = null,

    fn global(): JSGlobalObjectPtr {
        return unsafe { Bun__MockResults__matcherGlobal(_.handle) };
    }

    fn isNot(): bool {
        return unsafe { Bun__MockResults__matcherNot(_.handle) };
    }

    fn passes(matched: bool): bool {
        return unsafe { Bun__MockResults__matcherPasses(_.handle, matched) };
    }

    fn pass(): JSValue {
        return unsafe { Bun__MockResults__matcherPass(_.handle) };
    }

    fn failMsg(msg: string): JsError {
        unsafe { Bun__MockResults__matcherFail(_.handle, msg.ptr, msg.len); }
        return error.Thrown;
    }

    fn show(value: JSValue): BytesGuard {
        let raw = RawBytes{};
        unsafe { Bun__MockResults__matcherShow(_.handle, value, &raw); }
        return BytesGuard{ raw: raw };
    }

    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__MockResults__dropMatcher(h); }
        }
    }
}

/// RAII guard for ArrayIterHandle.
struct ArrayIterGuard {
    handle: ArrayIterHandle = null,

    fn next(*_): (JSValue?)!JsError {
        let has: bool = false;
        let val: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__MockResults__arrayIterNext(_.handle, &has, &val) }) {
            return error.Thrown;
        }
        if (!has) return null;
        return val;
    }

    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__MockResults__arrayIterDrop(h); }
        }
    }
}

/// RAII guard for `MarkedArgumentBuffer` keeping returned JSValues rooted during `jest_deep_equals`.
struct MarkedArgBufGuard {
    handle: MarkedArgBufHandle = null,

    static fn create(): MarkedArgBufGuard {
        return MarkedArgBufGuard{ handle: unsafe { Bun__MockResults__markedArgBufNew() } };
    }

    fn append(val: JSValue) {
        unsafe { Bun__MockResults__markedArgBufAppend(_.handle, val); }
    }

    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__MockResults__markedArgBufDrop(h); }
        }
    }
}

/// RAII dynamic array of `JSValue`.
struct ValueList {
    ptr: ([*]JSValue!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn push(*_, val: JSValue) {
        if (_.len == _.cap) {
            const next_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const next_ptr = unsafe { Bun__MockResults__vecAlloc(next_cap) };
            if (next_ptr != null) {
                let np = next_ptr.?;
                if (op := _.ptr) {
                    let i: usize = 0;
                    while (i < _.len) : (i += 1) {
                        unsafe { np[i] = op[i]; }
                    }
                    unsafe { Bun__MockResults__vecFree(op, _.cap); }
                }
                _.ptr = np;
                _.cap = next_cap;
            } else {
                return;
            }
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = val; }
            _.len += 1;
        }
    }

    fn at(index: usize): JSValue {
        if (p := _.ptr) {
            if (index < _.len) return unsafe { p[index] };
        }
        return JSVALUE_UNDEFINED;
    }

    ~init() {
        if (p := _.ptr) {
            const c = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            unsafe { Bun__MockResults__vecFree(p, c); }
        }
    }
}

/// Stack-backed message builder for failure formatting.
struct MsgBuf {
    data: [4096]u8 = undefined,
    len: usize = 0,

    fn append(*_, s: string) {
        let i: usize = 0;
        while (i < s.len && _.len < 4096) : (i += 1) {
            _.data[_.len] = s[i];
            _.len += 1;
        }
    }

    fn appendU32(*_, n: u32) {
        let tmp: [16]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..16], "{d}", .{ n }) catch "";
        _.append(s);
    }

    fn asSlice(*_): string {
        return _.data[0.._.len];
    }
}

fn valueOf(global: JSGlobalObjectPtr, entry: JSValue): JSValue!JsError {
    let val: JSValue = JSVALUE_UNDEFINED;
    if (!unsafe { Bun__MockResults__getValueProp(global, entry, &val) }) {
        return error.Thrown;
    }
    return val;
}

fn resultTypeOf(global: JSGlobalObjectPtr, entry: JSValue): (ResultType?)!JsError {
    let raw = RawBytes{};
    let has: bool = false;
    if (!unsafe { Bun__MockResults__getTypeName(global, entry, &raw, &has) }) {
        return error.Thrown;
    }
    const guard = BytesGuard{ raw: raw };
    if (!has) return null;
    const s = guard.slice();
    if (std.mem.eql(u8, s, "return")) return ResultType.Return;
    if (std.mem.eql(u8, s, "throw")) return ResultType.Throw;
    if (std.mem.eql(u8, s, "incomplete")) return ResultType.Incomplete;
    return null;
}

fn resultTypeOfValid(global: JSGlobalObjectPtr, entry: JSValue): ResultType!JsError {
    const opt = resultTypeOf(global, entry)?;
    if (rt := opt) return rt;
    const msg = " with returns";
    unsafe { Bun__MockResults__throwNotAMock(global, msg.ptr, msg.len, entry); }
    return error.Thrown;
}

struct Results {
    global: JSGlobalObjectPtr,
    kind: Kind,
    entries: JSValue,
    count: u32,

    static fn of(m: MatcherGuard, mock: JSValue, kind: Kind): Results!JsError {
        const global = m.global();
        let entries: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { JSMockFunction__getReturns(global, mock, &entries) }) {
            return error.Thrown;
        }
        if (!unsafe { Bun__MockResults__isArray(entries) }) {
            const empty_msg = "";
            unsafe { Bun__MockResults__throwNotAMock(global, empty_msg.ptr, empty_msg.len, mock); }
            return error.Thrown;
        }
        if (kind == Kind.Resolved) {
            const prop = "settledResults";
            const with_msg = " with returns";
            if (!unsafe {
                Bun__MockResults__stateArray(global, mock, prop.ptr, prop.len, with_msg.ptr, with_msg.len, &entries)
            }) {
                return error.Thrown;
            }
        }
        let len64: u64 = 0;
        if (!unsafe { Bun__MockResults__getLength(entries, global, &len64) }) {
            return error.Thrown;
        }
        return Results{
            global: global,
            kind: kind,
            entries: entries,
            count: @as(u32, @intCast(len64)),
        };
    }

    fn outcome(index: u32): Outcome!JsError {
        const global = _.global;
        if (_.kind == Kind.Returned) {
            let entry: JSValue = JSVALUE_UNDEFINED;
            if (!unsafe { Bun__MockResults__getDirectIndex(_.entries, global, index, &entry) }) {
                return error.Thrown;
            }
            const rt = resultTypeOf(global, entry)?;
            if (t := rt) {
                if (t == ResultType.Return) {
                    return Outcome{ value: valueOf(global, entry)? };
                }
                if (t == ResultType.Throw) {
                    return Outcome{ err_val: valueOf(global, entry)? };
                }
            }
            return Outcome{ pending: undefined };
        }
        let entry: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__MockResults__getIndex(_.entries, global, index, &entry) }) {
            return error.Thrown;
        }
        let raw = RawBytes{};
        let has: bool = false;
        if (!unsafe { Bun__MockResults__getTypeName(global, entry, &raw, &has) }) {
            return error.Thrown;
        }
        const guard = BytesGuard{ raw: raw };
        if (!has) return Outcome{ pending: undefined };
        const val = valueOf(global, entry)?;
        const name = guard.slice();
        if (std.mem.eql(u8, name, "fulfilled")) return Outcome{ value: val };
        if (std.mem.eql(u8, name, "rejected")) return Outcome{ err_val: val };
        return Outcome{ pending: undefined };
    }

    fn countValues(): u32!JsError {
        let values: u32 = 0;
        if (_.kind == Kind.Returned) {
            const iter_h = unsafe { Bun__MockResults__arrayIterNew(_.entries, _.global) };
            if (iter_h == null) return error.Thrown;
            let iter = ArrayIterGuard{ handle: iter_h };
            while (true) {
                const next_opt = iter.next()?;
                if (entry := next_opt) {
                    const rt = resultTypeOfValid(_.global, entry)?;
                    if (rt == ResultType.Return) values += 1;
                } else {
                    break;
                }
            }
        } else {
            let i: u32 = 0;
            while (i < _.count) : (i += 1) {
                const out = _.outcome(i)?;
                switch (out) {
                    .value => { values += 1; },
                    else => {},
                }
            }
        }
        return values;
    }
}

fn appendCallLabel(buf: *MsgBuf, call: Call) {
    switch (call) {
        .last => buf.append("The last call"),
        .nth n => {
            buf.append("Call ");
            buf.appendU32(n);
        },
    }
}

fn failMismatch(m: MatcherGuard, label: string, expected: JSValue, received: JSValue): JSValue!JsError {
    if (unsafe { Bun__MockResults__isString(expected) && Bun__MockResults__isString(received) }) {
        let raw = RawBytes{};
        if (!unsafe { Bun__MockResults__formatDiff(m.global(), received, expected, &raw) }) {
            return error.Thrown;
        }
        const diff = BytesGuard{ raw: raw };
        let msg = MsgBuf{};
        msg.append(label);
        msg.append(diff.slice());
        msg.append("\n");
        return m.failMsg(msg.asSlice());
    }
    const exp_s = m.show(expected);
    const rec_s = m.show(received);
    let msg = MsgBuf{};
    msg.append(label);
    msg.append("Expected: <green>");
    msg.append(exp_s.slice());
    msg.append("<r>\nReceived: <red>");
    msg.append(rec_s.slice());
    msg.append("<r>");
    return m.failMsg(msg.asSlice());
}

fn hasValues(m: MatcherGuard, mock: JSValue, kind: Kind, times: Times, argument: JSValue): JSValue!JsError {
    const results = Results.of(m, mock, kind)?;
    let expected: u32 = 1;
    if (times == Times.AtLeastOnce) {
        if (!unsafe { Bun__MockResults__noArgument(m.handle, argument) }) {
            return error.Thrown;
        }
        expected = 1;
    } else {
        if (!unsafe { Bun__MockResults__timesArgument(m.handle, argument, &expected) }) {
            return error.Thrown;
        }
        if (kind == Kind.Returned && expected > 2147483647) {
            expected = 2147483647;
        }
    }
    const values = results.countValues()?;
    const matched = if (times == Times.AtLeastOnce) values >= expected else values == expected;
    if (m.passes(matched)) return m.pass();

    const noun = if (kind == Kind.Returned) "succesful returns: " else "resolved calls: ";
    const calls = if (kind == Kind.Returned) "calls:             " else "calls:          ";
    const is_not = m.isNot();
    const relation = if (times == Times.AtLeastOnce)
        (if (!is_not) ">= " else "< ")
    else
        (if (!is_not) "== " else "!= ");
    const padding = if (times == Times.AtLeastOnce && is_not) "  " else "   ";

    let msg = MsgBuf{};
    msg.append("Expected number of ");
    msg.append(noun);
    msg.append(relation);
    msg.append("<green>");
    msg.appendU32(expected);
    msg.append("<r>\nReceived number of ");
    msg.append(noun);
    msg.append(padding);
    msg.append("<red>");
    msg.appendU32(values);
    msg.append("<r>\nReceived number of ");
    msg.append(calls);
    msg.append(padding);
    msg.append("<red>");
    msg.appendU32(results.count);
    msg.append("<r>\n");
    return m.failMsg(msg.asSlice());
}

fn callNth(m: MatcherGuard, nth: JSValue): Call!JsError {
    const msg1 = "first argument must be an integer";
    const msg2 = "n must be greater than 0";
    let n: u32 = 0;
    if (!unsafe {
        Bun__MockResults__nthArgument(m.handle, nth, msg1.ptr, msg1.len, msg2.ptr, msg2.len, &n)
    }) {
        return error.Thrown;
    }
    return Call{ nth: n };
}

fn callHasValue(m: MatcherGuard, results: Results, call: Call, expected: JSValue): JSValue!JsError {
    let has_outcome = false;
    let outcome = Outcome{ pending: undefined };
    switch (call) {
        .last => {
            if (results.count > 0) {
                outcome = results.outcome(results.count - 1)?;
                has_outcome = true;
            }
        },
        .nth n => {
            if (n <= results.count) {
                outcome = results.outcome(n - 1)?;
                has_outcome = true;
            }
        },
    }

    let matched = false;
    if (has_outcome) {
        switch (outcome) {
            .value v => {
                if (!unsafe { Bun__MockResults__jestDeepEquals(v, expected, m.global(), &matched) }) {
                    return error.Thrown;
                }
            },
            else => {},
        }
    }
    if (m.passes(matched)) return m.pass();

    if (m.isNot()) {
        const exp_s = m.show(expected);
        let msg = MsgBuf{};
        if (results.kind == Kind.Returned) {
            switch (call) {
                .last => {
                    msg.append("Expected mock function not to have last returned: <green>");
                    msg.append(exp_s.slice());
                    msg.append("<r>\nBut it did.\n");
                },
                .nth n => {
                    msg.append("Expected mock function not to have returned on call ");
                    msg.appendU32(n);
                    msg.append(": <green>");
                    msg.append(exp_s.slice());
                    msg.append("<r>\nBut it did.\n");
                },
            }
        } else {
            appendCallLabel(&msg, call);
            msg.append(" was expected not to resolve with: <green>");
            msg.append(exp_s.slice());
            msg.append("<r>\nBut it did.\n");
        }
        return m.failMsg(msg.asSlice());
    }

    if (!has_outcome) {
        switch (call) {
            .last => return m.failMsg("The mock function was not called."),
            .nth n => {
                const nl = "\n";
                unsafe { Bun__MockResults__failCalledLess(m.handle, results.count, n, nl.ptr, nl.len); }
                return error.Thrown;
            },
        }
    }

    let received: JSValue = JSVALUE_UNDEFINED;
    switch (outcome) {
        .value v => { received = v; },
        .pending => {
            if (results.kind == Kind.Returned) {
                received = JSVALUE_UNDEFINED;
            } else {
                let msg = MsgBuf{};
                appendCallLabel(&msg, call);
                msg.append(" has not settled.\n");
                return m.failMsg(msg.asSlice());
            }
        },
        .err_val ev => {
            const err_s = m.show(ev);
            let msg = MsgBuf{};
            appendCallLabel(&msg, call);
            if (results.kind == Kind.Returned) {
                msg.append(" threw an error: <red>");
            } else {
                msg.append(" rejected with: <red>");
            }
            msg.append(err_s.slice());
            msg.append("<r>\n");
            return m.failMsg(msg.asSlice());
        },
    }

    if (results.kind == Kind.Returned) {
        switch (call) {
            .last => return failMismatch(m, "", expected, received),
            else => {},
        }
    }
    let lbl = MsgBuf{};
    appendCallLabel(&lbl, call);
    lbl.append(":\n");
    return failMismatch(m, lbl.asSlice(), expected, received);
}

fn appendFormattedRow(
    buf: *MsgBuf,
    global: JSGlobalObjectPtr,
    indent: u32,
    row_index: u32,
    prefix: string,
    has_val: bool,
    value: JSValue,
): void!JsError {
    let raw = RawBytes{};
    if (!unsafe {
        Bun__MockResults__formatRow(global, indent, row_index, prefix.ptr, prefix.len, has_val, value, &raw)
    }) {
        return error.Thrown;
    }
    const guard = BytesGuard{ raw: raw };
    buf.append(guard.slice());
}

fn returnedWith(m: MatcherGuard, mock: JSValue, expected: JSValue, roots: MarkedArgBufGuard): JSValue!JsError {
    const global = m.global();
    const results = Results.of(m, mock, Kind.Returned)?;
    let matched = false;
    let some_threw = false;
    let returned = ValueList{};
    let index: u32 = 0;
    while (index < results.count) : (index += 1) {
        let entry: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__MockResults__getDirectIndex(results.entries, global, index, &entry) }) {
            return error.Thrown;
        }
        const rt = resultTypeOf(global, entry)?;
        if (t := rt) {
            if (t == ResultType.Return) {
                const value = valueOf(global, entry)?;
                roots.append(value);
                returned.push(value);
                if (!matched) {
                    if (!unsafe { Bun__MockResults__jestDeepEquals(value, expected, global, &matched) }) {
                        return error.Thrown;
                    }
                }
            } else if (t == ResultType.Throw) {
                some_threw = true;
            }
        }
    }
    if (m.passes(matched)) return m.pass();

    if (m.isNot()) {
        const exp_s = m.show(expected);
        let msg = MsgBuf{};
        msg.append("Expected mock function not to have returned: <green>");
        msg.append(exp_s.slice());
        msg.append("<r>\n");
        return m.failMsg(msg.asSlice());
    }
    if (results.count == 1 && returned.len == 1) {
        return failMismatch(m, "", expected, returned.at(0));
    }

    const exp_s = m.show(expected);
    let msg = MsgBuf{};
    if (!some_threw) {
        msg.append("    <green>Expected<r>: ");
        msg.append(exp_s.slice());
        msg.append("\n    <red>Received<r>:\n");
        let i: usize = 0;
        while (i < returned.len) : (i += 1) {
            appendFormattedRow(&msg, global, 4, @as(u32, @intCast(i)), "", true, returned.at(i))?;
        }
        msg.append("\n\n    Number of returns: ");
        msg.appendU32(@as(u32, @intCast(returned.len)));
        msg.append("\n");
        return m.failMsg(msg.asSlice());
    }

    msg.append("Some calls errored:\n\n    Expected: ");
    msg.append(exp_s.slice());
    msg.append("\n    Received:\n");
    const iter_h = unsafe { Bun__MockResults__arrayIterNew(results.entries, global) };
    if (iter_h == null) return error.Thrown;
    let iter = ArrayIterGuard{ handle: iter_h };
    let row_idx: u32 = 0;
    while (true) {
        const next_opt = iter.next()?;
        if (entry := next_opt) {
            const value = valueOf(global, entry)?;
            const rt = resultTypeOfValid(global, entry)?;
            if (rt == ResultType.Return) {
                appendFormattedRow(&msg, global, 2, row_idx, "", true, value)?;
            } else if (rt == ResultType.Throw) {
                appendFormattedRow(&msg, global, 2, row_idx, "function call threw an error: ", true, value)?;
            } else {
                appendFormattedRow(&msg, global, 2, row_idx, "<incomplete call>", false, JSVALUE_UNDEFINED)?;
            }
            row_idx += 1;
        } else {
            break;
        }
    }
    msg.append("\n\n    Number of returns: ");
    msg.appendU32(@as(u32, @intCast(returned.len)));
    msg.append("\n    Number of calls:   ");
    msg.appendU32(results.count);
    msg.append("\n");
    return m.failMsg(msg.asSlice());
}

fn startMatcher(
    expect: ExpectHandle,
    this_val: JSValue,
    cx: JsScopeHandle,
    name: string,
    params: string,
): MatcherStart!JsError {
    let out = MatcherStart{};
    unsafe {
        Bun__MockResults__start(expect, this_val, cx, name.ptr, name.len, params.ptr, params.len, &out);
    }
    if (!out.ok || out.handle == null) return error.Thrown;
    return out;
}

pub fn toHaveReturned(expect: ExpectHandle, this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
    const st = startMatcher(expect, this_val, cx, "toHaveReturned", EXPECTED)?;
    const m = MatcherGuard{ handle: st.handle };
    return hasValues(m, st.received, Kind.Returned, Times.AtLeastOnce, expected);
}

pub fn toHaveReturnedTimes(expect: ExpectHandle, this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
    const st = startMatcher(expect, this_val, cx, "toHaveReturnedTimes", EXPECTED)?;
    const m = MatcherGuard{ handle: st.handle };
    return hasValues(m, st.received, Kind.Returned, Times.Exactly, expected);
}

pub fn toHaveResolved(expect: ExpectHandle, this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
    const st = startMatcher(expect, this_val, cx, "toHaveResolved", NO_PARAMS)?;
    const m = MatcherGuard{ handle: st.handle };
    return hasValues(m, st.received, Kind.Resolved, Times.AtLeastOnce, expected);
}

pub fn toHaveResolvedTimes(expect: ExpectHandle, this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
    const st = startMatcher(expect, this_val, cx, "toHaveResolvedTimes", EXPECTED)?;
    const m = MatcherGuard{ handle: st.handle };
    return hasValues(m, st.received, Kind.Resolved, Times.Exactly, expected);
}

pub fn toHaveLastReturnedWith(expect: ExpectHandle, this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
    const st = startMatcher(expect, this_val, cx, "toHaveBeenLastReturnedWith", EXPECTED)?;
    const m = MatcherGuard{ handle: st.handle };
    const results = Results.of(m, st.received, Kind.Returned)?;
    return callHasValue(m, results, Call{ last: undefined }, expected);
}

pub fn toHaveLastResolvedWith(expect: ExpectHandle, this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
    const st = startMatcher(expect, this_val, cx, "toHaveLastResolvedWith", EXPECTED)?;
    const m = MatcherGuard{ handle: st.handle };
    const results = Results.of(m, st.received, Kind.Resolved)?;
    return callHasValue(m, results, Call{ last: undefined }, expected);
}

pub fn toHaveNthReturnedWith(
    expect: ExpectHandle,
    this_val: JSValue,
    cx: JsScopeHandle,
    nth: JSValue,
    expected: JSValue,
): JSValue!JsError {
    const st = startMatcher(expect, this_val, cx, "toHaveNthReturnedWith", NTH_EXPECTED)?;
    const m = MatcherGuard{ handle: st.handle };
    const results = Results.of(m, st.received, Kind.Returned)?;
    const call = callNth(m, nth)?;
    return callHasValue(m, results, call, expected);
}

pub fn toHaveNthResolvedWith(
    expect: ExpectHandle,
    this_val: JSValue,
    cx: JsScopeHandle,
    nth: JSValue,
    expected: JSValue,
): JSValue!JsError {
    const st = startMatcher(expect, this_val, cx, "toHaveNthResolvedWith", NTH_EXPECTED)?;
    const m = MatcherGuard{ handle: st.handle };
    const results = Results.of(m, st.received, Kind.Resolved)?;
    const call = callNth(m, nth)?;
    return callHasValue(m, results, call, expected);
}

pub fn toHaveReturnedWith(expect: ExpectHandle, this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
    const st = startMatcher(expect, this_val, cx, "toHaveReturnedWith", EXPECTED)?;
    const m = MatcherGuard{ handle: st.handle };
    const roots = MarkedArgBufGuard.create();
    return returnedWith(m, st.received, expected, roots);
}

pub fn toHaveResolvedWith(expect: ExpectHandle, this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
    const st = startMatcher(expect, this_val, cx, "toHaveResolvedWith", EXPECTED)?;
    const m = MatcherGuard{ handle: st.handle };
    const results = Results.of(m, st.received, Kind.Resolved)?;
    let matched = false;
    let resolved: u32 = 0;
    let last: JSValue = JSVALUE_UNDEFINED;
    let idx: u32 = 0;
    while (idx < results.count) : (idx += 1) {
        const out = results.outcome(idx)?;
        switch (out) {
            .value v => {
                resolved += 1;
                last = v;
                if (!matched) {
                    if (!unsafe { Bun__MockResults__jestDeepEquals(v, expected, m.global(), &matched) }) {
                        return error.Thrown;
                    }
                }
            },
            else => {},
        }
    }
    if (m.passes(matched)) return m.pass();

    if (m.isNot()) {
        const exp_s = m.show(expected);
        let msg = MsgBuf{};
        msg.append("Expected mock function not to have resolved with: <green>");
        msg.append(exp_s.slice());
        msg.append("<r>\n");
        return m.failMsg(msg.asSlice());
    }
    if (results.count == 0) {
        unsafe { Bun__MockResults__failNotCalled(m.handle, expected); }
        return error.Thrown;
    }
    if (results.count == 1 && resolved == 1) {
        return failMismatch(m, "", expected, last);
    }

    const exp_s = m.show(expected);
    let msg = MsgBuf{};
    msg.append("    <green>Expected<r>: ");
    msg.append(exp_s.slice());
    msg.append("\n    <red>Received<r>:\n");
    let i: u32 = 0;
    while (i < results.count) : (i += 1) {
        const out = results.outcome(i)?;
        switch (out) {
            .value v => appendFormattedRow(&msg, m.global(), 4, i, "", true, v)?,
            .err_val reason => appendFormattedRow(&msg, m.global(), 4, i, "function call rejected with: ", true, reason)?,
            .pending => appendFormattedRow(&msg, m.global(), 4, i, "<pending call>", false, JSVALUE_UNDEFINED)?,
        }
    }
    msg.append("\n\n    Number of resolved calls: ");
    msg.appendU32(resolved);
    msg.append("\n    Number of calls:          ");
    msg.appendU32(results.count);
    msg.append("\n");
    return m.failMsg(msg.asSlice());
}
