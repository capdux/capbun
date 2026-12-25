// Source: bun-v1.5.0 src/runtime/test_runner/expect/text.rs | Eco: bun-only

//! String and RegExp matchers for `expect()`:
//! `toStartWith`, `toEndWith`, `toInclude`, `toIncludeRepeated`, `toMatch`, `toEqualIgnoringWhitespace`.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type ExpectThisHandle = *!?;
pub type MatcherHandle = *!?;
pub type JSValue = i64;

pub const EXPECTED_PARAMS: string = "<green>expected<r>";

pub err JsError {
    JSError,
}

@c pub struct ShownBytes {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct Utf8Bytes {
    ptr: ([*]const u8!)?,
    len: usize,
    owned: bool,
}

@c pub struct MatcherInit {
    handle: MatcherHandle,
    global: JSGlobalObjectPtr,
    is_not: bool,
}

pub @c {
    fn Bun__JsScope__global(cx: JsScopeHandle): JSGlobalObjectPtr;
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
    fn Bun__Expect__matcherFailExpected(matcher: MatcherHandle, expected: JSValue, received: JSValue);
    fn Bun__Expect__matcherFailExpectedTo(
        matcher: MatcherHandle,
        verb_ptr: ([*]const u8!)?,
        verb_len: usize,
        expected: JSValue,
        received: JSValue,
    );
    fn Bun__Expect__show(global: JSGlobalObjectPtr, value: JSValue, out: *ShownBytes!);
    fn Bun__Expect__freeShown(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Expect__throwMessage(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);

    fn Bun__JSValue__isString(value: JSValue): bool;
    fn Bun__JSValue__isAnyInt(value: JSValue): bool;
    fn Bun__JSValue__toU32(value: JSValue): u32;
    fn Bun__JSValue__isRegExp(value: JSValue): bool;
    fn Bun__JSValue__toUtf8(value: JSValue, global: JSGlobalObjectPtr, out: *Utf8Bytes!): bool;
    fn Bun__JSValue__freeUtf8(ptr: ([*]const u8!)?, len: usize);
    fn Bun__JSValue__stringIncludes(
        received: JSValue,
        global: JSGlobalObjectPtr,
        expected: JSValue,
        out: *bool!,
    ): bool;
    fn Bun__JSValue__regExpToMatch(
        regexp: JSValue,
        global: JSGlobalObjectPtr,
        received: JSValue,
        out: *bool!,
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

/// RAII guard for UTF-8 bytes materialized from a `JSValue`.
struct Utf8Guard {
    raw: Utf8Bytes = Utf8Bytes{ ptr: null, len: 0, owned: false },

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    ~init() {
        if (_.raw.owned) {
            if (p := _.raw.ptr) {
                const n = _.raw.len;
                _.raw.ptr = null;
                _.raw.len = 0;
                _.raw.owned = false;
                unsafe { Bun__JSValue__freeUtf8(p, n); }
            }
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

    fn notWord(): string {
        return if (_.is_not) "not " else "";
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

    fn failExpected(expected: JSValue, actual: JSValue): JSValue!JsError {
        unsafe { Bun__Expect__matcherFailExpected(_.handle, expected, actual); }
        return error.JSError;
    }

    fn failExpectedTo(verb: string, expected: JSValue, actual: JSValue): JSValue!JsError {
        unsafe {
            Bun__Expect__matcherFailExpectedTo(
                _.handle,
                verb.ptr,
                verb.len,
                expected,
                actual,
            );
        }
        return error.JSError;
    }
}

/// Unlike `u8::is_ascii_whitespace`, a vertical tab (`0x0B`) is whitespace.
fn isAsciiWhitespaceWithVtab(b: u8): bool {
    return b == ' ' || (b >= '\t' && b <= '\r');
}

/// Zero-allocation comparison ignoring ASCII whitespace (including vertical tab).
pub fn equalIgnoringWhitespace(a: []const u8, b: []const u8): bool {
    let i: usize = 0;
    let j: usize = 0;
    while (true) {
        while (i < a.len && isAsciiWhitespaceWithVtab(a[i])) {
            i += 1;
        }
        while (j < b.len && isAsciiWhitespaceWithVtab(b[j])) {
            j += 1;
        }
        if (i == a.len || j == b.len) {
            return i == a.len && j == b.len;
        }
        if (a[i] != b[j]) {
            return false;
        }
        i += 1;
        j += 1;
    }
}

fn strHasPrefix(haystack: []const u8, needle: []const u8): bool {
    return std.mem.startsWith(u8, haystack, needle);
}

fn strHasSuffix(haystack: []const u8, needle: []const u8): bool {
    return std.mem.endsWith(u8, haystack, needle);
}

fn strContains(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn strCount(haystack: []const u8, needle: []const u8): usize {
    if (needle.len == 0 || needle.len > haystack.len) return 0;
    let count: usize = 0;
    let pos: usize = 0;
    while (pos + needle.len <= haystack.len) {
        if (idx := std.mem.indexOf(u8, haystack[pos..], needle)) {
            count += 1;
            pos += idx + needle.len;
        } else {
            break;
        }
    }
    return count;
}

pub struct Expect {
    custom_label: string = "",
    vitest: bool = false,

    fn toStartWith(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
    ): JSValue!JsError {
        return Expect.toHaveSubstring(expect_this, cx, expected, "toStartWith", "start with", strHasPrefix);
    }

    fn toEndWith(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
    ): JSValue!JsError {
        return Expect.toHaveSubstring(expect_this, cx, expected, "toEndWith", "end with", strHasSuffix);
    }

    fn toInclude(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
    ): JSValue!JsError {
        return Expect.toHaveSubstring(expect_this, cx, expected, "toInclude", "include", strContains);
    }

    static fn toHaveSubstring(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
        name: string,
        verb: string,
        has: *const fn ([]const u8, []const u8) bool,
    ): JSValue!JsError {
        if (!unsafe { Bun__JSValue__isString(expected) }) {
            let buf: [256]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "{s}() requires the first argument to be a string",
                .{ name },
            ) catch "requires the first argument to be a string";
            const global = unsafe { Bun__JsScope__global(cx) };
            unsafe { Bun__Expect__throwMessage(global, msg.ptr, msg.len); }
            return error.JSError;
        }
        const m = Matcher.beginCounted(expect_this, cx, name, EXPECTED_PARAMS);
        const received = m.received()?;
        let matched = false;
        if (unsafe { Bun__JSValue__isString(received) }) {
            let text = Utf8Guard{};
            let substring = Utf8Guard{};
            if (!unsafe { Bun__JSValue__toUtf8(received, m.global, &text.raw) }) return error.JSError;
            if (!unsafe { Bun__JSValue__toUtf8(expected, m.global, &substring.raw) }) return error.JSError;
            const sub_s = substring.slice();
            matched = sub_s.len == 0 || has(text.slice(), sub_s);
        }
        if (m.passes(matched)) {
            return m.pass();
        }
        return m.failExpectedTo(verb, expected, received);
    }

    fn toIncludeRepeated(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        substring: JSValue,
        count: JSValue,
    ): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toIncludeRepeated", EXPECTED_PARAMS);
        if (!unsafe { Bun__JSValue__isString(substring) }) {
            const msg = "toIncludeRepeated() requires the first argument to be a string";
            unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }
        if (!unsafe { Bun__JSValue__isAnyInt(count) }) {
            const msg = "toIncludeRepeated() requires the second argument to be a number";
            unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }
        const received = m.received()?;
        if (!unsafe { Bun__JSValue__isString(received) }) {
            const msg = "toIncludeRepeated() requires the expect(value) to be a string";
            unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }
        let text = Utf8Guard{};
        let needle = Utf8Guard{};
        if (!unsafe { Bun__JSValue__toUtf8(received, m.global, &text.raw) }) return error.JSError;
        if (!unsafe { Bun__JSValue__toUtf8(substring, m.global, &needle.raw) }) return error.JSError;
        const needle_s = needle.slice();
        if (needle_s.len == 0) {
            const msg = "toIncludeRepeated() requires the first argument to be a non-empty string";
            unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }

        const times = unsafe { Bun__JSValue__toU32(count) };
        if (m.passes(strCount(text.slice(), needle_s) == @as(usize, times))) {
            return m.pass();
        }

        const verb: string = if (!m.is_not && times == 0)
            "to not include"
        else if (m.is_not && times >= 1)
            "not to include"
        else
            "to include";

        let shown_sub = ShownGuard{};
        let shown_rec = ShownGuard{};
        unsafe {
            Bun__Expect__show(m.global, substring, &shown_sub.raw);
            Bun__Expect__show(m.global, received, &shown_rec.raw);
        }
        let buf: [2048]u8 = undefined;
        if (times > 1) {
            let shown_cnt = ShownGuard{};
            unsafe { Bun__Expect__show(m.global, count, &shown_cnt.raw); }
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected {s}: <green>{s}<r> <green>{s}<r> times \nReceived: <red>{s}<r>\n",
                .{ verb, shown_sub.slice(), shown_cnt.slice(), shown_rec.slice() },
            ) catch "Expected repeated substring\n";
            return m.fail(msg);
        }
        const space: string = if (m.is_not) " " else "";
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Expected {s}: <green>{s}<r>{s}\nReceived: <red>{s}<r>\n",
            .{ verb, shown_sub.slice(), space, shown_rec.slice() },
        ) catch "Expected repeated substring\n";
        return m.fail(msg);
    }

    fn toMatch(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
    ): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toMatch", EXPECTED_PARAMS);
        const received = m.received()?;
        const exp_is_str = unsafe { Bun__JSValue__isString(expected) };
        if (!exp_is_str && !unsafe { Bun__JSValue__isRegExp(expected) }) {
            let shown_exp = ShownGuard{};
            unsafe { Bun__Expect__show(m.global, expected, &shown_exp.raw); }
            let buf: [1024]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected value must be a string or regular expression: {s}",
                .{ shown_exp.slice() },
            ) catch "Expected value must be a string or regular expression";
            unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }
        if (!unsafe { Bun__JSValue__isString(received) }) {
            let shown_rec = ShownGuard{};
            unsafe { Bun__Expect__show(m.global, received, &shown_rec.raw); }
            let buf: [1024]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Received value must be a string: {s}",
                .{ shown_rec.slice() },
            ) catch "Received value must be a string";
            unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }

        let matched = false;
        if (exp_is_str) {
            if (!unsafe { Bun__JSValue__stringIncludes(received, m.global, expected, &matched) }) {
                return error.JSError;
            }
        } else {
            if (!unsafe { Bun__JSValue__regExpToMatch(expected, m.global, received, &matched) }) {
                return error.JSError;
            }
        }
        if (m.passes(matched)) {
            return m.pass();
        }

        let shown_exp = ShownGuard{};
        let shown_rec = ShownGuard{};
        unsafe {
            Bun__Expect__show(m.global, expected, &shown_exp.raw);
            Bun__Expect__show(m.global, received, &shown_rec.raw);
        }
        let buf: [2048]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Expected substring or pattern: {s}<green>{s}<r>\nReceived: <red>{s}<r>\n",
            .{ m.notWord(), shown_exp.slice(), shown_rec.slice() },
        ) catch "Expected string to match\n";
        return m.fail(msg);
    }

    fn toEqualIgnoringWhitespace(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
    ): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toEqualIgnoringWhitespace", EXPECTED_PARAMS);
        const received = m.received()?;
        if (!unsafe { Bun__JSValue__isString(expected) }) {
            const msg = "toEqualIgnoringWhitespace() requires argument to be a string";
            unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }
        let matched = false;
        if (unsafe { Bun__JSValue__isString(received) }) {
            let rec_utf8 = Utf8Guard{};
            let exp_utf8 = Utf8Guard{};
            if (!unsafe { Bun__JSValue__toUtf8(received, m.global, &rec_utf8.raw) }) return error.JSError;
            if (!unsafe { Bun__JSValue__toUtf8(expected, m.global, &exp_utf8.raw) }) return error.JSError;
            matched = equalIgnoringWhitespace(rec_utf8.slice(), exp_utf8.slice());
        }
        if (m.passes(matched)) {
            return m.pass();
        }
        return m.failExpected(expected, received);
    }
}
