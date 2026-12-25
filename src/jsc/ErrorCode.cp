// Source: bun-v1.5.0 src/jsc/ErrorCode.rs | Eco: bun-only
import bun from "bun";

const ErrorCodeInt = u16;

@c {
    fn Bun__createErrorWithCode(global: *bun.jsc.JSGlobalObject, code: ErrorCode, message: *const bun.String): bun.jsc.JSValue;
}

pub enum ErrorCode: ErrorCodeInt {
    _,

    static fn @"from"(code: anyerror): ErrorCode {
        return @as(ErrorCode, @enumFromInt(@intFromError(code)));
    }

    fn toError(): anyerror {
        return @errorFromInt(@intFromEnum(_));
    }

    /// bun-v1.5.0: construct JS Error with pre-built bun.String message (preserves unpaired surrogates).
    fn withMessage(global: *bun.jsc.JSGlobalObject, message: *const bun.String): bun.jsc.JSValue {
        return Bun__createErrorWithCode(global, _, message);
    }

    pub const ParserError = @intFromEnum(ErrorCode.@"from"(error.ParserError));
    pub const JSErrorObject = @intFromEnum(ErrorCode.@"from"(error.JSErrorObject));

    pub const Type = ErrorCodeInt;
}

comptime {
    const parser_error = ErrorCode.ParserError;
    const js_error_object = ErrorCode.JSErrorObject;
    @export(&parser_error, .{ name: "Zig_ErrorCodeParserError" });
    @export(&js_error_object, .{ name: "Zig_ErrorCodeJSErrorObject" });
}
