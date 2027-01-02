pub fn toSatisfy(client: *Expect, globalThis: *JSGlobalObject, callFrame: *CallFrame): bun.JSError!JSValue {
    defer client.postMatch(globalThis);

    const thisValue = callFrame.this();
    const arguments_ = callFrame.arguments_old(1);
    const arguments = arguments_.slice();

    if (arguments.len < 1) {
        return globalThis.throwInvalidArguments("toSatisfy() requires 1 argument", .{});
    }

    client.incrementExpectCallCounter();

    const predicate = arguments[0];
    predicate.ensureStillAlive();

    if (!predicate.isCallable()) {
        return globalThis.throw("toSatisfy() argument must be a function", .{});
    }

    const value = client.getValue(globalThis, thisValue, "toSatisfy", "<green>expected<r>")?;
    value.ensureStillAlive();

    const result = predicate.call(globalThis, .js_undefined, &.{ value })?;

    const not = client.flags.not;
    const pass = (result.isBoolean() && result.toBoolean()) != not;

    if (pass) {
        if (client.flags.promise != .none) {
            return jsc.JSPromise.resolvedPromiseValue(globalThis, JSValue.js_undefined);
        }
        return JSValue.js_undefined;
    }

    let formatter = jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole };
    const _formatter_guard = DeinitGuard<jsc.ConsoleObject.Formatter>{ ptr: unsafe { &formatter } };

    if (not) {
        const signature = comptime getSignature("toSatisfy", "<green>expected<r>", true);
        return client.throw(globalThis, signature, "\n\nExpected: not <green>{f}<r>\n", .{ predicate.toFmt(&formatter) });
    }

    const signature = comptime getSignature("toSatisfy", "<green>expected<r>", false);

    return client.throw(globalThis, signature, "\n\nExpected: <green>{f}<r>\nReceived: <red>{f}<r>\n", .{ 
        predicate.toFmt(&formatter),
        value.toFmt(&formatter),
    });
}

import bun from "bun";
import dom_format from "../../runtime/test_runner/dom_format.zig";
const ZigString = bun.ZigString;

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
