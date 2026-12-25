// Source: bun-v1.5.0 src/runtime/test_runner/expect/collections.rs | Eco: bun-only

//! Collection, length, emptiness, containment, key, and value matchers for `expect(...)`.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type ExpectHandle = *!?;
pub type MatcherHandle = *!?;
pub type ArrayIterHandle = *!?;
pub type JSValue = i64;

pub const JSVALUE_UNDEFINED: JSValue = 10;
pub const NO_PARAMS: string = "";
pub const EXPECTED: string = "<green>expected<r>";

pub err JsError {
    Thrown,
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
    fn Bun__ExpectCol__start(
        expect: ExpectHandle,
        this_val: JSValue,
        cx: JsScopeHandle,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        params_ptr: ([*]const u8!)?,
        params_len: usize,
        count_now: bool,
        out: *MatcherStart!,
    );
    fn Bun__ExpectCol__count(m: MatcherHandle);
    fn Bun__ExpectCol__received(m: MatcherHandle, out_val: *JSValue!): bool;
    fn Bun__ExpectCol__dropMatcher(m: MatcherHandle);
    fn Bun__ExpectCol__matcherGlobal(m: MatcherHandle): JSGlobalObjectPtr;
    fn Bun__ExpectCol__matcherNot(m: MatcherHandle): bool;
    fn Bun__ExpectCol__matcherPasses(m: MatcherHandle, matched: bool): bool;
    fn Bun__ExpectCol__matcherPass(m: MatcherHandle): JSValue;
    fn Bun__ExpectCol__matcherPassThis(m: MatcherHandle): JSValue;
    fn Bun__ExpectCol__matcherFail(m: MatcherHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__ExpectCol__matcherFailSigned(m: MatcherHandle, signed_not: bool, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__ExpectCol__matcherFailReceived(m: MatcherHandle, received: JSValue);
    fn Bun__ExpectCol__matcherFailExpectedTo(
        m: MatcherHandle,
        verb_ptr: ([*]const u8!)?,
        verb_len: usize,
        expected: JSValue,
        received: JSValue,
    );
    fn Bun__ExpectCol__matcherShow(m: MatcherHandle, value: JSValue, out: *RawBytes!);
    fn Bun__ExpectCol__show(global: JSGlobalObjectPtr, value: JSValue, out: *RawBytes!);
    fn Bun__ExpectCol__freeBytes(ptr: ([*]const u8!)?, len: usize);

    fn Bun__ExpectCol__isVitest(expect: ExpectHandle): bool;
    fn Bun__ExpectCol__nonNegativeInteger(global: JSGlobalObjectPtr, val: JSValue, max_val: f64, out_n: *f64!): bool;
    fn Bun__ExpectCol__throwMessage(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__ExpectCol__throwTypeError(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__ExpectCol__throwInvalidArguments(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__ExpectCol__throwInvalidArgType(
        global: JSGlobalObjectPtr,
        fn_ptr: ([*]const u8!)?,
        fn_len: usize,
        arg_ptr: ([*]const u8!)?,
        arg_len: usize,
        ty_ptr: ([*]const u8!)?,
        ty_len: usize,
    );

    fn Bun__ExpectCol__isObject(v: JSValue): bool;
    fn Bun__ExpectCol__isString(v: JSValue): bool;
    fn Bun__ExpectCol__isStringLiteral(v: JSValue): bool;
    fn Bun__ExpectCol__isStringObjectLike(v: JSValue): bool;
    fn Bun__ExpectCol__isArray(v: JSValue): bool;
    fn Bun__ExpectCol__isArrayLike(v: JSValue): bool;
    fn Bun__ExpectCol__isAnyInt(v: JSValue): bool;
    fn Bun__ExpectCol__toInt64(v: JSValue): i64;
    fn Bun__ExpectCol__isUndefinedOrNull(v: JSValue): bool;
    fn Bun__ExpectCol__isCallable(v: JSValue): bool;
    fn Bun__ExpectCol__toBoolean(v: JSValue): bool;
    fn Bun__ExpectCol__isIterable(v: JSValue, global: JSGlobalObjectPtr, out_ok: *bool!): bool;
    fn Bun__ExpectCol__getLength(v: JSValue, global: JSGlobalObjectPtr, out_len: *u64!): bool;
    fn Bun__ExpectCol__getLengthIfExists(v: JSValue, global: JSGlobalObjectPtr, out_len: *f64!): bool;
    fn Bun__ExpectCol__getIndex(v: JSValue, global: JSGlobalObjectPtr, idx: u32, out_val: *JSValue!): bool;
    fn Bun__ExpectCol__jestDeepEquals(a: JSValue, b: JSValue, global: JSGlobalObjectPtr, out_eq: *bool!): bool;
    fn Bun__ExpectCol__isStrictEqual(a: JSValue, b: JSValue, global: JSGlobalObjectPtr, out_eq: *bool!): bool;
    fn Bun__ExpectCol__propertyCount(v: JSValue, global: JSGlobalObjectPtr, out_len: *usize!): bool;
    fn Bun__ExpectCol__hasOwnPropertyValue(v: JSValue, global: JSGlobalObjectPtr, key: JSValue, out_has: *bool!): bool;
    fn Bun__ExpectCol__objectKeys(v: JSValue, global: JSGlobalObjectPtr, out_arr: *JSValue!): bool;
    fn Bun__ExpectCol__objectValues(v: JSValue, global: JSGlobalObjectPtr, out_arr: *JSValue!): bool;
    fn Bun__ExpectCol__getProp(v: JSValue, global: JSGlobalObjectPtr, name_ptr: ([*]const u8!)?, name_len: usize, out_has: *bool!, out_val: *JSValue!): bool;
    fn Bun__ExpectCol__globalValue(global: JSGlobalObjectPtr): JSValue;
    fn Bun__ExpectCol__isInstanceOf(v: JSValue, global: JSGlobalObjectPtr, ctor: JSValue, out_ok: *bool!): bool;
    fn Bun__ExpectCol__call1(callee: JSValue, global: JSGlobalObjectPtr, this_val: JSValue, arg: JSValue, out_ret: *JSValue!): bool;
    fn Bun__ExpectCol__jsTypeString(v: JSValue, global: JSGlobalObjectPtr, out: *RawBytes!);
    fn Bun__ExpectCol__toUtf8(v: JSValue, global: JSGlobalObjectPtr, out: *RawBytes!): bool;

    fn Bun__ExpectCol__arrayIterNew(v: JSValue, global: JSGlobalObjectPtr): ArrayIterHandle;
    fn Bun__ExpectCol__arrayIterNext(iter: ArrayIterHandle, out_has: *bool!, out_val: *JSValue!): bool;
    fn Bun__ExpectCol__arrayIterDrop(iter: ArrayIterHandle);
    fn Bun__ExpectCol__iterableHasAny(iterable: JSValue, global: JSGlobalObjectPtr, out_any: *bool!): bool;
    fn Bun__ExpectCol__iterableAnyDeepEquals(iterable: JSValue, target: JSValue, global: JSGlobalObjectPtr, out_any: *bool!): bool;
    fn Bun__ExpectCol__iterableAnyStrictEqual(iterable: JSValue, target: JSValue, global: JSGlobalObjectPtr, out_any: *bool!): bool;
    fn Bun__ExpectCol__itemsOfCached(global: JSGlobalObjectPtr, iterable: JSValue, out_arr: *JSValue!): bool;
}

/// RAII guard for heap-allocated byte slices returned by runtime FFI.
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
            unsafe { Bun__ExpectCol__freeBytes(p, n); }
        }
    }
}

/// RAII guard for JS array iteration.
struct ArrayIter {
    handle: ArrayIterHandle = null,

    static fn open(value: JSValue, global: JSGlobalObjectPtr): ArrayIter!JsError {
        const h = unsafe { Bun__ExpectCol__arrayIterNew(value, global) };
        if (h == null) return error.Thrown;
        return ArrayIter{ handle: h };
    }

    fn next(*_): (JSValue?)!JsError {
        let has = false;
        let val: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__ExpectCol__arrayIterNext(_.handle, &has, &val) }) return error.Thrown;
        if (!has) return null;
        return val;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__ExpectCol__arrayIterDrop(h); }
        }
    }
}

/// RAII guard for an active matcher invocation.
struct MatcherGuard {
    handle: MatcherHandle = null,
    global: JSGlobalObjectPtr = null,
    received: JSValue = JSVALUE_UNDEFINED,
    name: string = "",

    static fn start(
        expect: ExpectHandle,
        this_val: JSValue,
        cx: JsScopeHandle,
        name: string,
        params: string,
        count_now: bool,
    ): MatcherGuard!JsError {
        let res = MatcherStart{ handle: null, received: JSVALUE_UNDEFINED, ok: false };
        unsafe {
            Bun__ExpectCol__start(
                expect,
                this_val,
                cx,
                if (name.len == 0) null else name.ptr,
                name.len,
                if (params.len == 0) null else params.ptr,
                params.len,
                count_now,
                &res,
            );
        }
        if (!res.ok || res.handle == null) return error.Thrown;
        const g = unsafe { Bun__ExpectCol__matcherGlobal(res.handle) };
        return MatcherGuard{ handle: res.handle, global: g, received: res.received, name: name };
    }

    fn count() {
        unsafe { Bun__ExpectCol__count(_.handle); }
    }

    fn loadReceived(): JSValue!JsError {
        let v: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__ExpectCol__received(_.handle, &v) }) return error.Thrown;
        return v;
    }

    fn isNot(): bool {
        return unsafe { Bun__ExpectCol__matcherNot(_.handle) };
    }

    fn passes(matched: bool): bool {
        return unsafe { Bun__ExpectCol__matcherPasses(_.handle, matched) };
    }

    fn pass(): JSValue {
        return unsafe { Bun__ExpectCol__matcherPass(_.handle) };
    }

    fn passThis(): JSValue {
        return unsafe { Bun__ExpectCol__matcherPassThis(_.handle) };
    }

    fn fail(msg: string): JsError {
        unsafe { Bun__ExpectCol__matcherFail(_.handle, if (msg.len == 0) null else msg.ptr, msg.len); }
        return error.Thrown;
    }

    fn failSigned(signed_not: bool, msg: string): JsError {
        unsafe { Bun__ExpectCol__matcherFailSigned(_.handle, signed_not, if (msg.len == 0) null else msg.ptr, msg.len); }
        return error.Thrown;
    }

    fn failReceived(received: JSValue): JsError {
        unsafe { Bun__ExpectCol__matcherFailReceived(_.handle, received); }
        return error.Thrown;
    }

    fn failExpectedTo(verb: string, expected: JSValue, received: JSValue): JsError {
        unsafe {
            Bun__ExpectCol__matcherFailExpectedTo(
                _.handle,
                if (verb.len == 0) null else verb.ptr,
                verb.len,
                expected,
                received,
            );
        }
        return error.Thrown;
    }

    fn show(value: JSValue): BytesGuard {
        let g = BytesGuard{};
        unsafe { Bun__ExpectCol__matcherShow(_.handle, value, &g.raw); }
        return move g;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__ExpectCol__dropMatcher(h); }
        }
    }
}

fn getLength(global: JSGlobalObjectPtr, value: JSValue): u64!JsError {
    let len: u64 = 0;
    if (!unsafe { Bun__ExpectCol__getLength(value, global, &len) }) return error.Thrown;
    return len;
}

fn getIndex(global: JSGlobalObjectPtr, value: JSValue, index: u32): JSValue!JsError {
    let item: JSValue = JSVALUE_UNDEFINED;
    if (!unsafe { Bun__ExpectCol__getIndex(value, global, index, &item) }) return error.Thrown;
    return item;
}

fn jestDeepEquals(global: JSGlobalObjectPtr, a: JSValue, b: JSValue): bool!JsError {
    let eq = false;
    if (!unsafe { Bun__ExpectCol__jestDeepEquals(a, b, global, &eq) }) return error.Thrown;
    return eq;
}

fn isStrictEqual(global: JSGlobalObjectPtr, a: JSValue, b: JSValue): bool!JsError {
    let eq = false;
    if (!unsafe { Bun__ExpectCol__isStrictEqual(a, b, global, &eq) }) return error.Thrown;
    return eq;
}

fn anyItemEquals(global: JSGlobalObjectPtr, array: JSValue, target: JSValue): bool!JsError {
    let it = ArrayIter.open(array, global)?;
    while (true) {
        const next_opt = it.next()?;
        if (item := next_opt) {
            if (jestDeepEquals(global, item, target)?) return true;
        } else {
            break;
        }
    }
    return false;
}

fn anyItemStrictEqual(global: JSGlobalObjectPtr, array: JSValue, target: JSValue): bool!JsError {
    let it = ArrayIter.open(array, global)?;
    while (true) {
        const next_opt = it.next()?;
        if (item := next_opt) {
            if (isStrictEqual(global, item, target)?) return true;
        } else {
            break;
        }
    }
    return false;
}

fn throwNotAList(global: JSGlobalObjectPtr): JsError {
    const msg = "Received value must be an array type, or both received and expected values must be strings.";
    unsafe { Bun__ExpectCol__throwMessage(global, msg.ptr, msg.len); }
    return error.Thrown;
}

fn throwNoLength(global: JSGlobalObjectPtr, received: JSValue): JsError {
    let shown = BytesGuard{};
    unsafe { Bun__ExpectCol__show(global, received, &shown.raw); }
    let buf: [1024]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "Received value does not have a length property: {s}",
        .{ shown.slice() },
    ) catch "Received value does not have a length property";
    unsafe { Bun__ExpectCol__throwMessage(global, msg.ptr, msg.len); }
    return error.Thrown;
}

fn throwLengthIsNaN(global: JSGlobalObjectPtr): JsError {
    const msg = "Received value has non-number length property: NaN";
    unsafe { Bun__ExpectCol__throwMessage(global, msg.ptr, msg.len); }
    return error.Thrown;
}

/// Vitest's DOM Node check.
fn isDomNode(global: JSGlobalObjectPtr, value: JSValue): bool!JsError {
    const gval = unsafe { Bun__ExpectCol__globalValue(global) };
    let has = false;
    let node: JSValue = JSVALUE_UNDEFINED;
    const k = "Node";
    if (!unsafe { Bun__ExpectCol__getProp(gval, global, k.ptr, k.len, &has, &node) }) return error.Thrown;
    if (!has || !unsafe { Bun__ExpectCol__isCallable(node) }) return false;
    let ok = false;
    if (!unsafe { Bun__ExpectCol__isInstanceOf(value, global, node, &ok) }) return error.Thrown;
    return ok;
}

fn isSingleOrZeroUtf8CodePoint(s: []const u8): bool {
    if (s.len == 0) return true;
    const b0 = s[0];
    let cp_len: usize = 1;
    if ((b0 & 0x80) == 0) {
        cp_len = 1;
    } else if ((b0 & 0xE0) == 0xC0) {
        cp_len = 2;
    } else if ((b0 & 0xF0) == 0xE0) {
        cp_len = 3;
    } else if ((b0 & 0xF8) == 0xF0) {
        cp_len = 4;
    }
    return s.len <= cp_len;
}

fn arrayArgument(m: MatcherGuard, expected: JSValue): JSValue!JsError {
    if (unsafe { Bun__ExpectCol__isArray(expected) }) return expected;
    const arg = "expected";
    const ty = "array";
    unsafe {
        Bun__ExpectCol__throwInvalidArgType(
            m.global,
            if (m.name.len == 0) null else m.name.ptr,
            m.name.len,
            arg.ptr,
            arg.len,
            ty.ptr,
            ty.len,
        );
    }
    return error.Thrown;
}

fn contained(m: MatcherGuard, matched: bool, verb: string, expected: JSValue, received: JSValue): JSValue!JsError {
    if (m.passes(matched)) return m.passThis();
    return m.failExpectedTo(verb, expected, received);
}

/// `Object.values()` helper.
struct Values {
    global: JSGlobalObjectPtr,
    array: JSValue,
    count: u64,

    static fn of(global: JSGlobalObjectPtr, object: JSValue): (Values?)!JsError {
        if (unsafe { Bun__ExpectCol__isUndefinedOrNull(object) }) return null;
        let arr: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__ExpectCol__objectValues(object, global, &arr) }) return error.Thrown;
        const count = getLength(global, arr)?;
        return Values{ global: global, array: arr, count: count };
    }

    fn has(expected: JSValue): bool!JsError {
        let i: u32 = 0;
        const limit = u32(_.count);
        while (i < limit) : (i += 1) {
            const item = getIndex(_.global, _.array, i)?;
            if (jestDeepEquals(_.global, item, expected)?) return true;
        }
        return false;
    }

    fn hasAll(expected: JSValue): bool!JsError {
        let it = ArrayIter.open(expected, _.global)?;
        while (true) {
            const next_opt = it.next()?;
            if (item := next_opt) {
                if (!_.has(item)?) return false;
            } else {
                break;
            }
        }
        return true;
    }
}

pub struct ExpectCollections {
    handle: ExpectHandle,

    fn isVitest(): bool {
        return unsafe { Bun__ExpectCol__isVitest(_.handle) };
    }

    fn toHaveLength(this_val: JSValue, cx: JsScopeHandle, expected_val: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toHaveLength", EXPECTED, true)?;
        const received = m.received;
        if (!unsafe { Bun__ExpectCol__isObject(received) } && !unsafe { Bun__ExpectCol__isString(received) }) {
            return throwNoLength(m.global, received);
        }
        let expected: f64 = 0.0;
        if (!unsafe { Bun__ExpectCol__nonNegativeInteger(m.global, expected_val, std.math.floatMax(f64), &expected) }) {
            return error.Thrown;
        }
        let length: f64 = 0.0;
        if (!unsafe { Bun__ExpectCol__getLengthIfExists(received, m.global, &length) }) return error.Thrown;
        if (length == std.math.inf(f64)) return throwNoLength(m.global, received);
        if (std.math.isNan(length)) return throwLengthIsNaN(m.global);
        if (m.passes(length == expected)) return m.pass();
        let buf: [256]u8 = undefined;
        if (m.isNot()) {
            const msg = std.fmt.bufPrint(buf[0..], "Expected length: not <green>{d}<r>\n", .{ expected }) catch "Expected length mismatch";
            return m.fail(msg);
        }
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Expected length: <green>{d}<r>\nReceived length: <red>{d}<r>\n",
            .{ expected, length },
        ) catch "Expected length mismatch";
        return m.fail(msg);
    }

    fn toBeArrayOfSize(this_val: JSValue, cx: JsScopeHandle, size: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toBeArrayOfSize", NO_PARAMS, false)?;
        const received = m.loadReceived()?;
        if (!unsafe { Bun__ExpectCol__isAnyInt(size) }) {
            const msg = "toBeArrayOfSize() requires the first argument to be a number";
            unsafe { Bun__ExpectCol__throwMessage(m.global, msg.ptr, msg.len); }
            return error.Thrown;
        }
        m.count();
        let matched = false;
        if (unsafe { Bun__ExpectCol__isArray(received) }) {
            const len = getLength(m.global, received)?;
            matched = i64(len) == unsafe { Bun__ExpectCol__toInt64(size) };
        }
        if (m.passes(matched)) return m.pass();
        return m.failReceived(received);
    }

    fn toBeEmpty(this_val: JSValue, cx: JsScopeHandle): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toBeEmpty", NO_PARAMS, true)?;
        const global = m.global;
        const received = m.received;
        let length: f64 = 0.0;
        if (!unsafe { Bun__ExpectCol__getLengthIfExists(received, global, &length) }) return error.Thrown;
        let is_empty = false;
        if (std.math.isNan(length)) {
            return throwLengthIsNaN(global);
        } else if (length != std.math.inf(f64)) {
            is_empty = length == 0.0;
        } else if (!unsafe { Bun__ExpectCol__isObject(received) }) {
            const shown = m.show(received);
            let buf: [1024]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected value to be a string, object, or iterable\n\nReceived: <red>{s}<r>\n",
                .{ shown.slice() },
            ) catch "Expected value to be a string, object, or iterable";
            return m.failSigned(false, msg);
        } else {
            let iterable = false;
            if (!unsafe { Bun__ExpectCol__isIterable(received, global, &iterable) }) return error.Thrown;
            if (iterable) {
                let has_any = false;
                if (!unsafe { Bun__ExpectCol__iterableHasAny(received, global, &has_any) }) return error.Thrown;
                is_empty = !has_any;
            } else {
                let prop_len: usize = 0;
                if (!unsafe { Bun__ExpectCol__propertyCount(received, global, &prop_len) }) return error.Thrown;
                is_empty = prop_len == 0;
            }
        }
        if (m.passes(is_empty)) return m.pass();
        const shown = m.show(received);
        let buf: [1024]u8 = undefined;
        if (m.isNot()) {
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected value <b>not<r> to be a string, object, or iterable\n\nReceived: <red>{s}<r>\n",
                .{ shown.slice() },
            ) catch "Expected value not to be empty";
            return m.fail(msg);
        }
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Expected value to be empty\n\nReceived: <red>{s}<r>\n",
            .{ shown.slice() },
        ) catch "Expected value to be empty";
        return m.fail(msg);
    }

    fn toBeOneOf(this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toBeOneOf", EXPECTED, true)?;
        const global = m.global;
        const received = m.received;
        let matched = false;
        if (unsafe { Bun__ExpectCol__isArrayLike(expected) }) {
            matched = anyItemEquals(global, expected, received)?;
        } else {
            let iterable = false;
            if (!unsafe { Bun__ExpectCol__isIterable(expected, global, &iterable) }) return error.Thrown;
            if (iterable) {
                if (!unsafe { Bun__ExpectCol__iterableAnyDeepEquals(expected, received, global, &matched) }) return error.Thrown;
            } else {
                return throwNotAList(global);
            }
        }
        if (m.passes(matched)) return m.pass();
        return m.failExpectedTo("be one of", expected, received);
    }

    fn toContain(this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toContain", EXPECTED, true)?;
        const global = m.global;
        const received = m.received;
        let matched = false;
        if (unsafe { Bun__ExpectCol__isArrayLike(received) }) {
            matched = anyItemStrictEqual(global, received, expected)?;
        } else if (unsafe { Bun__ExpectCol__isStringLiteral(received) }
            && (unsafe { Bun__ExpectCol__isStringLiteral(expected) } || _.isVitest()))
        {
            let text = BytesGuard{};
            let sub = BytesGuard{};
            if (!unsafe { Bun__ExpectCol__toUtf8(received, global, &text.raw) }) return error.Thrown;
            if (!unsafe { Bun__ExpectCol__toUtf8(expected, global, &sub.raw) }) return error.Thrown;
            const sub_s = sub.slice();
            matched = sub_s.len == 0 || std.mem.indexOf(u8, text.slice(), sub_s) != null;
        } else if (_.isVitest() && isDomNode(global, received)?) {
            if (!isDomNode(global, expected)?) {
                let ty = BytesGuard{};
                unsafe { Bun__ExpectCol__jsTypeString(expected, global, &ty.raw); }
                let buf: [256]u8 = undefined;
                const msg = std.fmt.bufPrint(
                    buf[0..],
                    "toContain() expected a DOM node as the argument, but got {s}",
                    .{ ty.slice() },
                ) catch "toContain() expected a DOM node as the argument";
                unsafe { Bun__ExpectCol__throwTypeError(global, msg.ptr, msg.len); }
                return error.Thrown;
            }
            let has = false;
            let contains_fn: JSValue = JSVALUE_UNDEFINED;
            const k = "contains";
            if (!unsafe { Bun__ExpectCol__getProp(received, global, k.ptr, k.len, &has, &contains_fn) }) return error.Thrown;
            if (!has) contains_fn = JSVALUE_UNDEFINED;
            let ret: JSValue = JSVALUE_UNDEFINED;
            if (!unsafe { Bun__ExpectCol__call1(contains_fn, global, received, expected, &ret) }) return error.Thrown;
            matched = unsafe { Bun__ExpectCol__toBoolean(ret) };
        } else {
            let iterable = false;
            if (!unsafe { Bun__ExpectCol__isIterable(received, global, &iterable) }) return error.Thrown;
            if (iterable) {
                if (!unsafe { Bun__ExpectCol__iterableAnyStrictEqual(received, expected, global, &matched) }) return error.Thrown;
            } else {
                return throwNotAList(global);
            }
        }
        if (m.passes(matched)) return m.pass();
        return m.failExpectedTo("contain", expected, received);
    }

    fn toContainEqual(this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toContainEqual", EXPECTED, true)?;
        const global = m.global;
        const received = m.received;
        let matched = false;
        if (unsafe { Bun__ExpectCol__isArrayLike(received) }) {
            matched = anyItemEquals(global, received, expected)?;
        } else if (unsafe { Bun__ExpectCol__isStringLiteral(received) }
            && unsafe { Bun__ExpectCol__isStringObjectLike(expected) })
        {
            matched = false;
        } else if (unsafe { Bun__ExpectCol__isString(received) } && unsafe { Bun__ExpectCol__isString(expected) }) {
            let text = BytesGuard{};
            let ch = BytesGuard{};
            if (!unsafe { Bun__ExpectCol__toUtf8(received, global, &text.raw) }) return error.Thrown;
            if (!unsafe { Bun__ExpectCol__toUtf8(expected, global, &ch.raw) }) return error.Thrown;
            const ch_s = ch.slice();
            matched = isSingleOrZeroUtf8CodePoint(ch_s) && std.mem.indexOf(u8, text.slice(), ch_s) != null;
        } else {
            let iterable = false;
            if (!unsafe { Bun__ExpectCol__isIterable(received, global, &iterable) }) return error.Thrown;
            if (iterable) {
                let items: JSValue = JSVALUE_UNDEFINED;
                if (!unsafe { Bun__ExpectCol__itemsOfCached(global, received, &items) }) return error.Thrown;
                matched = anyItemEquals(global, items, expected)?;
            } else {
                return throwNotAList(global);
            }
        }
        if (m.passes(matched)) return m.passThis();
        if (m.isNot()) {
            const shown = m.show(expected);
            let buf: [1024]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected to not contain: <green>{s}<r>\n",
                .{ shown.slice() },
            ) catch "Expected to not contain value";
            return m.fail(msg);
        }
        return m.failExpectedTo("contain", expected, received);
    }

    fn toContainKey(this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toContainKey", EXPECTED, true)?;
        const received = m.loadReceived()?;
        if (!unsafe { Bun__ExpectCol__isObject(received) }) {
            const shown = m.show(received);
            let buf: [1024]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Expected value must be an object\nReceived: {s}",
                .{ shown.slice() },
            ) catch "Expected value must be an object";
            unsafe { Bun__ExpectCol__throwInvalidArguments(m.global, msg.ptr, msg.len); }
            return error.Thrown;
        }
        let has = false;
        if (!unsafe { Bun__ExpectCol__hasOwnPropertyValue(received, m.global, expected, &has) }) return error.Thrown;
        return contained(m, has, "contain", expected, received);
    }

    fn toContainKeys(this_val: JSValue, cx: JsScopeHandle, expected_arg: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toContainKeys", EXPECTED, true)?;
        const received = m.loadReceived()?;
        const expected = arrayArgument(m, expected_arg)?;
        const count = getLength(m.global, expected)?;
        let matched = false;
        if (unsafe { Bun__ExpectCol__isObject(received) }) {
            matched = true;
            let i: u32 = 0;
            const limit = u32(count);
            while (i < limit) : (i += 1) {
                const k = getIndex(m.global, expected, i)?;
                let has = false;
                if (!unsafe { Bun__ExpectCol__hasOwnPropertyValue(received, m.global, k, &has) }) return error.Thrown;
                if (!has) {
                    matched = false;
                    break;
                }
            }
        } else {
            matched = count == 0;
        }
        return contained(m, matched, "contain", expected, received);
    }

    fn toContainAnyKeys(this_val: JSValue, cx: JsScopeHandle, expected_arg: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toContainAnyKeys", EXPECTED, true)?;
        const received = m.loadReceived()?;
        const expected = arrayArgument(m, expected_arg)?;
        let matched = false;
        if (unsafe { Bun__ExpectCol__isObject(received) }) {
            const count = getLength(m.global, expected)?;
            let i: u32 = 0;
            const limit = u32(count);
            while (i < limit) : (i += 1) {
                const k = getIndex(m.global, expected, i)?;
                let has = false;
                if (!unsafe { Bun__ExpectCol__hasOwnPropertyValue(received, m.global, k, &has) }) return error.Thrown;
                if (has) {
                    matched = true;
                    break;
                }
            }
        }
        return contained(m, matched, "contain", expected, received);
    }

    fn toContainAllKeys(this_val: JSValue, cx: JsScopeHandle, expected_arg: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toContainAllKeys", EXPECTED, true)?;
        const global = m.global;
        const received = m.loadReceived()?;
        const expected = arrayArgument(m, expected_arg)?;
        const count = getLength(global, expected)?;
        let keys: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__ExpectCol__objectKeys(received, global, &keys) }) return error.Thrown;
        let matched = false;
        if (getLength(global, keys)? == count) {
            matched = true;
            let it = ArrayIter.open(keys, global)?;
            const limit = u32(count);
            while (true) {
                const next_opt = it.next()?;
                if (key := next_opt) {
                    let found = false;
                    let i: u32 = 0;
                    while (i < limit) : (i += 1) {
                        const exp_k = getIndex(global, expected, i)?;
                        if (jestDeepEquals(global, key, exp_k)?) {
                            found = true;
                            break;
                        }
                    }
                    if (!found) {
                        matched = false;
                        break;
                    }
                } else {
                    break;
                }
            }
        }
        return contained(m, matched, "contain all keys", expected, keys);
    }

    fn toContainValue(this_val: JSValue, cx: JsScopeHandle, expected: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toContainValue", EXPECTED, true)?;
        const received = m.loadReceived()?;
        let matched = false;
        if (!unsafe { Bun__ExpectCol__isUndefinedOrNull(received) }) {
            let vals: JSValue = JSVALUE_UNDEFINED;
            if (!unsafe { Bun__ExpectCol__objectValues(received, m.global, &vals) }) return error.Thrown;
            matched = anyItemEquals(m.global, vals, expected)?;
        }
        return contained(m, matched, "contain", expected, received);
    }

    fn toContainValues(this_val: JSValue, cx: JsScopeHandle, expected_arg: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toContainValues", EXPECTED, true)?;
        const expected = arrayArgument(m, expected_arg)?;
        const received = m.loadReceived()?;
        const vals_opt = Values.of(m.global, received)?;
        let matched = true;
        if (values := vals_opt) {
            matched = values.hasAll(expected)?;
        }
        return contained(m, matched, "contain", expected, received);
    }

    fn toContainAnyValues(this_val: JSValue, cx: JsScopeHandle, expected_arg: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toContainAnyValues", EXPECTED, true)?;
        const expected = arrayArgument(m, expected_arg)?;
        const received = m.loadReceived()?;
        const vals_opt = Values.of(m.global, received)?;
        let matched = false;
        if (values := vals_opt) {
            let it = ArrayIter.open(expected, m.global)?;
            while (true) {
                const next_opt = it.next()?;
                if (item := next_opt) {
                    if (values.has(item)?) {
                        matched = true;
                        break;
                    }
                } else {
                    break;
                }
            }
        }
        return contained(m, matched, "contain any of the following values", expected, received);
    }

    fn toContainAllValues(this_val: JSValue, cx: JsScopeHandle, expected_arg: JSValue): JSValue!JsError {
        const m = MatcherGuard.start(_.handle, this_val, cx, "toContainAllValues", EXPECTED, true)?;
        const expected = arrayArgument(m, expected_arg)?;
        const received = m.loadReceived()?;
        const vals_opt = Values.of(m.global, received)?;
        let matched = false;
        if (values := vals_opt) {
            if (values.count != 0 && values.count == getLength(m.global, expected)?) {
                matched = values.hasAll(expected)?;
            }
        }
        return contained(m, matched, "contain all values", expected, received);
    }
}
