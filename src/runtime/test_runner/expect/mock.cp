// Source: bun-v1.5.0 src/runtime/test_runner/expect/mock.rs | Eco: bun-only

//! What the matchers of mock functions share.

pub type JSGlobalObjectPtr = *!?;
pub type JSValue = i64;
pub type FormatterHandle = *!?;
pub type FmtOutHandle = *!?;
pub type MatcherHandle = *!?;

pub err JsError {
    JSError,
    FmtError,
}

@c pub struct ShownBytes {
    ptr: ([*]const u8!)?,
    len: usize,
}

pub @c {
    fn Bun__Expect__show(global: JSGlobalObjectPtr, value: JSValue, out: *ShownBytes!);
    fn Bun__Expect__freeShown(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Expect__throwMessage(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__Expect__throwInvalidArguments(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__Expect__matcherFail(matcher: MatcherHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);

    fn Bun__JSValue__getProp(
        value: JSValue,
        global: JSGlobalObjectPtr,
        prop_ptr: ([*]const u8!)?,
        prop_len: usize,
        out_found: *bool!,
        out_val: *JSValue!,
    ): bool;
    fn Bun__JSValue__isArray(value: JSValue): bool;
    fn Bun__JSValue__isAnyInt(value: JSValue): bool;
    fn Bun__JSValue__toInt32(value: JSValue): i32;
    fn Bun__JSValue__isUndefined(value: JSValue): bool;
    fn Bun__JSValue__isUint32AsAnyInt(value: JSValue): bool;
    fn Bun__JSValue__toU32(value: JSValue): u32;

    fn Bun__Expect__makeFormatter(global: JSGlobalObjectPtr): FormatterHandle;
    fn Bun__Expect__dropFormatter(formatter: FormatterHandle);
    fn Bun__FmtOut__writeBytes(out: FmtOutHandle, ptr: ([*]const u8!)?, len: usize): bool;
    fn Bun__FmtOut__writeValue(out: FmtOutHandle, formatter: FormatterHandle, value: JSValue): bool;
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

pub struct Matcher {
    global: JSGlobalObjectPtr,
    name: string,
    handle: MatcherHandle,

    fn fail(message: string): JsError {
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

pub fn throwNotAMock(global: JSGlobalObjectPtr, with_str: string, value: JSValue): JsError {
    let shown = ShownGuard{};
    unsafe { Bun__Expect__show(global, value, &shown.raw); }
    let buf: [1024]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "Expected value must be a mock function{s}: {s}",
        .{ with_str, shown.slice() },
    ) catch "Expected value must be a mock function";
    unsafe { Bun__Expect__throwMessage(global, msg.ptr, msg.len); }
    return error.JSError;
}

/// `mock.mock[property]`, for the arrays that have no native accessor.
pub fn stateArray(
    global: JSGlobalObjectPtr,
    mock: JSValue,
    property: string,
    with_str: string,
): JSValue!JsError {
    let has_state = false;
    let state_val: JSValue = 0;
    const ok_mock = unsafe {
        Bun__JSValue__getProp(mock, global, "mock".ptr, 4, &has_state, &state_val)
    };
    if (!ok_mock) return error.JSError;

    if (has_state) {
        let has_arr = false;
        let arr_val: JSValue = 0;
        const ok_prop = unsafe {
            Bun__JSValue__getProp(
                state_val,
                global,
                if (property.len == 0) null else property.ptr,
                property.len,
                &has_arr,
                &arr_val,
            )
        };
        if (!ok_prop) return error.JSError;
        if (has_arr && unsafe { Bun__JSValue__isArray(arr_val) }) {
            return arr_val;
        }
    }
    return throwNotAMock(global, with_str, mock);
}

pub fn nthArgument(
    m: Matcher,
    nth: JSValue,
    not_an_integer: string,
    not_positive: string,
): u32!JsError {
    let buf: [512]u8 = undefined;
    if (!unsafe { Bun__JSValue__isAnyInt(nth) }) {
        const msg = std.fmt.bufPrint(buf[0..], "{s}() {s}", .{ m.name, not_an_integer }) catch not_an_integer;
        unsafe { Bun__Expect__throwInvalidArguments(m.global, msg.ptr, msg.len); }
        return error.JSError;
    }
    const n = unsafe { Bun__JSValue__toInt32(nth) };
    if (n >= 1) {
        return @intCast(n);
    }
    const msg = std.fmt.bufPrint(buf[0..], "{s}() {s}", .{ m.name, not_positive }) catch not_positive;
    unsafe { Bun__Expect__throwInvalidArguments(m.global, msg.ptr, msg.len); }
    return error.JSError;
}

pub fn noArgument(m: Matcher, argument: JSValue): void!JsError {
    if (unsafe { Bun__JSValue__isUndefined(argument) }) {
        return;
    }
    let buf: [512]u8 = undefined;
    const msg = std.fmt.bufPrint(buf[0..], "{s}() must not have an argument", .{ m.name }) catch m.name;
    unsafe { Bun__Expect__throwInvalidArguments(m.global, msg.ptr, msg.len); }
    return error.JSError;
}

pub fn timesArgument(m: Matcher, times: JSValue): u32!JsError {
    if (unsafe { Bun__JSValue__isUint32AsAnyInt(times) }) {
        return unsafe { Bun__JSValue__toU32(times) };
    }
    let buf: [512]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "{s}() requires 1 non-negative integer argument",
        .{ m.name },
    ) catch m.name;
    unsafe { Bun__Expect__throwInvalidArguments(m.global, msg.ptr, msg.len); }
    return error.JSError;
}

pub fn failNotCalled(m: Matcher, expected: JSValue): void!JsError {
    let shown = ShownGuard{};
    unsafe { Bun__Expect__show(m.global, expected, &shown.raw); }
    let buf: [1024]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "Expected: <green>{s}<r>\nBut it was not called.",
        .{ shown.slice() },
    ) catch "But it was not called.";
    return m.fail(msg);
}

pub fn failCalledLess(m: Matcher, count: u32, nth: u32, end: string): void!JsError {
    const s: string = if (count == 1) "" else "s";
    let buf: [512]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "The mock function was called {d} time{s}, but call {d} was requested.{s}",
        .{ count, s, nth, end },
    ) catch end;
    return m.fail(msg);
}

/// A numbered list. One formatter prints every row, because it carries the length of the line from value to value.
pub struct Rows {
    out: FmtOutHandle,
    formatter: FormatterHandle,
    number_width: usize,
    count: u32 = 0,

    static fn init(global: JSGlobalObjectPtr, out: FmtOutHandle, number_width: usize): Rows {
        const fmt_handle = unsafe { Bun__Expect__makeFormatter(global) };
        return Rows{
            out: out,
            formatter: fmt_handle,
            number_width: number_width,
            count: 0,
        };
    }

    fn add(*_, text: string, value: JSValue?): void!JsError {
        const separator: string = if (_.count == 0) "" else "\n";
        _.count += 1;

        let num_buf: [32]u8 = undefined;
        const num_str = std.fmt.bufPrint(num_buf[0..], "{d}", .{ _.count }) catch "";

        let line_buf: [512]u8 = undefined;
        let pos: usize = 0;
        pos = appendBuf(line_buf[0..], pos, separator);
        pos = appendBuf(line_buf[0..], pos, "           ");
        if (_.number_width > num_str.len) {
            let pad = _.number_width - num_str.len;
            while (pad > 0) : (pad -= 1) {
                pos = appendBuf(line_buf[0..], pos, " ");
            }
        }
        pos = appendBuf(line_buf[0..], pos, num_str);
        pos = appendBuf(line_buf[0..], pos, ": ");
        pos = appendBuf(line_buf[0..], pos, text);

        if (!unsafe { Bun__FmtOut__writeBytes(_.out, line_buf[0..].ptr, pos) }) {
            return error.FmtError;
        }
        if (val := value) {
            if (!unsafe { Bun__FmtOut__writeValue(_.out, _.formatter, val) }) {
                return error.FmtError;
            }
        }
    }

    ~init() {
        if (_.formatter != null) {
            const f = _.formatter;
            _.formatter = null;
            unsafe { Bun__Expect__dropFormatter(f); }
        }
    }
}

fn appendBuf(buf: []u8, pos: usize, src: string): usize {
    if (pos >= buf.len || src.len == 0) return pos;
    const avail = buf.len - pos;
    const n = if (src.len < avail) src.len else avail;
    @memcpy(buf[pos..(pos + n)], src[0..n]);
    return pos + n;
}
