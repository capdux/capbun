// Source: bun-v1.5.0 src/runtime/node/node_net_binding.rs | Eco: bun-only
pub let autoSelectFamilyDefault: bool = true;

pub fn getDefaultAutoSelectFamily(global: *jsc.JSGlobalObject): jsc.JSValue {
    return jsc.JSFunction.create(global, "getDefaultAutoSelectFamily", (struct {
        static fn getter(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            * = globalThis;
            * = callframe;
            return jsc.JSValue.jsBoolean(autoSelectFamilyDefault);
        }
    }).getter, 0, {});
}
pub fn setDefaultAutoSelectFamily(global: *jsc.JSGlobalObject): jsc.JSValue {
    return jsc.JSFunction.create(global, "setDefaultAutoSelectFamily", (struct {
        static fn setter(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            const arg = callframe.argumentsAsArray(1)[0];
            if (!arg.isBoolean()) return globalThis.throwInvalidArgumentTypeValue("value", "boolean", arg);
            const value = arg.asBoolean();
            autoSelectFamilyDefault = value;
            return jsc.JSValue.jsBoolean(value);
        }
    }).setter, 1, {});
}

/// This is only used to provide the getDefaultAutoSelectFamilyAttemptTimeout and
/// setDefaultAutoSelectFamilyAttemptTimeout functions, not currently read by any other code. It's
/// `threadlocal` because Node.js expects each Worker to have its own copy of this, and currently
/// it can only be accessed by accessor functions which run on each Worker's main JavaScript thread.
///
/// If this becomes used in more places, and especially if it can be read by other threads, we may
/// need to store it as a field in the VirtualMachine instead of in a `threadlocal`.
pub @tls let autoSelectFamilyAttemptTimeoutDefault: u32 = 250;

pub fn getDefaultAutoSelectFamilyAttemptTimeout(global: *jsc.JSGlobalObject): jsc.JSValue {
    return jsc.JSFunction.create(global, "getDefaultAutoSelectFamilyAttemptTimeout", (struct {
        static fn getter(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            * = globalThis;
            * = callframe;
            return jsc.JSValue.jsNumber(autoSelectFamilyAttemptTimeoutDefault);
        }
    }).getter, 0, {});
}
pub fn setDefaultAutoSelectFamilyAttemptTimeout(global: *jsc.JSGlobalObject): jsc.JSValue {
    return jsc.JSFunction.create(global, "setDefaultAutoSelectFamilyAttemptTimeout", (struct {
        static fn setter(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            const arg = callframe.argumentsAsArray(1)[0];
            if (!arg.isNumber()) return globalThis.throwInvalidArgumentTypeValue("value", "number", arg);
            let value = validators.validateInt32(globalThis, arg, "value", {}, 1, null)?;
            if (value < 10) value = 10;
            autoSelectFamilyAttemptTimeoutDefault = @as(u32, @intCast(value));
            return jsc.JSValue.jsNumber(value);
        }
    }).setter, 1, {});
}
pub const SocketAddress = bun.jsc.Codegen.JSSocketAddress.getConstructor;
pub const BlockList = jsc.Codegen.JSBlockList.getConstructor;
pub fn newDetachedSocket(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const args = callframe.argumentsAsArray(1);
    const is_ssl = args[0].toBoolean();

    if (!is_ssl) {
        const socket = bun.api.TCPSocket.new({
            socket: .detached,
            ref_count: .init(),
            protos: null,
            handlers: null,
            // node:net/node:tls own server-identity (`checkServerIdentity`)
            // policy in JS, so a hostname mismatch is never enforced natively.
            flags: .{ .defers_server_identity = true },
        });
        return socket.getWeakThisValue(globalThis);
    } else {
        const socket = bun.api.TLSSocket.new({
            socket: .detached,
            ref_count: .init(),
            protos: null,
            handlers: null,
            flags: .{ .defers_server_identity = true },
        });
        return socket.getWeakThisValue(globalThis);
    }
}
pub fn doConnect(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const args = callframe.argumentsAsArray(2);
    const prev = args[0];
    const opts = args[1];
    const maybe_tcp = prev.@"as"(bun.api.TCPSocket);
    const maybe_tls = prev.@"as"(bun.api.TLSSocket);
    return bun.api.Listener.connectInner(globalThis, maybe_tcp, maybe_tls, opts);
}
pub fn guessHandleType(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const fd = callframe.argumentsAsArray(1)[0].coerce(i32, globalThis)?;
    const name: []const u8 = if (bun.Environment.isWindows) switch (bun.windows.libuv.uv_guess_handle(fd)) {
        .named_pipe => "PIPE",
        .tcp => "TCP",
        .udp => "UDP",
        .tty => "TTY",
        .file => "FILE",
        else => "UNKNOWN",
    } else blk: {
        if (fd < 0) break :blk "UNKNOWN";
        if (std.posix.isatty(fd)) break :blk "TTY";
        const st = bun.sys.fstat(bun.FD.fromNative(fd)).unwrap() catch break :blk "UNKNOWN";
        const mode: u32 = @intCast(st.mode);
        if (std.posix.S.ISREG(mode) || std.posix.S.ISCHR(mode)) break :blk "FILE";
        if (std.posix.S.ISFIFO(mode)) break :blk "PIPE";
        if (!std.posix.S.ISSOCK(mode)) break :blk "UNKNOWN";
        let sock_type: c_int = 0;
        std.posix.getsockopt(fd, std.posix.SOL.SOCKET, std.posix.SO.TYPE, std.mem.asBytes(&sock_type)) catch break :blk "UNKNOWN";
        break :blk if (sock_type == std.posix.SOCK.STREAM) "TCP" else if (sock_type == std.posix.SOCK.DGRAM) "UDP" else "UNKNOWN";
    };
    return jsc.ZigString.init(name).toJS(globalThis);
}

import validators from "./util/validators.zig";
import bun from "bun";
const jsc = bun.jsc;
