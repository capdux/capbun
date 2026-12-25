// Source: bun-v1.5.0 src/runtime/test_runner/expect/equality.rs | Eco: bun-only

//! Equality and object/property matchers for `expect()`:
//! `toBe`, `toEqual`, `toStrictEqual`, `toMatchObject`, `toHaveProperty`.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type ExpectThisHandle = *!?;
pub type MatcherHandle = *!?;
pub type JSValue = i64;

pub const EXPECTED_PARAMS: string = "<green>expected<r>";
pub const NO_PARAMS: string = "";

pub err JsError {
    JSError,
}

@c pub struct ShownBytes {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct MatcherInit {
    handle: MatcherHandle,
    global: JSGlobalObjectPtr,
    is_not: bool,
}

@c pub struct DeepMatchResult {
    ok: bool,
    matched: bool,
    shown: JSValue,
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
    fn Bun__Expect__matcherReceived(matcher: MatcherHandle, out_val: *JSValue!): bool;
    fn Bun__Expect__matcherPasses(matcher: MatcherHandle, matched: bool): bool;
    fn Bun__Expect__matcherPass(matcher: MatcherHandle): JSValue;
    fn Bun__Expect__matcherFail(matcher: MatcherHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__Expect__matcherFailWithParams(
        matcher: MatcherHandle,
        params_ptr: ([*]const u8!)?,
        params_len: usize,
        msg_ptr: ([*]const u8!)?,
        msg_len: usize,
    );
    fn Bun__Expect__matcherFailDiff(matcher: MatcherHandle, expected: JSValue, received: JSValue);
    fn Bun__Expect__matcherFailExpected(matcher: MatcherHandle, expected: JSValue, received: JSValue);
    fn Bun__Expect__show(global: JSGlobalObjectPtr, value: JSValue, out: *ShownBytes!);
    fn Bun__Expect__freeShown(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Expect__throwMessage(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__Expect__throwTypeError(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);

    fn Bun__JSValue__isSameValue(a: JSValue, b: JSValue, global: JSGlobalObjectPtr, out: *bool!): bool;
    fn Bun__JSValue__jestDeepEquals(a: JSValue, b: JSValue, global: JSGlobalObjectPtr, out: *bool!): bool;
    fn Bun__JSValue__jestStrictDeepEquals(a: JSValue, b: JSValue, global: JSGlobalObjectPtr, out: *bool!): bool;
    fn Bun__JSValue__jestDeepMatch(
        received: JSValue,
        expected: JSValue,
        global: JSGlobalObjectPtr,
        is_not: bool,
        out: *DeepMatchResult!,
    );
    fn Bun__JSValue__isString(value: JSValue): bool;
    fn Bun__JSValue__isObject(value: JSValue): bool;
    fn Bun__JSValue__isNull(value: JSValue): bool;
    fn Bun__JSValue__isUndefinedOrNull(value: JSValue): bool;
    fn Bun__JSValue__isEmpty(value: JSValue): bool;
    fn Bun__JSValue__isIterable(value: JSValue, global: JSGlobalObjectPtr, out: *bool!): bool;
    fn Bun__JSValue__getOwnByStringValue(
        received: JSValue,
        global: JSGlobalObjectPtr,
        key: JSValue,
        out_found: *bool!,
        out_val: *JSValue!,
    ): bool;
    fn Bun__JSValue__getIfPropertyExistsFromPath(
        received: JSValue,
        global: JSGlobalObjectPtr,
        path: JSValue,
        out_val: *JSValue!,
    ): bool;
}

/// RAII guard for formatted JS value output from `show()`.
struct ShownGuard {
    raw: ShownBytes = ShownBytes{ ptr: null, len: 0 },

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
        let init_out = MatcherInit{ handle: null, global: null, is_not: false };
        unsafe {
            Bun__Expect__beginCounted(
                expect_this,
                cx,
                name.ptr,
                name.len,
                params_str.ptr,
                params_str.len,
                &init_out,
            );
        }
        return Matcher{
            handle: init_out.handle,
            global: init_out.global,
            is_not: init_out.is_not,
        };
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

    fn pass(): JSValue!JsError {
        return unsafe { Bun__Expect__matcherPass(_.handle) };
    }

    fn fail(message: string): JSValue!JsError {
        unsafe {
            Bun__Expect__matcherFail(
                _.handle,
                if (message.len == 0) null else message.ptr,
                message.len,
            );
        }
        return error.JSError;
    }

    fn failWithParams(params_str: string, message: string): JSValue!JsError {
        unsafe {
            Bun__Expect__matcherFailWithParams(
                _.handle,
                if (params_str.len == 0) null else params_str.ptr,
                params_str.len,
                if (message.len == 0) null else message.ptr,
                message.len,
            );
        }
        return error.JSError;
    }

    fn failDiff(expected: JSValue, actual: JSValue): JSValue!JsError {
        unsafe { Bun__Expect__matcherFailDiff(_.handle, expected, actual); }
        return error.JSError;
    }

    fn failExpected(expected: JSValue, actual: JSValue): JSValue!JsError {
        unsafe { Bun__Expect__matcherFailExpected(_.handle, expected, actual); }
        return error.JSError;
    }
}

fn isSameValue(a: JSValue, b: JSValue, global: JSGlobalObjectPtr): bool!JsError {
    let out = false;
    if (!unsafe { Bun__JSValue__isSameValue(a, b, global, &out) }) return error.JSError;
    return out;
}

fn jestDeepEquals(a: JSValue, b: JSValue, global: JSGlobalObjectPtr): bool!JsError {
    let out = false;
    if (!unsafe { Bun__JSValue__jestDeepEquals(a, b, global, &out) }) return error.JSError;
    return out;
}

fn jestStrictDeepEquals(a: JSValue, b: JSValue, global: JSGlobalObjectPtr): bool!JsError {
    let out = false;
    if (!unsafe { Bun__JSValue__jestStrictDeepEquals(a, b, global, &out) }) return error.JSError;
    return out;
}

pub struct Expect {
    custom_label: string = "",
    vitest: bool = false,

    fn isVitest(): bool {
        return _.vitest;
    }

    /// `Object.is()`
    fn toBe(expect_this: ExpectThisHandle, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBe", EXPECTED_PARAMS);
        const received = m.received()?;
        if (m.passes(isSameValue(expected, received, m.global)?)) {
            return m.pass();
        }
        if (m.is_not) {
            let shown_exp = ShownGuard{};
            unsafe { Bun__Expect__show(m.global, expected, &shown_exp.raw); }
            let buf: [2048]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected: not <green>{s}<r>\n",
                .{ shown_exp.slice() },
            ) catch "Expected: not equal\n";
            return m.fail(msg);
        }
        if (jestDeepEquals(received, expected, m.global)?
            || jestStrictDeepEquals(received, expected, m.global)?)
        {
            let shown_exp = ShownGuard{};
            unsafe { Bun__Expect__show(m.global, expected, &shown_exp.raw); }
            let buf: [2048]u8 = undefined;
            if (_.custom_label.len == 0) {
                const msg = std.fmt.bufPrint(
                    buf[0..],
                    "Expected: <green>{s}<r>\nReceived: serializes to the same string\n",
                    .{ shown_exp.slice() },
                ) catch "Received: serializes to the same string\n";
                return m.fail(msg);
            }
            const msg = std.fmt.bufPrint(
                buf[0..],
                "<d>If this test should pass, replace \"toBe\" with \"toEqual\" or \"toStrictEqual\"<r>\n\nExpected: <green>{s}<r>\nReceived: serializes to the same string\n",
                .{ shown_exp.slice() },
            ) catch "Received: serializes to the same string\n";
            return m.fail(msg);
        }
        if (unsafe { Bun__JSValue__isString(expected) }
            && unsafe { Bun__JSValue__isString(received) })
        {
            return m.failDiff(expected, received);
        }
        return m.failExpected(expected, received);
    }

    fn toEqual(expect_this: ExpectThisHandle, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toEqual", EXPECTED_PARAMS);
        const received = m.received()?;
        if (m.passes(jestDeepEquals(received, expected, m.global)?)) {
            return m.pass();
        }
        return m.failDiff(expected, received);
    }

    fn toStrictEqual(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
    ): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toStrictEqual", EXPECTED_PARAMS);
        const received = m.received()?;
        if (m.passes(jestStrictDeepEquals(received, expected, m.global)?)) {
            return m.pass();
        }
        return m.failDiff(expected, received);
    }

    fn toMatchObject(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
    ): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toMatchObject", EXPECTED_PARAMS);
        const received = m.received()?;
        const rec_is_obj = unsafe { Bun__JSValue__isObject(received) };
        const exp_is_obj = unsafe { Bun__JSValue__isObject(expected) };

        // Jest refuses a value that isn't an object. To Vitest it's one that doesn't match.
        if (m.is_not && !(rec_is_obj && exp_is_obj) && _.isVitest()) {
            return m.pass();
        }
        if (!rec_is_obj) {
            return m.fail("<b>Matcher error<r>: <red>received<r> value must be a non-null object\n");
        }
        if (!exp_is_obj) {
            return m.failWithParams(
                NO_PARAMS,
                "<b>Matcher error<r>: <green>expected<r> value must be a non-null object\n",
            );
        }

        let match_res = DeepMatchResult{ ok: false, matched: false, shown: 0 };
        unsafe { Bun__JSValue__jestDeepMatch(received, expected, m.global, m.is_not, &match_res); }
        if (!match_res.ok) return error.JSError;
        if (m.passes(match_res.matched)) {
            return m.pass();
        }
        return m.failDiff(expected, match_res.shown);
    }

    fn toHaveProperty(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        path: JSValue,
        value: []const JSValue,
    ): JSValue!JsError {
        const m = Matcher.beginCounted(
            expect_this,
            cx,
            "toHaveProperty",
            "<green>path<r><d>, <r><green>value<r>",
        );
        const global = m.global;
        const expected: JSValue? = if (value.len > 0) value[0] else null;
        const received = m.received()?;

        // bun:test has always let `.not.toHaveProperty()` pass on these two.
        if (unsafe { Bun__JSValue__isUndefinedOrNull(received) } && _.isVitest()) {
            const kind: string = if (unsafe { Bun__JSValue__isNull(received) }) "null" else "undefined";
            let buf: [256]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                ".toHaveProperty() expects to receive a valid object, but got {s}",
                .{ kind },
            ) catch ".toHaveProperty() expects to receive a valid object";
            unsafe { Bun__Expect__throwTypeError(global, msg.ptr, msg.len); }
            return error.JSError;
        }

        const path_is_string = unsafe { Bun__JSValue__isString(path) };
        let path_is_iterable = false;
        if (!path_is_string) {
            if (!unsafe { Bun__JSValue__isIterable(path, global, &path_is_iterable) }) {
                return error.JSError;
            }
        }
        if (!path_is_string && !path_is_iterable) {
            const msg = "Expected path must be a string or an array";
            unsafe { Bun__Expect__throwMessage(global, msg.ptr, msg.len); }
            return error.JSError;
        }

        let found: JSValue? = null;
        if (!unsafe { Bun__JSValue__isUndefinedOrNull(received) }) {
            // In Vitest an own key spelled like the whole path, e.g. "a.b", wins over walking the path.
            if (path_is_string && _.isVitest()) {
                let own_exists = false;
                let own_val: JSValue = 0;
                if (!unsafe {
                    Bun__JSValue__getOwnByStringValue(received, global, path, &own_exists, &own_val)
                }) {
                    return error.JSError;
                }
                if (own_exists) {
                    found = own_val;
                }
            }
            if (found == null) {
                let path_val: JSValue = 0;
                if (!unsafe {
                    Bun__JSValue__getIfPropertyExistsFromPath(received, global, path, &path_val)
                }) {
                    return error.JSError;
                }
                if (!unsafe { Bun__JSValue__isEmpty(path_val) }) {
                    found = path_val;
                }
            }
        }

        let matched = false;
        if (f := found) {
            if (exp := expected) {
                matched = jestDeepEquals(f, exp, global)?;
            } else {
                matched = true;
            }
        }
        if (m.passes(matched)) {
            return m.pass();
        }

        const path_only_params = "<green>path<r>";
        let shown_path = ShownGuard{};
        unsafe { Bun__Expect__show(global, path, &shown_path.raw); }
        let buf: [2048]u8 = undefined;

        if (f := found) {
            if (exp := expected) {
                if (m.is_not) {
                    let shown_exp = ShownGuard{};
                    unsafe { Bun__Expect__show(global, exp, &shown_exp.raw); }
                    const msg = std.fmt.bufPrint(
                        buf[0..],
                        "Expected path: <green>{s}<r>\n\nExpected value: not <green>{s}<r>\n",
                        .{ shown_path.slice(), shown_exp.slice() },
                    ) catch "Expected property not to match\n";
                    return m.fail(msg);
                }
                return m.failDiff(exp, f);
            }
            let shown_found = ShownGuard{};
            unsafe { Bun__Expect__show(global, f, &shown_found.raw); }
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected path: not <green>{s}<r>\n\nReceived value: <red>{s}<r>\n",
                .{ shown_path.slice(), shown_found.slice() },
            ) catch "Expected path not to exist\n";
            return m.failWithParams(path_only_params, msg);
        }

        if (exp := expected) {
            let shown_exp = ShownGuard{};
            unsafe { Bun__Expect__show(global, exp, &shown_exp.raw); }
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected path: <green>{s}<r>\n\nExpected value: <green>{s}<r>\n\nUnable to find property\n",
                .{ shown_path.slice(), shown_exp.slice() },
            ) catch "Unable to find property\n";
            return m.fail(msg);
        }

        const msg = std.fmt.bufPrint(
            buf[0..],
            "Expected path: <green>{s}<r>\n\nUnable to find property\n",
            .{ shown_path.slice() },
        ) catch "Unable to find property\n";
        return m.failWithParams(path_only_params, msg);
    }
}
