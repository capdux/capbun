// Source: bun-v1.5.0 src/aot/lower/yield_star.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_gen from "../ir/generated.cp";
import ir_ssa from "../ir/ssa.cp";

pub const BlockId = ir_ids.BlockId;
pub const ValueId = ir_ids.ValueId;
pub const IteratorKind = ir_gen.IteratorKind;
pub const ResumeMode = ir_gen.ResumeMode;
pub const Edge = ir_ssa.Edge;
pub const ExprId = u32;

struct ValueBlock { block: BlockId, value: ValueId }

fn create_value_block(lowering: auto): ValueBlock {
    const block = lowering.create_block();
    return ValueBlock{ block: block, value: lowering.builder.add_parameter(block, null) };
}

fn emit_resume_step(
    lowering: auto,
    iterator: ValueId,
    kind: IteratorKind,
    mode: ResumeMode,
    if_done: BlockId,
    resume_next: ValueBlock,
    resume_throw: ValueBlock,
    resume_return: ValueBlock,
    suspend: ValueBlock,
) {
    const sent = switch (mode) {
        .Next => resume_next.value,
        .Throw => resume_throw.value,
        .Return => resume_return.value,
    };
    const step = lowering.emit_iterator_resume(iterator, kind, mode, sent);
    const done_args = [step.value];
    const susp_args = [step.value];
    lowering.builder.branch(
        step.done,
        Edge.with_arguments(if_done, done_args[0..]),
        Edge.with_arguments(suspend.block, susp_args[0..]),
    );
}

pub fn lower_yield_star(
    lowering: auto,
    expression: ExprId,
    operand: ExprId,
    convert_mod: auto,
): ValueId {
    const iterable = lowering.lower_expression(operand);
    const yielded = lowering.yielded_position();
    lowering.set_position(lowering.file.hir.exprAt(expression).pos);
    lowering.quote_if_next_fails(expression);
    const kind = if (lowering.is_async_generator()) IteratorKind.Async else IteratorKind.Sync;
    const iterator = lowering.builder.iterator_open(iterable, kind, null, false, false, true);
    const resume_next = create_value_block(lowering);
    const resume_throw = create_value_block(lowering);
    const resume_return = create_value_block(lowering);
    const suspend = create_value_block(lowering);
    const exit = create_value_block(lowering);
    let empty_vals: [0]ValueId = undefined;
    lowering.builder.declare_loop_header(resume_next.block, empty_vals[0..0]);
    lowering.builder.declare_loop_header(suspend.block, empty_vals[0..0]);
    const undef = lowering.builder.@"undefined"();
    const init_args = [undef];
    lowering.jump_with(resume_next.block, init_args[0..]);

    lowering.builder.switch_to(resume_next.block);
    lowering.builder.loop_hint();
    emit_resume_step(lowering, iterator, kind, ResumeMode.Next, exit.block, resume_next, resume_throw, resume_return, suspend);

    lowering.builder.switch_to(suspend.block);
    lowering.builder.loop_hint();
    const value = convert_mod.convert(lowering, suspend.value, yielded, null);
    const resumption = lowering.emit_yield(value);
    const sent_args = [resumption.sent];
    lowering.emit_resume_switch(
        resumption.mode,
        Edge.with_arguments(resume_throw.block, sent_args[0..]),
        Edge.with_arguments(resume_return.block, sent_args[0..]),
        Edge.with_arguments(resume_next.block, sent_args[0..]),
    );
    lowering.builder.seal(resume_next.block);

    lowering.continue_in(resume_throw.block);
    emit_resume_step(lowering, iterator, kind, ResumeMode.Throw, exit.block, resume_next, resume_throw, resume_return, suspend);

    lowering.continue_in(resume_return.block);
    const finished = create_value_block(lowering);
    emit_resume_step(lowering, iterator, kind, ResumeMode.Return, finished.block, resume_next, resume_throw, resume_return, suspend);
    lowering.builder.seal(suspend.block);

    lowering.continue_in(finished.block);
    lowering.emit_return(finished.value, null);

    lowering.continue_in(exit.block);
    return exit.value;
}
