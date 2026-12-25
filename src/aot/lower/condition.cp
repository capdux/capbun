// Source: bun-v1.5.0 src/aot/lower/condition.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_ssa from "../ir/ssa.cp";
import ir_types from "../ir/types.cp";
import operator_mod from "./operator.cp";
import scope_mod from "./scope.cp";

pub const BlockId = ir_ids.BlockId;
pub const TypeId = ir_ids.TypeId;
pub const ValueId = ir_ids.ValueId;
pub const Edge = ir_ssa.Edge;
pub const TypeTable = ir_types.TypeTable;

pub const Atom = u32;
pub const SymbolId = u32;
pub const ExprId = u32;

pub struct TestedField { holder: SymbolId, field: Atom, holder_version: u32 }

pub struct Split { taken: BlockId, taken_value: ValueId, not_taken: BlockId, not_taken_value: ValueId }

pub struct TargetPair { first: BlockId, second: BlockId }

pub struct TypeofCase { name: Atom, target: BlockId }

struct NarrowedFieldEntry { field: TestedField, values: [2]ValueId }

struct TruthinessEdge { block: BlockId, read: ValueId, target: BlockId }

struct ConditionOutcome { block: BlockId, outcome: bool }

fn order_targets(is_negated: bool, if_true: BlockId, if_false: BlockId): TargetPair {
    if (is_negated) {
        return TargetPair{ first: if_false, second: if_true };
    }
    return TargetPair{ first: if_true, second: if_false };
}

pub fn lower_condition(lowering: auto, expression: ExprId, if_true: BlockId, if_false: BlockId) {
    const position = lowering.file.hir.exprAt(expression).pos;
    if (!lowering.enter_nesting(position)) {
        lowering.jump(if_false);
        return;
    }
    lowering.set_position(position);
    const counted = lowering.enter_counted_expression(expression);
    if (lowering.file.decisions().is_truthy_without_effects(expression)) {
        lowering.lower_member_reads(expression);
        const value = lowering.builder.boolean(true);
        branch_on_truthiness(lowering, value, if_true, if_false);
    } else if (lowering.file.is_statically_resolved(expression)) {
        lower_truthiness(lowering, expression, if_true, if_false);
    } else {
        lower_condition_by_kind(lowering, expression, if_true, if_false);
    }
    lowering.leave_counted_expression(counted);
    lowering.leave_nesting();
}

pub fn lower_test_with_known_answer(lowering: auto, test_expr: ExprId, is_known_to_bun_run: bool) {
    if (is_known_to_bun_run) {
        lowering.lower_expression_for_effect(test_expr);
    } else {
        lowering.lower_taken_value_for_effect(test_expr);
    }
}

pub fn split_on_type(lowering: auto, value: ValueId, tested: TypeId): Split {
    const test_val = lowering.builder.type_test(value, tested);
    return split_on_test(lowering, test_val);
}

pub fn split_on_truthiness(lowering: auto, value: ValueId): Split {
    const test_val = lowering.builder.to_boolean(value);
    return split_on_test(lowering, test_val);
}

pub fn branch_if_nullish(lowering: auto, value: ValueId, if_nullish: BlockId): ValueId {
    const split = split_on_type(lowering, value, TypeTable.NULLISH);
    return jump_if_taken(lowering, split, if_nullish);
}

pub fn branch_if_undefined(lowering: auto, value: ValueId, if_undefined: BlockId): ValueId {
    const split = split_on_type(lowering, value, TypeTable.UNDEFINED);
    return jump_if_taken(lowering, split, if_undefined);
}

pub fn branch_if_expression_nullish(lowering: auto, tested: ExprId, value: ValueId, if_nullish: BlockId): ValueId {
    const split = split_on_type(lowering, value, TypeTable.NULLISH);
    const narrowed = jump_if_taken(lowering, split, if_nullish);
    lowering.count_rest_of_chain(tested);
    return narrowed;
}

pub fn try_lower_test_value(lowering: auto, expression: ExprId): ValueId? {
    const classified = lowering.classify_test(expression);
    switch (classified) {
        .Type info => {
            const value = lower_tested_operand(lowering, info.operand, info.is_typeof);
            lowering.set_position(lowering.file.hir.exprAt(expression).pos);
            const test_val = lowering.builder.type_test(value, info.tested);
            if (info.is_negated) { return lowering.builder.logical_not(test_val); }
            return test_val;
        },
        .TypeofObject => { return lower_condition_as_value(lowering, expression); },
        .Truthiness, .IsArray, .Comparison => { return null; },
    }
}

fn split_on_test(lowering: auto, test_val: ValueId): Split {
    const taken = lowering.create_block();
    const not_taken = lowering.create_block();
    const taken_value = lowering.builder.add_edge_result(taken);
    const not_taken_value = lowering.builder.add_edge_result(not_taken);
    const zero_proof: [1]u32 = [0];
    lowering.builder.branch(
        test_val,
        Edge.with_proofs(taken, zero_proof[0..1]),
        Edge.with_proofs(not_taken, zero_proof[0..1]),
    );
    lowering.builder.seal(taken);
    lowering.builder.seal(not_taken);
    return Split{
        taken: taken,
        taken_value: taken_value,
        not_taken: not_taken,
        not_taken_value: not_taken_value,
    };
}

fn jump_if_taken(lowering: auto, split: Split, on_taken: BlockId): ValueId {
    lowering.builder.switch_to(split.taken);
    lowering.jump(on_taken);
    lowering.builder.switch_to(split.not_taken);
    return split.not_taken_value;
}

fn jump_if_taken_narrowing(
    lowering: auto,
    split: Split,
    local: SymbolId?,
    value: ValueId,
    on_taken: BlockId,
): ValueId {
    if (sym := local) {
        lowering.builder.switch_to(split.taken);
        narrow_local(lowering, sym, value, split.taken_value);
        lowering.jump(on_taken);
        lowering.builder.switch_to(split.not_taken);
        narrow_local(lowering, sym, value, split.not_taken_value);
        return split.not_taken_value;
    }
    return jump_if_taken(lowering, split, on_taken);
}

fn finish_split(lowering: auto, split: Split, on_taken: BlockId, on_not_taken: BlockId) {
    * = jump_if_taken(lowering, split, on_taken);
    lowering.jump(on_not_taken);
}

fn finish_split_of_local(
    lowering: auto,
    split: Split,
    local: SymbolId,
    value: ValueId,
    on_taken: BlockId,
    on_not_taken: BlockId,
) {
    lowering.builder.switch_to(split.taken);
    narrow_local(lowering, local, value, split.taken_value);
    lowering.jump(on_taken);
    lowering.builder.switch_to(split.not_taken);
    narrow_local(lowering, local, value, split.not_taken_value);
    lowering.jump(on_not_taken);
}

fn finish_split_of_truthy_local(
    lowering: auto,
    split: Split,
    local: SymbolId,
    value: ValueId,
    on_truthy: BlockId,
    on_falsy: BlockId,
) {
    lowering.builder.switch_to(split.taken);
    narrow_local(lowering, local, value, split.taken_value);
    lowering.jump(on_truthy);
    lowering.builder.switch_to(split.not_taken);
    lowering.jump(on_falsy);
}

fn narrow_local(lowering: auto, local: SymbolId, value: ValueId, left: ValueId) {
    const origin = lowering.builder.value_behind_tests(value);
    const narrowed = lowering.builder.narrow_by_test(origin, left);
    lowering.rebind_narrowed_local(local, narrowed, value);
}

fn lower_is_array_test(
    lowering: auto,
    call: ExprId,
    local: SymbolId,
    callee: ExprId,
    if_true: BlockId,
    if_false: BlockId,
) {
    const file = lowering.file;
    let is_array_of_global = false;
    const stripped_callee = file.skip_type_syntax(callee);
    switch (file.hir.exprAt(stripped_callee).kind) {
        .Dot dot_expr => {
            const object = file.skip_type_syntax(dot_expr.obj);
            switch (file.hir.exprAt(object).kind) {
                .Ident => { is_array_of_global = file.bound.binding(object) == .Free; },
                else => {},
            }
        },
        else => {},
    }
    if (!is_array_of_global) { lowering.lower_taken_value_for_effect(callee); }
    const value = lowering.read_local(local);
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    const is_list = split_on_type(lowering, value, TypeTable.ARRAY);
    const passed = lowering.create_block();
    const passing = lowering.builder.create_variable(null);
    lowering.builder.switch_to(is_list.taken);
    lowering.builder.write_variable(passing, is_list.taken_value);
    lowering.jump(passed);

    lowering.builder.switch_to(is_list.not_taken);
    narrow_local(lowering, local, value, is_list.not_taken_value);
    const passed_as_other = lowering.create_block();
    lower_truthiness(lowering, call, passed_as_other, if_false);
    lowering.continue_in(passed_as_other);
    lowering.builder.write_variable(passing, is_list.not_taken_value);
    lowering.jump(passed);

    lowering.continue_in(passed);
    const left = lowering.builder.read_variable(passing);
    narrow_local(lowering, local, value, left);
    lowering.jump(if_true);
}

fn resolve_target_of_true(lowering: auto, late_opt: auto, operand: ExprId, if_true: BlockId): BlockId {
    if (late := late_opt) {
        if (!lowering.reads_only_variables(operand)) { return late.block; }
    }
    return if_true;
}

fn lower_condition_by_kind(lowering: auto, expression: ExprId, if_true: BlockId, if_false: BlockId) {
    const hir = lowering.file.hir;
    switch (hir.exprAt(expression).kind) {
        .Unary u => {
            if (u.op == .Not) {
                lower_condition(lowering, u.operand, if_false, if_true);
            } else {
                lower_leaf_test(lowering, expression, if_true, if_false);
            }
        },
        .Binary b => {
            if (b.op == .And || b.op == .Or) {
                let operands = collect_logical_operands(
                    lowering.file,
                    lowering.allocator,
                    expression,
                    b.op,
                );
                defer operands.deinit();
                const items = operands.items;
                std.debug.assert(items.len > 0);
                const last = items[items.len - 1];
                const leading = items[0 .. items.len - 1];

                let late_match: @TypeOf(lowering.suspending_arm_late_for(expression)) =
                    lowering.suspending_arm_late_for(expression);

                let tested_later = lowering.find_locals_tested_as_objects_later(b.op, items);
                defer tested_later.deinit();

                let idx: usize = 0;
                while (idx < leading.len) : (idx += 1) {
                    const operand = leading[idx];
                    const tested = tested_later.items[idx];
                    const next = lowering.create_block();
                    let on_true: BlockId = next;
                    let on_false: BlockId = if_false;
                    if (b.op == .Or) {
                        on_true = resolve_target_of_true(lowering, late_match, operand, if_true);
                        on_false = next;
                    }
                    if (local := tested) {
                        const if_not_object = if (b.op == .And) on_false else on_true;
                        lowering.set_position(hir.exprAt(operand).pos);
                        leave_unless_object(lowering, local, if_not_object);
                    }
                    lower_condition(lowering, operand, on_true, on_false);
                    lowering.continue_in(next);
                }
                const on_true = resolve_target_of_true(lowering, late_match, last, if_true);
                lower_condition(lowering, last, on_true, if_false);
            } else if (b.op == .Nullish) {
                if (lowering.file.decisions().is_dead_expr(b.right)) {
                    lower_truthiness(lowering, expression, if_true, if_false);
                    return;
                }
                const value = lowering.lower_expression(b.left);
                lowering.set_position(hir.exprAt(expression).pos);
                const right_block = lowering.create_block();
                const present = branch_if_expression_nullish(lowering, b.left, value, right_block);
                branch_on_truthiness(lowering, present, if_true, if_false);
                lowering.continue_in(right_block);
                lower_condition(lowering, b.right, if_true, if_false);
            } else if (b.op == .Comma) {
                lowering.lower_expression_for_effect(b.left);
                lower_condition(lowering, b.right, if_true, if_false);
            } else {
                lower_leaf_test(lowering, expression, if_true, if_false);
            }
        },
        .Cond => { lowering.lower_conditional_condition_arms(expression, if_true, if_false); },
        .Satisfies s => { lower_condition(lowering, s.expr, if_true, if_false); },
        .AsConst operand => { lower_condition(lowering, operand, if_true, if_false); },
        .NonNull operand => { lower_condition(lowering, operand, if_true, if_false); },
        .Instantiation inst => { lower_condition(lowering, inst.expr, if_true, if_false); },
        .Dot, .Index, .Call => {
            if (lowering.file.is_chain_root(expression)) {
                const exit = lowering.create_block();
                const value = lowering.lower_expression_in_chain(expression, exit, false);
                lowering.set_position(hir.exprAt(expression).pos);
                branch_on_truthiness(lowering, value, if_true, if_false);
                lowering.continue_in(exit);
                lowering.jump(if_false);
            } else {
                lower_leaf_test(lowering, expression, if_true, if_false);
            }
        },
        else => {
            lower_leaf_test(lowering, expression, if_true, if_false);
        },
    }
}

fn leave_unless_object(lowering: auto, local: SymbolId, if_not_object: BlockId) {
    const value = lowering.read_local(local);
    const split = split_on_type(lowering, value, TypeTable.OBJECT);
    const on_object = lowering.create_block();
    finish_split_of_local(lowering, split, local, value, on_object, if_not_object);
    lowering.continue_in(on_object);
}

fn lower_truthiness(lowering: auto, expression: ExprId, if_true: BlockId, if_false: BlockId) {
    const value = lowering.lower_expression(expression);
    const field_opt = lowering.find_field_of_union(expression);
    lowering.set_position(lowering.file.hir.exprAt(expression).pos);
    let local_opt = scope_mod.find_tested_local(lowering, expression);
    if (local := local_opt) {
        if (lowering.read_local(local) != value) { local_opt = null; }
    }
    const split = split_on_truthiness(lowering, value);
    if (field := field_opt) {
        const edges: [2]TruthinessEdge = [
            TruthinessEdge{ block: split.taken, read: split.taken_value, target: if_true },
            TruthinessEdge{ block: split.not_taken, read: split.not_taken_value, target: if_false },
        ];
        for (edge of edges) {
            lowering.builder.switch_to(edge.block);
            lowering.narrow_holder(field, edge.read);
            lowering.jump(edge.target);
        }
        return;
    }
    if (local := local_opt) {
        finish_split_of_truthy_local(lowering, split, local, value, if_true, if_false);
    } else {
        finish_split(lowering, split, if_true, if_false);
    }
}

fn branch_on_truthiness(lowering: auto, value: ValueId, if_true: BlockId, if_false: BlockId) {
    const split = split_on_truthiness(lowering, value);
    finish_split(lowering, split, if_true, if_false);
}

fn lower_leaf_test(lowering: auto, expression: ExprId, if_true: BlockId, if_false: BlockId) {
    if (answer := lowering.find_answer_of_case(expression)) {
        if (answer) {
            lowering.jump(if_true);
        } else {
            lowering.jump(if_false);
        }
        return;
    }
    const classified = lowering.classify_test_here(expression);
    switch (classified) {
        .Truthiness => { lower_truthiness(lowering, expression, if_true, if_false); },
        .Type info => {
            const value = lower_tested_operand(lowering, info.operand, info.is_typeof);
            let local_opt = scope_mod.find_tested_local(lowering, info.operand);
            if (local := local_opt) {
                if (lowering.read_local(local) != value) { local_opt = null; }
            }
            lowering.set_position(lowering.file.hir.exprAt(expression).pos);
            const split = split_on_type(lowering, value, info.tested);
            const targets = order_targets(info.is_negated, if_true, if_false);
            if (local := local_opt) {
                finish_split_of_local(lowering, split, local, value, targets.first, targets.second);
            } else {
                finish_split(lowering, split, targets.first, targets.second);
            }
        },
        .IsArray info => { lower_is_array_test(lowering, expression, info.local, info.callee, if_true, if_false); },
        .TypeofObject info => {
            const targets = order_targets(info.is_negated, if_true, if_false);
            const value = lowering.lower_typeof_operand(info.operand);
            let local_opt = scope_mod.find_tested_local(lowering, info.operand);
            if (local := local_opt) {
                if (lowering.read_local(local) != value) { local_opt = null; }
            }
            lowering.set_position(lowering.file.hir.exprAt(expression).pos);
            const single_case: [1]TypeofCase = [
                TypeofCase{ name: lowering.known_object_atom(), target: targets.first },
            ];
            jump_by_typeof(lowering, value, local_opt, single_case[0..1], targets.second);
        },
        .Comparison info => { lower_comparison(lowering, info.op, info.left, info.right, if_true, if_false); },
    }
}

fn lower_tested_operand(lowering: auto, operand: ExprId, is_typeof: bool): ValueId {
    if (is_typeof) { return lowering.lower_typeof_operand(operand); }
    return lowering.lower_expression(operand);
}

fn find_typeof_target(cases: []const TypeofCase, name: Atom): BlockId? {
    for (entry of cases) {
        if (entry.name == name) { return entry.target; }
    }
    return null;
}

pub fn jump_by_typeof(
    lowering: auto,
    value: ValueId,
    local: SymbolId?,
    cases: []const TypeofCase,
    otherwise: BlockId,
) {
    const object_atom = lowering.known_object_atom();
    const function_atom = lowering.known_function_atom();
    let remaining = value;
    const on_object_opt = find_typeof_target(cases, object_atom);
    if (on_object := on_object_opt) {
        const on_function = find_typeof_target(cases, function_atom) ?? otherwise;
        const fn_split = split_on_type(lowering, remaining, TypeTable.FUNCTION);
        remaining = jump_if_taken_narrowing(lowering, fn_split, local, value, on_function);
        const object_or_null = lowering.file.fragment.types.type_union(
            TypeTable.OBJECT,
            TypeTable.NULL,
        );
        const obj_split = split_on_type(lowering, remaining, object_or_null);
        remaining = jump_if_taken_narrowing(lowering, obj_split, local, value, on_object);
    }
    let seen_buf: [16]Atom = undefined;
    let seen_len: usize = 0;
    for (entry of cases) {
        const tested_opt = lowering.typeof_name_type(entry.name);
        if (tested := tested_opt) {
            const is_tested_above = entry.name == function_atom && on_object_opt != null;
            if (is_tested_above) { continue; }
            let already_seen = false;
            let idx: usize = 0;
            while (idx < seen_len) : (idx += 1) {
                if (seen_buf[idx] == entry.name) {
                    already_seen = true;
                    break;
                }
            }
            if (already_seen) { continue; }
            if (seen_len < seen_buf.len) {
                seen_buf[seen_len] = entry.name;
                seen_len += 1;
            }
            const split = split_on_type(lowering, remaining, tested);
            remaining = jump_if_taken_narrowing(lowering, split, local, value, entry.target);
        }
    }
    lowering.jump(otherwise);
}

fn lower_comparison(lowering: auto, op: auto, left: ExprId, right: ExprId, if_true: BlockId, if_false: BlockId) {
    const left_value = lowering.lower_expression(left);
    let left_field = find_compared_field(lowering, op, left, right);
    const right_value = lowering.lower_expression(right);
    if (lf := left_field) {
        if (!lowering.is_holder_unchanged(lf)) { left_field = null; }
    }
    const right_field = find_compared_field(lowering, op, right, left);
    lowering.set_position(lowering.file.hir.exprAt(left).pos);
    const cmp = operator_mod.emit_comparison(lowering, op, left_value, right_value);
    const targets = order_targets(cmp.is_negated, if_true, if_false);
    if (left_field == null && right_field == null) {
        lowering.builder.branch(cmp.value, Edge.to(targets.first), Edge.to(targets.second));
        return;
    }
    const fields: [2](TestedField?) = [left_field, right_field];
    const ends = split_on_comparison(lowering, cmp.value, fields);
    lowering.builder.switch_to(ends[0]);
    lowering.jump(targets.first);
    lowering.builder.switch_to(ends[1]);
    lowering.jump(targets.second);
}

fn find_compared_field(lowering: auto, op: auto, tested: ExprId, other: ExprId): TestedField? {
    if (op != .EqEqEq && op != .NotEqEq) { return null; }
    if (!lowering.file.has_unit_type(other)) { return null; }
    return lowering.find_tested_field(tested);
}

fn split_on_comparison(lowering: auto, test_val: ValueId, fields: [2](TestedField?)): [2]BlockId {
    const taken = lowering.create_block();
    const not_taken = lowering.create_block();
    let proofs_buf: [2]u32 = undefined;
    let proofs_len: usize = 0;
    let narrowed_buf: [2]NarrowedFieldEntry = undefined;
    let narrowed_len: usize = 0;

    let operand: u32 = 0;
    while (operand < 2) : (operand += 1) {
        const field_opt = fields[operand];
        if (field := field_opt) {
            const taken_value = lowering.builder.add_edge_result(taken);
            const not_taken_value = lowering.builder.add_edge_result(not_taken);
            proofs_buf[proofs_len] = operand;
            proofs_len += 1;
            narrowed_buf[narrowed_len] = NarrowedFieldEntry{
                field: field,
                values: [taken_value, not_taken_value],
            };
            narrowed_len += 1;
        }
    }
    lowering.builder.branch(
        test_val,
        Edge.with_proofs(taken, proofs_buf[0..proofs_len]),
        Edge.with_proofs(not_taken, proofs_buf[0..proofs_len]),
    );
    lowering.builder.seal(taken);
    lowering.builder.seal(not_taken);

    let ends: [2]BlockId = [taken, not_taken];
    let edge: usize = 0;
    while (edge < 2) : (edge += 1) {
        lowering.builder.switch_to(ends[edge]);
        let idx: usize = 0;
        while (idx < narrowed_len) : (idx += 1) {
            const item = narrowed_buf[idx];
            lowering.narrow_holder(item.field, item.values[edge]);
        }
        ends[edge] = lowering.builder.current_block();
    }
    return ends;
}

pub fn lower_condition_as_value(lowering: auto, expression: ExprId): ValueId {
    const passed = lowering.create_block();
    const failed = lowering.create_block();
    const join = lowering.create_block();
    const result = lowering.builder.create_variable(null);
    lower_condition(lowering, expression, passed, failed);
    const outcomes: [2]ConditionOutcome = [
        ConditionOutcome{ block: passed, outcome: true },
        ConditionOutcome{ block: failed, outcome: false },
    ];
    for (entry of outcomes) {
        lowering.continue_in(entry.block);
        const value = lowering.builder.boolean(entry.outcome);
        lowering.builder.write_variable(result, value);
        lowering.jump(join);
    }
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

pub fn is_test_of_several(file: auto, expression: ExprId): bool {
    switch (file.hir.exprAt(expression).kind) {
        .Binary b => { return b.op == .And || b.op == .Or; },
        .Cond => { return true; },
        .Unary u => {
            if (u.op == .Not) { return is_test_of_several(file, u.operand); }
            return false;
        },
        .Satisfies s => { return is_test_of_several(file, s.expr); },
        .AsConst operand => { return is_test_of_several(file, operand); },
        .NonNull operand => { return is_test_of_several(file, operand); },
        else => {
            return false;
        },
    }
}

pub fn collect_logical_operands(
    file: auto,
    allocator: std.mem.Allocator,
    expression: ExprId,
    op: auto,
): std.array_list.Managed(ExprId) {
    let operands = std.array_list.Managed(ExprId).init(allocator);
    let current = expression;
    while (true) {
        switch (file.hir.exprAt(current).kind) {
            .Binary b => {
                if (b.op != op || (current != expression && file.is_statically_resolved(current))) { break; }
                if (!file.decisions().is_dead_expr(b.right)) { operands.append(b.right) catch unreachable; }
                current = b.left;
            },
            else => {
                break;
            },
        }
    }
    operands.append(current) catch unreachable;
    std.mem.reverse(ExprId, operands.items);
    return operands;
}
