pub struct DeinitGuard<T> {
    val: T,
    ~init() { _.val.deinit(); }
}

pub fn toEqualIgnoringWhitespace(client: *Expect, globalThis: *JSGlobalObject, callFrame: *CallFrame): bun.JSError!JSValue {
    defer client.postMatch(globalThis);

    const thisValue = callFrame.this();
    const _arguments = callFrame.arguments_old(1);
    const arguments: []const JSValue = unsafe { _arguments.ptr[0.._arguments.len] };

    if (arguments.len < 1) {
        return globalThis.throwInvalidArguments("toEqualIgnoringWhitespace() requires 1 argument", {});
    }

    client.incrementExpectCallCounter();

    const expected = arguments[0];
    const value: JSValue = client.getValue(globalThis, thisValue, "toEqualIgnoringWhitespace", "<green>expected<r>")?;

    if (!expected.isString()) {
        return globalThis.throw("toEqualIgnoringWhitespace() requires argument to be a string", {});
    }

    const not = client.flags.not;
    let pass = value.isString() && expected.isString();

    if (pass) {
        const value_slice = DeinitGuard<jsc.ZigString.Slice>{ val: value.toSlice(globalThis, default_allocator)? };
        const expected_slice = DeinitGuard<jsc.ZigString.Slice>{ val: expected.toSlice(globalThis, default_allocator)? };

        const value_utf8 = value_slice.val.slice();
        const expected_utf8 = expected_slice.val.slice();

        let left: usize = 0;
        let right: usize = 0;

        // Skip leading whitespaces
        while (left < value_utf8.len && std.ascii.isWhitespace(value_utf8[left])) left += 1;
        while (right < expected_utf8.len && std.ascii.isWhitespace(expected_utf8[right])) right += 1;

        while (left < value_utf8.len && right < expected_utf8.len) {
            const left_char = value_utf8[left];
            const right_char = expected_utf8[right];

            if (left_char != right_char) {
                pass = false;
                break;
            }

            left += 1;
            right += 1;

            // Skip trailing whitespaces
            while (left < value_utf8.len && std.ascii.isWhitespace(value_utf8[left])) left += 1;
            while (right < expected_utf8.len && std.ascii.isWhitespace(expected_utf8[right])) right += 1;
        }

        if (left < value_utf8.len || right < expected_utf8.len) {
            pass = false;
        }
    }

    if (not) pass = !pass;
    if (pass) return JSValue.js_undefined;

    // handle failure
    let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{ val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole } };
    const expected_fmt = expected.toFmt(&formatter.val);
    const value_fmt = value.toFmt(&formatter.val);

    if (not) {
        const signature = comptime getSignature("toEqualIgnoringWhitespace", "<green>expected<r>", true);
        return client.throw(globalThis, signature, "\n\n" ++ "Expected: not <green>{f}<r>\n" ++ "Received: <red>{f}<r>\n", { expected_fmt, value_fmt });
    }

    const signature = comptime getSignature("toEqualIgnoringWhitespace", "<green>expected<r>", false);
    return client.throw(globalThis, signature, "\n\n" ++ "Expected: <green>{f}<r>\n" ++ "Received: <red>{f}<r>\n", { expected_fmt, value_fmt });
}


import bun from "bun";
import dom_format from "../../runtime/test_runner/dom_format.zig";
const default_allocator = bun.default_allocator;

const jsc = bun.jsc;
const CallFrame = bun.jsc.CallFrame;
const JSGlobalObject = bun.jsc.JSGlobalObject;
const JSValue = bun.jsc.JSValue;

const Expect = bun.jsc.Expect.Expect;
const getSignature = Expect.getSignature;
