// Source: bun-v1.5.0 src/runtime/socket/JSSocketHandlers.rs | Eco: bun-only
//! CP view of `Bun::JSSocketHandlers` (`src/jsc/bindings/JSSocketHandlers.cpp`):
//! a GC-visited internal-fields cell holding a socket context's JS callbacks
//! and its pending `Bun.connect` promise.

import bun from "bun";
const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const Strong = jsc.Strong;

@c {
    fn Bun__SocketHandlers__create(global: *JSGlobalObject, callbacks: [*]const JSValue): JSValue;
    fn Bun__SocketHandlers__getField(cell: JSValue, index: u32): JSValue;
    fn Bun__SocketHandlers__setField(global: *JSGlobalObject, cell: JSValue, index: u32, value: JSValue);
    fn Bun__SocketHandlers__setCallbacks(global: *JSGlobalObject, cell: JSValue, callbacks: [*]const JSValue);
}

enum Field: u32 {
    Open = 0,
    Close,
    Data,
    Writable,
    Timeout,
    ConnectError,
    End,
    Error,
    Handshake,
    Session,
    Keylog,
    ServerName,
    AlpnCallback,
    PskCallback,
    WriteComplete,
    Promise,
}

pub const CALLBACK_COUNT: usize = @intFromEnum(Field.Promise);

@root struct JSSocketHandlers {
    cell: JSValue,

    static fn create(global: *JSGlobalObject, cbs: *const [CALLBACK_COUNT]JSValue): JSSocketHandlers {
        return JSSocketHandlers{
            cell: unsafe { Bun__SocketHandlers__create(global, cbs) },
        };
    }

    fn toJS(): JSValue {
        return _.cell;
    }

    fn root(global: *JSGlobalObject): Strong {
        return Strong.create(_.cell, global);
    }

    fn onOpen(): JSValue { return _.get(.Open); }
    fn onClose(): JSValue { return _.get(.Close); }
    fn onData(): JSValue { return _.get(.Data); }
    fn onWritable(): JSValue { return _.get(.Writable); }
    fn onTimeout(): JSValue { return _.get(.Timeout); }
    fn onConnectError(): JSValue { return _.get(.ConnectError); }
    fn onEnd(): JSValue { return _.get(.End); }
    fn onError(): JSValue { return _.get(.Error); }
    fn onHandshake(): JSValue { return _.get(.Handshake); }
    fn onSession(): JSValue { return _.get(.Session); }
    fn onKeylog(): JSValue { return _.get(.Keylog); }
    fn onServerName(): JSValue { return _.get(.ServerName); }
    fn onAlpnCallback(): JSValue { return _.get(.AlpnCallback); }
    fn onPskCallback(): JSValue { return _.get(.PskCallback); }
    fn onWriteComplete(): JSValue { return _.get(.WriteComplete); }

    fn callbacks(): [CALLBACK_COUNT]JSValue {
        let res: [CALLBACK_COUNT]JSValue = undefined;
        res[0] = _.onOpen();
        res[1] = _.onClose();
        res[2] = _.onData();
        res[3] = _.onWritable();
        res[4] = _.onTimeout();
        res[5] = _.onConnectError();
        res[6] = _.onEnd();
        res[7] = _.onError();
        res[8] = _.onHandshake();
        res[9] = _.onSession();
        res[10] = _.onKeylog();
        res[11] = _.onServerName();
        res[12] = _.onAlpnCallback();
        res[13] = _.onPskCallback();
        res[14] = _.onWriteComplete();
        return res;
    }

    fn setCallbacks(global: *JSGlobalObject, cbs: *const [CALLBACK_COUNT]JSValue) {
        unsafe { Bun__SocketHandlers__setCallbacks(global, _.cell, cbs); }
    }

    fn clearOnOpen(global: *JSGlobalObject) {
        _.set(global, .Open, .zero);
    }

    fn setPromise(global: *JSGlobalObject, promise: JSValue) {
        _.set(global, .Promise, promise);
    }

    fn takePromise(global: *JSGlobalObject): JSValue? {
        const promise = _.get(.Promise);
        if (promise == .zero) return null;
        _.set(global, .Promise, .zero);
        return promise;
    }

    fn get(field: Field): JSValue {
        const value = Bun__SocketHandlers__getField(_.cell, @intFromEnum(field));
        if (value.isUndefined()) return .zero;
        return value;
    }

    fn set(global: *JSGlobalObject, field: Field, value: JSValue) {
        const stored = if (value == .zero) JSValue.js_undefined else value;
        Bun__SocketHandlers__setField(global, _.cell, @intFromEnum(field), stored);
    }
}
