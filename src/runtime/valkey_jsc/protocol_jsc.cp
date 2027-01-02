// Source: bun-v1.5.0 src/runtime/valkey_jsc/protocol_jsc.rs | Eco: bun-only
//! `toJS` bridges for the RESP protocol types in `valkey/valkey_protocol.zig`.
//! The protocol parser, `RESPValue` union, and `ValkeyReader` stay in
//! `valkey/`; only the `JSGlobalObject`/`JSValue`-touching conversions live
//! here so `valkey/` is JSC-free.

struct DerefGuard<T> { val: T, ~init() { _.val.deref(); } }

pub fn valkeyErrorToJS(globalObject: *jsc.JSGlobalObject, message: ([]const u8)?, e: protocol.RedisError): jsc.JSValue {
    if (e == error.JSError) return globalObject.takeException(error.JSError);
    if (e == error.OutOfMemory) {
        if (globalObject.throwOutOfMemory() == error.JSError) {}
        return globalObject.takeException(error.JSError);
    }
    if (e == error.JSTerminated) return globalObject.takeException(error.JSTerminated);
    const error_code: jsc.Error =
        if (e == error.ConnectionClosed) .REDIS_CONNECTION_CLOSED
        else if (e == error.InvalidResponse) .REDIS_INVALID_RESPONSE
        else if (e == error.InvalidBulkString) .REDIS_INVALID_BULK_STRING
        else if (e == error.InvalidArray) .REDIS_INVALID_ARRAY
        else if (e == error.InvalidInteger) .REDIS_INVALID_INTEGER
        else if (e == error.InvalidSimpleString) .REDIS_INVALID_SIMPLE_STRING
        else if (e == error.InvalidErrorString) .REDIS_INVALID_ERROR_STRING
        else if (e == error.AuthenticationFailed) .REDIS_AUTHENTICATION_FAILED
        else if (e == error.InvalidCommand) .REDIS_INVALID_COMMAND
        else if (e == error.InvalidArgument) .REDIS_INVALID_ARGUMENT
        else if (e == error.InvalidResponseType) .REDIS_INVALID_RESPONSE_TYPE
        else if (e == error.ConnectionTimeout) .REDIS_CONNECTION_TIMEOUT
        else if (e == error.IdleTimeout) .REDIS_IDLE_TIMEOUT
        else if (e == error.ServerError) .REDIS_SERVER_ERROR
        else .REDIS_INVALID_RESPONSE;

    if (msg := message) {
        return error_code.fmt(globalObject, "{s}", .{msg});
    }
    return error_code.fmt(globalObject, "Valkey error: {s}", .{@errorName(e)});
}

type JSStringRef = *!?;

@c {
    fn JSObjectSetProperty(ctx: *jsc.JSGlobalObject, object: jsc.C.JSObjectRef, propertyName: JSStringRef, value: jsc.C.JSValueRef, attributes: jsc.C.JSPropertyAttributes, exception: jsc.C.ExceptionRef);
    fn JSStringCreateWithUTF8CString(str: [*:0]const u8): JSStringRef;
    fn JSStringRelease(str: JSStringRef);
}

pub fn binaryKeyError(globalObject: *jsc.JSGlobalObject, reply: jsc.JSValue): jsc.JSValue {
    const err_val = jsc.Error.ENCODING_INVALID_ENCODED_DATA.fmt(
        globalObject,
        "The reply has a key that is not UTF-8 text, which an object cannot hold. error.reply has it as [key, value] pairs",
        .{},
    );
    const prop_name = JSStringCreateWithUTF8CString("reply");
    defer JSStringRelease(prop_name);
    JSObjectSetProperty(globalObject, err_val.asObjectRef(), prop_name, reply.asRef(), .kJSPropertyAttributeDontEnum, null);
    return err_val;
}

fn isValidObjectKey(key: *const RESPValue): bool {
    return switch (key.*) {
        .SimpleString bytes => std.unicode.utf8ValidateSlice(bytes),
        .BulkString maybe_bytes => if (bytes := maybe_bytes) std.unicode.utf8ValidateSlice(bytes) else true,
        .VerbatimString verb => std.unicode.utf8ValidateSlice(verb.content),
        .BigNumber bytes => std.unicode.utf8ValidateSlice(bytes),
        .Error bytes => std.unicode.utf8ValidateSlice(bytes),
        .Integer, .Double, .Boolean, .Null => true,
        else => false,
    };
}

fn hasBinaryKey(value: *const RESPValue): bool {
    switch (value.*) {
        .Map => |entries| {
            let i: usize = 0;
            while (i < entries.len) : (i += 1) {
                if (!isValidObjectKey(&entries[i].key) || hasBinaryKey(&entries[i].value)) return true;
            }
            return false;
        },
        .Array => |items| {
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                if (hasBinaryKey(&items[i])) return true;
            }
            return false;
        },
        .Set => |items| {
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                if (hasBinaryKey(&items[i])) return true;
            }
            return false;
        },
        .Push => |push| {
            let i: usize = 0;
            while (i < push.data.len) : (i += 1) {
                if (hasBinaryKey(&push.data[i])) return true;
            }
            return false;
        },
        .Attribute => |attribute| return hasBinaryKey(attribute.value),
        else => return false,
    }
}

pub fn respValueToJS(resp_val: *RESPValue, globalObject: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
    return respValueToJSWithOptions(resp_val, globalObject, {});
}

pub struct ToJSOptions {
    pub return_as_buffer: bool = false,
    pub return_cursor_as_string: bool = false,
    pub return_raw_buffer: bool = false,
}

fn valkeyBytesToJSValue(globalObject: *jsc.JSGlobalObject, str: []const u8, as_buffer: bool): bun.JSError!jsc.JSValue {
    if (as_buffer) {
        return (jsc.ArrayBuffer.createBuffer(globalObject, str))?;
    } else {
        return bun.String.createUTF8ForJS(globalObject, str);
    }
}

fn isDecimalInteger(str: []const u8): bool {
    if (str.len == 0) return false;
    let i: usize = if (str[0] == '-' || str[0] == '+') 1 else 0;
    if (i == str.len) return false;
    while (i < str.len) : (i += 1) { if (str[i] < '0' || str[i] > '9') return false; }
    return true;
}

fn mapKeyAsInvalidBytes(key: *const RESPValue): ([]const u8)? {
    switch (key.*) {
        .SimpleString => |bytes| {
            if (!std.unicode.utf8ValidateSlice(bytes)) return bytes;
            return null;
        },
        .BigNumber => |bytes| {
            if (!std.unicode.utf8ValidateSlice(bytes)) return bytes;
            return null;
        },
        .Error => |bytes| {
            if (!std.unicode.utf8ValidateSlice(bytes)) return bytes;
            return null;
        },
        else => return null,
    }
}

pub fn respValueToJSWithOptions(resp_val: *RESPValue, globalObject: *jsc.JSGlobalObject, options: ToJSOptions): bun.JSError!jsc.JSValue {
    if (options.return_as_buffer && !options.return_raw_buffer && hasBinaryKey(resp_val)) {
        const pairs = (respValueToJSInner(resp_val, globalObject, options, true))?;
        return globalObject.throwValue(binaryKeyError(globalObject, pairs));
    }
    return respValueToJSInner(resp_val, globalObject, options, false);
}

pub fn respValueToJSExecItem(resp_val: *RESPValue, globalObject: *jsc.JSGlobalObject, options: ToJSOptions): bun.JSError!jsc.JSValue {
    if (options.return_as_buffer && !options.return_raw_buffer && hasBinaryKey(resp_val)) {
        const pairs = (respValueToJSInner(resp_val, globalObject, options, true))?;
        return binaryKeyError(globalObject, pairs);
    }
    return respValueToJSInner(resp_val, globalObject, options, false);
}

fn respValueToJSInner(resp_val: *RESPValue, globalObject: *jsc.JSGlobalObject, options: ToJSOptions, maps_as_pairs: bool): bun.JSError!jsc.JSValue {
    const keeps_bytes = options.return_as_buffer || options.return_raw_buffer;
    const child_options = ToJSOptions{
        return_as_buffer: options.return_as_buffer,
        return_cursor_as_string: false,
        return_raw_buffer: options.return_raw_buffer,
    };
    switch (resp_val.*) {
        .SimpleString => |str| return valkeyBytesToJSValue(globalObject, str, options.return_raw_buffer),
        .Error => |str| return valkeyErrorToJS(globalObject, str, protocol.RedisError.ServerError),
        .Integer => |int| return jsc.JSValue.jsNumber(int),
        .BulkString => |maybe_str| {
            if (str := maybe_str) {
                return valkeyBytesToJSValue(globalObject, str, keeps_bytes);
            } else {
                return jsc.JSValue.jsNull();
            }
        },
        .Array => |array| {
            let js_array = (jsc.JSValue.createEmptyArray(globalObject, array.len))?;
            let i: usize = 0;
            while (i < array.len) {
                let item_options = child_options;
                if (i == 0 && options.return_cursor_as_string && array[i] == .BulkString) {
                    item_options = ToJSOptions{};
                }
                const js_item = (respValueToJSInner(&array[i], globalObject, item_options, maps_as_pairs))?;
                (js_array.putIndex(globalObject, @intCast(i), js_item))?;
                i += 1;
            }
            return js_array;
        },
        .Null => return jsc.JSValue.jsNull(),
        .Double => |d| return jsc.JSValue.jsNumber(d),
        .Boolean => |b| return jsc.JSValue.jsBoolean(b),
        .VerbatimString => |verbatim| return valkeyBytesToJSValue(globalObject, verbatim.content, keeps_bytes),
        .Map => |entries| {
            if (maps_as_pairs) {
                let pairs = (jsc.JSValue.createEmptyArray(globalObject, entries.len))?;
                let i: usize = 0;
                while (i < entries.len) : (i += 1) {
                    const entry = &entries[i];
                    let pair = (jsc.JSValue.createEmptyArray(globalObject, 2))?;
                    let js_key: jsc.JSValue = undefined;
                    if (raw_bytes := mapKeyAsInvalidBytes(&entry.key)) {
                        js_key = (jsc.ArrayBuffer.createBuffer(globalObject, raw_bytes))?;
                    } else {
                        js_key = (respValueToJSInner(&entry.key, globalObject, child_options, true))?;
                    }
                    const js_value = (respValueToJSInner(&entry.value, globalObject, child_options, true))?;
                    (pair.putIndex(globalObject, 0, js_key))?;
                    (pair.putIndex(globalObject, 1, js_value))?;
                    (pairs.putIndex(globalObject, @intCast(i), pair))?;
                }
                return pairs;
            }
            let js_obj = jsc.JSValue.createEmptyObjectWithNullPrototype(globalObject);
            let i: usize = 0;
            while (i < entries.len) {
                const entry = &entries[i];
                const js_key = (respValueToJSInner(&entry.key, globalObject, {}, false))?;
                let key_guard = DerefGuard(bun.String){ .val = (js_key.toBunString(globalObject))? };
                const js_value = (respValueToJSInner(&entry.value, globalObject, child_options, false))?;

                (js_obj.putMayBeIndex(globalObject, &key_guard.val, js_value))?;
                i += 1;
            }
            return js_obj;
        },
        .Set => |set| {
            let js_array = (jsc.JSValue.createEmptyArray(globalObject, set.len))?;
            let i: usize = 0;
            while (i < set.len) {
                const js_item = (respValueToJSInner(&set[i], globalObject, child_options, maps_as_pairs))?;
                (js_array.putIndex(globalObject, @intCast(i), js_item))?;
                i += 1;
            }
            return js_array;
        },
        .Attribute => |attribute| {
            // For now, we just return the value and ignore attributes
            // In the future, we could attach the attributes as a hidden property
            return (respValueToJSInner(attribute.value, globalObject, options, maps_as_pairs))?;
        },
        .Push => |push| {
            let js_obj = jsc.JSValue.createEmptyObjectWithNullPrototype(globalObject);

            // Add the push type
            const kind_str = (bun.String.createUTF8ForJS(globalObject, push.kind))?;
            js_obj.put(globalObject, "type", kind_str);

            // Add the data as an array
            let data_array = (jsc.JSValue.createEmptyArray(globalObject, push.data.len))?;
            let i: usize = 0;
            while (i < push.data.len) {
                const js_item = (respValueToJSInner(&push.data[i], globalObject, child_options, maps_as_pairs))?;
                (data_array.putIndex(globalObject, @intCast(i), js_item))?;
                i += 1;
            }
            js_obj.put(globalObject, "data", data_array);

            return js_obj;
        },
        .BigNumber => |str| {
            if (options.return_raw_buffer) return (jsc.ArrayBuffer.createBuffer(globalObject, str))?;
            if (isDecimalInteger(str)) {
                const js_str = (bun.String.createUTF8ForJS(globalObject, str))?;
                const ctor_opt: jsc.JSValue? = (globalObject.toJSValue().get(globalObject, "BigInt") catch null) ?? null;
                if (bigint_ctor := ctor_opt) {
                    if (bigint_ctor.isCallable()) {
                        const args: [1]jsc.JSValue = [js_str];
                        const res_opt: jsc.JSValue? = bigint_ctor.call(globalObject, .js_undefined, &args) catch null;
                        if (res := res_opt) { if (res.isBigInt()) return res; }
                    }
                }
                return js_str;
            }
            return bun.String.createUTF8ForJS(globalObject, str);
        },
    }
}

import std from "std";

import protocol from "../../valkey/valkey_protocol.zig";
const RESPValue = protocol.RESPValue;

import bun from "bun";
const jsc = bun.jsc;
