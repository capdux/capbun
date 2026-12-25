// Source: bun-v1.5.0 src/runtime/test_runner/expect/numbers.rs | Eco: bun-only

//! Numeric comparison matchers for `expect()`: `toBeGreaterThan`, `toBeLessThan`, `toBeCloseTo`, `toBeWithin`.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type ExpectThisHandle = *!?;
pub type MatcherHandle = *!?;
pub type JSValue = i64;

pub const EXPECTED_PARAMS: string = "<green>expected<r>";

pub err JsError {
    JSError,
}

pub enum Ordering: u8 {
    Less = 0,
    Equal = 1,
    Greater = 2,

    fn reverse(): Ordering {
        return switch (_) {
            .Less => .Greater,
            .Equal => .Equal,
            .Greater => .Less,
        };
    }

    fn isGt(): bool {
        return _ == .Greater;
    }

    fn isGe(): bool {
        return _ == .Greater || _ == .Equal;
    }

    fn isLt(): bool {
        return _ == .Less;
    }

    fn isLe(): bool {
        return _ == .Less || _ == .Equal;
    }
}

pub enum ComparisonResult: u8 {
    LessThan = 0,
    Equal = 1,
    GreaterThan = 2,
    Undefined = 3,
    InvalidComparison = 4,
}

@c pub struct ShownBytes {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct NumberOut {
    has_value: bool,
    value: f64,
}

@c pub struct MatcherInit {
    handle: MatcherHandle,
    global: JSGlobalObjectPtr,
    is_not: bool,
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
    fn Bun__Expect__show(global: JSGlobalObjectPtr, value: JSValue, out: *ShownBytes!);
    fn Bun__Expect__freeShown(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Expect__throwMessage(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__Expect__throwInvalidArgumentType(
        global: JSGlobalObjectPtr,
        fn_ptr: ([*]const u8!)?,
        fn_len: usize,
        arg_ptr: ([*]const u8!)?,
        arg_len: usize,
        ty_ptr: ([*]const u8!)?,
        ty_len: usize,
    );

    fn Bun__JSValue__getNumber(value: JSValue, out: *NumberOut!);
    fn Bun__JSValue__isNumber(value: JSValue): bool;
    fn Bun__JSValue__asNumber(value: JSValue): f64;
    fn Bun__JSValue__isUndefined(value: JSValue): bool;
    fn Bun__JSValue__isBigInt(value: JSValue): bool;
    fn Bun__JSValue__asBigIntCompare(big_int: JSValue, other: JSValue): u8;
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
}

fn getNumber(value: JSValue): f64? {
    let out = NumberOut{ has_value: false, value: 0.0 };
    unsafe { Bun__JSValue__getNumber(value, &out); }
    if (out.has_value) return out.value;
    return null;
}

fn partialCmpF64(a: f64, b: f64): Ordering? {
    if (a < b) return .Less;
    if (a > b) return .Greater;
    if (a == b) return .Equal;
    return null;
}

fn compareBigInt(big_int: JSValue, other: JSValue): Ordering? {
    const raw = unsafe { Bun__JSValue__asBigIntCompare(big_int, other) };
    const cmp: ComparisonResult = @enumFromInt(raw);
    return switch (cmp) {
        .LessThan => .Less,
        .Equal => .Equal,
        .GreaterThan => .Greater,
        .Undefined, .InvalidComparison => null,
    };
}

fn orderingIsGt(ord: Ordering): bool { return ord.isGt(); }
fn orderingIsGe(ord: Ordering): bool { return ord.isGe(); }
fn orderingIsLt(ord: Ordering): bool { return ord.isLt(); }
fn orderingIsLe(ord: Ordering): bool { return ord.isLe(); }

pub struct Expect {
    custom_label: string = "",
    vitest: bool = false,

    fn toBeGreaterThan(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
    ): JSValue!JsError {
        return Expect.toBeOrdered(expect_this, cx, expected, "toBeGreaterThan", ">", orderingIsGt);
    }

    fn toBeGreaterThanOrEqual(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
    ): JSValue!JsError {
        return Expect.toBeOrdered(expect_this, cx, expected, "toBeGreaterThanOrEqual", ">=", orderingIsGe);
    }

    fn toBeLessThan(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
    ): JSValue!JsError {
        return Expect.toBeOrdered(expect_this, cx, expected, "toBeLessThan", "<", orderingIsLt);
    }

    fn toBeLessThanOrEqual(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
    ): JSValue!JsError {
        return Expect.toBeOrdered(expect_this, cx, expected, "toBeLessThanOrEqual", "<=", orderingIsLe);
    }

    static fn toBeOrdered(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
        name: string,
        operator: string,
        holds: *const fn (Ordering) bool,
    ): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, name, EXPECTED_PARAMS);
        const received = m.received()?;
        const rec_num = getNumber(received);
        const exp_num = getNumber(expected);

        let order: Ordering? = null;
        if (r := rec_num) {
            if (e := exp_num) {
                order = partialCmpF64(r, e);
            } else if (unsafe { Bun__JSValue__isBigInt(expected) }) {
                if (o := compareBigInt(expected, received)) {
                    order = o.reverse();
                }
            } else {
                const msg = "Expected and actual values must be numbers or bigints";
                unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
                return error.JSError;
            }
        } else if (unsafe { Bun__JSValue__isBigInt(received) }
            && (exp_num != null || unsafe { Bun__JSValue__isBigInt(expected) }))
        {
            order = compareBigInt(received, expected);
        } else {
            const msg = "Expected and actual values must be numbers or bigints";
            unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }

        let matched = false;
        if (o := order) {
            matched = holds(o);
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
            "Expected: {s}{s} <green>{s}<r>\nReceived: <red>{s}<r>\n",
            .{ m.notWord(), operator, shown_exp.slice(), shown_rec.slice() },
        ) catch "Expected ordered comparison to pass\n";
        return m.fail(msg);
    }

    fn toBeCloseTo(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        expected: JSValue,
        precision_val: JSValue,
    ): JSValue!JsError {
        const m = Matcher.beginCounted(expect_this, cx, "toBeCloseTo", "<green>expected<r>, precision");
        const exp_opt = getNumber(expected);
        if (exp_opt == null) {
            const fn_name = "toBeCloseTo";
            const arg_name = "expected";
            const ty_name = "number";
            unsafe {
                Bun__Expect__throwInvalidArgumentType(
                    m.global,
                    fn_name.ptr,
                    fn_name.len,
                    arg_name.ptr,
                    arg_name.len,
                    ty_name.ptr,
                    ty_name.len,
                );
            }
            return error.JSError;
        }
        const expected_number = exp_opt.?;

        if (!unsafe { Bun__JSValue__isUndefined(precision_val) }
            && !unsafe { Bun__JSValue__isNumber(precision_val) })
        {
            const fn_name = "toBeCloseTo";
            const arg_name = "precision";
            const ty_name = "number";
            unsafe {
                Bun__Expect__throwInvalidArgumentType(
                    m.global,
                    fn_name.ptr,
                    fn_name.len,
                    arg_name.ptr,
                    arg_name.len,
                    ty_name.ptr,
                    ty_name.len,
                );
            }
            return error.JSError;
        }
        const precision: f64 = if (unsafe { Bun__JSValue__isUndefined(precision_val) })
            2.0
        else
            unsafe { Bun__JSValue__asNumber(precision_val) };

        const received = m.received()?;
        const rec_opt = getNumber(received);
        if (rec_opt == null) {
            const fn_name = "expect";
            const arg_name = "received";
            const ty_name = "number";
            unsafe {
                Bun__Expect__throwInvalidArgumentType(
                    m.global,
                    fn_name.ptr,
                    fn_name.len,
                    arg_name.ptr,
                    arg_name.len,
                    ty_name.ptr,
                    ty_name.len,
                );
            }
            return error.JSError;
        }
        const received_number = rec_opt.?;

        const same_infinity = std.math.isInf(received_number) && received_number == expected_number;
        const expected_difference = std.math.pow(f64, 10.0, -precision) / 2.0;
        const difference: f64 = if (same_infinity) 0.0 else @abs(received_number - expected_number);
        if (m.passes(same_infinity || difference < expected_difference)) {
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
            "Expected: <green>{s}<r>\nReceived: <red>{s}<r>\n\nExpected precision: {d}\nExpected difference: \\< <green>{d}<r>\nReceived difference: <red>{d}<r>\n",
            .{ shown_exp.slice(), shown_rec.slice(), precision, expected_difference, difference },
        ) catch "Expected values to be close\n";
        return m.fail(msg);
    }

    fn toBeWithin(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        start: JSValue,
        end: JSValue,
    ): JSValue!JsError {
        const m = Matcher.beginCounted(
            expect_this,
            cx,
            "toBeWithin",
            "<green>start<r><d>, <r><green>end<r>",
        );
        const received = m.received()?;
        const start_opt = getNumber(start);
        if (start_opt == null) {
            const msg = "toBeWithin() requires the first argument to be a number";
            unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }
        const end_opt = getNumber(end);
        if (end_opt == null) {
            const msg = "toBeWithin() requires the second argument to be a number";
            unsafe { Bun__Expect__throwMessage(m.global, msg.ptr, msg.len); }
            return error.JSError;
        }
        const start_number = start_opt.?;
        const end_number = end_opt.?;

        let in_range = false;
        if (num := getNumber(received)) {
            in_range = num >= start_number && num < end_number;
        }
        if (m.passes(in_range)) {
            return m.pass();
        }

        let shown_start = ShownGuard{};
        let shown_end = ShownGuard{};
        let shown_rec = ShownGuard{};
        unsafe {
            Bun__Expect__show(m.global, start, &shown_start.raw);
            Bun__Expect__show(m.global, end, &shown_end.raw);
            Bun__Expect__show(m.global, received, &shown_rec.raw);
        }
        let buf: [2048]u8 = undefined;
        const msg = std.fmt.bufPrint(
            buf[0..],
            "Expected: {s}between <green>{s}<r> <d>(inclusive)<r> and <green>{s}<r> <d>(exclusive)<r>\nReceived: <red>{s}<r>\n",
            .{ m.notWord(), shown_start.slice(), shown_end.slice(), shown_rec.slice() },
        ) catch "Expected value to be within range\n";
        return m.fail(msg);
    }
}
