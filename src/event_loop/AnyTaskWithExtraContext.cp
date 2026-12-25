// Source: bun-v1.5.0 src/event_loop/AnyTaskWithExtraContext.rs | Eco: decouple
//! Type-erased task carrying two context pointers.
//! Generally, prefer jsc.Task instead of this.

import bun from "bun";

const jsc = bun.jsc;
const Task = jsc.Task;

type CallbackFn = *const fn (*!, *!);

fn defaultCallback(raw: *!, extra: *!) { * = raw; * = extra; unreachable; }

fn AutoDeinitWrapper(comptime Ptr: type, comptime fieldName: [:0]const u8): type {
    return struct {
        any_task: AnyTaskWithExtraContext,
        wrapped: *Ptr,
        static fn function(raw: *!, extra: *!) {
            unsafe {
                const that: *@This() = @ptrCast(@alignCast(raw));
                defer bun.destroy(that);
                @field(Ptr, fieldName)(that.wrapped, extra);
            }
        }
    };
}

@root struct AnyTaskWithExtraContext {
    ctx: *!? = null,
    callback: CallbackFn = &defaultCallback,
    next: (*AnyTaskWithExtraContext)? = null,

    static fn initDefault(): AnyTaskWithExtraContext {
        return AnyTaskWithExtraContext{ ctx: null, callback: &defaultCallback, next: null };
    }

    static fn fromCallbackAutoDeinit(ptr: auto, comptime fieldName: [:0]const u8): *AnyTaskWithExtraContext {
        const Ptr = std.meta.Child(@TypeOf(ptr));
        const Wrapper = AutoDeinitWrapper(Ptr, fieldName);
        const task = bun.new(Wrapper, Wrapper{
            any_task: AnyTaskWithExtraContext{
                callback: &Wrapper.function,
                ctx: null,
            },
            wrapped: ptr,
        });
        task.any_task.ctx = task;
        unsafe {
            return &task.any_task;
        }
    }

    fn from(*_, any_val: auto, comptime field: []const u8): *AnyTaskWithExtraContext {
        const TheTask = AnyTaskWithExtraContext.New(std.meta.Child(@TypeOf(any_val)), void, @field(std.meta.Child(@TypeOf(any_val)), field));
        _.* = TheTask.init(any_val);
        return _;
    }

    fn run(*_, extra: *!) {
        @setRuntimeSafety(false);
        const cb = _.callback;
        const context = _.ctx;
        cb(context.?, extra);
    }

    static fn New(comptime Type: type, comptime ContextType: type, comptime Callback: auto): type {
        return struct {
            static fn init(ctx: *Type): AnyTaskWithExtraContext {
                return AnyTaskWithExtraContext{
                    callback: wrap,
                    ctx: ctx,
                };
            }

            static fn wrap(raw: *!?, extra: *!?) {
                unsafe {
                    @call(bun.callmod_inline, Callback, .{ @as(*Type, raw.?), @as(*ContextType, extra.?) });
                }
            }
        };
    }
}
