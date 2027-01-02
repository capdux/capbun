pub fn toHaveBeenCalledWith(client: *Expect, globalThis: *JSGlobalObject, callframe: *CallFrame): bun.JSError!JSValue {
    jsc.markBinding(@src());

    const thisValue = callframe.this();
    const arguments = callframe.arguments();
    defer client.postMatch(globalThis);
    const value: JSValue = client.getValue(globalThis, thisValue, "toHaveBeenCalledWith", "<green>...expected<r>")?;

    client.incrementExpectCallCounter();

    const calls = bun.cpp.JSMockFunction__getCalls(globalThis, value)?;
    if (!calls.jsType().isArray()) {
        let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
        return client.throw(globalThis, comptime getSignature("toHaveBeenCalledWith", "<green>...expected<r>", false), "\n\nMatcher error: <red>received<r> value must be a mock function\nReceived: {f}", .{ value.toFmt(&formatter.val) });
    }

    let pass = false;

    const calls_count = @as(u32, @intCast(calls.getLength(globalThis)?));
    if (calls_count > 0) {
        let itr = calls.arrayIterator(globalThis)?;
        while (callItem := itr.next()?) {
            if (callItem == .zero || !callItem.jsType().isArray()) {
                // This indicates a malformed mock object, which is an internal error.
                return globalThis.throw("Internal error: expected mock call item to be an array of arguments.", .{});
            }

            if ((callItem.getLength(globalThis)?) != arguments.len) {
                continue;
            }

            let callItr = callItem.arrayIterator(globalThis)?;
            let is_match = true;
            while (callArg := callItr.next()?) {
                if (!(callArg.jestDeepEquals(arguments[callItr.i - 1], globalThis)?)) {
                    is_match = false;
                    break;
                }
            }

            if (is_match) {
                pass = true;
                break;
            }
        }
    }

    if (pass != client.flags.not) {
        return JSValue.js_undefined;
    }

    // handle failure
    let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };

    const expected_args_js_array = JSValue.createEmptyArray(globalThis, arguments.len)?;
    let i: u32 = 0;
    while (i < arguments.len) : (i += 1) {
        expected_args_js_array.putIndex(globalThis, i, arguments[i])?;
    }
    expected_args_js_array.ensureStillAlive();

    if (client.flags.not) {
        const signature = comptime getSignature("toHaveBeenCalledWith", "<green>...expected<r>", true);
        return client.throw(globalThis, signature, "\n\nExpected mock function not to have been called with: <green>{f}<r>\nBut it was.", .{ 
            expected_args_js_array.toFmt(&formatter.val),
        });
    }
    const signature = comptime getSignature("toHaveBeenCalledWith", "<green>...expected<r>", false);

    if (calls_count == 0) {
        return client.throw(globalThis, signature, "\n\nExpected: <green>{f}<r>\nBut it was not called.", .{ 
            expected_args_js_array.toFmt(&formatter.val),
        });
    }

    // If there's only one call, provide a nice diff.
    if (calls_count == 1) {
        const received_call_args = calls.getIndex(globalThis, 0)?;
        const diff_format = DiffFormatter{
            expected: expected_args_js_array,
            received: received_call_args,
            globalThis: globalThis,
            not: false,
        };
        return client.throw(globalThis, signature, "\n\n{f}\n", .{ diff_format });
    }

    // If there are multiple calls, list them all to help debugging.
    const list_formatter = mock.AllCallsWithArgsFormatter{
        globalThis: globalThis,
        calls: calls,
        formatter: &formatter.val,
    };

    const fmt =
        "    <green>Expected<r>: {f}\n" ++
        "    <red>Received<r>:\n" ++
        "{f}\n\n" ++
        "    Number of calls: {d}";

    switch (Output.enable_ansi_colors_stderr) {
        inline else => |colors| {
            return client.throw(globalThis, signature, Output.prettyFmt("\n\n" ++ fmt ++ "\n", colors), .{ 
                expected_args_js_array.toFmt(&formatter.val),
                list_formatter,
                calls_count,
            });
        },
    }
}

pub fn toHaveBeenCalledExactlyOnceWith(client: *Expect, globalThis: *JSGlobalObject, callframe: *CallFrame): bun.JSError!JSValue {
    jsc.markBinding(@src());

    const thisValue = callframe.this();
    const arguments = callframe.arguments();
    defer client.postMatch(globalThis);
    const value: JSValue = client.getValue(globalThis, thisValue, "toHaveBeenCalledExactlyOnceWith", "<green>...expected<r>")?;

    client.incrementExpectCallCounter();

    const calls = bun.cpp.JSMockFunction__getCalls(globalThis, value)?;
    if (!calls.jsType().isArray()) {
        let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
        return client.throw(globalThis, comptime getSignature("toHaveBeenCalledExactlyOnceWith", "<green>...expected<r>", false), "\n\nMatcher error: <red>received<r> value must be a mock function\nReceived: {f}", .{ value.toFmt(&formatter.val) });
    }

    let pass = false;
    const calls_count = @as(u32, @intCast(calls.getLength(globalThis)?));
    if (calls_count == 1) {
        const callItem = calls.getIndex(globalThis, 0)?;
        if (callItem == .zero || !callItem.jsType().isArray()) {
            return globalThis.throw("Internal error: expected mock call item to be an array of arguments.", .{});
        }
        if ((callItem.getLength(globalThis)?) == arguments.len) {
            let callItr = callItem.arrayIterator(globalThis)?;
            let is_match = true;
            while (callArg := callItr.next()?) {
                if (!(callArg.jestDeepEquals(arguments[callItr.i - 1], globalThis)?)) {
                    is_match = false;
                    break;
                }
            }
            pass = is_match;
        }
    }

    if (pass != client.flags.not) {
        return JSValue.js_undefined;
    }

    let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };

    const expected_args_js_array = JSValue.createEmptyArray(globalThis, arguments.len)?;
    let i: u32 = 0;
    while (i < arguments.len) : (i += 1) {
        expected_args_js_array.putIndex(globalThis, i, arguments[i])?;
    }
    expected_args_js_array.ensureStillAlive();

    if (client.flags.not) {
        const signature = comptime getSignature("toHaveBeenCalledExactlyOnceWith", "<green>...expected<r>", true);
        return client.throw(globalThis, signature, "\n\nExpected mock function not to have been called exactly once with: <green>{f}<r>\nBut it was.", .{
            expected_args_js_array.toFmt(&formatter.val),
        });
    }
    const signature = comptime getSignature("toHaveBeenCalledExactlyOnceWith", "<green>...expected<r>", false);

    if (calls_count == 0) {
        return client.throw(globalThis, signature, "\n\nExpected: <green>{f}<r>\nBut it was not called.", .{
            expected_args_js_array.toFmt(&formatter.val),
        });
    }

    if (calls_count == 1) {
        const received_call_args = calls.getIndex(globalThis, 0)?;
        const diff_format = DiffFormatter{
            expected: expected_args_js_array,
            received: received_call_args,
            globalThis: globalThis,
            not: false,
        };
        return client.throw(globalThis, signature, "\n\n{f}\n", .{ diff_format });
    }

    const list_formatter = mock.AllCallsWithArgsFormatter{
        globalThis: globalThis,
        calls: calls,
        formatter: &formatter.val,
    };

    const fmt =
        "    <green>Expected<r>: {f}\n" ++
        "    <red>Received<r>:\n" ++
        "{f}\n\n" ++
        "    Expected number of calls: <green>1<r>\n" ++
        "    Received number of calls: <red>{d}<r>";

    switch (Output.enable_ansi_colors_stderr) {
        inline else => |colors| {
            return client.throw(globalThis, signature, Output.prettyFmt("\n\n" ++ fmt ++ "\n", colors), .{
                expected_args_js_array.toFmt(&formatter.val),
                list_formatter,
                calls_count,
            });
        },
    }
}

fn getFirstInvocationOrder(globalThis: *JSGlobalObject, value: JSValue): bun.JSError!(f64?) {
    const mock_obj = (value.get(globalThis, "mock")?) ?? .js_undefined;
    if (!mock_obj.isObject()) return null;
    const order = (mock_obj.get(globalThis, "invocationCallOrder")?) ?? .js_undefined;
    if (!order.jsType().isArray()) return null;
    const len: u32 = @truncate(order.getLength(globalThis)?);
    if (len == 0) return null;
    const first = order.getDirectIndex(globalThis, 0);
    return first.toNumber(globalThis)?;
}

pub fn toHaveBeenCalledBefore(client: *Expect, globalThis: *JSGlobalObject, callframe: *CallFrame): bun.JSError!JSValue {
    jsc.markBinding(@src());
    const thisValue = callframe.this();
    const args_pair = callframe.argumentsAsArray(2);
    const other = args_pair[0];
    const fail_if_no_first = args_pair[1];
    defer client.postMatch(globalThis);
    const value: JSValue = client.getValue(globalThis, thisValue, "toHaveBeenCalledBefore", "<green>expected<r>")?;

    client.incrementExpectCallCounter();

    const calls = bun.cpp.JSMockFunction__getCalls(globalThis, value)?;
    if (!calls.jsType().isArray()) {
        let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
        return client.throw(globalThis, comptime getSignature("toHaveBeenCalledBefore", "<green>expected<r>", false), "\n\nMatcher error: <red>received<r> value must be a mock function\nReceived: {f}", .{ value.toFmt(&formatter.val) });
    }
    const other_calls = bun.cpp.JSMockFunction__getCalls(globalThis, other)?;
    if (!other_calls.jsType().isArray()) {
        let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
        return client.throw(globalThis, comptime getSignature("toHaveBeenCalledBefore", "<green>expected<r>", false), "\n\nMatcher error: <green>expected<r> value must be a mock function\nExpected: {f}", .{ other.toFmt(&formatter.val) });
    }

    const received_order = getFirstInvocationOrder(globalThis, value)?;
    const expected_order = getFirstInvocationOrder(globalThis, other)?;
    let pass = false;
    if (r := received_order) {
        if (e := expected_order) {
            pass = r < e;
        }
    } else {
        pass = !fail_if_no_first.isUndefined() && !fail_if_no_first.toBoolean();
    }

    if (pass != client.flags.not) return JSValue.js_undefined;

    if (client.flags.not) {
        const not_sig = comptime getSignature("toHaveBeenCalledBefore", "<green>expected<r>", true);
        return client.throw(globalThis, not_sig, "\n\nExpected first call of mock function not to have been before the other mock function\n", .{});
    }
    const sig = comptime getSignature("toHaveBeenCalledBefore", "<green>expected<r>", false);
    return client.throw(globalThis, sig, "\n\nExpected first call of mock function to have been before the other mock function\n", .{});
}

pub fn toHaveBeenCalledAfter(client: *Expect, globalThis: *JSGlobalObject, callframe: *CallFrame): bun.JSError!JSValue {
    jsc.markBinding(@src());
    const thisValue = callframe.this();
    const args_pair = callframe.argumentsAsArray(2);
    const other = args_pair[0];
    const fail_if_no_first = args_pair[1];
    defer client.postMatch(globalThis);
    const value: JSValue = client.getValue(globalThis, thisValue, "toHaveBeenCalledAfter", "<green>expected<r>")?;

    client.incrementExpectCallCounter();

    const calls = bun.cpp.JSMockFunction__getCalls(globalThis, value)?;
    if (!calls.jsType().isArray()) {
        let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
        return client.throw(globalThis, comptime getSignature("toHaveBeenCalledAfter", "<green>expected<r>", false), "\n\nMatcher error: <red>received<r> value must be a mock function\nReceived: {f}", .{ value.toFmt(&formatter.val) });
    }
    const other_calls = bun.cpp.JSMockFunction__getCalls(globalThis, other)?;
    if (!other_calls.jsType().isArray()) {
        let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
        return client.throw(globalThis, comptime getSignature("toHaveBeenCalledAfter", "<green>expected<r>", false), "\n\nMatcher error: <green>expected<r> value must be a mock function\nExpected: {f}", .{ other.toFmt(&formatter.val) });
    }

    const received_order = getFirstInvocationOrder(globalThis, value)?;
    const expected_order = getFirstInvocationOrder(globalThis, other)?;
    let pass = false;
    if (r := received_order) {
        if (e := expected_order) {
            pass = e < r;
        }
    } else {
        pass = !fail_if_no_first.isUndefined() && !fail_if_no_first.toBoolean();
    }

    if (pass != client.flags.not) return JSValue.js_undefined;

    if (client.flags.not) {
        const not_sig = comptime getSignature("toHaveBeenCalledAfter", "<green>expected<r>", true);
        return client.throw(globalThis, not_sig, "\n\nExpected first call of mock function not to have been after the other mock function\n", .{});
    }
    const sig = comptime getSignature("toHaveBeenCalledAfter", "<green>expected<r>", false);
    return client.throw(globalThis, sig, "\n\nExpected first call of mock function to have been after the other mock function\n", .{});
}

import diff_format_mod from "../diff_format.zig";
const DiffFormatter = diff_format_mod.DiffFormatter;

import bun from "bun";
import dom_format from "../../runtime/test_runner/dom_format.zig";
const Output = bun.Output;

const jsc = bun.jsc;
const CallFrame = bun.jsc.CallFrame;
const JSGlobalObject = bun.jsc.JSGlobalObject;
const JSValue = bun.jsc.JSValue;
const mock = bun.jsc.Expect.mock;

const Expect = bun.jsc.Expect.Expect;
const getSignature = Expect.getSignature;

pub struct DeinitGuard<T> {
    val: T,
    ~init() {
        _.val.deinit();
    }
}
