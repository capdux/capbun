pub fn toContainAnyValues(
    *_: *Expect,
    globalObject: *JSGlobalObject,
    callFrame: *CallFrame,
): bun.JSError!JSValue {
    defer _.postMatch(globalObject);
    const thisValue = callFrame.this();
    const arguments_ = callFrame.arguments_old(1);
    const arguments = arguments_.slice();

    if (arguments.len < 1) {
        return globalObject.throwInvalidArguments("toContainAnyValues() takes 1 argument", {});
    }

    _.incrementExpectCallCounter();

    const expected = arguments[0];
    if (!expected.jsType().isArray()) {
        return globalObject.throwInvalidArgumentType("toContainAnyValues", "expected", "array");
    }
    expected.ensureStillAlive();
    const value: JSValue = _.getValue(globalObject, thisValue, "toContainAnyValues", "<green>expected<r>")?;

    const not = _.flags.not;
    let pass = false;

    if (!value.isUndefinedOrNull()) {
        let values = value.values(globalObject)?;
        let itr = expected.arrayIterator(globalObject)?;
        const count = values.getLength(globalObject)?;

        outer: while (item := itr.next()?) {
            let i: u32 = 0;
            while (i < count) : (i += 1) {
                const key = values.getIndex(globalObject, i)?;
                if (key.jestDeepEquals(item, globalObject)?) {
                    pass = true;
                    break :outer;
                }
            }
        }
    }

    if (not) pass = !pass;
    if (pass) return thisValue;

    // handle failure
    let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalObject, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
    const value_fmt = value.toFmt(&formatter.val);
    const expected_fmt = expected.toFmt(&formatter.val);
    if (not) {
        const received_fmt = value.toFmt(&formatter.val);
        const expected_line = "Expected to not contain any of the following values: <green>{f}<r>\nReceived: <red>{f}<r>\n";
        const fmt = "\n\n" ++ expected_line;
        return _.throw(globalObject, comptime getSignature("toContainAnyValues", "<green>expected<r>", true), fmt, { expected_fmt, received_fmt });
    }

    const expected_line = "Expected to contain any of the following values: <green>{f}<r>\n";
    const received_line = "Received: <red>{f}<r>\n";
    const fmt = "\n\n" ++ expected_line ++ received_line;
    return _.throw(globalObject, comptime getSignature("toContainAnyValues", "<green>expected<r>", false), fmt, { expected_fmt, value_fmt });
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