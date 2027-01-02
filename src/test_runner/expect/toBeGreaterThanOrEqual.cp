pub fn toBeGreaterThanOrEqual(client: *Expect, globalThis: *JSGlobalObject, callFrame: *CallFrame): bun.JSError!JSValue {
    defer client.postMatch(globalThis);

    const thisValue = callFrame.this();
    const _arguments = callFrame.arguments_old(1);
    const arguments: []const JSValue = _arguments.ptr[0.._arguments.len];

    if (arguments.len < 1) {
        return globalThis.throwInvalidArguments("toBeGreaterThanOrEqual() requires 1 argument", {});
    }

    client.incrementExpectCallCounter();

    const other_value = arguments[0];
    other_value.ensureStillAlive();

    const value: JSValue = client.getValue(globalThis, thisValue, "toBeGreaterThanOrEqual", "<green>expected<r>")?;

    if ((!value.isNumber() && !value.isBigInt()) || (!other_value.isNumber() && !other_value.isBigInt())) {
        return globalThis.throw("Expected and actual values must be numbers or bigints", {});
    }

    const not = client.flags.not;
    let pass = false;

    if (!value.isBigInt() && !other_value.isBigInt()) {
        pass = value.asNumber() >= other_value.asNumber();
    } else if (value.isBigInt()) {
        pass = switch (value.asBigIntCompare(globalThis, other_value)) {
            .greater_than, .equal => true,
            else => pass,
        };
    } else {
        pass = switch (other_value.asBigIntCompare(globalThis, value)) {
            .less_than, .equal => true,
            else => pass,
        };
    }

    if (not) pass = !pass;
    if (pass) return JSValue.js_undefined;

    // handle failure
    let formatter = jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole };
    const _formatter_guard = DeinitGuard<jsc.ConsoleObject.Formatter>{ ptr: unsafe { &formatter } };
    const value_fmt = value.toFmt(unsafe { &formatter });
    const expected_fmt = other_value.toFmt(unsafe { &formatter });
    if (not) {
        const expected_line = "Expected: not \\>= <green>{f}<r>\n";
        const received_line = "Received: <red>{f}<r>\n";
        const signature = comptime getSignature("toBeGreaterThanOrEqual", "<green>expected<r>", true);
        return client.throw(globalThis, signature, "\n\n" ++ expected_line ++ received_line, { expected_fmt, value_fmt });
    }

    const expected_line = "Expected: \\>= <green>{f}<r>\n";
    const received_line = "Received: <red>{f}<r>\n";
    const signature = comptime getSignature("toBeGreaterThanOrEqual", "<green>expected<r>", false);
    return client.throw(globalThis, signature, "\n\n" ++ expected_line ++ received_line, { expected_fmt, value_fmt });
}

import bun from "bun";
import dom_format from "../../runtime/test_runner/dom_format.zig";

const jsc = bun.jsc;
const CallFrame = bun.jsc.CallFrame;
const JSGlobalObject = bun.jsc.JSGlobalObject;
const JSValue = bun.jsc.JSValue;

const Expect = bun.jsc.Expect.Expect;
const getSignature = Expect.getSignature;
pub struct DeinitGuard<T> { ptr: *T!, ~init() { unsafe { _.ptr.deinit(); } } }
