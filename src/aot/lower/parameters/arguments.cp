// Source: bun-v1.5.0 src/aot/lower/parameters/arguments.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import ir_gen from "../../ir/generated.cp";

pub const ValueId = ir_ids.ValueId;
pub const FunctionFlags = ir_gen.FunctionFlags;

pub fn create_arguments_object(
    lowering: auto,
    unit: auto,
    parameters: []const ValueId,
): ValueId? {
    let callee: ValueId? = null;
    switch (lowering.file.scopes.arguments_object(unit)) {
        .None => return null,
        .Unmapped => callee = null,
        .Mapped => {
            callee = lowering.builder.callee() ?? unreachable;
        }
    }
    const count = lowering.builder.argument_count() ?? unreachable;
    const function = lowering.builder.function();
    const declared_count = function.parameters.len;
    const has_rest_parameter = function.flags.contains(FunctionFlags.HAS_REST_PARAMETER);
    let positional_count: usize = declared_count;
    let rest_opt: ValueId? = null;
    if (has_rest_parameter) {
        const last = declared_count - 1;
        positional_count = last;
        rest_opt = lowering.builder.parameter(@as(u32, @intCast(last)));
    } else {
        rest_opt = lowering.builder.hidden_rest();
    }
    const rest = rest_opt ?? unreachable;
    const positional = parameters[0..positional_count];
    if (callee_val := callee) {
        return lowering.builder.create_mapped_arguments(callee_val, count, rest, positional);
    }
    return lowering.builder.create_unmapped_arguments(count, rest, positional);
}
