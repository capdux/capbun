// Source: bun-v1.5.0 src/aot/lower/expression/chain.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";

pub const BlockId = ir_ids.BlockId;
pub const ValueId = ir_ids.ValueId;
pub const ExprId = u32;

pub enum ShortCircuit: u8 {
    Undefined,
    True,
}

pub fn is_chain_root(file: auto, expression: ExprId): bool {
    const hir = file.hir;
    const chain = switch (hir.exprAt(expression).kind) {
        .Dot d => d.chain,
        .Index idx => idx.chain,
        .Call call => hir.callAt(call).chain,
        else => .No,
    };
    return switch (chain) {
        .Start, .Continue => true,
        .No => false,
    };
}

pub fn is_link_in_brackets(chain: auto, has_parent_outside_chain: bool): bool {
    return chain != .No && has_parent_outside_chain;
}

pub fn lower_chain_base(lowering: auto, base: ExprId, exit: BlockId?, eval_mod: auto): ValueId {
    const hir = lowering.file.hir;
    let inner = base;
    while (true) {
        switch (hir.exprAt(inner).kind) {
            .NonNull operand => {
                if (hir.expr_flags(inner).contains(.PARENTHESIZED)) break;
                inner = operand;
            }
            else => break,
        }
    }
    if (exit_block := exit) {
        if (is_chain_root(lowering.file, inner) && !hir.expr_flags(inner).contains(.PARENTHESIZED)) {
            return lowering.lower_expression_in(inner, eval_mod.Evaluation.in_chain(exit_block, .No));
        }
    }
    return lowering.lower_expression(base);
}

pub fn lower_in_chain(
    lowering: auto,
    short_circuit: ShortCircuit,
    ctx: auto,
    body: auto,
): ValueId {
    const exit = lowering.create_block();
    const join = lowering.create_block();
    const result = lowering.builder.create_variable(null);
    const value = body(ctx, lowering, exit);
    lowering.builder.write_variable(result, value);
    lowering.jump(join);
    lowering.continue_in(exit);
    const skipped = switch (short_circuit) {
        .Undefined => lowering.builder.@"undefined"(),
        .True => lowering.builder.boolean(true),
    };
    lowering.builder.write_variable(result, skipped);
    lowering.jump(join);
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}
