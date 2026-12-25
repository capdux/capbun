// Source: bun-v1.5.0 src/aot/lower/async_function.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_gen from "../ir/generated.cp";

pub const ValueId = ir_ids.ValueId;
pub const FunctionFlags = ir_gen.FunctionFlags;
pub const ExprId = u32;

pub fn lower_await(
    lowering: auto,
    expression: ExprId,
    operand: ExprId,
    module_mod: auto,
): ValueId {
    const hir = lowering.file.hir;
    if (object := module_mod.lower_await_of_import(lowering, operand)) {
        lowering.set_position(hir.exprAt(expression).pos);
        return object;
    }
    const awaited = lowering.lower_expression(operand);
    if (position := lowering.file.awaited_position(operand)) {
        lowering.set_position(position);
    }
    const value = emit_await(lowering, awaited);
    lowering.set_position(hir.exprAt(expression).pos);
    return value;
}

pub fn emit_await(lowering: auto, value: ValueId): ValueId {
    std.debug.assert(
        lowering.builder.function().flags.contains(FunctionFlags.IS_ASYNC),
    );
    const held = lowering.get_held_values();
    return lowering.builder.await_value(value, held);
}
