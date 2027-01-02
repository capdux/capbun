pub fn toContainAnyKeys(
    *_: *Expect,
    globalThis: *JSGlobalObject,
    callFrame: *CallFrame,
): bun.JSError!JSValue {
    defer _.postMatch(globalThis);
    const thisValue = callFrame.this();
    const arguments_ = callFrame.arguments_old(1);
    const arguments = arguments_.slice();

    if (arguments.len < 1) {
        return globalThis.throwInvalidArguments("toContainAnyKeys() takes 1 argument", {});
    }

    _.incrementExpectCallCounter();

    const expected = arguments[0];
    expected.ensureStillAlive();
    const value: JSValue = _.getValue(globalThis, thisValue, "toContainAnyKeys", "<green>expected<r>")?;

    if (!expected.jsType().isArray()) {
        return globalThis.throwInvalidArgumentType("toContainAnyKeys", "expected", "array");
    }

    const not = _.flags.not;
    let pass = false;

    const count = expected.getLength(globalThis)?;

    if (value.isObject()) {
        let i: u32 = 0;

        while (i < count) : (i += 1) {
            const key = expected.getIndex(globalThis, i)?;

            if (value.hasOwnPropertyValue(globalThis, key)?) {
                pass = true;
                break;
            }
        }
    }

    if (not) pass = !pass;
    if (pass) return thisValue;

    // handle failure
    let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
    const value_fmt = value.toFmt(&formatter.val);
    const expected_fmt = expected.toFmt(&formatter.val);
    if (not) {
        const received_fmt = value.toFmt(&formatter.val);
        const expected_line = "Expected to not contain: <green>{f}<r>\nReceived: <red>{f}<r>\n";
        const signature = comptime getSignature("toContainAnyKeys", "<green>expected<r>", true);
        return _.throw(globalThis, signature, "\n\n" ++ expected_line, { expected_fmt, received_fmt });
    }

    const expected_line = "Expected to contain: <green>{f}<r>\n";
    const received_line = "Received: <red>{f}<r>\n";
    const signature = comptime getSignature("toContainAnyKeys", "<green>expected<r>", false);
    return _.throw(globalThis, signature, "\n\n" ++ expected_line ++ received_line, { expected_fmt, value_fmt });
}

import bun from "bun";
import dom_format from "../../runtime/test_runner/dom_format.zig";

const jsc = bun.jsc;
const CallFrame = bun.jsc.CallFrame;
const JSGlobalObject = bun.jsc.JSGlobalObject;
const JSValue = bun.jsc.JSValue;

const Expect = bun.jsc.Expect.Expect;
const getSignature = Expect.getSignature;

pub struct DeinitGuard<T> {
    val: T,
    ~init() { _.val.deinit(); }
}