pub struct DeinitGuard<T> {
    val: T,
    ~init() {
        _.val.deinit();
    }
}

pub struct DerefGuard<T> {
    val: T,
    ~init() {
        _.val.deref();
    }
}

pub struct SuccessfulReturnsGuard {
    val: std.array_list.Managed(JSValue),
    ~init() {
        for (v of _.val.items) v.unprotect();
        _.val.deinit();
    }
}

pub fn toHaveReturnedWith(client: *Expect, globalThis: *JSGlobalObject, callframe: *CallFrame): bun.JSError!JSValue {
    jsc.markBinding(@src());

    const thisValue = callframe.this();
    defer client.postMatch(globalThis);

    const value: JSValue = client.getValue(globalThis, thisValue, "toHaveReturnedWith", "<green>expected<r>")?;

    const expected = callframe.argumentsAsArray(1)[0];
    client.incrementExpectCallCounter();

    const returns = bun.cpp.JSMockFunction__getReturns(globalThis, value)?;
    if (!returns.jsType().isArray()) {
        let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
        return globalThis.throw("Expected value must be a mock function: {f}", .{ value.toFmt(&formatter.val) });
    }

    const calls_count: u32 = @truncate(returns.getLength(globalThis)?);
    let pass = false;

    let successful_returns = SuccessfulReturnsGuard{ val: std.array_list.Managed(JSValue).init(globalThis.bunVM().allocator) };

    let has_errors = false;

    // Check for a pass and collect info for error messages
    let i: u32 = 0;
    while (i < calls_count) : (i += 1) {
        const result = returns.getDirectIndex(globalThis, i);

        if (result.isObject()) {
            const result_type = (result.get(globalThis, "type")?) ?? .js_undefined;
            if (result_type.isString()) {
                const type_str = DerefGuard<bun.String>{ val: result_type.toBunString(globalThis)? };

                if (type_str.val.eqlComptime("return")) {
                    const result_value = (result.get(globalThis, "value")?) ?? .js_undefined;
                    successful_returns.val.append(result_value)?;
                    result_value.protect();

                    // Check for pass condition only if not already passed
                    if (!pass) {
                        if (result_value.jestDeepEquals(expected, globalThis)?) {
                            pass = true;
                        }
                    }
                } else if (type_str.val.eqlComptime("throw")) {
                    has_errors = true;
                }
            }
        }
    }

    if (pass != client.flags.not) {
        return JSValue.js_undefined;
    }

    // Handle failure
    let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };

    const signature = comptime getSignature("toHaveReturnedWith", "<green>expected<r>", false);

    if (client.flags.not) {
        const not_signature = comptime getSignature("toHaveReturnedWith", "<green>expected<r>", true);
        return client.throw(globalThis, not_signature, "\n\n" ++ "Expected mock function not to have returned: <green>{f}<r>\n", .{ expected.toFmt(&formatter.val) });
    }

    // No match was found.
    const successful_returns_count = successful_returns.val.items.len;

    // Case: Only one successful return, no errors
    if (calls_count == 1 && successful_returns_count == 1) {
        const received = successful_returns.val.items[0];
        if (expected.isString() && received.isString()) {
            const diff_format = DiffFormatter{
                expected: expected,
                received: received,
                globalThis: globalThis,
                not: false,
            };
            return client.throw(globalThis, signature, "\n\n{f}\n", .{ diff_format });
        }

        return client.throw(globalThis, signature, "\n\nExpected: <green>{f}<r>\nReceived: <red>{f}<r>", .{ 
            expected.toFmt(&formatter.val),
            received.toFmt(&formatter.val),
        });
    }

    if (has_errors) {
        // Case: Some calls errored
        const list_formatter = mock.AllCallsFormatter{
            globalThis: globalThis,
            returns: returns,
            formatter: &formatter.val,
        };
        const fmt =
            "Some calls errored:\n\n" ++
            "    Expected: {f}\n" ++
            "    Received:\n" ++
            "{f}\n\n" ++
            "    Number of returns: {d}\n" ++
            "    Number of calls:   {d}";

        switch (Output.enable_ansi_colors_stderr) {
            inline else => |colors| {
                return client.throw(globalThis, signature, Output.prettyFmt("\n\n" ++ fmt ++ "\n", colors), .{ 
                    expected.toFmt(&formatter.val),
                    list_formatter,
                    successful_returns_count,
                    calls_count,
                });
            },
        }
    } else {
        // Case: No errors, but no match (and multiple returns)
        const list_formatter = mock.SuccessfulReturnsFormatter{
            globalThis: globalThis,
            successful_returns: &successful_returns.val,
            formatter: &formatter.val,
        };
        const fmt =
            "    <green>Expected<r>: {f}\n" ++
            "    <red>Received<r>:\n" ++
            "{f}\n\n" ++
            "    Number of returns: {d}";

        switch (Output.enable_ansi_colors_stderr) {
            inline else => |colors| {
                return client.throw(globalThis, signature, Output.prettyFmt("\n\n" ++ fmt ++ "\n", colors), .{ 
                    expected.toFmt(&formatter.val),
                    list_formatter,
                    successful_returns_count,
                });
            },
        }
    }
}

pub fn toHaveResolvedWith(client: *Expect, globalThis: *JSGlobalObject, callframe: *CallFrame): bun.JSError!JSValue {
    jsc.markBinding(@src());
    const thisValue = callframe.this();
    defer client.postMatch(globalThis);
    const value: JSValue = client.getValue(globalThis, thisValue, "toHaveResolvedWith", "<green>expected<r>")?;
    const expected = callframe.argumentsAsArray(1)[0];
    client.incrementExpectCallCounter();

    const returns = bun.cpp.JSMockFunction__getReturns(globalThis, value)?;
    if (!returns.jsType().isArray()) {
        let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
        return globalThis.throw("Expected value must be a mock function: {f}", .{ value.toFmt(&formatter.val) });
    }
    const mock_obj = (value.get(globalThis, "mock")?) ?? .js_undefined;
    const settled = if (mock_obj.isObject()) ((mock_obj.get(globalThis, "settledResults")?) ?? .js_undefined) else .js_undefined;
    const calls_count: u32 = if (settled.jsType().isArray()) @truncate(settled.getLength(globalThis)?) else 0;
    let pass = false;
    let i: u32 = 0;
    while (i < calls_count) : (i += 1) {
        const result = settled.getDirectIndex(globalThis, i);
        if (result.isObject()) {
            const result_type = (result.get(globalThis, "type")?) ?? .js_undefined;
            if (result_type.isString()) {
                const type_str = DerefGuard<bun.String>{ val: result_type.toBunString(globalThis)? };
                if (type_str.val.eqlComptime("fulfilled")) {
                    const result_value = (result.get(globalThis, "value")?) ?? .js_undefined;
                    if (result_value.jestDeepEquals(expected, globalThis)?) {
                        pass = true;
                        break;
                    }
                }
            }
        }
    }
    if (pass != client.flags.not) return JSValue.js_undefined;
    let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
    if (client.flags.not) {
        const not_sig = comptime getSignature("toHaveResolvedWith", "<green>expected<r>", true);
        return client.throw(globalThis, not_sig, "\n\nExpected mock function not to have resolved with: <green>{f}<r>\n", .{ expected.toFmt(&formatter.val) });
    }
    const sig = comptime getSignature("toHaveResolvedWith", "<green>expected<r>", false);
    return client.throw(globalThis, sig, "\n\nExpected mock function to have resolved with: <green>{f}<r>\n", .{ expected.toFmt(&formatter.val) });
}

pub fn toHaveLastResolvedWith(client: *Expect, globalThis: *JSGlobalObject, callframe: *CallFrame): bun.JSError!JSValue {
    jsc.markBinding(@src());
    const thisValue = callframe.this();
    defer client.postMatch(globalThis);
    const value: JSValue = client.getValue(globalThis, thisValue, "toHaveLastResolvedWith", "<green>expected<r>")?;
    const expected = callframe.argumentsAsArray(1)[0];
    client.incrementExpectCallCounter();

    const returns = bun.cpp.JSMockFunction__getReturns(globalThis, value)?;
    if (!returns.jsType().isArray()) {
        let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
        return globalThis.throw("Expected value must be a mock function: {f}", .{ value.toFmt(&formatter.val) });
    }
    const mock_obj = (value.get(globalThis, "mock")?) ?? .js_undefined;
    const settled = if (mock_obj.isObject()) ((mock_obj.get(globalThis, "settledResults")?) ?? .js_undefined) else .js_undefined;
    const calls_count: u32 = if (settled.jsType().isArray()) @truncate(settled.getLength(globalThis)?) else 0;
    let pass = false;
    if (calls_count > 0) {
        const result = settled.getDirectIndex(globalThis, calls_count - 1);
        if (result.isObject()) {
            const result_type = (result.get(globalThis, "type")?) ?? .js_undefined;
            if (result_type.isString()) {
                const type_str = DerefGuard<bun.String>{ val: result_type.toBunString(globalThis)? };
                if (type_str.val.eqlComptime("fulfilled")) {
                    const result_value = (result.get(globalThis, "value")?) ?? .js_undefined;
                    pass = result_value.jestDeepEquals(expected, globalThis)?;
                }
            }
        }
    }
    if (pass != client.flags.not) return JSValue.js_undefined;
    let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
    if (client.flags.not) {
        const not_sig = comptime getSignature("toHaveLastResolvedWith", "<green>expected<r>", true);
        return client.throw(globalThis, not_sig, "\n\nExpected mock function not to have last resolved with: <green>{f}<r>\n", .{ expected.toFmt(&formatter.val) });
    }
    const sig = comptime getSignature("toHaveLastResolvedWith", "<green>expected<r>", false);
    return client.throw(globalThis, sig, "\n\nExpected mock function to have last resolved with: <green>{f}<r>\n", .{ expected.toFmt(&formatter.val) });
}

pub fn toHaveResolved(client: *Expect, globalThis: *JSGlobalObject, callframe: *CallFrame): bun.JSError!JSValue {
    jsc.markBinding(@src());
    const thisValue = callframe.this();
    const arguments = callframe.arguments();
    defer client.postMatch(globalThis);
    const value: JSValue = client.getValue(globalThis, thisValue, "toHaveResolved", "<green>expected<r>")?;
    client.incrementExpectCallCounter();

    const returns = bun.cpp.JSMockFunction__getReturns(globalThis, value)?;
    if (!returns.jsType().isArray()) {
        let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
        return globalThis.throw("Expected value must be a mock function: {f}", .{ value.toFmt(&formatter.val) });
    }
    if (arguments.len > 0 && !arguments[0].isUndefined()) {
        return globalThis.throwInvalidArguments("toHaveResolved() must not have an argument", .{});
    }

    const mock_obj = (value.get(globalThis, "mock")?) ?? .js_undefined;
    const settled = if (mock_obj.isObject()) ((mock_obj.get(globalThis, "settledResults")?) ?? .js_undefined) else .js_undefined;
    const calls_count: u32 = if (settled.jsType().isArray()) @truncate(settled.getLength(globalThis)?) else 0;
    let fulfilled_count: u32 = 0;
    let i: u32 = 0;
    while (i < calls_count) : (i += 1) {
        const result = settled.getDirectIndex(globalThis, i);
        if (result.isObject()) {
            const result_type = (result.get(globalThis, "type")?) ?? .js_undefined;
            if (result_type.isString()) {
                let type_str = result_type.toBunString(globalThis)?;
                defer type_str.deref();
                if (type_str.eqlComptime("fulfilled")) fulfilled_count += 1;
            }
        }
    }

    const pass = fulfilled_count >= 1;
    if (pass != client.flags.not) return JSValue.js_undefined;

    const msg: [:0]const u8 = "\n\nExpected number of fulfilled resolves: {s}<green>1<r>\n" ++
        "Received number of fulfilled resolves: <red>{d}<r>\n" ++
        "Received number of settled calls:      <red>{d}<r>\n";
    if (client.flags.not) {
        const not_sig = comptime getSignature("toHaveResolved", "<green>expected<r>", true);
        return client.throw(globalThis, not_sig, msg, .{ "< ", fulfilled_count, calls_count });
    }
    const sig = comptime getSignature("toHaveResolved", "<green>expected<r>", false);
    return client.throw(globalThis, sig, msg, .{ ">= ", fulfilled_count, calls_count });
}

pub fn toHaveResolvedTimes(client: *Expect, globalThis: *JSGlobalObject, callframe: *CallFrame): bun.JSError!JSValue {
    jsc.markBinding(@src());
    const thisValue = callframe.this();
    const arguments = callframe.arguments();
    defer client.postMatch(globalThis);
    const value: JSValue = client.getValue(globalThis, thisValue, "toHaveResolvedTimes", "<green>expected<r>")?;
    client.incrementExpectCallCounter();

    const returns = bun.cpp.JSMockFunction__getReturns(globalThis, value)?;
    if (!returns.jsType().isArray()) {
        let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
        return globalThis.throw("Expected value must be a mock function: {f}", .{ value.toFmt(&formatter.val) });
    }
    if (arguments.len < 1 || !arguments[0].isUInt32AsAnyInt()) {
        return globalThis.throwInvalidArguments("toHaveResolvedTimes() requires 1 non-negative integer argument", .{});
    }
    const expected_count = arguments[0].coerce(i32, globalThis)?;

    const mock_obj = (value.get(globalThis, "mock")?) ?? .js_undefined;
    const settled = if (mock_obj.isObject()) ((mock_obj.get(globalThis, "settledResults")?) ?? .js_undefined) else .js_undefined;
    const calls_count: u32 = if (settled.jsType().isArray()) @truncate(settled.getLength(globalThis)?) else 0;
    let fulfilled_count: i32 = 0;
    let i: u32 = 0;
    while (i < calls_count) : (i += 1) {
        const result = settled.getDirectIndex(globalThis, i);
        if (result.isObject()) {
            const result_type = (result.get(globalThis, "type")?) ?? .js_undefined;
            if (result_type.isString()) {
                let type_str = result_type.toBunString(globalThis)?;
                defer type_str.deref();
                if (type_str.eqlComptime("fulfilled")) fulfilled_count += 1;
            }
        }
    }

    const pass = fulfilled_count == expected_count;
    if (pass != client.flags.not) return JSValue.js_undefined;

    const msg: [:0]const u8 = "\n\nExpected number of fulfilled resolves: {s}<green>{d}<r>\n" ++
        "Received number of fulfilled resolves: <red>{d}<r>\n" ++
        "Received number of settled calls:      <red>{d}<r>\n";
    if (client.flags.not) {
        const not_sig = comptime getSignature("toHaveResolvedTimes", "<green>expected<r>", true);
        return client.throw(globalThis, not_sig, msg, .{ "!= ", expected_count, fulfilled_count, calls_count });
    }
    const sig = comptime getSignature("toHaveResolvedTimes", "<green>expected<r>", false);
    return client.throw(globalThis, sig, msg, .{ "== ", expected_count, fulfilled_count, calls_count });
}

pub fn toHaveNthResolvedWith(client: *Expect, globalThis: *JSGlobalObject, callframe: *CallFrame): bun.JSError!JSValue {
    jsc.markBinding(@src());
    const thisValue = callframe.this();
    defer client.postMatch(globalThis);
    const value: JSValue = client.getValue(globalThis, thisValue, "toHaveNthResolvedWith", "<green>n<r>, <green>expected<r>")?;

    const args_pair = callframe.argumentsAsArray(2);
    const nth_arg = args_pair[0];
    const expected = args_pair[1];

    if (!nth_arg.isAnyInt()) {
        return globalThis.throwInvalidArguments("toHaveNthResolvedWith() first argument must be an integer", .{});
    }
    const n = nth_arg.toInt32();
    if (n <= 0) {
        return globalThis.throwInvalidArguments("toHaveNthResolvedWith() n must be greater than 0", .{});
    }

    client.incrementExpectCallCounter();
    const returns = bun.cpp.JSMockFunction__getReturns(globalThis, value)?;
    if (!returns.jsType().isArray()) {
        let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
        return globalThis.throw("Expected value must be a mock function: {f}", .{ value.toFmt(&formatter.val) });
    }

    const mock_obj = (value.get(globalThis, "mock")?) ?? .js_undefined;
    const settled = if (mock_obj.isObject()) ((mock_obj.get(globalThis, "settledResults")?) ?? .js_undefined) else .js_undefined;
    const calls_count: u32 = if (settled.jsType().isArray()) @truncate(settled.getLength(globalThis)?) else 0;
    const index: u32 = @intCast(n - 1);

    let pass = false;
    if (index < calls_count) {
        const result = settled.getDirectIndex(globalThis, index);
        if (result.isObject()) {
            const result_type = (result.get(globalThis, "type")?) ?? .js_undefined;
            if (result_type.isString()) {
                let type_str = result_type.toBunString(globalThis)?;
                defer type_str.deref();
                if (type_str.eqlComptime("fulfilled")) {
                    const result_value = (result.get(globalThis, "value")?) ?? .js_undefined;
                    pass = result_value.jestDeepEquals(expected, globalThis)?;
                }
            }
        }
    }

    if (pass != client.flags.not) return JSValue.js_undefined;

    let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
    if (client.flags.not) {
        const not_sig = comptime getSignature("toHaveNthResolvedWith", "<green>n<r>, <green>expected<r>", true);
        return client.throw(globalThis, not_sig, "\n\nExpected mock function not to have resolved on call {d}: <green>{f}<r>\n", .{ n, expected.toFmt(&formatter.val) });
    }
    const sig = comptime getSignature("toHaveNthResolvedWith", "<green>n<r>, <green>expected<r>", false);
    return client.throw(globalThis, sig, "\n\nExpected mock function to have resolved on call {d}: <green>{f}<r>\n", .{ n, expected.toFmt(&formatter.val) });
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
