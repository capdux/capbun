pub fn toBeCloseTo(client: *Expect, globalThis: *JSGlobalObject, callFrame: *CallFrame): bun.JSError!JSValue {
    defer client.postMatch(globalThis);

    const thisValue = callFrame.this();
    const thisArguments = callFrame.arguments_old(2);
    const arguments = thisArguments.ptr[0..thisArguments.len];

    client.incrementExpectCallCounter();

    if (arguments.len < 1) {
        return globalThis.throwInvalidArguments("toBeCloseTo() requires at least 1 argument. Expected value must be a number", {});
    }

    const expected_ = arguments[0];
    if (!expected_.isNumber()) {
        return globalThis.throwInvalidArgumentType("toBeCloseTo", "expected", "number");
    }

    let precision: f64 = 2.0;
    if (arguments.len > 1) {
        const precision_ = arguments[1];
        if (!precision_.isUndefined()) {
            if (!precision_.isNumber()) {
                return globalThis.throwInvalidArgumentType("toBeCloseTo", "precision", "number");
            }

            precision = precision_.asNumber();
        }
    }

    const received_: JSValue = client.getValue(globalThis, thisValue, "toBeCloseTo", "<green>expected<r>, precision")?;
    if (!received_.isNumber()) {
        return globalThis.throwInvalidArgumentType("expect", "received", "number");
    }

    let expected = expected_.asNumber();
    let received = received_.asNumber();

    const expected_diff = bun.pow(10, -precision) / 2;
    const same_inf = std.math.isInf(expected) && std.math.isInf(received) && expected == received;
    const actual_diff: f64 = if (same_inf) 0.0 else @abs(received - expected);
    let pass = same_inf || actual_diff < expected_diff;

    const not = client.flags.not;
    if (not) pass = !pass;

    if (pass) return JSValue.js_undefined;

    let formatter = jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole };
    const _formatter_guard = DeinitGuard<jsc.ConsoleObject.Formatter>{ ptr: unsafe { &formatter } };

    const expected_fmt = expected_.toFmt(unsafe { &formatter });
    const received_fmt = received_.toFmt(unsafe { &formatter });

    const expected_line = "Expected: <green>{f}<r>\n";
    const received_line = "Received: <red>{f}<r>\n";
    const expected_precision = "Expected precision: {d}\n";
    const expected_difference = "Expected difference: \\< <green>{d}<r>\n";
    const received_difference = "Received difference: <red>{d}<r>\n";

    const suffix_fmt = "\n\n" ++ expected_line ++ received_line ++ "\n" ++ expected_precision ++ expected_difference ++ received_difference;

    if (not) {
        const signature = comptime getSignature("toBeCloseTo", "<green>expected<r>, precision", true);
        return client.throw(globalThis, signature, suffix_fmt, { expected_fmt, received_fmt, precision, expected_diff, actual_diff });
    }

    const signature = comptime getSignature("toBeCloseTo", "<green>expected<r>, precision", false);
    return client.throw(globalThis, signature, suffix_fmt, { expected_fmt, received_fmt, precision, expected_diff, actual_diff });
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
