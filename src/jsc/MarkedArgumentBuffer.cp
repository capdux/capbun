// Source: bun-v1.5.0 src/jsc/MarkedArgumentBuffer.rs | Eco: bun-only
@c {
    fn MarkedArgumentBuffer__append(args: *MarkedArgumentBuffer, value: JSValue);
    fn MarkedArgumentBuffer__size(args: *const MarkedArgumentBuffer): usize;
    fn MarkedArgumentBuffer__constructArray(args: *const MarkedArgumentBuffer, global: *jsc.JSGlobalObject): JSValue;
    fn MarkedArgumentBuffer__constructArrayOfRange(args: *const MarkedArgumentBuffer, global: *jsc.JSGlobalObject, start: usize, end: usize): JSValue;
    fn MarkedArgumentBuffer__run(ctx: *!, cb: @c fn (ctx: *!, args: *!): void);
}

@opaque pub struct MarkedArgumentBuffer {
    fn append(*_, value: JSValue) {
        MarkedArgumentBuffer__append(_, value);
    }

    fn size(): usize {
        return MarkedArgumentBuffer__size(unsafe { &_ });
    }

    fn constructArray(globalThis: *jsc.JSGlobalObject): bun.JSError!JSValue {
        return jsc.fromJSHostCall(globalThis, @src(), MarkedArgumentBuffer__constructArray, .{ unsafe { &_ }, globalThis });
    }

    fn constructArrayOfRange(globalThis: *jsc.JSGlobalObject, start: usize, end: usize): bun.JSError!JSValue {
        return jsc.fromJSHostCall(globalThis, @src(), MarkedArgumentBuffer__constructArrayOfRange, .{ unsafe { &_ }, globalThis, start, end });
    }

    static fn run(comptime T: type, ctx: *T, func: @c fn (ctx: *T, args: *MarkedArgumentBuffer): void) {
        unsafe {
            MarkedArgumentBuffer__run(@ptrCast(ctx), @ptrCast(func));
        }
    }

    static fn wrap(comptime function: fn (globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame, marked_argument_buffer: *MarkedArgumentBuffer): bun.JSError!jsc.JSValue): jsc.JSHostFnZig {
        return struct {
            static fn wrapper(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
                const Context = struct {
                    result: bun.JSError!jsc.JSValue,
                    globalThis: *jsc.JSGlobalObject,
                    callframe: *jsc.CallFrame,
                    @callconv("c")
                    fn run(*_, marked_argument_buffer: *MarkedArgumentBuffer) {
                        _.result = function(_.globalThis, _.callframe, marked_argument_buffer);
                    }
                };

                let ctx = Context{
                    globalThis: globalThis,
                    callframe: callframe,
                    result: undefined,
                };
                jsc.MarkedArgumentBuffer.run(Context, &ctx, &Context.run);
                return ctx.result?;
            }
        }.wrapper;
    }
}

import bun from "bun";

const jsc = bun.jsc;
const JSValue = jsc.JSValue;
