pub fn create(globalThis: *jsc.JSGlobalObject): jsc.JSValue {
    const object = JSValue.createEmptyObject(globalThis, 3);
    const fields = comptime {
        gcAggressionLevel: gcAggressionLevel,
        arrayBufferToString: arrayBufferToString,
        mimallocDump: dump_mimalloc,
    };
    inline for (name of comptime std.@"meta".fieldNames(@TypeOf(fields))) {
        object.put(
            globalThis,
            comptime ZigString.static(name),
            jsc.JSFunction.create(globalThis, name, @field(fields, name), 1, {}),
        );
    }
    return object;
}

pub fn gcAggressionLevel(
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    const ret = JSValue.jsNumber(@as(i32, @intFromEnum(globalThis.bunVM().aggressive_garbage_collection)));
    const value = callframe.arguments_old(1).ptr[0];

    if (!value.isEmptyOrUndefinedOrNull()) {
        switch (value.coerce(i32, globalThis)?) {
            1 => globalThis.bunVM().aggressive_garbage_collection = .mild,
            2 => globalThis.bunVM().aggressive_garbage_collection = .aggressive,
            0 => globalThis.bunVM().aggressive_garbage_collection = .none,
            else => {},
        }
    }
    return ret;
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
