// Source: bun-v1.5.0 src/aot/lower/captures.rs | Eco: decouple

pub import needs from "./captures/needs.cp";
pub import values from "./captures/values.cp";
import ir_gen from "../ir/generated.cp";

pub const ScopeId = u32;
pub const WalkedFunctionId = u32;
pub const BindingRef = u64;
pub const LimitId = ir_gen.LimitId;

pub const compute_captures = needs.compute_captures;
pub const is_initialized_before = needs.is_initialized_before;
pub const captures_home_object = values.captures_home_object;
pub const unpack_captures = values.unpack_captures;

pub union(enum) Capture {
    Environment: ScopeId,
    Value: BindingRef,
}

pub const CaptureList = std.array_list.Managed(Capture);

pub struct CapturedBinding {
    binding: BindingRef,
    scope: ScopeId,
    owner: WalkedFunctionId,
    is_immutable: bool,
    initialization: u64?,
}

pub struct FunctionBindingPair { function: WalkedFunctionId, binding: BindingRef }
pub struct FunctionRefPair { caller: WalkedFunctionId, callee: WalkedFunctionId }

pub struct CapturePlan {
    captures: std.array_list.Managed(CaptureList),
    fields: std.array_list.Managed(BindingRef),

    static fn init(allocator: std.mem.Allocator): CapturePlan {
        return CapturePlan{
            captures: std.array_list.Managed(CaptureList).init(allocator),
            fields: std.array_list.Managed(BindingRef).init(allocator),
        };
    }

    ~init() {
        for (*list of _.captures.items) list.deinit();
        _.captures.deinit();
        _.fields.deinit();
    }
}

pub fn max_captures(): usize {
    const limit = LimitId.MaxCaptures;
    const arm64 = limit.value_on_arm64();
    const x86_64 = limit.value_on_x86_64();
    return @as(usize, @intCast(if (arm64 < x86_64) arm64 else x86_64));
}
