// Source: bun-v1.5.0 src/aot/lower/expression/logical.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import ir_types from "../../ir/types.cp";

pub const BlockId = ir_ids.BlockId;
pub const ValueId = ir_ids.ValueId;
pub const LocalVariable = u32;
pub const TypeTable = ir_types.TypeTable;
pub const ExprId = u32;

pub enum LogicalOperator { And, Or, Nullish }
pub struct Level { operator: LogicalOperator, result: LocalVariable?, rhs: BlockId, join: BlockId }
pub struct ShortCircuitTarget { result: LocalVariable?, block: BlockId }
pub struct SpineEntry { node: ExprId, operator: LogicalOperator, right: ExprId }

fn where_left_sides_go_at_once(allocator: std.mem.Allocator, levels: []const Level): std.array_list.Managed(ShortCircuitTarget)! {
    let answers = std.array_list.Managed(ShortCircuitTarget).init(allocator);
    errdefer answers.deinit();
    if (levels.len == 0) return answers;
    answers.ensureTotalCapacity(levels.len)?;
    const last = levels[levels.len - 1];
    let where_falsy_goes = ShortCircuitTarget{ result: last.result, block: last.join };
    let where_truthy_goes = where_falsy_goes;

    let idx: usize = levels.len;
    while (idx > 0) {
        idx -= 1;
        const level = levels[idx];
        switch (level.operator) {
            .And => { where_truthy_goes = ShortCircuitTarget{ result: null, block: level.rhs }; answers.append(where_falsy_goes)?; }
            .Or => { where_falsy_goes = ShortCircuitTarget{ result: null, block: level.rhs }; answers.append(where_truthy_goes)?; }
            .Nullish => {
                if (idx > 0) where_falsy_goes = ShortCircuitTarget{ result: levels[idx - 1].result, block: levels[idx - 1].join };
                answers.append(ShortCircuitTarget{ result: level.result, block: level.join })?;
            }
        }
    }
    std.mem.reverse(ShortCircuitTarget, answers.items);
    return answers;
}

pub fn is_written_as_boolean(kind: auto): bool {
    switch (kind) {
        .True, .False => return true,
        .Unary un => return un.op == .Not,
        .Binary bin => {
            switch (bin.op) {
                .Lt, .Le, .Gt, .Ge, .EqEq, .NotEq, .EqEqEq, .NotEqEq, .In, .Instanceof => return true,
                else => return false,
            }
        }
        else => return false,
    }
}

pub fn branch_on_logical_operator(
    lowering: auto,
    left: ValueId,
    operator: LogicalOperator,
    result: LocalVariable?,
    right: BlockId,
    join: BlockId,
) {
    const split = switch (operator) {
        .And, .Or => lowering.split_on_truthiness(left),
        .Nullish => lowering.split_on_type(left, TypeTable.NULLISH),
    };
    let right_edge: BlockId = split.taken;
    let short_circuit_edge: BlockId = split.not_taken;
    let short_circuit_value: ValueId = split.not_taken_value;
    if (operator == .Or) {
        right_edge = split.not_taken;
        short_circuit_edge = split.taken;
        short_circuit_value = split.taken_value;
    }
    lowering.builder.switch_to(right_edge);
    lowering.jump(right);
    lowering.builder.switch_to(short_circuit_edge);
    if (res_var := result) {
        lowering.builder.write_variable(res_var, short_circuit_value);
    }
    lowering.jump(join);
}

pub fn lower_unless_nullish(
    lowering: auto,
    left: ValueId,
    maker: auto,
): ValueId {
    const result = lowering.builder.create_variable(null);
    const right = lowering.create_block();
    const join = lowering.create_block();
    branch_on_logical_operator(lowering, left, .Nullish, result, right, join);
    lowering.continue_in(right);
    const made = maker.make(lowering);
    lowering.builder.write_variable(result, made);
    lowering.jump(join);
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

pub fn lower_logical(
    allocator: std.mem.Allocator,
    lowering: auto,
    expression: ExprId,
    usage: auto,
    tail: auto,
    expr_mod: auto,
): ValueId! {
    if (usage == .Value && lowering.is_boolean_chain_with_object_test(expression)) {
        return lowering.lower_condition_as_value(expression);
    }
    const hir = lowering.file.hir;
    const decisions = lowering.file.decisions();
    let spine = std.array_list.Managed(SpineEntry).init(allocator);
    defer spine.deinit();

    let innermost = expression;
    while (true) {
        const expr = hir.exprAt(innermost);
        let matched = false;
        switch (expr.kind) {
            .Binary bin => {
                let op_opt: LogicalOperator? = null;
                switch (bin.op) {
                    .And => op_opt = .And,
                    .Or => op_opt = .Or,
                    .Nullish => op_opt = .Nullish,
                    else => {}
                }
                if (op := op_opt) {
                    if (innermost == expression || !expr_mod.is_decided(lowering.file, innermost)) {
                        spine.append(SpineEntry{
                            node: innermost,
                            operator: op,
                            right: bin.right,
                        })?;
                        innermost = bin.left;
                        matched = true;
                    }
                }
            }
            else => {}
        }
        if (!matched) {
            break;
        }
    }

    let write_idx: usize = 0;
    for (entry of spine.items) {
        if (!decisions.is_dead_expr(entry.right)) {
            spine.items[write_idx] = entry;
            write_idx += 1;
        }
    }
    spine.shrinkRetainingCapacity(write_idx);
    std.mem.reverse(SpineEntry, spine.items);

    let passes_by_operators = false;
    if (spine.items.len > 1) {
        if (!is_written_as_boolean(hir.exprAt(innermost).kind)) {
            passes_by_operators = true;
        } else {
            let si: usize = 0;
            while (si + 1 < spine.items.len) : (si += 1) {
                if (!is_written_as_boolean(hir.exprAt(spine.items[si].right).kind)) {
                    passes_by_operators = true;
                    break;
                }
            }
        }
    }

    let levels = std.array_list.Managed(Level).init(allocator);
    defer levels.deinit();
    levels.ensureTotalCapacity(spine.items.len)?;
    for (entry of spine.items) {
        const needs_result = usage == .Value || entry.node != expression;
        let res_var: LocalVariable? = null;
        if (needs_result) {
            res_var = lowering.builder.create_variable(null);
        }
        levels.append(Level{
            operator: entry.operator,
            result: res_var,
            rhs: lowering.create_block(),
            join: lowering.create_block(),
        })?;
    }

    let goes_at_once = if (passes_by_operators)
        where_left_sides_go_at_once(allocator, levels.items)?
    else
        std.array_list.Managed(ShortCircuitTarget).init(allocator);
    defer goes_at_once.deinit();

    let exit_of_chain: BlockId? = null;
    if (spine.items.len > 0 && lowering.file.is_chain_root(innermost)) {
        exit_of_chain = lowering.create_block();
    }
    let value: ValueId = undefined;
    if (exit_blk := exit_of_chain) {
        value = lowering.lower_expression_in(innermost, expr_mod.evaluation_in_chain(exit_blk, expr_mod.tail_no()));
    } else {
        value = lowering.lower_expression(innermost);
    }

    let number: usize = 0;
    for (entry of spine.items) {
        lowering.set_position(hir.exprAt(entry.node).pos);
        const is_outermost = entry.node == expression;
        const level = levels.items[number];
        let result_at_once = level.result;
        let at_once = level.join;
        if (passes_by_operators) {
            result_at_once = goes_at_once.items[number].result;
            at_once = goes_at_once.items[number].block;
        }
        branch_on_logical_operator(lowering, value, entry.operator, result_at_once, level.rhs, at_once);
        if (exit_blk := exit_of_chain) {
            exit_of_chain = null;
            lowering.continue_in(exit_blk);
            switch (entry.operator) {
                .And => {
                    if (res_var := result_at_once) {
                        const skipped = lowering.builder.@"undefined"();
                        lowering.builder.write_variable(res_var, skipped);
                    }
                    lowering.jump(at_once);
                }
                .Or, .Nullish => lowering.jump(level.rhs),
            }
        }
        lowering.continue_in(level.rhs);
        const right_tail = if (is_outermost) tail else expr_mod.tail_no();
        lower_arm(lowering, entry.right, level.result, usage, right_tail, expr_mod);
        lowering.jump(level.join);
        lowering.continue_in(level.join);
        if (res_var := level.result) {
            value = lowering.builder.read_variable(res_var);
        }
        number += 1;
    }
    return value;
}

pub fn lower_conditional(
    lowering: auto,
    expression: ExprId,
    usage: auto,
    tail: auto,
    expr_mod: auto,
): ValueId {
    const join = lowering.create_block();
    let result: LocalVariable? = null;
    if (usage == .Value) {
        result = lowering.builder.create_variable(null);
    }
    lowering.lower_conditional_arms_into(expression, true, result, usage, tail, join, expr_mod);
    lowering.continue_in(join);
    if (res_var := result) {
        return lowering.builder.read_variable(res_var);
    }
    return lowering.builder.@"undefined"();
}

pub fn lower_conditional_arms(
    lowering: auto,
    expression: ExprId,
    stops_at_simplified: bool,
    arm_cb: auto,
) {
    const hir = lowering.file.hir;
    const decisions = lowering.file.decisions();
    const in_bun_run = decisions.as_folded_by_bun_run();
    let current = expression;
    const counted = lowering.counted_expression;
    while (true) {
        const expr = hir.exprAt(current);
        let cond_test: ExprId = 0;
        let cond_branches: u32 = 0;
        let is_cond = false;
        switch (expr.kind) {
            .Cond c => {
                cond_test = c.test_expr;
                cond_branches = c.branches;
                is_cond = true;
            }
            else => {}
        }
        if (!is_cond) {
            break;
        }
        if (current != expression && (lowering.file.is_statically_resolved(current) || (stops_at_simplified && lowering.file.is_simplified(current)))) {
            break;
        }
        const branches = hir.branches(cond_branches);
        if (answer := lowering.find_answer_of_case(cond_test)) {
            current = if (answer) branches.yes else branches.no;
            lowering.enter_counted_expression(current);
            if (answer) {
                break;
            }
            continue;
        }
        if (decisions.is_dead_expr(branches.yes)) {
            lowering.lower_test_with_known_answer(cond_test, in_bun_run.is_dead_expr(branches.yes));
            current = branches.no;
            lowering.enter_counted_expression(current);
            continue;
        }
        if (decisions.is_dead_expr(branches.no)) {
            lowering.lower_test_with_known_answer(cond_test, in_bun_run.is_dead_expr(branches.no));
            current = branches.yes;
            break;
        }
        const if_true = lowering.create_block();
        const if_false = lowering.create_block();
        lowering.lower_condition(cond_test, if_true, if_false);
        lowering.continue_in(if_true);
        arm_cb.lower(lowering, branches.yes);
        lowering.continue_in(if_false);
        current = branches.no;
        lowering.enter_counted_expression(current);
    }
    arm_cb.lower(lowering, current);
    lowering.leave_counted_expression(counted);
}

pub fn lower_arm(
    lowering: auto,
    arm: ExprId,
    result: LocalVariable?,
    usage: auto,
    tail: auto,
    expr_mod: auto,
) {
    if (res_var := result) {
        const value = lowering.lower_expression_in(arm, expr_mod.evaluation_at_tail(tail));
        lowering.builder.write_variable(res_var, value);
    } else {
        lowering.lower_for_effect(arm, usage);
    }
}

fn lower_part_of_comma(lowering: auto, part: ExprId, usage: auto) {
    const file = lowering.file;
    const reads_name = usage == .Value
        && !file.inputs.options.removable.minifies_syntax()
        && file.reads_only_what_bun_run_leaves_out(part, true)
        && !file.reads_only_what_bun_run_leaves_out(part, false);
    if (reads_name) {
        lowering.lower_taken_value_for_effect(part);
    } else {
        lowering.lower_expression_for_effect(part);
    }
}

pub fn lower_comma_prefix(
    allocator: std.mem.Allocator,
    lowering: auto,
    prefix: ExprId,
    usage: auto,
    expr_mod: auto,
)! {
    const hir = lowering.file.hir;
    let rights = std.array_list.Managed(ExprId).init(allocator);
    defer rights.deinit();
    let innermost = prefix;
    while (true) {
        if (expr_mod.is_decided(lowering.file, innermost)) {
            break;
        }
        let matched = false;
        switch (hir.exprAt(innermost).kind) {
            .Binary bin => {
                if (bin.op == .Comma) {
                    rights.append(bin.right)?;
                    innermost = bin.left;
                    matched = true;
                }
            }
            else => {}
        }
        if (!matched) {
            break;
        }
    }
    lower_part_of_comma(lowering, innermost, usage);
    let idx: usize = rights.items.len;
    while (idx > 0) {
        idx -= 1;
        lower_part_of_comma(lowering, rights.items[idx], usage);
    }
}
