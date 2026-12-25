// Source: bun-v1.5.0 src/runtime/test_runner/expect/to_throw.rs | Eco: bun-only

//! `toThrow` matcher implementation for `expect()`.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type ExpectHandle = *!?;
pub type ExpectThisHandle = *!?;
pub type MatcherHandle = *!?;
pub type JSValue = i64;

pub const JSVALUE_UNDEFINED: JSValue = 0x0a;
pub const NO_PARAMS: string = "";
pub const EXPECTED_PARAMS: string = "<green>expected<r>";

pub err JsError {
    JSError,
}

pub enum PromiseMode: u8 {
    None = 0,
    Resolves = 1,
    Rejects = 2,
}

pub enum ReceivedKind: u8 {
    Value = 0,
    Thrown = 1,
}

@c pub struct Received {
    kind: u8,
    value: JSValue,
}

@c pub struct MatcherInit {
    handle: MatcherHandle,
    global: JSGlobalObjectPtr,
    is_not: bool,
    promise_mode: u8,
}

@c pub struct OptValueOut {
    has_value: bool,
    value: JSValue,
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
    fn Bun__Expect__matcherSetParams(matcher: MatcherHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__Expect__matcherReceived(matcher: MatcherHandle, out_val: *JSValue!): bool;
    fn Bun__Expect__matcherPasses(matcher: MatcherHandle, matched: bool): bool;
    fn Bun__Expect__matcherPass(matcher: MatcherHandle): JSValue;
    fn Bun__Expect__matcherFail(matcher: MatcherHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__Expect__show(global: JSGlobalObjectPtr, value: JSValue, out: *OwnedBytes!);
    fn Bun__Expect__freeShown(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Expect__throwMessage(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);

    fn Bun__Expect__isVitest(expect_obj: ExpectHandle): bool;
    fn Bun__Expect__callToThrow(matcher: MatcherHandle, received: JSValue, out: *Received!): bool;
    fn Bun__Expect__isAsymmetricMatcher(val: JSValue): bool;
    fn Bun__ExpectAny__constructorValueGetCached(val: JSValue, out: *OptValueOut!);

    fn Bun__JSValue__isObject(val: JSValue): bool;
    fn Bun__JSValue__isString(val: JSValue): bool;
    fn Bun__JSValue__isUndefined(val: JSValue): bool;
    fn Bun__JSValue__isRegExp(val: JSValue): bool;
    fn Bun__JSValue__isFunction(val: JSValue): bool;
    fn Bun__JSValue__isAnyError(val: JSValue): bool;
    fn Bun__JSValue__isDirectExpectAny(val: JSValue): bool;
    fn Bun__JSValue__toBoolean(val: JSValue): bool;
    fn Bun__JSValue__toError(val: JSValue, out: *OptValueOut!);
    fn Bun__JSValue__stringLength(val: JSValue, global: JSGlobalObjectPtr, out_len: *usize!): bool;
    fn Bun__JSValue__toJsStringValue(val: JSValue, global: JSGlobalObjectPtr, out: *JSValue!): bool;
    fn Bun__JSValue__toUtf8Owned(global: JSGlobalObjectPtr, val: JSValue, out: *OwnedBytes!): bool;
    fn Bun__JSValue__fastGetMessage(val: JSValue, global: JSGlobalObjectPtr, out: *OptValueOut!): bool;
    fn Bun__JSValue__getProp(
        val: JSValue,
        global: JSGlobalObjectPtr,
        prop_ptr: ([*]const u8!)?,
        prop_len: usize,
        out: *OptValueOut!,
    ): bool;
    fn Bun__JSValue__getTruthy(
        val: JSValue,
        global: JSGlobalObjectPtr,
        prop_ptr: ([*]const u8!)?,
        prop_len: usize,
        out: *OptValueOut!,
    ): bool;
    fn Bun__JSValue__call1(
        callee: JSValue,
        global: JSGlobalObjectPtr,
        this_val: JSValue,
        arg0: JSValue,
        out: *JSValue!,
    ): bool;
    fn Bun__JSValue__isSameValue(a: JSValue, b: JSValue, global: JSGlobalObjectPtr, out: *bool!): bool;
    fn Bun__JSValue__jestStrictDeepEquals(a: JSValue, b: JSValue, global: JSGlobalObjectPtr, out: *bool!): bool;
    fn Bun__JSValue__isInstanceOf(val: JSValue, global: JSGlobalObjectPtr, ctor: JSValue, out: *bool!): bool;
    fn Bun__JSValue__getClassName(val: JSValue, global: JSGlobalObjectPtr, out: *OwnedBytes!): bool;
}

/// RAII guard for formatted JS values, UTF-8 strings, and class names returned via FFI.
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
    promise_mode: u8,

    fn setParams(params_str: string) {
        unsafe {
            Bun__Expect__matcherSetParams(
                _.handle,
                if (params_str.len == 0) null else params_str.ptr,
                params_str.len,
            );
        }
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

    fn fail(msg: string): JsError {
        unsafe { Bun__Expect__matcherFail(_.handle, if (msg.len == 0) null else msg.ptr, msg.len); }
        return error.JSError;
    }

    fn notWord(): string {
        return if (_.is_not) "not " else "";
    }
}

fn showValue(global: JSGlobalObjectPtr, val: JSValue): ShownGuard {
    let g = ShownGuard{};
    unsafe { Bun__Expect__show(global, val, &g.raw); }
    return g;
}

fn toUtf8Owned(global: JSGlobalObjectPtr, val: JSValue): ShownGuard!JsError {
    let g = ShownGuard{};
    if (!unsafe { Bun__JSValue__toUtf8Owned(global, val, &g.raw) }) {
        return error.JSError;
    }
    return g;
}

fn getClassName(global: JSGlobalObjectPtr, val: JSValue): ShownGuard!JsError {
    let g = ShownGuard{};
    if (!unsafe { Bun__JSValue__getClassName(val, global, &g.raw) }) {
        return error.JSError;
    }
    return g;
}

/// What a message is compared with.
enum Text: u8 {
    Substring = 0,
    Pattern = 1,
    Message = 2,

    fn noun(): string {
        return switch (_) {
            .Substring => "substring",
            .Pattern => "pattern",
            .Message => "message",
        };
    }

    /// `null` for a RegExp without `test`.
    fn matches(global: JSGlobalObjectPtr, expected: JSValue, message: JSValue): (bool?)!JsError {
        if (_ == .Substring) {
            const sub = toUtf8Owned(global, expected)?;
            const msg = toUtf8Owned(global, message)?;
            return std.mem.indexOf(u8, msg.slice(), sub.slice()) != null;
        }
        if (_ == .Pattern) {
            let prop = OptValueOut{ has_value: false, value: 0 };
            const test_key: string = "test";
            if (!unsafe { Bun__JSValue__getProp(expected, global, test_key.ptr, test_key.len, &prop) }) {
                return error.JSError;
            }
            if (!prop.has_value) return null;
            let res: JSValue = 0;
            if (!unsafe { Bun__JSValue__call1(prop.value, global, expected, message, &res) }) {
                return error.JSError;
            }
            return unsafe { Bun__JSValue__toBoolean(res) };
        }
        let same = false;
        if (!unsafe { Bun__JSValue__isSameValue(message, expected, global, &same) }) {
            return error.JSError;
        }
        return same;
    }
}

/// What `toThrow(expected)` compares the thrown value with.
enum ExpectedKind: u8 {
    Text = 0,
    Class = 1,
}

struct Expected {
    kind: ExpectedKind,
    text: Text,
    value: JSValue,

    /// Reads `value.message`, so it waits until the function has run.
    static fn of(global: JSGlobalObjectPtr, value: JSValue): Expected!JsError {
        if (unsafe { Bun__JSValue__isString(value) }) {
            return Expected{ kind: .Text, text: .Substring, value: value };
        }
        if (unsafe { Bun__JSValue__isRegExp(value) }) {
            return Expected{ kind: .Text, text: .Pattern, value: value };
        }
        let msg_out = OptValueOut{ has_value: false, value: 0 };
        if (!unsafe { Bun__JSValue__fastGetMessage(value, global, &msg_out) }) {
            return error.JSError;
        }
        if (msg_out.has_value) {
            return Expected{ kind: .Text, text: .Message, value: msg_out.value };
        }
        return Expected{ kind: .Class, text: .Substring, value: value };
    }
}

/// `null` if anything thrown will do.
fn expectedArgument(m: Matcher, value: JSValue): (JSValue?)!JsError {
    if (unsafe { Bun__JSValue__isObject(value) }) {
        if (unsafe { Bun__JSValue__isDirectExpectAny(value) }) {
            let cached = OptValueOut{ has_value: false, value: 0 };
            unsafe { Bun__ExpectAny__constructorValueGetCached(value, &cached); }
            if (cached.has_value) return cached.value;
        }
        return value;
    }
    if (unsafe { Bun__JSValue__isString(value) }) {
        let len: usize = 0;
        if (!unsafe { Bun__JSValue__stringLength(value, m.global, &len) }) {
            return error.JSError;
        }
        if (len != 0) return value;
        return null;
    }
    if (unsafe { Bun__JSValue__isUndefined(value) }) {
        return null;
    }
    const shown = showValue(m.global, value);
    let buf: [1024]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "Expected value must be string or Error: {s}",
        .{ shown.slice() },
    ) catch "Expected value must be string or Error";
    unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
    return error.JSError;
}

/// A thrown primitive is its own message.
fn messageOf(global: JSGlobalObjectPtr, thrown: JSValue): (JSValue?)!JsError {
    if (unsafe { Bun__JSValue__isObject(thrown) }) {
        let out = OptValueOut{ has_value: false, value: 0 };
        if (!unsafe { Bun__JSValue__fastGetMessage(thrown, global, &out) }) {
            return error.JSError;
        }
        if (!out.has_value) return null;
        return out.value;
    }
    let str_val: JSValue = 0;
    if (!unsafe { Bun__JSValue__toJsStringValue(thrown, global, &str_val) }) {
        return error.JSError;
    }
    return str_val;
}

fn readMessage(
    global: JSGlobalObjectPtr,
    thrown: JSValue,
    has_cached: bool,
    cached: JSValue?,
): (JSValue?)!JsError {
    if (has_cached) return cached;
    return messageOf(global, thrown);
}

fn compareThrown(m: Matcher, expected_val: JSValue, thrown_raw: JSValue): JSValue!JsError {
    const global = m.global;
    let err_out = OptValueOut{ has_value: false, value: 0 };
    unsafe { Bun__JSValue__toError(thrown_raw, &err_out); }
    const thrown = if (err_out.has_value) err_out.value else thrown_raw;

    // Without `.not`, the message is read before anything else, whatever it is compared with.
    let has_read_first = false;
    let read_first: JSValue? = null;
    if (!m.is_not) {
        read_first = messageOf(global, thrown)?;
        has_read_first = true;
    }

    // With `.not`, a matcher is not asked.
    if (!m.is_not && unsafe { Bun__JSValue__isObject(expected_val) && Bun__Expect__isAsymmetricMatcher(expected_val) }) {
        let eq = false;
        if (!unsafe { Bun__JSValue__jestStrictDeepEquals(thrown, expected_val, global, &eq) }) {
            return error.JSError;
        }
        if (eq) return m.pass();
        const shown_exp = showValue(global, expected_val);
        const shown_thrown = showValue(global, thrown);
        let buf: [2048]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Expected value: <green>{s}<r>\nReceived value: <red>{s}<r>\n",
            .{ shown_exp.slice(), shown_thrown.slice() },
        ) catch "Expected value mismatch\n";
        return m.fail(msg);
    }

    const exp = Expected.of(global, expected_val)?;
    if (exp.kind == .Text) {
        const text = exp.text;
        const expected = exp.value;
        // With `.not`, a missing message is compared as `undefined`.
        const opt_msg = readMessage(global, thrown, has_read_first, read_first)?;
        let message: JSValue = JSVALUE_UNDEFINED;
        if (msg_v := opt_msg) {
            message = msg_v;
        } else if (!m.is_not) {
            const end: string = if (text == .Message) "\n" else "";
            const shown_exp = showValue(global, expected);
            const shown_thrown = showValue(global, thrown);
            let buf: [2048]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected {s}: <green>{s}<r>\nReceived value: <red>{s}<r>{s}",
                .{ text.noun(), shown_exp.slice(), shown_thrown.slice(), end },
            ) catch "Expected message mismatch\n";
            return m.fail(msg);
        }
        const opt_matched = text.matches(global, expected, message)?;
        if (matched := opt_matched) {
            if (m.passes(matched)) return m.pass();
        }
        if (m.is_not && text == .Message) {
            const shown_exp = showValue(global, expected);
            let buf: [1024]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected message: not <green>{s}<r>\n",
                .{ shown_exp.slice() },
            ) catch "Expected message: not\n";
            return m.fail(msg);
        }
        const shown_exp = showValue(global, expected);
        const shown_msg = showValue(global, message);
        let buf: [2048]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Expected {s}: {s}<green>{s}<r>\nReceived message: <red>{s}<r>\n",
            .{ text.noun(), m.notWord(), shown_exp.slice(), shown_msg.slice() },
        ) catch "Expected message mismatch\n";
        return m.fail(msg);
    }

    const class_val = exp.value;
    let is_inst = false;
    if (!unsafe { Bun__JSValue__isInstanceOf(thrown, global, class_val, &is_inst) }) {
        return error.JSError;
    }
    if (m.passes(is_inst)) return m.pass();

    const name = getClassName(global, class_val)?;
    if (m.is_not) {
        // `Symbol.hasInstance` can accept a thrown value that isn't an object.
        let opt_msg: JSValue? = null;
        if (unsafe { Bun__JSValue__isObject(thrown) }) {
            opt_msg = readMessage(global, thrown, has_read_first, read_first)?;
        }
        const noun: string = if (opt_msg != null) "message" else "value";
        const rec_val = opt_msg ?? thrown;
        const shown_rec = showValue(global, rec_val);
        let buf: [2048]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Expected constructor: not <green>{s}<r>\n\nReceived {s}: <red>{s}<r>\n",
            .{ name.slice(), noun, shown_rec.slice() },
        ) catch "Expected constructor: not\n";
        return m.fail(msg);
    }

    const thrown_name = getClassName(global, thrown)?;
    const opt_msg = readMessage(global, thrown, has_read_first, read_first)?;
    const noun: string = if (opt_msg != null) "message" else "value";
    const rec_val = opt_msg ?? thrown;
    const shown_rec = showValue(global, rec_val);
    let buf: [2048]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "Expected constructor: <green>{s}<r>\nReceived constructor: <red>{s}<r>\n\nReceived {s}: <red>{s}<r>\n",
        .{ name.slice(), thrown_name.slice(), noun, shown_rec.slice() },
    ) catch "Expected constructor mismatch\n";
    return m.fail(msg);
}

fn failThrew(m: Matcher, thrown: JSValue): JSValue!JsError {
    let err_out = OptValueOut{ has_value: false, value: 0 };
    unsafe { Bun__JSValue__toError(thrown, &err_out); }
    if (!err_out.has_value) {
        const shown = showValue(m.global, thrown);
        let buf: [1024]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Thrown value: <red>{s}<r>\n",
            .{ shown.slice() },
        ) catch "Thrown value\n";
        return m.fail(msg);
    }
    const err_obj = err_out.value;
    let name_out = OptValueOut{ has_value: false, value: 0 };
    const name_key: string = "name";
    if (!unsafe { Bun__JSValue__getTruthy(err_obj, m.global, name_key.ptr, name_key.len, &name_out) }) {
        return error.JSError;
    }
    const name_val = if (name_out.has_value) name_out.value else JSVALUE_UNDEFINED;

    let msg_out = OptValueOut{ has_value: false, value: 0 };
    const msg_key: string = "message";
    if (!unsafe { Bun__JSValue__getTruthy(err_obj, m.global, msg_key.ptr, msg_key.len, &msg_out) }) {
        return error.JSError;
    }
    const msg_val = if (msg_out.has_value) msg_out.value else JSVALUE_UNDEFINED;

    const shown_name = showValue(m.global, name_val);
    const shown_msg = showValue(m.global, msg_val);
    let buf: [2048]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "Error name: <red>{s}<r>\nError message: <red>{s}<r>\n",
        .{ shown_name.slice(), shown_msg.slice() },
    ) catch "Error thrown\n";
    return m.fail(msg);
}

fn failDidNotThrow(m: Matcher, opt_expected: JSValue?, returned: JSValue): JSValue!JsError {
    const shown_ret = showValue(m.global, returned);
    let buf: [2048]u8 = undefined;
    let expected_val: JSValue = 0;
    if (ev := opt_expected) {
        expected_val = ev;
    } else {
        m.setParams(NO_PARAMS);
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Received function did not throw\nReceived value: <red>{s}<r>\n",
            .{ shown_ret.slice() },
        ) catch "Received function did not throw\n";
        return m.fail(msg);
    }

    const exp = Expected.of(m.global, expected_val)?;
    if (exp.kind == .Text) {
        const shown_exp = showValue(m.global, exp.value);
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Expected {s}: <green>{s}<r>\n\nReceived function did not throw\nReceived value: <red>{s}<r>\n",
            .{ exp.text.noun(), shown_exp.slice(), shown_ret.slice() },
        ) catch "Received function did not throw\n";
        return m.fail(msg);
    }
    const class_name = getClassName(m.global, exp.value)?;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "Expected constructor: <green>{s}<r>\n\nReceived function did not throw\nReceived value: <red>{s}<r>\n",
        .{ class_name.slice(), shown_ret.slice() },
    ) catch "Received function did not throw\n";
    return m.fail(msg);
}

pub struct Expect {
    handle: ExpectHandle,

    fn toThrow(expect_this: ExpectThisHandle, cx: JsScopeHandle, expected_val: JSValue): JSValue!JsError {
        let init_out = MatcherInit{ handle: null, global: null, is_not: false, promise_mode: 0 };
        const name: string = "toThrow";
        unsafe {
            Bun__Expect__beginCounted(
                expect_this,
                cx,
                name.ptr,
                name.len,
                EXPECTED_PARAMS.ptr,
                EXPECTED_PARAMS.len,
                &init_out,
            );
        }
        const m = Matcher{
            handle: init_out.handle,
            global: init_out.global,
            is_not: init_out.is_not,
            promise_mode: init_out.promise_mode,
        };
        const expected = expectedArgument(m, expected_val)?;
        const received = m.received()?;

        // Nothing was thrown if the promise resolved to a value that can't be called. Jest, unlike Vitest, counts an error as thrown.
        const resolved_without_throwing = m.promise_mode == @intFromEnum(PromiseMode.Resolves)
            && !unsafe { Bun__JSValue__isFunction(received) }
            && (!unsafe { Bun__JSValue__isAnyError(received) } || unsafe { Bun__Expect__isVitest(_.handle) });

        let outcome = Received{ kind: @intFromEnum(ReceivedKind.Value), value: received };
        if (!resolved_without_throwing) {
            if (!unsafe { Bun__Expect__callToThrow(m.handle, received, &outcome) }) {
                return error.JSError;
            }
        }

        if (outcome.kind == @intFromEnum(ReceivedKind.Value)) {
            if (m.is_not) return m.pass();
            return failDidNotThrow(m, expected, outcome.value);
        }
        if (exp_val := expected) {
            return compareThrown(m, exp_val, outcome.value);
        }
        if (m.is_not) {
            m.setParams(NO_PARAMS);
            return failThrew(m, outcome.value);
        }
        return m.pass();
    }
}
