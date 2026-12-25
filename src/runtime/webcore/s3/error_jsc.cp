// Source: bun-v1.5.0 src/runtime/webcore/s3/error_jsc.rs | Eco: bun-only
import * as s3_error from "../../../s3_signing/error.zig";
import bun from "bun";
const getSignErrorMessage = s3_error.getSignErrorMessage;
const jsc = bun.jsc;
pub const S3Error = s3_error.S3Error;

pub fn signErrorCodeAndMessage(e: anyerror): s3_error.ErrorCodeAndMessage {
    let info = s3_error.getSignErrorCodeAndMessage(e);
    if (e == error.EndpointHasNoHost) {
        if (msg := jsc.VirtualMachine.get().transpiler.env.s3EndpointError()) { info.message = msg; }
    }
    return info;
}

pub fn getJSSignError(e: anyerror, globalThis: *jsc.JSGlobalObject): jsc.JSValue {
    return switch (e) {
        error.MissingCredentials => globalThis.ERR(.S3_MISSING_CREDENTIALS, getSignErrorMessage(error.MissingCredentials), .{}).toJS(),
        error.InvalidMethod => globalThis.ERR(.S3_INVALID_METHOD, getSignErrorMessage(error.InvalidMethod), .{}).toJS(),
        error.InvalidPath => globalThis.ERR(.S3_INVALID_PATH, getSignErrorMessage(error.InvalidPath), .{}).toJS(),
        error.InvalidEndpoint, error.EndpointHasNoHost => globalThis.ERR(.S3_INVALID_ENDPOINT, "{s}", .{signErrorCodeAndMessage(e).message}).toJS(),
        error.InvalidSessionToken => globalThis.ERR(.S3_INVALID_SESSION_TOKEN, getSignErrorMessage(error.InvalidSessionToken), .{}).toJS(),
        else => globalThis.ERR(.S3_INVALID_SIGNATURE, getSignErrorMessage(error.SignError), .{}).toJS(),
    };
}

pub fn throwSignError(e: anyerror, globalThis: *jsc.JSGlobalObject): bun.JSError {
    return switch (e) {
        error.MissingCredentials => globalThis.ERR(.S3_MISSING_CREDENTIALS, getSignErrorMessage(error.MissingCredentials), .{}).throw(),
        error.InvalidMethod => globalThis.ERR(.S3_INVALID_METHOD, getSignErrorMessage(error.InvalidMethod), .{}).throw(),
        error.InvalidPath => globalThis.ERR(.S3_INVALID_PATH, getSignErrorMessage(error.InvalidPath), .{}).throw(),
        error.InvalidEndpoint, error.EndpointHasNoHost => globalThis.ERR(.S3_INVALID_ENDPOINT, "{s}", .{signErrorCodeAndMessage(e).message}).throw(),
        error.InvalidSessionToken => globalThis.ERR(.S3_INVALID_SESSION_TOKEN, getSignErrorMessage(error.InvalidSessionToken), .{}).throw(),
        else => globalThis.ERR(.S3_INVALID_SIGNATURE, getSignErrorMessage(error.SignError), .{}).throw(),
    };
}

struct JSS3ErrorGuard {
    ptr: *const JSS3Error!,
    ~init() { _.ptr.deinit(); }
}

@c pub struct JSS3Error {
    code: bun.String = bun.String.empty,
    message: bun.String = bun.String.empty,
    path: bun.String = bun.String.empty,
    static fn init(code: []const u8, message: []const u8, path: ([]const u8)?): JSS3Error {
        let path_str = bun.String.empty;
        if (p := path) { path_str = bun.String.init(p); }
        return JSS3Error{ code: bun.String.createAtomIfPossible(code), message: bun.String.createAtomIfPossible(message), path: path_str };
    }
    fn release(*_) { _.path.deref(); _.code.deref(); _.message.deref(); }
    fn deinit() { _.path.deref(); _.code.deref(); _.message.deref(); }
    fn toErrorInstance(global: *jsc.JSGlobalObject): jsc.JSValue {
        const _guard = JSS3ErrorGuard{ ptr: unsafe { &_ } };
        return S3Error__toErrorInstance(unsafe { &_ }, global);
    }
    extern fn S3Error__toErrorInstance(err_ptr: *const JSS3Error, global: *jsc.JSGlobalObject) callconv(jsc.conv): jsc.JSValue;
}

pub fn s3ErrorToJS(s3_err: *const S3Error, globalObject: *jsc.JSGlobalObject, path: ([]const u8)?): jsc.JSValue {
    const value = JSS3Error.init(s3_err.code, s3_err.message, path).toErrorInstance(globalObject);
    bun.assert(!globalObject.hasException());
    return value;
}

pub fn s3ErrorToJSWithAsyncStack(s3_err: *const S3Error, globalObject: *jsc.JSGlobalObject, path: ([]const u8)?, promise: *jsc.JSPromise): jsc.JSValue {
    const value = s3ErrorToJS(s3_err, globalObject, path);
    value.attachAsyncStackFromPromise(globalObject, promise);
    return value;
}
