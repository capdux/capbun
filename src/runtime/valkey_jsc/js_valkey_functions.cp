// Source: bun-v1.5.0 src/runtime/valkey_jsc/js_valkey_functions.rs | Eco: bun-only
import bun from "bun";
import std from "std";
import js_valkey from "./js_valkey.zig";
const valkeySend = JSValkeyClient.send;
const JSValkeyClient = js_valkey.JSValkeyClient;
const SubscriptionCtx = js_valkey.SubscriptionCtx;

const jsc = bun.jsc;
const JSValue = jsc.JSValue;
const JSArgument = jsc.Node.BlobOrStringOrBuffer;
const Slice = jsc.ZigString.Slice;

const valkey = bun.valkey;
const Command = valkey.Command;
const protocol = valkey.protocol;

let empty_args: [0]JSArgument = undefined;

pub struct DerefGuard<T> {
    val: T,
    ~init() {
        _.val.deref();
    }
}

pub struct DeinitGuard<T> {
    val: T,
    ~init() {
        _.val.deinit();
    }
}

pub struct DeinitPtrGuard<T> {
    ptr: T,
    ~init() {
        unsafe {
            _.ptr.deinit();
        }
    }
}

pub struct DeinitListPtrGuard<T> {
    list: T,
    ~init() {
        unsafe {
            for (*item of _.list.items) {
                item.deinit();
            }
            _.list.deinit();
        }
    }
}

pub struct DeinitSliceGuard<T> {
    slice: T,
    ~init() {
        for (*item of _.slice) {
            item.deinit();
        }
    }
}


fn requireNotSubscriber(client: *JSValkeyClient, function_name: []const u8): bun.JSError!void {
    if (client.isSubscriber()) {
        return client.globalObject.ERR(.REDIS_INVALID_STATE, "RedisClient.prototype.{s} cannot be called while in subscriber mode.", .{function_name}).throw();
    }
}

fn requireSubscriber(client: *JSValkeyClient, function_name: []const u8): bun.JSError!void {
    if (!client.isSubscriber()) {
        return client.globalObject.ERR(.REDIS_INVALID_STATE, "RedisClient.prototype.{s} can only be called while in subscriber mode.", .{function_name}).throw();
    }
}

pub fn jsSend(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    const command = callframe.argument(0).toBunString(globalObject)?;
    const _command_deref_guard = DerefGuard<@TypeOf(command)>{ val: command };

    const args_array = callframe.argument(1);
    if (!args_array.isObject() || !args_array.isArray()) {
        return globalObject.throw("Arguments must be an array", .{});
    }
    let return_as_buffer = false;
    if (callframe.argumentsCount() > 2) {
        const opt_arg = callframe.argument(2);
        if (!opt_arg.isUndefinedOrNull()) {
            if (b := parseReplyOptions(globalObject, opt_arg, false)?) {
                return_as_buffer = b;
            }
        }
    }
    let iter = args_array.arrayIterator(globalObject)?;
    let args = std.array_list.Managed(JSArgument).initCapacity(bun.default_allocator, iter.len)?;
    const _args_ptr = unsafe { &args };
    const _args_list_guard = DeinitListPtrGuard<@TypeOf(_args_ptr)>{ list: _args_ptr };

    while (arg_js := iter.next()?) {
        const arg_opt = fromJS(globalObject, arg_js)?;
        if (arg_opt == null) {
            return globalObject.throwInvalidArgumentType("sendCommand", "argument", "string or buffer");
        }
        args.appendAssumeCapacity(arg_opt.?);
    }

    const cmd_str = command.toUTF8WithoutRef(bun.default_allocator);
    const _cmd_str_deinit_guard = DeinitGuard<@TypeOf(cmd_str)>{ val: cmd_str };
    let cmd: Command = Command{
        command: cmd_str.slice(),
        args: .{ .args = args.items },
        meta: .{ .return_as_buffer = return_as_buffer },
    };
    cmd.meta = cmd.meta.check(&cmd);
    // Send command with slices directly
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &cmd,
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send command", e);
    };
    return promise.toJS();
}

pub fn get(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("get", "key", "string or buffer");
    }
    const key = key_opt.?;
    const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };

    let return_as_buffer = false;
    if (callframe.argumentsCount() > 1) {
        const opt_arg = callframe.argument(1);
        if (!opt_arg.isUndefinedOrNull()) {
            if (b := parseReplyOptions(globalObject, opt_arg, false)?) {
                return_as_buffer = b;
            }
        }
    }

    // Send GET command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "GET",
            args: .{ .args = &.{key} },
            meta: .{ .return_as_buffer = return_as_buffer },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send GET command", e);
    };
    return promise.toJS();
}

pub fn getBuffer(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("getBuffer", "key", "string or buffer");
    }
    const key = key_opt.?;
    const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };

    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "GET",
            args: .{ .args = &.{key} },
            meta: .{ .return_as_buffer = true },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send GET command", e);
    };
    return promise.toJS();
}

pub fn set(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const args_view = callframe.arguments();
    let stack_fallback = std.heap.stackFallback(512, bun.default_allocator);
    let args = std.array_list.Managed(JSArgument).initCapacity(stack_fallback.get(), args_view.len)?;
    const _args_ptr = unsafe { &args };
    const _args_list_guard = DeinitListPtrGuard<@TypeOf(_args_ptr)>{ list: _args_ptr };
    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("set", "key", "string or buffer");
    }
    args.appendAssumeCapacity(key_opt.?);

    const value_opt = fromJS(globalObject, callframe.argument(1))?;
    if (value_opt == null) {
        return globalObject.throwInvalidArgumentType("set", "value", "string or buffer or number");
    }
    args.appendAssumeCapacity(value_opt.?);

    let return_as_buffer = false;
    let saw_nullish = false;
    if (args_view.len > 2) {
        for (arg of args_view[2..]) {
            if (arg.isUndefinedOrNull()) {
                saw_nullish = true;
                continue;
            }
            if (b := parseReplyOptions(globalObject, arg, true)?) {
                return_as_buffer = b;
                break;
            }
            if (saw_nullish) {
                if (arg.isString()) {
                    const arg_str = arg.toBunString(globalObject)?;
                    const _arg_str_guard = DerefGuard<@TypeOf(arg_str)>{ val: arg_str };
                    const utf8 = arg_str.toUTF8WithoutRef(bun.default_allocator);
                    const _utf8_guard = DeinitGuard<@TypeOf(utf8)>{ val: utf8 };
                    const s = utf8.slice();
                    if (std.ascii.eqlIgnoreCase(s, "NX")) return globalObject.throw("set() cannot send NX after a null or undefined argument", .{});
                    if (std.ascii.eqlIgnoreCase(s, "XX")) return globalObject.throw("set() cannot send XX after a null or undefined argument", .{});
                    if (std.ascii.eqlIgnoreCase(s, "GET")) return globalObject.throw("set() cannot send GET after a null or undefined argument", .{});
                    if (std.ascii.eqlIgnoreCase(s, "EX")) return globalObject.throw("set() cannot send EX after a null or undefined argument", .{});
                    if (std.ascii.eqlIgnoreCase(s, "PX")) return globalObject.throw("set() cannot send PX after a null or undefined argument", .{});
                    if (std.ascii.eqlIgnoreCase(s, "EXAT")) return globalObject.throw("set() cannot send EXAT after a null or undefined argument", .{});
                    if (std.ascii.eqlIgnoreCase(s, "PXAT")) return globalObject.throw("set() cannot send PXAT after a null or undefined argument", .{});
                    if (std.ascii.eqlIgnoreCase(s, "KEEPTTL")) return globalObject.throw("set() cannot send KEEPTTL after a null or undefined argument", .{});
                    if (std.ascii.eqlIgnoreCase(s, "IFEQ")) return globalObject.throw("set() cannot send IFEQ after a null or undefined argument", .{});
                    if (std.ascii.eqlIgnoreCase(s, "IFNE")) return globalObject.throw("set() cannot send IFNE after a null or undefined argument", .{});
                    if (std.ascii.eqlIgnoreCase(s, "IFDEQ")) return globalObject.throw("set() cannot send IFDEQ after a null or undefined argument", .{});
                    if (std.ascii.eqlIgnoreCase(s, "IFDNE")) return globalObject.throw("set() cannot send IFDNE after a null or undefined argument", .{});
                }
                continue;
            }
            const arg_opt = fromJS(globalObject, arg)?;
            if (arg_opt == null) {
                return globalObject.throwInvalidArgumentType("set", "arguments", "string or buffer");
            }
            args.appendAssumeCapacity(arg_opt.?);
        }
    }

    // Send SET command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "SET",
            args: .{ .args = args.items },
            meta: .{ .return_as_buffer = return_as_buffer },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send SET command", e);
    };

    return promise.toJS();
}

pub fn incr(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("incr", "key", "string or buffer");
    }
    const key = key_opt.?;
    const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };

    // Send INCR command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "INCR",
            args: .{ .args = &.{key} },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send INCR command", e);
    };
    return promise.toJS();
}

pub fn decr(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("decr", "key", "string or buffer");
    }
    const key = key_opt.?;
    const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };

    // Send DECR command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "DECR",
            args: .{ .args = &.{key} },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send DECR command", e);
    };
    return promise.toJS();
}

pub fn exists(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("exists", "key", "string or buffer");
    }
    const key = key_opt.?;
    const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };

    // Send EXISTS command with special Exists type for boolean conversion
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "EXISTS",
            args: .{ .args = &.{key} },
            meta: .{ .return_as_bool = true },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send EXISTS command", e);
    };
    return promise.toJS();
}

pub fn expire(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("expire", "key", "string or buffer");
    }
    const key = key_opt.?;
    const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };

    const seconds_value = callframe.argument(1);
    if (seconds_value.isUndefined()) {
        return globalObject.throwInvalidPropertyTypeValue("seconds", "number", seconds_value);
    }
    if (seconds_value.isNumber() && std.math.isNan(seconds_value.asNumber())) {
        return globalObject.throwInvalidPropertyTypeValue("seconds", "integer", seconds_value);
    }

    const seconds = globalObject.validateIntegerRange(seconds_value, i32, 0, .{
        .min = 0,
        .max = 2147483647,
        .field_name = "seconds",
    })?;

    // Convert seconds to a string
    let int_buf: [64]u8 = undefined;
    const seconds_len = std.fmt.printInt(&int_buf, seconds, 10, .lower, .{});
    const seconds_slice = int_buf[0..seconds_len];

    // Send EXPIRE command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "EXPIRE",
            args: .{ .raw = &.{ key.slice(), seconds_slice } },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send EXPIRE command", e);
    };
    return promise.toJS();
}

pub fn ttl(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("ttl", "key", "string or buffer");
    }
    const key = key_opt.?;
    const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };

    // Send TTL command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "TTL",
            args: .{ .args = &.{key} },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send TTL command", e);
    };
    return promise.toJS();
}

// Implement srem (remove value from a set)
pub fn srem(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const args_view = callframe.arguments();
    if (args_view.len < 2) {
        return globalObject.throw("SREM requires at least a key and one member", .{});
    }

    let stack_fallback = std.heap.stackFallback(512, bun.default_allocator);
    let args = std.array_list.Managed(JSArgument).initCapacity(stack_fallback.get(), args_view.len)?;
    const _args_ptr = unsafe { &args };
    const _args_list_guard = DeinitListPtrGuard<@TypeOf(_args_ptr)>{ list: _args_ptr };

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("srem", "key", "string or buffer");
    }
    args.appendAssumeCapacity(key_opt.?);

    for (arg of args_view[1..]) {
        if (arg.isUndefinedOrNull()) {
            continue;
        }
        const value_opt = fromJS(globalObject, arg)?;
        if (value_opt == null) {
            return globalObject.throwInvalidArgumentType("srem", "member", "string or buffer");
        }
        args.appendAssumeCapacity(value_opt.?);
    }

    // Send SREM command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "SREM",
            args: .{ .args = args.items },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send SREM command", e);
    };
    return promise.toJS();
}

// Implement srandmember (get random member from set)
pub fn srandmember(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const args_view = callframe.arguments();
    let stack_fallback = std.heap.stackFallback(512, bun.default_allocator);
    let args = std.array_list.Managed(JSArgument).initCapacity(stack_fallback.get(), args_view.len)?;
    const _args_ptr = unsafe { &args };
    const _args_list_guard = DeinitListPtrGuard<@TypeOf(_args_ptr)>{ list: _args_ptr };

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("srandmember", "key", "string or buffer");
    }
    args.appendAssumeCapacity(key_opt.?);

    let return_as_buffer = false;
    let saw_options = false;
    // Optional count argument (or trailing reply options)
    if (args_view.len > 1 && !callframe.argument(1).isUndefinedOrNull()) {
        const arg1 = callframe.argument(1);
        if (b := parseReplyOptions(globalObject, arg1, true)?) {
            return_as_buffer = b;
            saw_options = true;
        } else {
            const count_opt = fromJS(globalObject, arg1)?;
            if (count_opt == null) {
                return globalObject.throwInvalidArgumentType("srandmember", "count", "number or string");
            }
            args.appendAssumeCapacity(count_opt.?);
        }
    }
    if (!saw_options && args_view.len > 2 && !callframe.argument(2).isUndefinedOrNull()) {
        if (b := parseReplyOptions(globalObject, callframe.argument(2), true)?) {
            return_as_buffer = b;
        }
    }

    // Send SRANDMEMBER command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "SRANDMEMBER",
            args: .{ .args = args.items },
            meta: .{ .return_as_buffer = return_as_buffer },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send SRANDMEMBER command", e);
    };
    return promise.toJS();
}

// Implement smembers (get all members of a set)
pub fn smembers(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("smembers", "key", "string or buffer");
    }
    const key = key_opt.?;
    const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };

    // Send SMEMBERS command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "SMEMBERS",
            args: .{ .args = &.{key} },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send SMEMBERS command", e);
    };
    return promise.toJS();
}

// Implement spop (pop a random member from a set)
pub fn spop(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const args_view = callframe.arguments();
    let stack_fallback = std.heap.stackFallback(512, bun.default_allocator);
    let args = std.array_list.Managed(JSArgument).initCapacity(stack_fallback.get(), args_view.len)?;
    const _args_ptr = unsafe { &args };
    const _args_list_guard = DeinitListPtrGuard<@TypeOf(_args_ptr)>{ list: _args_ptr };

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("spop", "key", "string or buffer");
    }
    args.appendAssumeCapacity(key_opt.?);

    let return_as_buffer = false;
    let saw_options = false;
    // Optional count argument (or trailing reply options)
    if (args_view.len > 1 && !callframe.argument(1).isUndefinedOrNull()) {
        const arg1 = callframe.argument(1);
        if (b := parseReplyOptions(globalObject, arg1, true)?) {
            return_as_buffer = b;
            saw_options = true;
        } else {
            const count_opt = fromJS(globalObject, arg1)?;
            if (count_opt == null) {
                return globalObject.throwInvalidArgumentType("spop", "count", "number or string");
            }
            args.appendAssumeCapacity(count_opt.?);
        }
    }
    if (!saw_options && args_view.len > 2 && !callframe.argument(2).isUndefinedOrNull()) {
        if (b := parseReplyOptions(globalObject, callframe.argument(2), true)?) {
            return_as_buffer = b;
        }
    }

    // Send SPOP command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "SPOP",
            args: .{ .args = args.items },
            meta: .{ .return_as_buffer = return_as_buffer },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send SPOP command", e);
    };
    return promise.toJS();
}

// Implement sadd (add member to a set)
pub fn sadd(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const args_view = callframe.arguments();
    if (args_view.len < 2) {
        return globalObject.throw("SADD requires at least a key and one member", .{});
    }

    let stack_fallback = std.heap.stackFallback(512, bun.default_allocator);
    let args = std.array_list.Managed(JSArgument).initCapacity(stack_fallback.get(), args_view.len)?;
    const _args_ptr = unsafe { &args };
    const _args_list_guard = DeinitListPtrGuard<@TypeOf(_args_ptr)>{ list: _args_ptr };

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("sadd", "key", "string or buffer");
    }
    args.appendAssumeCapacity(key_opt.?);

    for (arg of args_view[1..]) {
        if (arg.isUndefinedOrNull()) {
            continue;
        }
        const value_opt = fromJS(globalObject, arg)?;
        if (value_opt == null) {
            return globalObject.throwInvalidArgumentType("sadd", "member", "string or buffer");
        }
        args.appendAssumeCapacity(value_opt.?);
    }

    // Send SADD command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "SADD",
            args: .{ .args = args.items },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send SADD command", e);
    };
    return promise.toJS();
}

// Implement sismember (check if value is member of a set)
pub fn sismember(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("sismember", "key", "string or buffer");
    }
    const key = key_opt.?;
    const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };
    const value_opt = fromJS(globalObject, callframe.argument(1))?;
    if (value_opt == null) {
        return globalObject.throwInvalidArgumentType("sismember", "value", "string or buffer");
    }
    const value = value_opt.?;
    const _value_deinit_guard = DeinitGuard<@TypeOf(value)>{ val: value };

    // Send SISMEMBER command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "SISMEMBER",
            args: .{ .args = &.{ key, value } },
            meta: .{ .return_as_bool = true },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send SISMEMBER command", e);
    };
    return promise.toJS();
}

// Implement hmget (get multiple values from hash)
pub fn hmget(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const args_view = callframe.arguments();
    if (args_view.len < 2) {
        return globalObject.throw("HMGET requires at least a key and one field", .{});
    }

    let stack_fallback = std.heap.stackFallback(512, bun.default_allocator);
    let args = std.array_list.Managed(JSArgument).initCapacity(stack_fallback.get(), args_view.len)?;
    const _args_ptr = unsafe { &args };
    const _args_list_guard = DeinitListPtrGuard<@TypeOf(_args_ptr)>{ list: _args_ptr };

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("hmget", "key", "string or buffer");
    }
    args.appendAssumeCapacity(key_opt.?);

    let return_as_buffer = false;
    const second_arg = callframe.argument(1);
    if (second_arg.isArray()) {
        const array_len = second_arg.getLength(globalObject)?;
        if (array_len == 0) {
            return globalObject.throw("HMGET requires at least one field", .{});
        }

        let array_iter = second_arg.arrayIterator(globalObject)?;
        while (element := array_iter.next()?) {
            const field_opt = fromJS(globalObject, element)?;
            if (field_opt == null) {
                return globalObject.throwInvalidArgumentType("hmget", "field", "string or buffer");
            }
            args.append(field_opt.?)?;
        }

        if (args_view.len > 2 && !callframe.argument(2).isUndefinedOrNull()) {
            if (b := parseReplyOptions(globalObject, callframe.argument(2), false)?) {
                return_as_buffer = b;
            }
        }
    } else {
        for (arg of args_view[1..]) {
            if (arg.isUndefinedOrNull()) {
                break;
            }
            if (b := parseReplyOptions(globalObject, arg, true)?) {
                return_as_buffer = b;
                break;
            }
            const field_opt = fromJS(globalObject, arg)?;
            if (field_opt == null) {
                return globalObject.throwInvalidArgumentType("hmget", "field", "string or buffer");
            }
            args.append(field_opt.?)?;
        }
    }

    // Send HMGET command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "HMGET",
            args: .{ .args = args.items },
            meta: .{ .return_as_buffer = return_as_buffer },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send HMGET command", e);
    };
    return promise.toJS();
}

// Implement hincrby (increment hash field by integer value)
pub fn hincrby(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const key = callframe.argument(0).toBunString(globalObject)?;
    const _key_deref_guard = DerefGuard<@TypeOf(key)>{ val: key };
    const field = callframe.argument(1).toBunString(globalObject)?;
    const _field_deref_guard = DerefGuard<@TypeOf(field)>{ val: field };
    const value = callframe.argument(2).toBunString(globalObject)?;
    const _value_deref_guard = DerefGuard<@TypeOf(value)>{ val: value };

    const key_slice = key.toUTF8WithoutRef(bun.default_allocator);
    const _key_slice_deinit_guard = DeinitGuard<@TypeOf(key_slice)>{ val: key_slice };
    const field_slice = field.toUTF8WithoutRef(bun.default_allocator);
    const _field_slice_deinit_guard = DeinitGuard<@TypeOf(field_slice)>{ val: field_slice };
    const value_slice = value.toUTF8WithoutRef(bun.default_allocator);
    const _value_slice_deinit_guard = DeinitGuard<@TypeOf(value_slice)>{ val: value_slice };

    // Send HINCRBY command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "HINCRBY",
            args: .{ .slices = &.{ key_slice, field_slice, value_slice } },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send HINCRBY command", e);
    };
    return promise.toJS();
}

// Implement hincrbyfloat (increment hash field by float value)
pub fn hincrbyfloat(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const key = callframe.argument(0).toBunString(globalObject)?;
    const _key_deref_guard = DerefGuard<@TypeOf(key)>{ val: key };
    const field = callframe.argument(1).toBunString(globalObject)?;
    const _field_deref_guard = DerefGuard<@TypeOf(field)>{ val: field };
    const value = callframe.argument(2).toBunString(globalObject)?;
    const _value_deref_guard = DerefGuard<@TypeOf(value)>{ val: value };

    const key_slice = key.toUTF8WithoutRef(bun.default_allocator);
    const _key_slice_deinit_guard = DeinitGuard<@TypeOf(key_slice)>{ val: key_slice };
    const field_slice = field.toUTF8WithoutRef(bun.default_allocator);
    const _field_slice_deinit_guard = DeinitGuard<@TypeOf(field_slice)>{ val: field_slice };
    const value_slice = value.toUTF8WithoutRef(bun.default_allocator);
    const _value_slice_deinit_guard = DeinitGuard<@TypeOf(value_slice)>{ val: value_slice };

    // Send HINCRBYFLOAT command
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "HINCRBYFLOAT",
            args: .{ .slices = &.{ key_slice, field_slice, value_slice } },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send HINCRBYFLOAT command", e);
    };
    return promise.toJS();
}

fn hsetImpl(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame, comptime function_name: []const u8, comptime command: []const u8): bun.JSError!JSValue {
    requireNotSubscriber(client, function_name)?;

    const key = callframe.argument(0).toBunString(globalObject)?;
    const _key_deref_guard = DerefGuard<@TypeOf(key)>{ val: key };

    const second_arg = callframe.argument(1);

    let args = std.array_list.Managed(jsc.ZigString.Slice).init(bun.default_allocator);
    const _args_ptr = unsafe { &args };
    const _args_list_guard = DeinitListPtrGuard<@TypeOf(_args_ptr)>{ list: _args_ptr };

    args.append(key.toUTF8(bun.default_allocator))?;

    if (second_arg.isObject() && !second_arg.isArray()) {
        // Pattern 1: Object/Record - hset(key, {field: value, ...})
        const obj_opt = second_arg.getObject();
        if (obj_opt == null) {
            return globalObject.throwInvalidArgumentType(command, "fields", "object");
        }
        const obj = obj_opt.?;

        let object_iter = jsc.JSPropertyIterator(.{
            .skip_empty_name = false,
            .include_value = true,
        }).init(globalObject, obj)?;
        const _object_iter_ptr = unsafe { &object_iter };
        const _object_iter_guard = DeinitPtrGuard<@TypeOf(_object_iter_ptr)>{ ptr: _object_iter_ptr };

        args.ensureTotalCapacity(1 + object_iter.len * 2)?;

        while (field_name := object_iter.next()?) {
            const field_slice = field_name.toUTF8(bun.default_allocator);
            args.appendAssumeCapacity(field_slice);

            const value_str = object_iter.value.toBunString(globalObject)?;
            const _value_str_deref_guard = DerefGuard<@TypeOf(value_str)>{ val: value_str };

            const value_slice = value_str.toUTF8(bun.default_allocator);
            args.appendAssumeCapacity(value_slice);
        }
    } else if (second_arg.isArray()) {
        // Pattern 3: Array - hmset(key, [field, value, ...])
        let iter = second_arg.arrayIterator(globalObject)?;
        if (iter.len % 2 != 0) {
            return globalObject.throw("Array must have an even number of elements (field-value pairs)", .{});
        }

        args.ensureTotalCapacity(1 + iter.len)?;

        while (field_js := iter.next()?) {
            const field_str = field_js.toBunString(globalObject)?;
            args.appendAssumeCapacity(field_str.toUTF8(bun.default_allocator));
            field_str.deref();

            const value_js_opt = iter.next()?;
            if (value_js_opt == null) {
                return globalObject.throw("Array must have an even number of elements (field-value pairs)", .{});
            }
            const value_js = value_js_opt.?;
            const value_str = value_js.toBunString(globalObject)?;
            args.appendAssumeCapacity(value_str.toUTF8(bun.default_allocator));
            value_str.deref();
        }
    } else {
        // Pattern 2: Variadic - hset(key, field, value, ...)
        const args_count = callframe.argumentsCount();
        if (args_count < 3) {
            return globalObject.throw("HSET requires at least key, field, and value arguments", .{});
        }

        const field_value_count = args_count - 1; // Exclude key
        if (field_value_count % 2 != 0) {
            return globalObject.throw("HSET requires field-value pairs (even number of arguments after key)", .{});
        }

        args.ensureTotalCapacity(args_count)?;

        let i: u32 = 1;
        while (i < args_count) : (i += 1) {
            const arg_str = callframe.argument(i).toBunString(globalObject)?;
            args.appendAssumeCapacity(arg_str.toUTF8(bun.default_allocator));
            arg_str.deref();
        }
    }

    if (args.items.len == 1) {
        return globalObject.throw("HSET requires at least one field-value pair", .{});
    }

    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: command,
            args: .{ .slices = args.items },
        },
    ) catch e => {
        const msg = if (bun.strings.eqlComptime(command, "HSET")) "Failed to send HSET command" else "Failed to send HMSET command";
        return protocol.valkeyErrorToJS(globalObject, msg, e);
    };

    return promise.toJS();
}

pub fn hset(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    return hsetImpl(client, globalObject, callframe, "hset", "HSET");
}

pub fn hmset(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    return hsetImpl(client, globalObject, callframe, "hmset", "HMSET");
}

pub const hdel = compile.@"(key: RedisKey, ...args: RedisKey[])"("hdel", "HDEL", "key", .not_subscriber).call;
pub const hrandfield = compile.@"(key: RedisKey, ...args: RedisKey[])"("hrandfield", "HRANDFIELD", "key", .not_subscriber).call;
pub const hscan = compile.@"(key: RedisKey, ...args: RedisKey[], options?: ReplyOptions)"("hscan", "HSCAN", "key", .not_subscriber).call;
pub const hgetdel = compile.@"(...strings: string[])"("hgetdel", "HGETDEL", .not_subscriber).call;
pub const hgetex = compile.@"(...strings: string[])"("hgetex", "HGETEX", .not_subscriber).call;
pub const hsetex = compile.@"(...strings: string[])"("hsetex", "HSETEX", .not_subscriber).call;
pub const hexpire = compile.@"(...strings: string[])"("hexpire", "HEXPIRE", .not_subscriber).call;
pub const hexpireat = compile.@"(...strings: string[])"("hexpireat", "HEXPIREAT", .not_subscriber).call;
pub const hexpiretime = compile.@"(...strings: string[])"("hexpiretime", "HEXPIRETIME", .not_subscriber).call;
pub const hpersist = compile.@"(...strings: string[])"("hpersist", "HPERSIST", .not_subscriber).call;
pub const hpexpire = compile.@"(...strings: string[])"("hpexpire", "HPEXPIRE", .not_subscriber).call;
pub const hpexpireat = compile.@"(...strings: string[])"("hpexpireat", "HPEXPIREAT", .not_subscriber).call;
pub const hpexpiretime = compile.@"(...strings: string[])"("hpexpiretime", "HPEXPIRETIME", .not_subscriber).call;
pub const hpttl = compile.@"(...strings: string[])"("hpttl", "HPTTL", .not_subscriber).call;
pub const httl = compile.@"(...strings: string[])"("httl", "HTTL", .not_subscriber).call;

pub fn hsetnx(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, "hsetnx")?;

    const key_opt = fromJS(globalObject, callframe.argument(0))?;
    if (key_opt == null) {
        return globalObject.throwInvalidArgumentType("hsetnx", "key", "string or buffer");
    }
    const key = key_opt.?;
    const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };
    const field_opt = fromJS(globalObject, callframe.argument(1))?;
    if (field_opt == null) {
        return globalObject.throwInvalidArgumentType("hsetnx", "field", "string or buffer");
    }
    const field = field_opt.?;
    const _field_deinit_guard = DeinitGuard<@TypeOf(field)>{ val: field };
    const value_opt = fromJS(globalObject, callframe.argument(2))?;
    if (value_opt == null) {
        return globalObject.throwInvalidArgumentType("hsetnx", "value", "string or buffer");
    }
    const value = value_opt.?;
    const _value_deinit_guard = DeinitGuard<@TypeOf(value)>{ val: value };

    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "HSETNX",
            args: .{ .args = &.{ key, field, value } },
            meta: .{ .return_as_bool = true },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send HSETNX command", e);
    };
    return promise.toJS();
}

pub fn hexists(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, "hexists")?;

    let key: JSArgument = undefined;
    if (k := fromJS(globalObject, callframe.argument(0))?) {
        key = k;
    } else return globalObject.throwInvalidArgumentType("hexists", "key", "string or buffer");
    const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };

    let field: JSArgument = undefined;
    if (f := fromJS(globalObject, callframe.argument(1))?) {
        field = f;
    } else return globalObject.throwInvalidArgumentType("hexists", "field", "string or buffer");
    const _field_deinit_guard = DeinitGuard<@TypeOf(field)>{ val: field };

    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "HEXISTS",
            args: .{ .args = &.{ key, field } },
            meta: .{ .return_as_bool = true },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send HEXISTS command", e);
    };
    return promise.toJS();
}

// Implement ping (send a PING command with an optional message)
pub fn ping(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    let message_buf: [1]JSArgument = undefined;
    let args_slice: []JSArgument = empty_args[0..0];

    if (!callframe.argument(0).isUndefinedOrNull()) {
        // Only use the first argument if provided, ignore any additional arguments
        const message_opt = fromJS(globalObject, callframe.argument(0))?;
        if (message_opt == null) {
            return globalObject.throwInvalidArgumentType("ping", "message", "string or buffer");
        }
        message_buf[0] = message_opt.?;
        args_slice = message_buf[0..1];
    }
    const _args_slice_guard = DeinitSliceGuard<@TypeOf(args_slice)>{ slice: args_slice };

    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "PING",
            args: .{ .args = args_slice },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send PING command", e);
    };
    return promise.toJS();
}

pub const bitcount = compile.@"(key: RedisKey)"("bitcount", "BITCOUNT", "key", .not_subscriber).call;
pub const blmove = compile.@"(...strings: string[])"("blmove", "BLMOVE", .not_subscriber).call;
pub const blmpop = compile.@"(...strings: string[])"("blmpop", "BLMPOP", .not_subscriber).call;
pub const blpop = compile.@"(...strings: string[])"("blpop", "BLPOP", .not_subscriber).call;
pub const brpop = compile.@"(...strings: string[])"("brpop", "BRPOP", .not_subscriber).call;
pub const brpoplpush = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("brpoplpush", "BRPOPLPUSH", "source", "destination", "timeout", .not_subscriber).call;
pub const getbit = compile.@"(key: RedisKey, value: RedisValue)"("getbit", "GETBIT", "key", "offset", .not_subscriber).call;
pub const setbit = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("setbit", "SETBIT", "key", "offset", "value", .not_subscriber).call;
pub const getrange = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("getrange", "GETRANGE", "key", "start", "end", .not_subscriber).call;
pub const setrange = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("setrange", "SETRANGE", "key", "offset", "value", .not_subscriber).call;
pub const dump = compile.@"(key: RedisKey, options?: ReplyOptions)"("dump", "DUMP", "key", .not_subscriber).call;
pub const expireat = compile.@"(key: RedisKey, value: RedisValue)"("expireat", "EXPIREAT", "key", "timestamp", .not_subscriber).call;
pub const expiretime = compile.@"(key: RedisKey)"("expiretime", "EXPIRETIME", "key", .not_subscriber).call;
pub const getdel = compile.@"(key: RedisKey, options?: ReplyOptions)"("getdel", "GETDEL", "key", .not_subscriber).call;
pub const getex = compile.@"(...strings: string[])"("getex", "GETEX", .not_subscriber).call;
pub const hgetall = compile.@"(key: RedisKey)"("hgetall", "HGETALL", "key", .not_subscriber).call;
pub const hkeys = compile.@"(key: RedisKey)"("hkeys", "HKEYS", "key", .not_subscriber).call;
pub const hlen = compile.@"(key: RedisKey)"("hlen", "HLEN", "key", .not_subscriber).call;
pub const hvals = compile.@"(key: RedisKey)"("hvals", "HVALS", "key", .not_subscriber).call;
pub const keys = compile.@"(key: RedisKey)"("keys", "KEYS", "key", .not_subscriber).call;
pub const lindex = compile.@"(key: RedisKey, value: RedisValue)"("lindex", "LINDEX", "key", "index", .not_subscriber).call;
pub const linsert = compile.@"(...strings: string[])"("linsert", "LINSERT", .not_subscriber).call;
pub const llen = compile.@"(key: RedisKey)"("llen", "LLEN", "key", .not_subscriber).call;
pub const lmove = compile.@"(...strings: string[])"("lmove", "LMOVE", .not_subscriber).call;
pub const lmpop = compile.@"(...strings: string[])"("lmpop", "LMPOP", .not_subscriber).call;
pub const lpop = compile.@"(key: RedisKey, ...args: RedisKey[], options?: ReplyOptions)"("lpop", "LPOP", "key", .not_subscriber).call;
pub const lpos = compile.@"(...strings: string[])"("lpos", "LPOS", .not_subscriber).call;
pub const lrange = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("lrange", "LRANGE", "key", "start", "stop", .not_subscriber).call;
pub const lrem = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("lrem", "LREM", "key", "count", "element", .not_subscriber).call;
pub const lset = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("lset", "LSET", "key", "index", "element", .not_subscriber).call;
pub const ltrim = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("ltrim", "LTRIM", "key", "start", "stop", .not_subscriber).call;
pub const persist = compile.@"(key: RedisKey)"("persist", "PERSIST", "key", .not_subscriber).call;
pub const pexpire = compile.@"(key: RedisKey, value: RedisValue)"("pexpire", "PEXPIRE", "key", "milliseconds", .not_subscriber).call;
pub const pexpireat = compile.@"(key: RedisKey, value: RedisValue)"("pexpireat", "PEXPIREAT", "key", "milliseconds-timestamp", .not_subscriber).call;
pub const pexpiretime = compile.@"(key: RedisKey)"("pexpiretime", "PEXPIRETIME", "key", .not_subscriber).call;
pub const pttl = compile.@"(key: RedisKey)"("pttl", "PTTL", "key", .not_subscriber).call;
pub const randomkey = compile.@"()"("randomkey", "RANDOMKEY", .not_subscriber).call;
pub const rpop = compile.@"(key: RedisKey, ...args: RedisKey[])"("rpop", "RPOP", "key", .not_subscriber).call;
pub const rpoplpush = compile.@"(key: RedisKey, value: RedisValue)"("rpoplpush", "RPOPLPUSH", "source", "destination", .not_subscriber).call;
pub const scan = compile.@"(...strings: string[], options?: ReplyOptions)"("scan", "SCAN", .not_subscriber).call;
pub const scard = compile.@"(key: RedisKey)"("scard", "SCARD", "key", .not_subscriber).call;
pub const sdiff = compile.@"(...strings: string[])"("sdiff", "SDIFF", .not_subscriber).call;
pub const sdiffstore = compile.@"(...strings: string[])"("sdiffstore", "SDIFFSTORE", .not_subscriber).call;
pub const sinter = compile.@"(...strings: string[])"("sinter", "SINTER", .not_subscriber).call;
pub const sintercard = compile.@"(...strings: string[])"("sintercard", "SINTERCARD", .not_subscriber).call;
pub const sinterstore = compile.@"(...strings: string[])"("sinterstore", "SINTERSTORE", .not_subscriber).call;
pub const smismember = compile.@"(...strings: string[])"("smismember", "SMISMEMBER", .not_subscriber).call;
pub const sscan = compile.@"(...strings: string[], options?: ReplyOptions)"("sscan", "SSCAN", .not_subscriber).call;
pub const strlen = compile.@"(key: RedisKey)"("strlen", "STRLEN", "key", .not_subscriber).call;
pub const sunion = compile.@"(...strings: string[])"("sunion", "SUNION", .not_subscriber).call;
pub const sunionstore = compile.@"(...strings: string[])"("sunionstore", "SUNIONSTORE", .not_subscriber).call;
pub const @"type" = compile.@"(key: RedisKey)"("type", "TYPE", "key", .not_subscriber).call;
pub const zcard = compile.@"(key: RedisKey)"("zcard", "ZCARD", "key", .not_subscriber).call;
pub const zcount = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("zcount", "ZCOUNT", "key", "min", "max", .not_subscriber).call;
pub const zlexcount = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("zlexcount", "ZLEXCOUNT", "key", "min", "max", .not_subscriber).call;
pub const zpopmax = compile.@"(key: RedisKey, ...args: RedisKey[])"("zpopmax", "ZPOPMAX", "key", .not_subscriber).call;
pub const zpopmin = compile.@"(key: RedisKey, ...args: RedisKey[])"("zpopmin", "ZPOPMIN", "key", .not_subscriber).call;
pub const zrandmember = compile.@"(key: RedisKey, ...args: RedisKey[])"("zrandmember", "ZRANDMEMBER", "key", .not_subscriber).call;
pub const zrange = compile.@"(...strings: string[])"("zrange", "ZRANGE", .not_subscriber).call;
pub const zrevrange = compile.@"(...strings: string[])"("zrevrange", "ZREVRANGE", .not_subscriber).call;
pub const zrangebyscore = compile.@"(...strings: string[])"("zrangebyscore", "ZRANGEBYSCORE", .not_subscriber).call;
pub const zrevrangebyscore = compile.@"(...strings: string[])"("zrevrangebyscore", "ZREVRANGEBYSCORE", .not_subscriber).call;
pub const zrangebylex = compile.@"(key: RedisKey, ...args: RedisKey[])"("zrangebylex", "ZRANGEBYLEX", "key", .not_subscriber).call;
pub const zrevrangebylex = compile.@"(key: RedisKey, ...args: RedisKey[])"("zrevrangebylex", "ZREVRANGEBYLEX", "key", .not_subscriber).call;
pub const append = compile.@"(key: RedisKey, value: RedisValue)"("append", "APPEND", "key", "value", .not_subscriber).call;
pub const getset = compile.@"(key: RedisKey, value: RedisValue)"("getset", "GETSET", "key", "value", .not_subscriber).call;
pub const hget = compile.@"(key: RedisKey, value: RedisValue)"("hget", "HGET", "key", "field", .not_subscriber).call;
pub const incrby = compile.@"(key: RedisKey, value: RedisValue)"("incrby", "INCRBY", "key", "increment", .not_subscriber).call;
pub const incrbyfloat = compile.@"(key: RedisKey, value: RedisValue)"("incrbyfloat", "INCRBYFLOAT", "key", "increment", .not_subscriber).call;
pub const decrby = compile.@"(key: RedisKey, value: RedisValue)"("decrby", "DECRBY", "key", "decrement", .not_subscriber).call;
pub const lpush = compile.@"(key: RedisKey, value: RedisValue, ...args: RedisValue)"("lpush", "LPUSH", .not_subscriber).call;
pub const lpushx = compile.@"(key: RedisKey, value: RedisValue, ...args: RedisValue)"("lpushx", "LPUSHX", .not_subscriber).call;
pub const pfadd = compile.@"(key: RedisKey, value: RedisValue)"("pfadd", "PFADD", "key", "value", .not_subscriber).call;
pub const rpush = compile.@"(key: RedisKey, value: RedisValue, ...args: RedisValue)"("rpush", "RPUSH", .not_subscriber).call;
pub const rpushx = compile.@"(key: RedisKey, value: RedisValue, ...args: RedisValue)"("rpushx", "RPUSHX", .not_subscriber).call;
pub const setnx = compile.@"(key: RedisKey, value: RedisValue)"("setnx", "SETNX", "key", "value", .not_subscriber).call;
pub const setex = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("setex", "SETEX", "key", "seconds", "value", .not_subscriber).call;
pub const psetex = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("psetex", "PSETEX", "key", "milliseconds", "value", .not_subscriber).call;
pub const zscore = compile.@"(key: RedisKey, value: RedisValue)"("zscore", "ZSCORE", "key", "value", .not_subscriber).call;
pub const zincrby = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("zincrby", "ZINCRBY", "key", "increment", "member", .not_subscriber).call;
pub const zmscore = compile.@"(key: RedisKey, value: RedisValue, ...args: RedisValue)"("zmscore", "ZMSCORE", .not_subscriber).call;
pub const zadd = compile.@"(...strings: string[])"("zadd", "ZADD", .not_subscriber).call;
pub const zscan = compile.@"(...strings: string[], options?: ReplyOptions)"("zscan", "ZSCAN", .not_subscriber).call;
pub const zdiff = compile.@"(...strings: string[])"("zdiff", "ZDIFF", .not_subscriber).call;
pub const zdiffstore = compile.@"(...strings: string[])"("zdiffstore", "ZDIFFSTORE", .not_subscriber).call;
pub const zinter = compile.@"(...strings: string[])"("zinter", "ZINTER", .not_subscriber).call;
pub const zintercard = compile.@"(...strings: string[])"("zintercard", "ZINTERCARD", .not_subscriber).call;
pub const zinterstore = compile.@"(...strings: string[])"("zinterstore", "ZINTERSTORE", .not_subscriber).call;
pub const zunion = compile.@"(...strings: string[])"("zunion", "ZUNION", .not_subscriber).call;
pub const zunionstore = compile.@"(...strings: string[])"("zunionstore", "ZUNIONSTORE", .not_subscriber).call;
pub const zmpop = compile.@"(...strings: string[])"("zmpop", "ZMPOP", .not_subscriber).call;
pub const bzmpop = compile.@"(...strings: string[])"("bzmpop", "BZMPOP", .not_subscriber).call;
pub const bzpopmin = compile.@"(...strings: string[])"("bzpopmin", "BZPOPMIN", .not_subscriber).call;
pub const bzpopmax = compile.@"(...strings: string[])"("bzpopmax", "BZPOPMAX", .not_subscriber).call;
pub const del = compile.@"(key: RedisKey, ...args: RedisKey[])"("del", "DEL", "key", .not_subscriber).call;
pub const mget = compile.@"(key: RedisKey, ...args: RedisKey[], options?: ReplyOptions)"("mget", "MGET", "key", .not_subscriber).call;
pub const mset = compile.@"(...strings: string[])"("mset", "MSET", .not_subscriber).call;
pub const msetnx = compile.@"(...strings: string[])"("msetnx", "MSETNX", .not_subscriber).call;
pub const script = compile.@"(...strings: string[])"("script", "SCRIPT", .not_subscriber).call;
pub const select = compile.@"(...strings: string[])"("select", "SELECT", .not_subscriber).call;
pub const spublish = compile.@"(key: RedisKey, value: RedisValue)"("spublish", "SPUBLISH", "channel", "message", .not_subscriber).call;
pub fn smove(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const source_opt = fromJS(globalObject, callframe.argument(0))?;
    if (source_opt == null) {
        return globalObject.throwInvalidArgumentType("smove", "source", "string or buffer");
    }
    const source = source_opt.?;
    const _source_deinit_guard = DeinitGuard<@TypeOf(source)>{ val: source };
    const destination_opt = fromJS(globalObject, callframe.argument(1))?;
    if (destination_opt == null) {
        return globalObject.throwInvalidArgumentType("smove", "destination", "string or buffer");
    }
    const destination = destination_opt.?;
    const _destination_deinit_guard = DeinitGuard<@TypeOf(destination)>{ val: destination };
    const member_opt = fromJS(globalObject, callframe.argument(2))?;
    if (member_opt == null) {
        return globalObject.throwInvalidArgumentType("smove", "member", "string or buffer");
    }
    const member = member_opt.?;
    const _member_deinit_guard = DeinitGuard<@TypeOf(member)>{ val: member };

    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "SMOVE",
            args: .{ .args = &.{ source, destination, member } },
            meta: .{ .return_as_bool = true },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send SMOVE command", e);
    };
    return promise.toJS();
}
pub const substr = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("substr", "SUBSTR", "key", "start", "end", .not_subscriber).call;
pub const hstrlen = compile.@"(key: RedisKey, value: RedisValue)"("hstrlen", "HSTRLEN", "key", "field", .not_subscriber).call;
pub const zrank = compile.@"(key: RedisKey, ...args: RedisKey[])"("zrank", "ZRANK", "key", .not_subscriber).call;
pub const zrangestore = compile.@"(...strings: string[])"("zrangestore", "ZRANGESTORE", .not_subscriber).call;
pub const zrem = compile.@"(key: RedisKey, ...args: RedisKey[])"("zrem", "ZREM", "key", .not_subscriber).call;
pub const zremrangebylex = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("zremrangebylex", "ZREMRANGEBYLEX", "key", "min", "max", .not_subscriber).call;
pub const zremrangebyrank = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("zremrangebyrank", "ZREMRANGEBYRANK", "key", "start", "stop", .not_subscriber).call;
pub const zremrangebyscore = compile.@"(key: RedisKey, value: RedisValue, value2: RedisValue)"("zremrangebyscore", "ZREMRANGEBYSCORE", "key", "min", "max", .not_subscriber).call;
pub const zrevrank = compile.@"(key: RedisKey, ...args: RedisKey[])"("zrevrank", "ZREVRANK", "key", .not_subscriber).call;
pub const psubscribe = compile.@"(...strings: string[])"("psubscribe", "PSUBSCRIBE", .dont_care).call;
pub const punsubscribe = compile.@"(...strings: string[])"("punsubscribe", "PUNSUBSCRIBE", .dont_care).call;
pub const pubsub = compile.@"(...strings: string[], options?: ReplyOptions)"("pubsub", "PUBSUB", .dont_care).call;
pub const copy = compile.@"(...strings: string[])"("copy", "COPY", .not_subscriber).call;
pub const unlink = compile.@"(key: RedisKey, ...args: RedisKey[])"("unlink", "UNLINK", "key", .not_subscriber).call;
pub const touch = compile.@"(key: RedisKey, ...args: RedisKey[])"("touch", "TOUCH", "key", .not_subscriber).call;
pub const rename = compile.@"(key: RedisKey, value: RedisValue)"("rename", "RENAME", "key", "newkey", .not_subscriber).call;
pub const renamenx = compile.@"(key: RedisKey, value: RedisValue)"("renamenx", "RENAMENX", "key", "newkey", .not_subscriber).call;
pub const dbsize = compile.@"()"("dbsize", "DBSIZE", .not_subscriber).call;
pub const debug = compile.@"(...strings: string[])"("debug", "DEBUG", .not_subscriber).call;
pub const @"eval" = compile.@"(...strings: string[])"("eval", "EVAL", .not_subscriber).call;
pub const flushall = compile.@"(...strings: string[])"("flushall", "FLUSHALL", .not_subscriber).call;
pub const increx = compile.@"(key: RedisKey, value: RedisValue, ...args: RedisValue)"("increx", "INCREX", .not_subscriber).call;
pub const object = compile.@"(...strings: string[])"("object", "OBJECT", .not_subscriber).call;
pub const xautoclaim = compile.@"(...strings: string[], options?: ReplyOptions)"("xautoclaim", "XAUTOCLAIM", .not_subscriber).call;
pub const xgroup = compile.@"(...strings: string[])"("xgroup", "XGROUP", .not_subscriber).call;

pub fn publish(
    client: *JSValkeyClient,
    globalObject: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!JSValue {
    requireNotSubscriber(client, @src().fn_name)?;

    const args_view = callframe.arguments();
    let stack_fallback = std.heap.stackFallback(512, bun.default_allocator);
    let args = std.array_list.Managed(JSArgument).initCapacity(stack_fallback.get(), args_view.len)?;
    const _args_ptr = unsafe { &args };
    const _args_list_guard = DeinitListPtrGuard<@TypeOf(_args_ptr)>{ list: _args_ptr };

    const arg0 = callframe.argument(0);
    if (!arg0.isString()) {
        return globalObject.throwInvalidArgumentType("publish", "channel", "string");
    }
    const channel = (fromJS(globalObject, arg0)?).?;

    args.appendAssumeCapacity(channel);

    const arg1 = callframe.argument(1);
    if (!arg1.isString()) {
        return globalObject.throwInvalidArgumentType("publish", "message", "string");
    }
    const message = (fromJS(globalObject, arg1)?).?;
    args.appendAssumeCapacity(message);

    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &Command{
            command: "PUBLISH",
            args: .{ .args = args.items },
        },
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send PUBLISH command", e);
    };

    return promise.toJS();
}

pub fn subscribe(
    client: *JSValkeyClient,
    globalObject: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!JSValue {
    const sub_args = callframe.argumentsAsArray(2);
    const channel_or_many = sub_args[0];
    const handler_callback = sub_args[1];
    let stack_fallback = std.heap.stackFallback(512, bun.default_allocator);
    const allocator = stack_fallback.get();
    let redis_channels = std.array_list.Managed(JSArgument).initCapacity(allocator, 1)?;
    const _redis_channels_ptr = unsafe { &redis_channels };
    const _redis_channels_list_guard = DeinitListPtrGuard<@TypeOf(_redis_channels_ptr)>{ list: _redis_channels_ptr };

    if (!handler_callback.isCallable()) {
        return globalObject.throwInvalidArgumentType("subscribe", "listener", "function");
    }
    if (!channel_or_many.isString() && !channel_or_many.isArray()) {
        return globalObject.throwInvalidArgumentType("subscribe", "channel", "string or array");
    }

    // Validate all channels before dialing or mutating subscription handlers.
    let validated_channel_args = std.array_list.Managed(JSValue).initCapacity(allocator, 1)?;
    defer validated_channel_args.deinit();

    if (channel_or_many.isArray()) {
        const len = channel_or_many.getLength(globalObject)?;
        if (len == 0) {
            return globalObject.throwInvalidArguments("subscribe requires at least one channel", .{});
        }
        redis_channels.ensureTotalCapacity(len)?;
        validated_channel_args.ensureTotalCapacity(len)?;

        let array_iter = channel_or_many.arrayIterator(globalObject)?;
        while (channel_arg := array_iter.next()?) {
            const channel_opt = fromJS(globalObject, channel_arg)?;
            if (channel_opt == null) {
                return globalObject.throwInvalidArgumentType("subscribe", "channel", "string");
            }
            const channel_val = channel_opt.?;
            if (!std.unicode.utf8ValidateSlice(channel_val.slice())) {
                return globalObject.throwInvalidArguments("Expected channel to be a UTF-8 string", .{});
            }
            const key_js = bun.String.createUTF8ForJS(globalObject, channel_val.slice())?;
            redis_channels.appendAssumeCapacity(channel_val);
            validated_channel_args.appendAssumeCapacity(key_js);
        }
    } else {
        // It is a single string channel
        const channel_opt = fromJS(globalObject, channel_or_many)?;
        if (channel_opt == null) {
            return globalObject.throwInvalidArgumentType("subscribe", "channel", "string");
        }
        const channel_val = channel_opt.?;
        if (!std.unicode.utf8ValidateSlice(channel_val.slice())) {
            return globalObject.throwInvalidArguments("Expected channel to be a UTF-8 string", .{});
        }
        const key_js = bun.String.createUTF8ForJS(globalObject, channel_val.slice())?;
        redis_channels.appendAssumeCapacity(channel_val);
        validated_channel_args.appendAssumeCapacity(key_js);
    }

    if (msg := client.client.sendRejection()) {
        if (client.client.flags.failed_from_subscribe) {
            client.client.flags.failed = false;
            client.client.flags.failed_from_subscribe = false;
            client.client.flags.onclose_notified = false;
            client.client.flags.is_manually_closed = false;
            client.client.flags.needs_to_open_socket = true;
        } else {
            const err_val = valkey.ValkeyClient.sendRejectionError(globalObject, msg);
            return jsc.JSPromise.rejectedPromise(globalObject, err_val).toJS();
        }
    }
    client.ensureDialing();
    if (client.client.flags.is_resp2) {
        const err_val = protocol.valkeyErrorToJS(
            globalObject,
            "Subscriptions need RESP3, but this connection uses RESP2",
            protocol.RedisError.InvalidResponse,
        );
        client.client.failWithJSValue(globalObject, err_val)?;
        return jsc.JSPromise.rejectedPromise(globalObject, err_val).toJS();
    }

    for (channel_arg of validated_channel_args.items) {
        // What we do here is add our receive handler. Notice that this doesn't really do anything until the
        // "SUBSCRIBE" command is sent to redis && we get a response.
        client._subscription_ctx.upsertReceiveHandler(globalObject, channel_arg, handler_callback)?;
    }

    const command: Command = Command{
        command: "SUBSCRIBE",
        args: .{ .args = redis_channels.items },
        meta: .{
            .subscription_request = true,
        },
    };
    const promise = valkeySend(client, 
        globalObject,
        callframe.this(),
        &command,
    ) catch e => {
        // If we catch an error, we need to clean up any handlers we may have added && fall out of subscription mode
        client._subscription_ctx.clearAllReceiveHandlers(globalObject)?;
        return protocol.valkeyErrorToJS(globalObject, "Failed to send SUBSCRIBE command", e);
    };

    return promise.toJS();
}

/// Send redis the UNSUBSCRIBE RESP command && clean up anything necessary after the unsubscribe commoand.
///
/// The subscription context must exist when calling this function.
fn sendUnsubscribeRequestAndCleanup(
    client: *JSValkeyClient,
    this_js: jsc.JSValue,
    globalObject: *jsc.JSGlobalObject,
    redis_channels: []JSArgument,
): bun.JSError!jsc.JSValue {
    // Send UNSUBSCRIBE command
    const command: Command = Command{
        command: "UNSUBSCRIBE",
        args: .{ .args = redis_channels },
        meta: .{
            .subscription_request = true,
        },
    };
    const promise = valkeySend(client, 
        globalObject,
        this_js,
        &command,
    ) catch e => {
        return protocol.valkeyErrorToJS(globalObject, "Failed to send UNSUBSCRIBE command", e);
    };

    return promise.toJS();
}

pub fn unsubscribe(
    client: *JSValkeyClient,
    globalObject: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!JSValue {
    // Check if we're in subscription mode or have an unacknowledged SUBSCRIBE
    if (!client.isSubscriber() && !client.client.hasPendingSubscription() && !client._subscription_ctx.may_unsubscribe) {
        requireSubscriber(client, @src().fn_name)?;
    }

    const args_view = callframe.arguments();

    let stack_fallback = std.heap.stackFallback(512, bun.default_allocator);
    const allocator = stack_fallback.get();
    let redis_channels = std.array_list.Managed(JSArgument).initCapacity(allocator, 1)?;
    const _redis_channels_ptr = unsafe { &redis_channels };
    const _redis_channels_list_guard = DeinitListPtrGuard<@TypeOf(_redis_channels_ptr)>{ list: _redis_channels_ptr };

    // If no arguments, unsubscribe from all channels
    if (args_view.len == 0) {
        client._subscription_ctx.clearAllReceiveHandlers(globalObject)?;
        return sendUnsubscribeRequestAndCleanup(client, callframe.this(), globalObject, redis_channels.items)?;
    }

    // The first argument can be a channel || an array of channels
    const channel_or_many = callframe.argument(0);

    // Get the subscription context
    if (!client._subscription_ctx.is_subscriber && !client.client.hasPendingSubscription()) {
        return jsc.JSPromise.resolvedPromiseValue(globalObject, .js_undefined);
    }

    // Handle .unsubscribe(channel, listener[, ...]) when a listener is provided.
    const listener_opt: JSValue? = if (args_view.len == 2 && !args_view[1].isUndefined())
        args_view[1]
    else if (args_view.len >= 2 && channel_or_many.isString() && args_view[1].isCallable())
        args_view[1]
    else
        null;

    if (listener_cb := listener_opt) {
        // In this case, the first argument is a channel string && the second
        // argument is the handler to remove.
        if (!channel_or_many.isString()) {
            return globalObject.throwInvalidArgumentType(
                "unsubscribe",
                "channel",
                "string",
            );
        }

        const channel = channel_or_many;

        if (!listener_cb.isCallable()) {
            return globalObject.throwInvalidArgumentType(
                "unsubscribe",
                "listener",
                "function",
            );
        }

        // Populate the redis_channels list with the single channel to
        // unsubscribe from. This s important since this list is used to send
        // the UNSUBSCRIBE command to redis. Without client, we would end up
        // unsubscribing from all channels.
        const ch_opt = fromJS(globalObject, channel)?;
        if (ch_opt == null) {
            return globalObject.throwInvalidArgumentType("unsubscribe", "channel", "string");
        }
        redis_channels.appendAssumeCapacity(ch_opt.?);

        const remaining_listeners_opt = client._subscription_ctx.removeReceiveHandler(
            globalObject,
            channel,
            listener_cb,
        ) catch e => return e;
        if (remaining_listeners_opt == null) {
            // Listeners weren't present in the first place, so we can return a
            // resolved promise.
            return jsc.JSPromise.resolvedPromiseValue(globalObject, .js_undefined);
        }
        const remaining_listeners = remaining_listeners_opt.?;

        // In this case, we only want to send the unsubscribe command to redis if there are no more listeners for this
        // channel.
        if (remaining_listeners == 0) {
            return sendUnsubscribeRequestAndCleanup(client, callframe.this(), globalObject, redis_channels.items)?;
        }

        // Otherwise, in order to keep the API consistent, we need to return a resolved promise.
        return jsc.JSPromise.resolvedPromiseValue(globalObject, .js_undefined);
    }

    if (channel_or_many.isArray()) {
        const len = channel_or_many.getLength(globalObject)?;
        if (len == 0) {
            return globalObject.throwInvalidArguments(
                "unsubscribe requires at least one channel",
                .{},
            );
        }

        let validated_channel_args = std.array_list.Managed(JSValue).initCapacity(allocator, 1)?;
        defer validated_channel_args.deinit();

        redis_channels.ensureTotalCapacity(len)?;
        validated_channel_args.ensureTotalCapacity(len)?;
        // Validate all channels before clearing any handlers.
        let array_iter = channel_or_many.arrayIterator(globalObject)?;
        while (channel_arg := array_iter.next()?) {
            const channel_opt = fromJS(globalObject, channel_arg)?;
            if (channel_opt == null) {
                return globalObject.throwInvalidArgumentType("unsubscribe", "channel", "string");
            }
            redis_channels.appendAssumeCapacity(channel_opt.?);
            validated_channel_args.appendAssumeCapacity(channel_arg);
        }
        for (channel_arg of validated_channel_args.items) {
            // Clear the handlers for this channel
            client._subscription_ctx.clearReceiveHandlers(globalObject, channel_arg)?;
        }
    } else if (channel_or_many.isString()) {
        // It is a single string channel
        const channel_opt = fromJS(globalObject, channel_or_many)?;
        if (channel_opt == null) {
            return globalObject.throwInvalidArgumentType("unsubscribe", "channel", "string");
        }
        redis_channels.appendAssumeCapacity(channel_opt.?);
        // Clear the handlers for this channel
        client._subscription_ctx.clearReceiveHandlers(globalObject, channel_or_many)?;
    } else {
        return globalObject.throwInvalidArgumentType("unsubscribe", "channel", "string or array");
    }

    // Now send the unsubscribe command && clean up if necessary
    return sendUnsubscribeRequestAndCleanup(client, callframe.this(), globalObject, redis_channels.items)?;
}

pub fn duplicate(
    client: *JSValkeyClient,
    globalObject: *jsc.JSGlobalObject,
    _: *jsc.CallFrame,
): bun.JSError!JSValue {

    let new_client: *JSValkeyClient = client.cloneWithoutConnecting(globalObject)?;

    const new_client_js = new_client.toJS(globalObject);
    new_client.this_value = jsc.JSRef.initWeak(new_client_js);
    new_client._subscription_ctx = SubscriptionCtx.init(new_client)?;
    // If the original client is already connected && not manually closed, start connecting the new client.
    if (client.client.status == .connected && !client.client.flags.is_manually_closed) {
        // Use strong reference during connection to prevent premature GC
        new_client.client.flags.connection_promise_returns_client = true;
        return new_client.doConnect(globalObject, new_client_js)?;
    }

    return jsc.JSPromise.resolvedPromiseValue(globalObject, new_client_js);
}

// script(subcommand: "LOAD", script: RedisValue)
// select(index: number | string)
// spublish(shardchannel: RedisValue, message: RedisValue)
// smove(source: RedisKey, destination: RedisKey, member: RedisValue)
// substr(key: RedisKey, start: number, end: number)` // Deprecated alias for getrang
// hstrlen(key: RedisKey, field: RedisValue)
// zrank(key: RedisKey, member: RedisValue)
// zrevrank(key: RedisKey, member: RedisValue)
// zscore(key: RedisKey, member: RedisValue)

// cluster(subcommand: "KEYSLOT", key: RedisKey)

pub enum ClientStateRequirement {
    /// The client must be a subscriber (in subscription mode).
    subscriber,
    /// The client must not be a subscriber (not in subscription mode).
    not_subscriber,
    /// We don't care about the client state (subscriber || not).
    dont_care,
}

struct compile {
    static fn testCorrectState(
        client: *JSValkeyClient,
        js_client_prototype_function_name: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
    ): bun.JSError!void {
        return switch (client_state_requirement) {
            .subscriber => requireSubscriber(client, js_client_prototype_function_name),
            .not_subscriber => requireNotSubscriber(client, js_client_prototype_function_name),
            .dont_care => {},
        };
    }

    static fn @"()"(
        comptime name: []const u8,
        comptime command: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
    ): type {
        return struct {
            static fn call(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
                testCorrectState(client, name, client_state_requirement)?;

                const promise = valkeySend(client, 
                    globalObject,
                    callframe.this(),
                    &Command{
            command: command,
                        args: .{ .args = [] },
                    },
                ) catch e => {
                    return protocol.valkeyErrorToJS(globalObject, "Failed to send " ++ command, e);
                };
                return promise.toJS();
            }
        };
    }

    static fn @"(key: RedisKey)"(
        comptime name: []const u8,
        comptime command: []const u8,
        comptime arg0_name: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
    ): type {
        return keyImpl(name, command, arg0_name, client_state_requirement, false);
    }

    static fn @"(key: RedisKey, options?: ReplyOptions)"(
        comptime name: []const u8,
        comptime command: []const u8,
        comptime arg0_name: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
    ): type {
        return keyImpl(name, command, arg0_name, client_state_requirement, true);
    }

    static fn keyImpl(
        comptime name: []const u8,
        comptime command: []const u8,
        comptime arg0_name: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
        comptime allow_reply_options: bool,
    ): type {
        return struct {
            static fn call(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
                testCorrectState(client, name, client_state_requirement)?;

                const key = (fromJS(globalObject, callframe.argument(0))?) ?? {
                    return globalObject.throwInvalidArgumentType(name, arg0_name, "string or buffer");
                };
                const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };

                let return_as_buffer = false;
                if (allow_reply_options && callframe.argumentsCount() > 1) {
                    const opt_arg = callframe.argument(1);
                    if (!opt_arg.isUndefinedOrNull()) {
                        if (b := parseReplyOptions(globalObject, opt_arg, false)?) {
                            return_as_buffer = b;
                        }
                    }
                }

                const promise = valkeySend(client, 
                    globalObject,
                    callframe.this(),
                    &Command{
            command: command,
                        args: .{ .args = &.{key} },
                        meta: .{ .return_as_buffer = return_as_buffer },
                    },
                ) catch e => {
                    return protocol.valkeyErrorToJS(globalObject, "Failed to send " ++ command, e);
                };
                return promise.toJS();
            }
        };
    }

    static fn @"(key: RedisKey, ...args: RedisKey[])"(
        comptime name: []const u8,
        comptime command: []const u8,
        comptime arg0_name: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
    ): type {
        return keyArgsImpl(name, command, arg0_name, client_state_requirement, false);
    }

    static fn @"(key: RedisKey, ...args: RedisKey[], options?: ReplyOptions)"(
        comptime name: []const u8,
        comptime command: []const u8,
        comptime arg0_name: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
    ): type {
        return keyArgsImpl(name, command, arg0_name, client_state_requirement, true);
    }

    static fn keyArgsImpl(
        comptime name: []const u8,
        comptime command: []const u8,
        comptime arg0_name: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
        comptime allow_reply_options: bool,
    ): type {
        return struct {
            static fn call(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
                testCorrectState(client, name, client_state_requirement)?;

                if (callframe.argument(0).isUndefinedOrNull()) {
                    return globalObject.throwMissingArgumentsValue(&.{arg0_name});
                }

                const arguments = callframe.arguments();
                let args = std.array_list.Managed(JSArgument).initCapacity(bun.default_allocator, arguments.len)?;
                const _args_ptr = unsafe { &args };
                const _args_list_guard = DeinitListPtrGuard<@TypeOf(_args_ptr)>{ list: _args_ptr };

                let return_as_buffer = false;
                for (arg of arguments) {
                    if (arg.isUndefinedOrNull()) {
                        continue;
                    }
                    if (allow_reply_options && args.items.len > 0) {
                        if (b := parseReplyOptions(globalObject, arg, true)?) {
                            return_as_buffer = b;
                            break;
                        }
                    }

                    const another = (fromJS(globalObject, arg)?) ?? {
                        return globalObject.throwInvalidArgumentType(name, "additional arguments", "string or buffer");
                    };
                    args.append(another)?;
                }

                const promise = valkeySend(client, 
                    globalObject,
                    callframe.this(),
                    &Command{
            command: command,
                        args: .{ .args = args.items },
                        meta: .{ .return_as_buffer = return_as_buffer },
                    },
                ) catch e => {
                    return protocol.valkeyErrorToJS(globalObject, "Failed to send " ++ command, e);
                };
                return promise.toJS();
            }
        };
    }
    static fn @"(key: RedisKey, value: RedisValue)"(
        comptime name: []const u8,
        comptime command: []const u8,
        comptime arg0_name: []const u8,
        comptime arg1_name: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
    ): type {
        return struct {
            static fn call(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
                testCorrectState(client, name, client_state_requirement)?;

                const key = (fromJS(globalObject, callframe.argument(0))?) ?? {
                    return globalObject.throwInvalidArgumentType(name, arg0_name, "string or buffer");
                };
                const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };
                const value = (fromJS(globalObject, callframe.argument(1))?) ?? {
                    return globalObject.throwInvalidArgumentType(name, arg1_name, "string or buffer");
                };
                const _value_deinit_guard = DeinitGuard<@TypeOf(value)>{ val: value };

                const promise = valkeySend(client, 
                    globalObject,
                    callframe.this(),
                    &Command{
            command: command,
                        args: .{ .args = &.{ key, value } },
                    },
                ) catch e => {
                    return protocol.valkeyErrorToJS(globalObject, "Failed to send " ++ command, e);
                };
                return promise.toJS();
            }
        };
    }

    static fn @"(key: RedisKey, value: RedisValue, value2: RedisValue)"(
        comptime name: []const u8,
        comptime command: []const u8,
        comptime arg0_name: []const u8,
        comptime arg1_name: []const u8,
        comptime arg2_name: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
    ): type {
        return struct {
            static fn call(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
                testCorrectState(client, name, client_state_requirement)?;

                const key = (fromJS(globalObject, callframe.argument(0))?) ?? {
                    return globalObject.throwInvalidArgumentType(name, arg0_name, "string or buffer");
                };
                const _key_deinit_guard = DeinitGuard<@TypeOf(key)>{ val: key };
                const value = (fromJS(globalObject, callframe.argument(1))?) ?? {
                    return globalObject.throwInvalidArgumentType(name, arg1_name, "string or buffer");
                };
                const _value_deinit_guard = DeinitGuard<@TypeOf(value)>{ val: value };
                const value2 = (fromJS(globalObject, callframe.argument(2))?) ?? {
                    return globalObject.throwInvalidArgumentType(name, arg2_name, "string or buffer");
                };
                const _value2_deinit_guard = DeinitGuard<@TypeOf(value2)>{ val: value2 };

                const promise = valkeySend(client, 
                    globalObject,
                    callframe.this(),
                    &Command{
            command: command,
                        args: .{ .args = &.{ key, value, value2 } },
                    },
                ) catch e => {
                    return protocol.valkeyErrorToJS(globalObject, "Failed to send " ++ command, e);
                };
                return promise.toJS();
            }
        };
    }

    static fn @"(...strings: string[])"(
        comptime name: []const u8,
        comptime command: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
    ): type {
        return stringsImpl(name, command, client_state_requirement, false);
    }

    static fn @"(...strings: string[], options?: ReplyOptions)"(
        comptime name: []const u8,
        comptime command: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
    ): type {
        return stringsImpl(name, command, client_state_requirement, true);
    }

    static fn stringsImpl(
        comptime name: []const u8,
        comptime command: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
        comptime allow_reply_options: bool,
    ): type {
        return struct {
            static fn call(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
                testCorrectState(client, name, client_state_requirement)?;

                let args = std.array_list.Managed(JSArgument).initCapacity(bun.default_allocator, callframe.arguments().len)?;
                const _args_ptr = unsafe { &args };
                const _args_list_guard = DeinitListPtrGuard<@TypeOf(_args_ptr)>{ list: _args_ptr };

                let return_as_buffer = false;
                for (arg of callframe.arguments()) {
                    if (allow_reply_options && !arg.isUndefinedOrNull()) {
                        if (b := parseReplyOptions(globalObject, arg, true)?) {
                            return_as_buffer = b;
                            break;
                        }
                    }

                    const another = (fromJS(globalObject, arg)?) ?? {
                        return globalObject.throwInvalidArgumentType(name, "additional arguments", "string or buffer");
                    };
                    args.append(another)?;
                }

                const promise = valkeySend(client, 
                    globalObject,
                    callframe.this(),
                    &Command{
            command: command,
                        args: .{ .args = args.items },
                        meta: .{ .return_as_buffer = return_as_buffer },
                    },
                ) catch e => {
                    return protocol.valkeyErrorToJS(globalObject, "Failed to send " ++ command, e);
                };
                return promise.toJS();
            }
        };
    }

    static fn @"(key: RedisKey, value: RedisValue, ...args: RedisValue)"(
        comptime name: []const u8,
        comptime command: []const u8,
        comptime client_state_requirement: ClientStateRequirement,
    ): type {
        return struct {
            static fn call(client: *JSValkeyClient, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
                testCorrectState(client, name, client_state_requirement)?;

                let args = std.array_list.Managed(JSArgument).initCapacity(bun.default_allocator, callframe.arguments().len)?;
                const _args_ptr = unsafe { &args };
                const _args_list_guard = DeinitListPtrGuard<@TypeOf(_args_ptr)>{ list: _args_ptr };

                for (arg of callframe.arguments()) {
                    if (arg.isUndefinedOrNull()) {
                        continue;
                    }

                    const another = (fromJS(globalObject, arg)?) ?? {
                        return globalObject.throwInvalidArgumentType(name, "additional arguments", "string or buffer");
                    };
                    args.append(another)?;
                }

                const promise = valkeySend(client, 
                    globalObject,
                    callframe.this(),
                    &Command{
            command: command,
                        args: .{ .args = args.items },
                    },
                ) catch e => {
                    return protocol.valkeyErrorToJS(globalObject, "Failed to send " ++ command, e);
                };
                return promise.toJS();
            }
        };
    }
}

const ReplyOptionsKeyCheck = struct {
    unknown_key: (jsc.ZigString.Slice)? = null,

    @callconv("c")
    static fn callback(
        _: *jsc.JSGlobalObject,
        ctx_raw: *!?,
        key: *jsc.ZigString,
        _: JSValue,
        _: bool,
        _: bool,
    ) {
        const ctx: *ReplyOptionsKeyCheck = unsafe { @ptrCast(@alignCast(ctx_raw.?)) };
        if (ctx.unknown_key != null) return;
        const key_slice = key.toSlice(bun.default_allocator);
        if (!std.mem.eql(u8, key_slice.slice(), "buffer")) {
            ctx.unknown_key = key_slice;
        } else {
            key_slice.deinit();
        }
    }
};

fn isPlainReplyOptionsCandidate(globalObject: *jsc.JSGlobalObject, value: JSValue): bool {
    if (!value.isObject() || value.isArray() || value.isStringObjectLike()) {
        return false;
    }
    if (value.asArrayBuffer(globalObject) != null) {
        return false;
    }
    if (value.as(jsc.WebCore.Blob) != null) {
        return false;
    }
    return true;
}

fn parseReplyOptions(
    globalObject: *jsc.JSGlobalObject,
    value: JSValue,
    require_buffer_key: bool,
): bun.JSError!(bool?) {
    if (!isPlainReplyOptionsCandidate(globalObject, value)) {
        return null;
    }

    const buf_prop = value.get(globalObject, "buffer")?;
    if (require_buffer_key && buf_prop == null) {
        return null;
    }

    if (require_buffer_key) {
        let check = ReplyOptionsKeyCheck{};
        value.forEachProperty(globalObject, unsafe { &check }, ReplyOptionsKeyCheck.callback)?;
        if (unknown := check.unknown_key) {
            const _unknown_guard = DeinitGuard<@TypeOf(unknown)>{ val: unknown };
            return globalObject.throw("Unknown option \"{s}\": only \"buffer\" is supported here", .{unknown.slice()});
        }
    }

    if (buf_val := buf_prop) {
        if (buf_val.isUndefined()) {
            return false;
        }
        if (b := buf_val.getBoolean()) {
            return b;
        }
        if (buf_val.isNull()) {
            return globalObject.ERR(.INVALID_ARG_TYPE, "\"options.buffer\" property must be of type boolean", .{}).throw();
        }
        const got_type = bun.String.init(buf_val.jsTypeString(globalObject).getZigString(globalObject));
        return globalObject.ERR(.INVALID_ARG_TYPE, "\"options.buffer\" property must be of type boolean, got {f}", .{got_type}).throw();
    }

    return false;
}

fn fromJS(globalObject: *jsc.JSGlobalObject, value: JSValue): !(JSArgument?) {
    if (value.isUndefinedOrNull()) {
        return null;
    }

    if (value.isNumber()) {
        // Allow numbers to be passed as strings.
        const str = value.toJSString(globalObject)?;
        return JSArgument.fromJSMaybeFile(globalObject, bun.default_allocator, str.toJS(), true)?;
    }

    return JSArgument.fromJSMaybeFile(globalObject, bun.default_allocator, value, false)?;
}
