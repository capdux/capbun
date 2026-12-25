// Source: bun-v1.5.0 src/runtime/test_runner/expect/matcher.rs | Eco: bun-only

//! One call of a matcher: it is counted, reads the received value, then passes or fails.

pub type JSValue = i64;
pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type ExpectHandle = *!?;
pub type TextBufHandle = *!?;

pub const JSVALUE_UNDEFINED: JSValue = 10;

pub err JsError {
    Thrown,
    FmtError,
}

pub enum PromiseKind: u8 {
    None = 0,
    Resolves = 1,
    Rejects = 2,
}

pub enum SettledKind: u8 {
    NotAPromise = 0,
    Fulfilled = 1,
    Rejected = 2,
}

pub struct Settled {
    kind: SettledKind = .NotAPromise,
    value: JSValue = JSVALUE_UNDEFINED,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

pub @c {
    fn Bun__ExpectMatcher__enableAnsiColorsStderr(): bool;
    fn Bun__ExpectMatcher__scopeGlobal(cx: JsScopeHandle): JSGlobalObjectPtr;
    fn Bun__ExpectMatcher__capturedValueGetCached(this_val: JSValue, out_val: *JSValue!): bool;
    fn Bun__ExpectMatcher__incrementExpectCallCounter(expect: ExpectHandle);
    fn Bun__ExpectMatcher__customLabel(expect: ExpectHandle, out: *RawSlice!);
    fn Bun__ExpectMatcher__hasException(global: JSGlobalObjectPtr): bool;
    fn Bun__ExpectMatcher__throwMessage(global: JSGlobalObjectPtr, msg: RawSlice);
    fn Bun__ExpectMatcher__showValue(global: JSGlobalObjectPtr, value: JSValue, out_buf: TextBufHandle): bool;
    fn Bun__ExpectMatcher__formatDiff(
        global: JSGlobalObjectPtr,
        received: JSValue,
        expected: JSValue,
        is_not: bool,
        out_buf: TextBufHandle,
    ): bool;

    fn Bun__ExpectMatcher__bufNew(cap: usize): TextBufHandle;
    fn Bun__ExpectMatcher__bufDrop(buf: TextBufHandle);
    fn Bun__ExpectMatcher__bufPush(buf: TextBufHandle, text: RawSlice);
    fn Bun__ExpectMatcher__bufPushPretty(buf: TextBufHandle, colors: bool, markup: RawSlice);
    fn Bun__ExpectMatcher__bufSlice(buf: TextBufHandle, out: *RawSlice!);
}

fn toRawSlice(s: string): RawSlice {
    return RawSlice{
        ptr: if (s.len == 0) null else s.ptr,
        len: s.len,
    };
}

fn fromRawSlice(r: RawSlice): string {
    if (r.len == 0) return "";
    if (p := r.ptr) {
        return unsafe { p[0..r.len] };
    }
    return "";
}

/// RAII growable text buffer backed by runtime allocator.
pub struct TextBuf {
    handle: TextBufHandle = null,

    static fn create(cap: usize): TextBuf {
        return TextBuf{ handle: unsafe { Bun__ExpectMatcher__bufNew(cap) } };
    }

    fn push(s: string) {
        if (s.len > 0) {
            unsafe { Bun__ExpectMatcher__bufPush(_.handle, toRawSlice(s)); }
        }
    }

    fn pushPretty(colors: bool, markup: string) {
        if (markup.len > 0) {
            unsafe { Bun__ExpectMatcher__bufPushPretty(_.handle, colors, toRawSlice(markup)); }
        }
    }

    fn slice(): string {
        let raw = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__ExpectMatcher__bufSlice(_.handle, &raw); }
        return fromRawSlice(raw);
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__ExpectMatcher__bufDrop(h); }
        }
    }
}

/// What a matcher returns to script. Only a `Matcher` makes one, so no matcher passes without being counted.
pub struct Passed {
    value: JSValue,

    fn into_js(move _): JSValue {
        return _.value;
    }
}

/// The parameters in `expect(received).toBe(expected)`, without and with colors.
pub struct Params {
    plain: string,
    colored: string,

    fn current(): string {
        if (unsafe { Bun__ExpectMatcher__enableAnsiColorsStderr() }) {
            return _.colored;
        }
        return _.plain;
    }

    fn forColors(colors: bool): string {
        return if (colors) _.colored else _.plain;
    }
}

pub const NO_PARAMS: Params = Params{
    plain: "",
    colored: "",
};

pub const EXPECTED: Params = Params{
    plain: "expected",
    colored: "\x1b[32mexpected\x1b[0m",
};

pub struct MatcherFlags {
    not_flag: bool = false,
    promise_kind: PromiseKind = .None,

    fn isNot(): bool {
        return _.not_flag;
    }

    fn promise(): PromiseKind {
        return _.promise_kind;
    }
}

/// `expect(received).resolves.not.toBe(expected)`
pub struct Signature {
    promise: PromiseKind,
    not_flag: bool,
    name: string,
    params: Params,

    fn writeTo(out: *TextBuf) {
        const colors = unsafe { Bun__ExpectMatcher__enableAnsiColorsStderr() };
        out.pushPretty(colors, "<d>expect(<r><red>received<r><d>).<r>");
        switch (_.promise) {
            .None => {},
            .Resolves => out.pushPretty(colors, "resolves<d>.<r>"),
            .Rejects => out.pushPretty(colors, "rejects<d>.<r>"),
        }
        if (_.not_flag) {
            out.pushPretty(colors, "not<d>.<r>");
        }
        out.push(_.name);
        out.pushPretty(colors, "<d>(<r>");
        out.push(_.params.forColors(colors));
        out.pushPretty(colors, "<d>)<r>");
    }
}

pub struct StartedMatcher {
    matcher: Matcher,
    received: JSValue,
}

pub struct MatcherCall {
    this_val: JSValue,
    expect: ExpectHandle,
    flags: MatcherFlags,
    settled: Settled,

    fn begin(cx: JsScopeHandle, name: string, params: Params): Uncounted {
        const global = unsafe { Bun__ExpectMatcher__scopeGlobal(cx) };
        return Uncounted{
            inner: Matcher{
                call: _,
                global: global,
                name: name,
                params: params,
                signed_not: _.flags.isNot(),
            },
        };
    }

    /// Reads the received value, then counts the call.
    fn start(cx: JsScopeHandle, name: string, params: Params): StartedMatcher!JsError {
        const call = _.begin(cx, name, params);
        const recv = call.received()?;
        return StartedMatcher{
            matcher: call.count(),
            received: recv,
        };
    }

    /// The value in `expect(value)`, or what it settled with after `.resolves` / `.rejects`.
    fn received(global: JSGlobalObjectPtr, name: string, params: Params): JSValue!JsError {
        let cached: JSValue = JSVALUE_UNDEFINED;
        const has_cached = unsafe { Bun__ExpectMatcher__capturedValueGetCached(_.this_val, &cached) };
        if (has_cached && _.flags.promise() == .None) {
            return cached;
        }
        return _.received_from_promise(global, if (has_cached) cached else null, name, params);
    }

    fn received_from_promise(
        global: JSGlobalObjectPtr,
        value: JSValue?,
        name: string,
        params: Params,
    ): JSValue!JsError {
        let val: JSValue = JSVALUE_UNDEFINED;
        if (v := value) {
            val = v;
        } else {
            unsafe {
                Bun__ExpectMatcher__throwMessage(
                    global,
                    toRawSlice("Internal error: the expect(value) was garbage collected but it should not have been!"),
                );
            }
            return JsError.Thrown;
        }

        const promise = _.flags.promise();
        let expected_msg: string = "";
        let received_msg: string = "";
        if (_.settled.kind == .NotAPromise) {
            expected_msg = "Expected promise";
            received_msg = "Received: ";
        } else if (_.settled.kind == .Fulfilled && promise == .Rejects) {
            expected_msg = "Expected promise that rejects";
            received_msg = "Received promise that resolved: ";
        } else if (_.settled.kind == .Rejected && promise == .Resolves) {
            expected_msg = "Expected promise that resolves";
            received_msg = "Received promise that rejected: ";
        } else {
            return _.settled.value;
        }

        let buf = TextBuf.create(256);
        const label = _.customLabel();
        if (label.len > 0) {
            buf.push(label);
        } else {
            const sig = Signature{
                promise: promise,
                not_flag: _.flags.isNot(),
                name: name,
                params: params,
            };
            sig.writeTo(*buf);
        }
        buf.push("\n\n");
        const colors = unsafe { Bun__ExpectMatcher__enableAnsiColorsStderr() };
        buf.push(expected_msg);
        buf.pushPretty(colors, "<r>\n");
        buf.push(received_msg);
        buf.pushPretty(colors, "<red>");
        * = unsafe { Bun__ExpectMatcher__showValue(global, val, buf.handle) };
        buf.pushPretty(colors, "<r>\n");

        unsafe { Bun__ExpectMatcher__throwMessage(global, toRawSlice(buf.slice())); }
        return JsError.Thrown;
    }

    fn customLabel(): string {
        let raw = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__ExpectMatcher__customLabel(_.expect, &raw); }
        return fromRawSlice(raw);
    }
}

/// A call that has not been counted yet. It can't pass.
pub struct Uncounted {
    inner: Matcher,

    fn global(): JSGlobalObjectPtr {
        return _.inner.global;
    }

    fn received(): JSValue!JsError {
        return _.inner.received();
    }

    /// Before anything that can `Pass::wait_for`: `matcher_threw` takes the count back.
    fn count(move _): Matcher {
        unsafe { Bun__ExpectMatcher__incrementExpectCallCounter(_.inner.call.expect); }
        return _.inner;
    }
}

/// A call that `expect.assertions()` has counted.
pub struct Matcher {
    call: MatcherCall,
    global: JSGlobalObjectPtr,
    name: string,
    params: Params,
    signed_not: bool,

    fn received(): JSValue!JsError {
        return _.call.received(_.global, _.name, _.params);
    }

    fn promise(): PromiseKind {
        return _.call.flags.promise();
    }

    fn isNot(): bool {
        return _.call.flags.isNot();
    }

    fn not_word(): string {
        return if (_.isNot()) "not " else "";
    }

    fn passes(matched: bool): bool {
        return matched != _.isNot();
    }

    fn pass(): Passed!JsError {
        return _.pass_with(JSVALUE_UNDEFINED);
    }

    /// For the `chainable` matchers of expect.bind.ts.
    fn pass_this(): Passed!JsError {
        return _.pass_with(_.call.this_val);
    }

    fn pass_with(returned: JSValue): Passed!JsError {
        return Passed{ value: returned };
    }

    /// For a failure whose signature has other parameters.
    fn with_params(params: Params): Matcher {
        return Matcher{
            call: _.call,
            global: _.global,
            name: _.name,
            params: params,
            signed_not: _.signed_not,
        };
    }

    /// For a failure whose signature has `.not`, or lacks it, whatever the call has.
    fn with_signed_not(signed_not: bool): Matcher {
        return Matcher{
            call: _.call,
            global: _.global,
            name: _.name,
            params: _.params,
            signed_not: signed_not,
        };
    }

    /// Throws `body` under the label or the signature.
    fn fail(body: string): JsError {
        const sig = Signature{
            promise: .None,
            not_flag: _.signed_not,
            name: _.name,
            params: _.params,
        };
        return _.fail_under(sig, true, body);
    }

    /// An argument error that has the label, but no signature.
    fn fail_unsigned(err_text: string): JsError {
        let body = TextBuf.create(64 + err_text.len);
        body.push("Matcher error: ");
        body.push(err_text);
        body.push("\n");
        const empty_sig = Signature{
            promise: .None,
            not_flag: false,
            name: "",
            params: NO_PARAMS,
        };
        return _.fail_under(empty_sig, false, body.slice());
    }

    fn fail_under(sig: Signature, use_sig: bool, body: string): JsError {
        let msg = TextBuf.create(256);
        const label = _.call.customLabel();
        if (label.len > 0) {
            msg.push(label);
        } else if (use_sig) {
            sig.writeTo(*msg);
        }
        msg.push("\n\n");
        msg.push(body);
        if (unsafe { Bun__ExpectMatcher__hasException(_.global) }) {
            return JsError.Thrown;
        }
        unsafe { Bun__ExpectMatcher__throwMessage(_.global, toRawSlice(msg.slice())); }
        return JsError.Thrown;
    }

    fn fail_received(received_val: JSValue): Passed!JsError {
        const colors = unsafe { Bun__ExpectMatcher__enableAnsiColorsStderr() };
        let body = TextBuf.create(128);
        body.pushPretty(colors, "Received: <red>");
        if (!unsafe { Bun__ExpectMatcher__showValue(_.global, received_val, body.handle) }) {
            if (unsafe { Bun__ExpectMatcher__hasException(_.global) }) {
                return JsError.Thrown;
            }
        }
        body.pushPretty(colors, "<r>\n");
        return _.fail(body.slice());
    }

    fn fail_expected(expected: JSValue, received_val: JSValue): Passed!JsError {
        const colors = unsafe { Bun__ExpectMatcher__enableAnsiColorsStderr() };
        let body = TextBuf.create(256);
        body.push("Expected: ");
        body.push(_.not_word());
        body.pushPretty(colors, "<green>");
        if (!unsafe { Bun__ExpectMatcher__showValue(_.global, expected, body.handle) }) {
            if (unsafe { Bun__ExpectMatcher__hasException(_.global) }) {
                return JsError.Thrown;
            }
        }
        body.pushPretty(colors, "<r>\nReceived: <red>");
        if (!unsafe { Bun__ExpectMatcher__showValue(_.global, received_val, body.handle) }) {
            if (unsafe { Bun__ExpectMatcher__hasException(_.global) }) {
                return JsError.Thrown;
            }
        }
        body.pushPretty(colors, "<r>\n");
        return _.fail(body.slice());
    }

    fn fail_expected_to(verb: string, expected: JSValue, received_val: JSValue): Passed!JsError {
        const colors = unsafe { Bun__ExpectMatcher__enableAnsiColorsStderr() };
        let body = TextBuf.create(256);
        body.push("Expected to ");
        body.push(_.not_word());
        body.push(verb);
        body.pushPretty(colors, ": <green>");
        if (!unsafe { Bun__ExpectMatcher__showValue(_.global, expected, body.handle) }) {
            if (unsafe { Bun__ExpectMatcher__hasException(_.global) }) {
                return JsError.Thrown;
            }
        }
        body.pushPretty(colors, "<r>\nReceived: <red>");
        if (!unsafe { Bun__ExpectMatcher__showValue(_.global, received_val, body.handle) }) {
            if (unsafe { Bun__ExpectMatcher__hasException(_.global) }) {
                return JsError.Thrown;
            }
        }
        body.pushPretty(colors, "<r>\n");
        return _.fail(body.slice());
    }

    fn fail_diff(expected: JSValue, received_val: JSValue): Passed!JsError {
        let body = TextBuf.create(256);
        if (!unsafe { Bun__ExpectMatcher__formatDiff(_.global, received_val, expected, _.isNot(), body.handle) }) {
            return JsError.Thrown;
        }
        body.push("\n");
        return _.fail(body.slice());
    }
}
