pub fn toContainKey(
    client: *Expect,
    globalThis: *JSGlobalObject,
    callFrame: *CallFrame,
): bun.JSError!JSValue {
    defer client.postMatch(globalThis);
    const thisValue = callFrame.this();
    const arguments_ = callFrame.arguments_old(1);
    const arguments = arguments_.slice();

    client.incrementExpectCallCounter();

    const expected: JSValue = if (arguments.len >= 1) arguments[0] else JSValue.js_undefined;
    expected.ensureStillAlive();
    const value: JSValue = client.getValue(globalThis, thisValue, "toContainKey", "<green>expected<r>")?;
    let formatter = jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole };
    const _formatter_guard = DeinitGuard<jsc.ConsoleObject.Formatter>{ ptr: unsafe { &formatter } };

    const not = client.flags.not;
    if (!value.isObject()) {
        return globalThis.throwInvalidArguments("Expected value must be an object\nReceived: {f}", .{ value.toFmt(&formatter) });
    }

    let pass = value.hasOwnPropertyValue(globalThis, expected)?;

    if (not) pass = !pass;
    if (pass) {
        if (client.flags.promise != .none) {
            return jsc.JSPromise.resolvedPromiseValue(globalThis, JSValue.js_undefined);
        }
        return thisValue;
    }

    // handle failure

    const value_fmt = value.toFmt(&formatter);
    const expected_fmt = expected.toFmt(&formatter);
    if (not) {
        const received_fmt = value.toFmt(&formatter);
        const expected_line = "Expected to not contain: <green>{f}<r>\nReceived: <red>{f}<r>\n";
        const signature = comptime getSignature("toContainKey", "<green>expected<r>", true);
        return client.throw(globalThis, signature, "\n\n" ++ expected_line, .{ expected_fmt, received_fmt });
    }

    const expected_line = "Expected to contain: <green>{f}<r>\n";
    const received_line = "Received: <red>{f}<r>\n";
    const signature = comptime getSignature("toContainKey", "<green>expected<r>", false);
    return client.throw(globalThis, signature, "\n\n" ++ expected_line ++ received_line, .{ expected_fmt, value_fmt });
}

import bun from "bun";
import dom_format from "../../runtime/test_runner/dom_format.zig";

const jsc = bun.jsc;
const CallFrame = bun.jsc.CallFrame;
const JSGlobalObject = bun.jsc.JSGlobalObject;
const JSValue = bun.jsc.JSValue;

const Expect = bun.jsc.Expect.Expect;
const getSignature = Expect.getSignature;

struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.deinit();
    }
}
