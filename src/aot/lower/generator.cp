// Source: bun-v1.5.0 src/aot/lower/generator.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_declared from "../ir/declared.cp";
import ir_gen from "../ir/generated.cp";
import ir_ssa from "../ir/ssa.cp";

pub const ValueId = ir_ids.ValueId;
pub const DeclaredType = ir_declared.DeclaredType;
pub const PositionFlags = ir_declared.PositionFlags;
pub const FunctionFlags = ir_gen.FunctionFlags;
pub const ResumeMode = ir_gen.ResumeMode;
pub const YieldResult = ir_gen.YieldResult;
pub const Edge = ir_ssa.Edge;

pub const ExprId = u32;
pub const FnId = u32;
pub const BindingRef = u64;

const MOST_VALUES_THAT_WAIT_WHERE_FRAMES_ARE_SAVED: usize = 32;

pub struct CoroutineState {
    yielded: DeclaredType?,
    held: std.array_list.Managed(BindingRef),

    static fn init(allocator: std.mem.Allocator): CoroutineState {
        return CoroutineState{
            yielded: null,
            held: std.array_list.Managed(BindingRef).init(allocator),
        };
    }

    ~init() {
        _.held.deinit();
    }
}

pub struct Resumption {
    sent: ValueId,
    mode: ValueId,
}

pub fn coroutine_flags(hir: auto, function: FnId, hir_flags_mod: auto): FunctionFlags {
    const source_flags = hir.fnAt(function).flags;
    let flags = FunctionFlags{};
    if (source_flags.contains(hir_flags_mod.ASYNC)) {
        flags = flags.with(FunctionFlags.IS_ASYNC);
    }
    if (source_flags.contains(hir_flags_mod.GENERATOR)) {
        flags = flags.with(FunctionFlags.IS_GENERATOR).with(FunctionFlags.TAKES_CALLEE);
    }
    return flags;
}

pub fn may_wait_with(lowering: auto, waiting: usize): bool {
    const suspends = FunctionFlags.IS_ASYNC.with(FunctionFlags.IS_GENERATOR);
    return waiting < MOST_VALUES_THAT_WAIT_WHERE_FRAMES_ARE_SAVED ||
        !lowering.builder.function().flags.intersects(suspends);
}

pub fn is_async_generator(lowering: auto): bool {
    const flags = lowering.builder.function().flags;
    return flags.contains(FunctionFlags.IS_ASYNC.with(FunctionFlags.IS_GENERATOR));
}

pub fn emit_coroutine_start(lowering: auto) {
    const flags = lowering.builder.function().flags;
    if (!flags.contains(FunctionFlags.IS_GENERATOR)) {
        return;
    }
    let yielded = ir_declared.declaredTypeUntyped();
    switch (lowering.key) {
        .Source src => yielded = lowering.file.function_positions(src.function).yielded,
        else => {},
    }
    const held = lowering.get_held_values();
    lowering.builder.initial_yield(held);
    lowering.coroutine.yielded = yielded;
}

pub fn await_in_async_generator(lowering: auto, value: ValueId): ValueId {
    if (is_async_generator(lowering)) {
        return lowering.emit_await(value);
    }
    return value;
}

pub fn yielded_position(lowering: auto): DeclaredType {
    const yielded = lowering.coroutine.yielded;
    std.debug.assert(yielded != null);
    if (y := yielded) return y;
    return ir_declared.declaredTypeUntyped();
}

pub fn emit_yield(lowering: auto, value: ValueId): Resumption {
    const held = lowering.get_held_values();
    const results = lowering.builder.yield_value(value, held);
    return Resumption{
        sent: lowering.builder.result_at(results, YieldResult.Sent.to_wire()),
        mode: lowering.builder.result_at(results, YieldResult.Mode.to_wire()),
    };
}

pub fn emit_resume_switch(
    lowering: auto,
    mode: ValueId,
    on_throw: Edge,
    on_return: Edge,
    on_next: Edge,
) {
    const cases: [2]i64 = [
        @as(i64, @intCast(ResumeMode.Throw.to_wire())),
        @as(i64, @intCast(ResumeMode.Return.to_wire())),
    ];
    const targets: [2]Edge = [on_throw, on_return];
    lowering.builder.switch_inst(mode, cases[0..], targets[0..], on_next);
}

pub fn lower_yield(
    lowering: auto,
    expression: ExprId,
    value_expr: ExprId,
    convert_mod: auto,
): ValueId {
    const operand = lowering.expr_some(value_expr);
    let value = if (op := operand)
        lowering.lower_expression(op)
    else
        lowering.builder.@"undefined"();
    lowering.set_position(lowering.file.hir.exprAt(expression).pos);
    value = await_in_async_generator(lowering, value);
    const yielded = yielded_position(lowering);
    let source: ExprId? = operand;
    if (is_async_generator(lowering)) {
        if (op := operand) {
            source = find_awaited_source(lowering.file, op, yielded);
        } else {
            source = null;
        }
    }
    value = convert_mod.convert(lowering, value, yielded, source);
    const resumption = emit_yield(lowering, value);

    const on_throw = lowering.create_block();
    const on_return = lowering.create_block();
    const on_next = lowering.create_block();
    emit_resume_switch(
        lowering,
        resumption.mode,
        Edge.to(on_throw),
        Edge.to(on_return),
        Edge.to(on_next),
    );

    lowering.continue_in(on_throw);
    lowering.emit_throw(resumption.sent);

    lowering.continue_in(on_return);
    lowering.emit_return(resumption.sent, null);

    lowering.continue_in(on_next);
    return resumption.sent;
}

fn find_awaited_source(file: auto, operand: ExprId, position: DeclaredType): ExprId? {
    if (!position.flags.contains(PositionFlags.IS_INT32_PROMISE)) {
        return null;
    }
    const operand_type = file.queries.expression_type(operand) catch return null;
    const fulfilled = file.queries.awaited_type(operand_type) catch return null;
    if (fulfilled == operand_type) return operand;
    return null;
}
