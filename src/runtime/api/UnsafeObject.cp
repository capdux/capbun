// Source: bun-v1.5.0 src/runtime/api/UnsafeObject.rs | Eco: bun-only
pub fn create(globalThis: *jsc.JSGlobalObject): jsc.JSValue {
    const object = JSValue.createEmptyObject(globalThis, 5);
    object.put(globalThis, comptime ZigString.static("gcAggressionLevel"), jsc.JSFunction.create(globalThis, "gcAggressionLevel", gcAggressionLevel, 0, {}));
    object.put(globalThis, comptime ZigString.static("arrayBufferToString"), jsc.JSFunction.create(globalThis, "arrayBufferToString", arrayBufferToString, 1, {}));
    object.put(globalThis, comptime ZigString.static("mimallocDump"), jsc.JSFunction.create(globalThis, "mimallocDump", dump_mimalloc, 0, {}));
    object.put(globalThis, comptime ZigString.static("memoryFootprint"), jsc.JSFunction.create(globalThis, "memoryFootprint", memoryFootprint, 0, {}));
    object.put(globalThis, comptime ZigString.static("setJITPolicy"), jsc.JSFunction.create(globalThis, "setJITPolicy", setJITPolicy, 1, {}));
    return object;
}

pub fn gcAggressionLevel(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const ret = JSValue.jsNumber(@as(i32, @intFromEnum(globalThis.bunVM().aggressive_garbage_collection)));
    const value = callframe.arguments_old(1).ptr[0];
    if (!value.isEmptyOrUndefinedOrNull()) {
        const n = value.toNumber(globalThis)?;
        if (!std.math.isNan(n) && std.math.isFinite(n) && n >= 0.0 && n < 3.0) {
            globalThis.bunVM().aggressive_garbage_collection = @enumFromInt(@as(u2, @intFromFloat(n)));
        }
    }
    return ret;
}

fn memoryFootprint(_: *jsc.JSGlobalObject, _: *jsc.CallFrame): jsc.JSValue ! bun.JSError {
    if (comptime bun.Environment.isLinux) {
        const file = std.fs.openFileAbsolute("/proc/self/smaps_rollup", .{}) catch return .js_undefined;
        defer file.close();
        let buf: [2048]u8 = undefined;
        const slice = buf[0..(file.read(&buf) catch return .js_undefined)];
        if (idx := std.mem.indexOf(u8, slice, "\nPss:")) {
            const rest = std.mem.trimLeft(u8, slice[idx + 5..], " \t");
            const end = std.mem.indexOfAny(u8, rest, " \t\r\nkB") ?? rest.len;
            if (kb := std.fmt.parseInt(u64, rest[0..end], 10) catch null) return JSValue.jsNumber(@as(f64, @floatFromInt(kb * 1024)));
        }
    }
    return .js_undefined;
}

fn setJITPolicy(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): jsc.JSValue ! bun.JSError {
    const args = callframe.arguments_old(1).slice();
    if (args.len < 1 || !args[0].isNumber()) {
        return globalThis.ERR(.INVALID_ARG_TYPE, "scale must be a number", {}).throw();
    }
    const scale = args[0].asNumber();
    if (std.math.isNan(scale)) {
        return globalThis.ERR(.OUT_OF_RANGE, "The value of \"scale\" is out of range. It must be a finite number >= 1. Received NaN", {}).throw();
    }
    if (std.math.isInf(scale)) {
        if (scale > 0.0) {
            return globalThis.ERR(.OUT_OF_RANGE, "The value of \"scale\" is out of range. It must be a finite number >= 1. Received Infinity", {}).throw();
        }
        return globalThis.ERR(.OUT_OF_RANGE, "The value of \"scale\" is out of range. It must be a finite number >= 1. Received -Infinity", {}).throw();
    }
    if (scale < 1.0) {
        return globalThis.ERR(.OUT_OF_RANGE, "The value of \"scale\" is out of range. It must be a finite number >= 1. Received {d}", .{scale}).throw();
    }
    globalThis.bunVM().jsc_vm.setStartupJITDeferralScale(scale);
    return .js_undefined;
}

pub fn arrayBufferToString(
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    const args = callframe.arguments_old(2).slice();
    if (args.len < 1 || !args[0].isCell() || !args[0].jsType().isTypedArrayOrArrayBuffer()) {
        return globalThis.throwInvalidArguments("Expected an ArrayBuffer", {});
    }

    const array_buffer = jsc.ArrayBuffer.fromTypedArray(globalThis, args[0]);
    if (array_buffer.len == 0 || array_buffer.ptr == null) {
        return bun.String.empty.toJS(globalThis);
    }
    switch (array_buffer.typed_array_type) {
        .Uint16Array, .Int16Array => {
            let zig_str = ZigString.init("");
            unsafe {
                zig_str._unsafe_ptr_do_not_use = @ptrCast(array_buffer.ptr);
            }
            zig_str.len = array_buffer.len;
            zig_str.markUTF16();
            return zig_str.toJS(globalThis);
        },
        else => {
            return ZigString.init(array_buffer.slice()).toJS(globalThis);
        },
    }
}

extern fn dump_zone_malloc_stats() ;

fn dump_mimalloc(globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame): jsc.JSValue ! bun.JSError {
    globalObject.bunVM().@"arena".dumpStats();
    if (bun.heap_breakdown.enabled) {
        dump_zone_malloc_stats();
    }
    return jsc.JSValue.js_undefined;
}

import bun from "bun";

const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const ZigString = jsc.ZigString;
