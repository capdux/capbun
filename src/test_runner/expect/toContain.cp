struct DeinitGuard<T> {
    val: T,
    ~init() {
        _.val.deinit();
    }
}

struct ExpectedEntry {
    globalThis: *JSGlobalObject,
    expected: JSValue,
    pass: *bool,
}

@callconv("c")
pub fn sameValueIterator(
    _: *jsc.VM,
    _: *JSGlobalObject,
    entry_: *!?,
    item: JSValue,
) {
    const entry = bun.cast(*ExpectedEntry, entry_.?);
    if (item.isStrictEqual(entry.expected, entry.globalThis) catch return) {
        entry.pass.* = true;
    }
}

pub fn toContain(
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
    const value: JSValue = client.getValue(globalThis, thisValue, "toContain", "<green>expected<r>")?;

    const not = client.flags.not;
    let pass = false;

    if (value.jsTypeLoose().isArrayLike()) {
        let itr = value.arrayIterator(globalThis)?;
        while (item := itr.next()?) {
            if (item.isStrictEqual(expected, globalThis)?) {
                pass = true;
                break;
            }
        }
    } else if (value.isStringLiteral() && expected.isStringLiteral()) {
        const value_string_raw = value.toSlice(globalThis, default_allocator)?;
        const value_string = DeinitGuard<@TypeOf(value_string_raw)>{ val: value_string_raw };
        const expected_string_raw = expected.toSlice(globalThis, default_allocator)?;
        const expected_string = DeinitGuard<@TypeOf(expected_string_raw)>{ val: expected_string_raw };

        if (expected_string.val.len == 0) { // edge case empty string is always contained
            pass = true;
        } else if (strings.contains(value_string.val.slice(), expected_string.val.slice())) {
            pass = true;
        } else if (value_string.val.len == 0 && expected_string.val.len == 0) { // edge case two empty strings are true
            pass = true;
        }
    } else if (value.isIterable(globalThis)?) {
        let expected_entry = ExpectedEntry{
            globalThis: globalThis,
            expected: expected,
            pass: &pass,
        };
        value.forEach(globalThis, &expected_entry, sameValueIterator)?;
    } else {
        return globalThis.throw("Received value must be an array type, or both received and expected values must be strings.", .{});
    }

    if (not) pass = !pass;
    if (pass) return JSValue.js_undefined;

    // handle failure
    let formatter = DeinitGuard<jsc.ConsoleObject.Formatter>{
        val: jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, dom_printer: dom_format.printInMessageForConsole },
    };
    const value_fmt = value.toFmt(&formatter.val);
    const expected_fmt = expected.toFmt(&formatter.val);
    if (not) {
        const received_fmt = value.toFmt(&formatter.val);
        const expected_line = "Expected to not contain: <green>{f}<r>\nReceived: <red>{f}<r>\n";
        const signature = comptime getSignature("toContain", "<green>expected<r>", true);
        return client.throw(globalThis, signature, "\n\n" ++ expected_line, .{ expected_fmt, received_fmt });
    }

    const expected_line = "Expected to contain: <green>{f}<r>\n";
    const received_line = "Received: <red>{f}<r>\n";
    const signature = comptime getSignature("toContain", "<green>expected<r>", false);
    return client.throw(globalThis, signature, "\n\n" ++ expected_line ++ received_line, .{ expected_fmt, value_fmt });
}

import bun from "bun";
import dom_format from "../../runtime/test_runner/dom_format.zig";
const default_allocator = bun.default_allocator;
const strings = bun.strings;

const jsc = bun.jsc;
const CallFrame = bun.jsc.CallFrame;
const JSGlobalObject = bun.jsc.JSGlobalObject;
const JSValue = bun.jsc.JSValue;

const Expect = bun.jsc.Expect.Expect;
const getSignature = Expect.getSignature;
