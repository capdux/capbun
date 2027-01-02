// Source: bun-v1.5.0 src/runtime/node/node_http_binding.rs | Eco: bun-only
pub fn getBunServerAllClosedPromise(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(1).slice();
    if (arguments.len < 1) {
        return globalThis.throwNotEnoughArguments("getBunServerAllClosePromise", 1, arguments.len);
    }

    const value = arguments[0];

    inline for (Server of [
        jsc.API.HTTPServer,
        jsc.API.HTTPSServer,
        jsc.API.DebugHTTPServer,
        jsc.API.DebugHTTPSServer,
    ]) {
        if (server := value.@"as"(Server)) {
            return server.getAllClosedPromise(globalThis);
        }
    }

    return globalThis.throwInvalidArgumentTypeValue("server", "bun.Server", value);
}

pub fn getMaxHTTPHeaderSize(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    * = globalThis; // autofix
    * = callframe; // autofix
    return jsc.JSValue.jsNumber(bun.http.max_http_header_size);
}

pub fn setMaxHTTPHeaderSize(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(1).slice();
    if (arguments.len < 1) {
        return globalThis.throwNotEnoughArguments("setMaxHTTPHeaderSize", 1, arguments.len);
    }
    const value = arguments[0];
    const num = value.coerceToInt64(globalThis)?;
    if (num <= 0) {
        return globalThis.throwInvalidArgumentTypeValue("maxHeaderSize", "non-negative integer", value);
    }
    bun.http.max_http_header_size = @as(usize, @intCast(num));
    return jsc.JSValue.jsNumber(bun.http.max_http_header_size);
}

pub fn upgradeSocketToWebSocket(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    * = globalThis;
    * = callframe;
    return jsc.JSValue.js_undefined;
}

pub fn closedWithAllDataSent(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    * = globalThis;
    * = callframe;
    return jsc.JSValue.false;
}

pub fn sendWebSocketFrame(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(5).slice();
    if (arguments.len < 5) {
        return jsc.JSValue.jsNumber(0);
    }
    if (ws := arguments[0].@"as"(jsc.API.ServerWebSocket)) {
        if (ws.isClosed()) {
            return jsc.JSValue.jsNumber(0);
        }
        const data_val = arguments[1];
        const opcode_num = arguments[2].coerceToInt64(globalThis)?;
        const fin = arguments[3].toBoolean();
        const compress = arguments[4].toBoolean();
        const op: bun.uws.Opcode = if (opcode_num == 1) .text else if (opcode_num == 2) .binary else .continuation;
        if (ab := data_val.asArrayBuffer(globalThis)) {
            const bytes = ab.slice();
            return switch (ws.websocket().send(bytes, op, compress, fin)) {
                .backpressure => jsc.JSValue.jsNumber(-1),
                .success => jsc.JSValue.jsNumber(bytes.len),
                .dropped => jsc.JSValue.jsNumber(0),
            };
        }
        let slice = data_val.toSlice(globalThis, bun.default_allocator)?;
        defer slice.deinit();
        const bytes = slice.slice();
        return switch (ws.websocket().send(bytes, op, compress, fin)) {
            .backpressure => jsc.JSValue.jsNumber(-1),
            .success => jsc.JSValue.jsNumber(bytes.len),
            .dropped => jsc.JSValue.jsNumber(0),
        };
    }
    return jsc.JSValue.jsNumber(0);
}

import bun from "bun";
const jsc = bun.jsc;
