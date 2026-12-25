// Source: bun-v1.5.0 src/runtime/test_runner/expect/predicates.rs | Eco: bun-only

//! Matchers that ask one question about the received value.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type ExpectThisHandle = *!?;
pub type MatcherHandle = *!?;
pub type JSValue = i64;

pub const JSVALUE_UNDEFINED: JSValue = 0x0a;
pub const JSVALUE_FALSE: JSValue = 0x06;
pub const JSVALUE_TRUE: JSValue = 0x07;
pub const NO_PARAMS: string = "";
pub const EXPECTED_PARAMS: string = "<green>expected<r>";

pub const TYPES: [8]string = [
    "function",
    "object",
    "bigint",
    "boolean",
    "number",
    "string",
    "symbol",
    "undefined",
];

pub err JsError {
    JSError,
}

@c pub struct MatcherInit {
    handle: MatcherHandle,
    global: JSGlobalObjectPtr,
    is_not: bool,
}

@c pub struct NumberOut {
    has_value: bool,
    value: f64,
}

@c pub struct OwnedBytes {
    ptr: ([*]const u8!)?,
    len: usize,
}

pub @c {
    fn Bun__Expect__beginCounted(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        params_ptr: ([*]const u8!)?,
        params_len: usize,
        out: *MatcherInit!,
    );
    fn Bun__Expect__beginUncounted(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        params_ptr: ([*]const u8!)?,
        params_len: usize,
        out: *MatcherInit!,
    );
    fn Bun__Expect__matcherCount(matcher: MatcherHandle);
    fn Bun__Expect__matcherReceived(matcher: MatcherHandle, out_val: *JSValue!): bool;
    fn Bun__Expect__matcherPasses(matcher: MatcherHandle, matched: bool): bool;
    fn Bun__Expect__matcherPass(matcher: MatcherHandle): JSValue;
    fn Bun__Expect__matcherPassThis(matcher: MatcherHandle): JSValue;
    fn Bun__Expect__matcherFail(matcher: MatcherHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__Expect__matcherFailReceived(matcher: MatcherHandle, received: JSValue);
    fn Bun__Expect__matcherFailExpected(matcher: MatcherHandle, expected: JSValue, received: JSValue);
    fn Bun__Expect__matcherSetSignedNot(matcher: MatcherHandle, signed_not: bool);
    fn Bun__Expect__show(global: JSGlobalObjectPtr, value: JSValue, out: *OwnedBytes!);
    fn Bun__Expect__freeShown(ptr: ([*]const u8!)?, len: usize);

    fn Bun__Expect__throwMessage(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__Expect__throwInvalidArguments(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__Expect__throwInvalidArgumentType(
        global: JSGlobalObjectPtr,
        fn_ptr: ([*]const u8!)?,
        fn_len: usize,
        arg_ptr: ([*]const u8!)?,
        arg_len: usize,
        ty_ptr: ([*]const u8!)?,
        ty_len: usize,
    );

    fn Bun__JSValue__isArray(v: JSValue): bool;
    fn Bun__JSValue__isBoolean(v: JSValue): bool;
    fn Bun__JSValue__isDate(v: JSValue): bool;
    fn Bun__JSValue__isUndefined(v: JSValue): bool;
    fn Bun__JSValue__toBoolean(v: JSValue): bool;
    fn Bun__JSValue__getNumber(v: JSValue, out: *NumberOut!);
    fn Bun__JSValue__isCallable(v: JSValue): bool;
    fn Bun__JSValue__isInteger(v: JSValue): bool;
    fn Bun__JSValue__isUndefinedOrNull(v: JSValue): bool;
    fn Bun__JSValue__isNull(v: JSValue): bool;
    fn Bun__JSValue__isNumber(v: JSValue): bool;
    fn Bun__JSValue__isString(v: JSValue): bool;
    fn Bun__JSValue__isStringLiteral(v: JSValue): bool;
    fn Bun__JSValue__isSymbol(v: JSValue): bool;
    fn Bun__JSValue__isInt32(v: JSValue): bool;
    fn Bun__JSValue__isBigInt(v: JSValue): bool;
    fn Bun__JSValue__toInt64(v: JSValue): i64;
    fn Bun__JSValue__isObject(v: JSValue): bool;
    fn Bun__JSValue__isObjectEmpty(v: JSValue, global: JSGlobalObjectPtr, out: *bool!): bool;
    fn Bun__JSValue__getUnixTimestamp(v: JSValue): f64;
    fn Bun__JSValue__isConstructor(v: JSValue): bool;
    fn Bun__JSValue__isInstanceOf(v: JSValue, global: JSGlobalObjectPtr, ctor: JSValue, out: *bool!): bool;
    fn Bun__JSValue__call1(
        callee: JSValue,
        global: JSGlobalObjectPtr,
        this_val: JSValue,
        arg0: JSValue,
        out: *JSValue!,
    ): bool;
    fn Bun__JSValue__toUtf8Owned(global: JSGlobalObjectPtr, val: JSValue, out: *OwnedBytes!): bool;
}

/// RAII guard for formatted JS values or UTF-8 strings returned via FFI.
struct ShownGuard {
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
            unsafe { Bun__Expect__freeShown(p, n); }
        }
    }
}

struct Matcher {
    handle: MatcherHandle,
    global: JSGlobalObjectPtr,
    is_not: bool,

    static fn beginCounted(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        name: string,
        params_str: string,
    ): Matcher {
        let out = MatcherInit{ handle: null, global: null, is_not: false };
        unsafe {
            Bun__Expect__beginCounted(
                expect_this,
                cx,
                name.ptr,
                name.len,
                if (params_str.len == 0) null else params_str.ptr,
                params_str.len,
                &out,
            );
        }
        return Matcher{ handle: out.handle, global: out.global, is_not: out.is_not };
    }

    fn received(): JSValue!JsError {
        let val: JSValue = 0;
        if (!unsafe { Bun__Expect__matcherReceived(_.handle, &val) }) {
            return error.JSError;
        }
        return val;
    }

    fn passes(matched: bool): bool {
        return unsafe { Bun__Expect__matcherPasses(_.handle, matched) };
    }

    fn pass(): JSValue {
        return unsafe { Bun__Expect__matcherPass(_.handle) };
    }

    fn passThis(): JSValue {
        return unsafe { Bun__Expect__matcherPassThis(_.handle) };
    }

    fn fail(msg: string): JsError {
        unsafe { Bun__Expect__matcherFail(_.handle, if (msg.len == 0) null else msg.ptr, msg.len); }
        return error.JSError;
    }

    fn failReceived(val: JSValue): JsError {
        unsafe { Bun__Expect__matcherFailReceived(_.handle, val); }
        return error.JSError;
    }

    fn failExpected(expected: JSValue, received_val: JSValue): JsError {
        unsafe { Bun__Expect__matcherFailExpected(_.handle, expected, received_val); }
        return error.JSError;
    }

    fn notWord(): string {
        return if (_.is_not) "not " else "";
    }
}

fn showValue(global: JSGlobalObjectPtr, value: JSValue): ShownGuard {
    let g = ShownGuard{};
    unsafe { Bun__Expect__show(global, value, &g.raw); }
    return g;
}

fn getNumber(value: JSValue): f64? {
    let out = NumberOut{ has_value: false, value: 0.0 };
    unsafe { Bun__JSValue__getNumber(value, &out); }
    if (!out.has_value) return null;
    return out.value;
}

/// `None` for anything but an integer.
pub fn isOdd(value: JSValue): bool? {
    if (unsafe { Bun__JSValue__isInt32(value) || Bun__JSValue__isBigInt(value) }) {
        return (unsafe { Bun__JSValue__toInt64(value) } & 1) == 1;
    }
    const n = getNumber(value) ?? return null;
    if (!std.math.isFinite(n)) return null;
    const rem = @abs(@rem(n, 2.0));
    if (rem == 0.0 || rem == 1.0) {
        return rem == 1.0;
    }
    return null;
}

pub fn typeOf(value: JSValue): string? {
    if (unsafe { Bun__JSValue__isCallable(value) }) return "function";
    if (unsafe { Bun__JSValue__isObject(value) || Bun__JSValue__isNull(value) }) return "object";
    if (unsafe { Bun__JSValue__isBigInt(value) }) return "bigint";
    if (unsafe { Bun__JSValue__isBoolean(value) }) return "boolean";
    if (unsafe { Bun__JSValue__isNumber(value) }) return "number";
    if (unsafe { Bun__JSValue__isStringLiteral(value) }) return "string";
    if (unsafe { Bun__JSValue__isSymbol(value) }) return "symbol";
    if (unsafe { Bun__JSValue__isUndefined(value) }) return "undefined";
    return null;
}

fn finishPredicate(m: Matcher, received: JSValue, matched: bool): JSValue!JsError {
    if (m.passes(matched)) {
        return m.pass();
    }
    return m.failReceived(received);
}

struct StartMessageResult {
    matcher: Matcher,
    message: ShownGuard,
    static_msg: string,
    use_static: bool,

    fn text(): string {
        if (_.use_static) return _.static_msg;
        return _.message.slice();
    }
}

fn startWithMessage(
    expect_this: ExpectThisHandle,
    cx: JsScopeHandle,
    name: string,
    message: JSValue,
    default_msg: string,
): StartMessageResult!JsError {
    let init_out = MatcherInit{ handle: null, global: null, is_not: false };
    unsafe {
        Bun__Expect__beginUncounted(expect_this, cx, name.ptr, name.len, null, 0, &init_out);
    }
    const m = Matcher{ handle: init_out.handle, global: init_out.global, is_not: init_out.is_not };
    if (unsafe { Bun__JSValue__isUndefined(message) }) {
        unsafe { Bun__Expect__matcherCount(m.handle); }
        return StartMessageResult{
            matcher: m,
            message: ShownGuard{},
            static_msg: default_msg,
            use_static: true,
        };
    }
    if (unsafe { Bun__JSValue__isString(message) }) {
        let owned = ShownGuard{};
        if (!unsafe { Bun__JSValue__toUtf8Owned(m.global, message, &owned.raw) }) {
            return error.JSError;
        }
        unsafe { Bun__Expect__matcherCount(m.handle); }
        return StartMessageResult{
            matcher: m,
            message: move owned,
            static_msg: "",
            use_static: false,
        };
    }
    const arg_name: string = "message";
    const ty_name: string = "string";
    unsafe {
        Bun__Expect__throwInvalidArgumentType(
            m.global,
            name.ptr,
            name.len,
            arg_name.ptr,
            arg_name.len,
            ty_name.ptr,
            ty_name.len,
        );
    }
    return error.JSError;
}

pub struct Expect {
    static fn toBeArray(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeArray", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, unsafe { Bun__JSValue__isArray(v) });
    }

    static fn toBeBoolean(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeBoolean", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, unsafe { Bun__JSValue__isBoolean(v) });
    }

    static fn toBeDate(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeDate", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, unsafe { Bun__JSValue__isDate(v) });
    }

    static fn toBeDefined(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeDefined", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, !unsafe { Bun__JSValue__isUndefined(v) });
    }

    static fn toBeEven(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeEven", NO_PARAMS);
        const v = m.received()?;
        const odd = isOdd(v);
        let matched = false;
        if (b := odd) {
            matched = !b;
        }
        return finishPredicate(m, v, matched);
    }

    static fn toBeFalse(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeFalse", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, v == JSVALUE_FALSE);
    }

    static fn toBeFalsy(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeFalsy", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, !unsafe { Bun__JSValue__toBoolean(v) });
    }

    static fn toBeFinite(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeFinite", NO_PARAMS);
        const v = m.received()?;
        const opt_n = getNumber(v);
        let matched = false;
        if (n := opt_n) {
            matched = std.math.isFinite(n);
        }
        return finishPredicate(m, v, matched);
    }

    static fn toBeFunction(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeFunction", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, unsafe { Bun__JSValue__isCallable(v) });
    }

    static fn toBeInteger(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeInteger", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, unsafe { Bun__JSValue__isInteger(v) });
    }

    static fn toBeNaN(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeNaN", NO_PARAMS);
        const v = m.received()?;
        const opt_n = getNumber(v);
        let matched = false;
        if (n := opt_n) {
            matched = std.math.isNan(n);
        }
        return finishPredicate(m, v, matched);
    }

    static fn toBeNegative(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeNegative", NO_PARAMS);
        const v = m.received()?;
        const opt_n = getNumber(v);
        let matched = false;
        if (n := opt_n) {
            matched = std.math.isFinite(n) && n < 0.0;
        }
        return finishPredicate(m, v, matched);
    }

    static fn toBeNil(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeNil", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, unsafe { Bun__JSValue__isUndefinedOrNull(v) });
    }

    static fn toBeNull(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeNull", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, unsafe { Bun__JSValue__isNull(v) });
    }

    static fn toBeNumber(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeNumber", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, unsafe { Bun__JSValue__isNumber(v) });
    }

    static fn toBeOdd(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeOdd", NO_PARAMS);
        const v = m.received()?;
        const odd = isOdd(v);
        let matched = false;
        if (b := odd) {
            matched = b;
        }
        return finishPredicate(m, v, matched);
    }

    static fn toBePositive(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBePositive", NO_PARAMS);
        const v = m.received()?;
        const opt_n = getNumber(v);
        let matched = false;
        if (n := opt_n) {
            matched = std.math.isFinite(n) && n > 0.0;
        }
        return finishPredicate(m, v, matched);
    }

    static fn toBeString(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeString", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, unsafe { Bun__JSValue__isString(v) });
    }

    static fn toBeSymbol(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeSymbol", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, unsafe { Bun__JSValue__isSymbol(v) });
    }

    static fn toBeTrue(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeTrue", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, v == JSVALUE_TRUE);
    }

    static fn toBeTruthy(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeTruthy", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, unsafe { Bun__JSValue__toBoolean(v) });
    }

    static fn toBeUndefined(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeUndefined", NO_PARAMS);
        const v = m.received()?;
        return finishPredicate(m, v, unsafe { Bun__JSValue__isUndefined(v) });
    }

    static fn toBeObject(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeObject", NO_PARAMS);
        const received = m.received()?;
        if (m.passes(unsafe { Bun__JSValue__isObject(received) })) {
            return m.passThis();
        }
        const shown = showValue(m.global, received);
        let buf: [1024]u8 = undefined;
        if (m.is_not) {
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected value <b>not<r> to be an object\n\nReceived: <red>{s}<r>\n",
                .{ shown.slice() },
            ) catch "Expected value <b>not<r> to be an object\n";
            return m.fail(msg);
        }
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Expected value to be an object\n\nReceived: <red>{s}<r>\n",
            .{ shown.slice() },
        ) catch "Expected value to be an object\n";
        return m.fail(msg);
    }

    static fn toBeEmptyObject(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeEmptyObject", NO_PARAMS);
        const received = m.received()?;
        let is_empty = false;
        if (!unsafe { Bun__JSValue__isObjectEmpty(received, m.global, &is_empty) }) {
            return error.JSError;
        }
        if (m.passes(is_empty)) {
            return m.passThis();
        }
        return m.failReceived(received);
    }

    static fn toBeValidDate(expect_this: ExpectThisHandle, cx: JsScopeHandle): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeValidDate", NO_PARAMS);
        const received = m.received()?;
        const valid = unsafe { Bun__JSValue__isDate(received) }
            && !std.math.isNan(unsafe { Bun__JSValue__getUnixTimestamp(received) });
        if (m.passes(valid)) {
            return m.passThis();
        }
        return m.failReceived(received);
    }

    static fn toBeTypeOf(expect_this: ExpectThisHandle, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeTypeOf", NO_PARAMS);
        const received = m.received()?;
        if (!unsafe { Bun__JSValue__isString(expected) }) {
            const msg: string = "toBeTypeOf() requires a string argument";
            unsafe { Bun__Expect__throwInvalidArguments(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }
        let expected_type = ShownGuard{};
        if (!unsafe { Bun__JSValue__toUtf8Owned(m.global, expected, &expected_type.raw) }) {
            return error.JSError;
        }
        const expected_slice = expected_type.slice();
        let valid_type = false;
        for (ty_name of TYPES) {
            if (std.mem.eql(u8, expected_slice, ty_name)) {
                valid_type = true;
                break;
            }
        }
        if (!valid_type) {
            const msg: string = "toBeTypeOf() requires a valid type string argument ('function', 'object', 'bigint', 'boolean', 'number', 'string', 'symbol', 'undefined')";
            unsafe { Bun__Expect__throwInvalidArguments(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }
        const opt_received_type = typeOf(received);
        let received_type: string = "";
        if (rt := opt_received_type) {
            received_type = rt;
        } else {
            const msg: string = "Internal consistency error: unknown JSValue type";
            unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }
        if (m.passes(std.mem.eql(u8, expected_slice, received_type))) {
            return m.pass();
        }
        const shown_exp = showValue(m.global, expected);
        const shown_rec = showValue(m.global, received);
        let buf: [2048]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Expected type: {s}<green>{s}<r>\nReceived type: <red>\"{s}\"<r>\nReceived value: <red>{s}<r>\n",
            .{ m.notWord(), shown_exp.slice(), received_type, shown_rec.slice() },
        ) catch "Expected type mismatch\n";
        return m.fail(msg);
    }

    static fn toBeInstanceOf(expect_this: ExpectThisHandle, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeInstanceOf", EXPECTED_PARAMS);
        if (!unsafe { Bun__JSValue__isConstructor(expected) }) {
            const shown = showValue(m.global, expected);
            let buf: [1024]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected value must be a function: {s}",
                .{ shown.slice() },
            ) catch "Expected value must be a function";
            unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }
        const received = m.received()?;
        let is_inst = false;
        if (!unsafe { Bun__JSValue__isInstanceOf(received, m.global, expected, &is_inst) }) {
            return error.JSError;
        }
        if (m.passes(is_inst)) {
            return m.pass();
        }
        const shown_exp = showValue(m.global, expected);
        const shown_rec = showValue(m.global, received);
        let buf: [2048]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Expected constructor: {s}<green>{s}<r>\nReceived value: <red>{s}<r>\n",
            .{ m.notWord(), shown_exp.slice(), shown_rec.slice() },
        ) catch "Expected constructor mismatch\n";
        return m.fail(msg);
    }

    static fn toSatisfy(expect_this: ExpectThisHandle, cx: JsScopeHandle, predicate: JSValue): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toSatisfy", EXPECTED_PARAMS);
        if (!unsafe { Bun__JSValue__isCallable(predicate) }) {
            const msg: string = "toSatisfy() argument must be a function";
            unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }
        const received = m.received()?;
        let result: JSValue = 0;
        if (!unsafe { Bun__JSValue__call1(predicate, m.global, JSVALUE_UNDEFINED, received, &result) }) {
            return error.JSError;
        }
        if (m.passes(result == JSVALUE_TRUE)) {
            return m.pass();
        }
        if (m.is_not) {
            const shown = showValue(m.global, predicate);
            let buf: [1024]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected: not <green>{s}<r>\n",
                .{ shown.slice() },
            ) catch "Expected: not predicate\n";
            return m.fail(msg);
        }
        return m.failExpected(predicate, received);
    }

    static fn pass(expect_this: ExpectThisHandle, cx: JsScopeHandle, message: JSValue): JSValue!JsError {
        const started = startWithMessage(expect_this, cx, "pass", message, "passes by .pass() assertion")?;
        if (started.matcher.passes(true)) {
            return started.matcher.pass();
        }
        let buf: [1024]u8 = undefined;
        const msg = std.fmt.bufPrint(buf[0..], "{s}\n", .{ started.text() }) catch started.text();
        return started.matcher.fail(msg);
    }

    static fn fail(expect_this: ExpectThisHandle, cx: JsScopeHandle, message: JSValue): JSValue!JsError {
        const started = startWithMessage(expect_this, cx, "fail", message, "fails by .fail() assertion")?;
        if (started.matcher.passes(false)) {
            return started.matcher.pass();
        }
        unsafe { Bun__Expect__matcherSetSignedNot(started.matcher.handle, true); }
        let buf: [1024]u8 = undefined;
        const msg = std.fmt.bufPrint(buf[0..], "{s}\n", .{ started.text() }) catch started.text();
        return started.matcher.fail(msg);
    }
}
