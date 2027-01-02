pub fn toBeObject(client: *Expect, globalThis: *JSGlobalObject, callFrame: *CallFrame): bun.JSError!JSValue {
    defer client.postMatch(globalThis);

    const thisValue = callFrame.this();
    const value: JSValue = client.getValue(globalThis, thisValue, "toBeObject", "")?;

    client.incrementExpectCallCounter();

    const not = client.flags.not;
    const pass = value.isObject() != not;

    if (pass) return thisValue;

    let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
    const received = value.toFmt(&formatter.val);

    if (not) {
        const signature = comptime getSignature("toBeObject", "", true);
        return client.throw(globalThis, signature, "\n\nExpected value <b>not<r> to be an object" ++ "\n\nReceived: <red>{f}<r>\n", { received});
    }

    const signature = comptime getSignature("toBeObject", "", false);
    return client.throw(globalThis, signature, "\n\nExpected value to be an object" ++ "\n\nReceived: <red>{f}<r>\n", { received});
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