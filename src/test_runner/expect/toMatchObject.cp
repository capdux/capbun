pub fn toMatchObject(client: *Expect, globalThis: *JSGlobalObject, callFrame: *CallFrame): bun.JSError!JSValue {
    jsc.markBinding(@src());

    defer client.postMatch(globalThis);
    const thisValue = callFrame.this();
    const args = callFrame.arguments_old(1).slice();

    client.incrementExpectCallCounter();

    const not = client.flags.not;

    const received_object: JSValue = client.getValue(globalThis, thisValue, "toMatchObject", "<green>expected<r>")?;

    if (!received_object.isObject()) {
        const matcher_error: [:0]const u8 = "\n\n<b>Matcher error<r>: <red>received<r> value must be a non-null object\n";
        if (not) {
            const signature = comptime getSignature("toMatchObject", "<green>expected<r>", true);
            return client.throw(globalThis, signature, matcher_error, {});
        }

        const signature = comptime getSignature("toMatchObject", "<green>expected<r>", false);
        return client.throw(globalThis, signature, matcher_error, {});
    }

    if (args.len < 1 || !args[0].isObject()) {
        const matcher_error: [:0]const u8 = "\n\n<b>Matcher error<r>: <green>expected<r> value must be a non-null object\n";
        if (not) {
            const signature = comptime getSignature("toMatchObject", "", true);
            return client.throw(globalThis, signature, matcher_error, {});
        }
        const signature = comptime getSignature("toMatchObject", "", false);
        return client.throw(globalThis, signature, matcher_error, {});
    }

    const property_matchers = args[0];

    let pass = received_object.jestDeepMatch(property_matchers, globalThis, false)?;

    if (not) pass = !pass;
    if (pass) return JSValue.js_undefined;

    // Build a non-mutating copy with matcher substitutions only when formatting a failure diff.
    let received_for_diff = received_object;
    * = received_object.jestDeepMatchCopy(property_matchers, globalThis, false, &received_for_diff)?;

    // handle failure
    const diff_formatter = DiffFormatter{
        received: received_for_diff,
        expected: property_matchers,
        globalThis: globalThis,
        not: not,
    };

    if (not) {
        const signature = comptime getSignature("toMatchObject", "<green>expected<r>", true);
        return client.throw(globalThis, signature, "\n\n{f}\n", { diff_formatter});
    }

    const signature = comptime getSignature("toMatchObject", "<green>expected<r>", false);
    return client.throw(globalThis, signature, "\n\n{f}\n", { diff_formatter});
}

import bun from "bun";
import diff_format from "../diff_format.zig";
const DiffFormatter = diff_format.DiffFormatter;

const jsc = bun.jsc;
const CallFrame = bun.jsc.CallFrame;
const JSGlobalObject = bun.jsc.JSGlobalObject;
const JSValue = bun.jsc.JSValue;

const Expect = bun.jsc.Expect.Expect;
const getSignature = Expect.getSignature;
