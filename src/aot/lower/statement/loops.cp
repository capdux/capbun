// Source: bun-v1.5.0 src/aot/lower/statement/loops.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";

pub const BlockId = ir_ids.BlockId;
pub const ExprId = u32;
pub const StmtId = u32;
pub const EXPR_NONE: ExprId = std.math.maxInt(u32);

pub enum SuspendingPart { Arm, Rest }
pub struct SuspendingArm { part: SuspendingPart, statement: StmtId, loop_statement: StmtId, resumed: BlockId, late_continue: BlockId? }
pub struct SuspendingLoop {
    header: BlockId,
    arm: SuspendingArm,
    static fn end_of_body(resumed: SuspendingLoop?): BlockId? {
        if (info := resumed) { if (info.arm.part == .Rest) return info.arm.resumed; }
        return null;
    }
}
pub struct LoopEndTarget { end_block: BlockId, header_block: BlockId }

pub fn begin_loop(lowering: auto, statement: StmtId): BlockId {
    const header = lowering.create_loop_header(statement);
    lowering.jump(header);
    lowering.builder.switch_to(header);
    lowering.builder.loop_hint();
    return header;
}

pub fn lower_loop_body(lowering: auto, statement: StmtId, body: StmtId, break_block: BlockId, continue_block: BlockId) {
    lowering.push_break_target(statement, .Loop, break_block);
    lowering.push_continue_target(statement, continue_block);
    lowering.lower_statement(body);
    lowering.pop_jump_target();
    lowering.pop_jump_target();
}

fn lower_test_of_dead_loop(lowering: auto, test_expr: ExprId, body: StmtId) {
    const in_bun_run = lowering.file.decisions().as_folded_by_bun_run();
    lowering.lower_test_with_known_answer(test_expr, in_bun_run.is_dead_stmt(body));
}

pub fn find_step_before_test(lowering: auto, test_expr: ExprId): ExprId? {
    const hir = lowering.file.hir;
    let tested = test_expr;
    while (true) {
        const expr = hir.exprAt(tested);
        switch (expr.kind) {
            .Binary bin => {
                if (lowering.file.is_statically_resolved(tested)) {
                    return null;
                }
                switch (bin.op) {
                    .And, .Or => {
                        tested = bin.left;
                    }
                    .Lt, .Le, .Gt, .Ge => {
                        const left_expr = hir.exprAt(bin.left);
                        switch (left_expr.kind) {
                            .Unary un => {
                                if (un.op == .PreInc || un.op == .PreDec) {
                                    if (is_local_variable(lowering, un.operand)) {
                                        return bin.left;
                                    }
                                }
                                return null;
                            }
                            else => return null,
                        }
                    }
                    else => return null,
                }
            }
            else => return null,
        }
    }
}

fn is_local_variable(lowering: auto, name_expr: ExprId): bool {
    if (is_immutable := find_local(lowering, name_expr)) {
        return !is_immutable;
    }
    return false;
}

pub fn find_local(lowering: auto, name_expr: ExprId): bool? {
    const bound = lowering.file.bound;
    const expr = lowering.file.hir.exprAt(name_expr);
    switch (expr.kind) {
        .Ident => {}
        else => return null,
    }
    if (bound.dynamic_lookup_scope_expr(name_expr) != null) {
        return null;
    }
    const binding = bound.binding(name_expr);
    let symbol: u32 = 0;
    switch (binding) {
        .Symbol sym => symbol = sym,
        else => return null,
    }
    const scopes = lowering.file.scopes;
    if (scopes.form(symbol) != .Stored) {
        return null;
    }
    const place_opt = scopes.placement_symbol(symbol);
    if (place_opt == null) {
        return null;
    }
    const place = place_opt.?;
    if (place.storage == .Local) {
        return place.is_immutable;
    }
    return null;
}

fn lower_test_after_step(
    lowering: auto,
    test_expr: ExprId,
    step: ExprId?,
    if_true: BlockId,
    if_false: BlockId,
) {
    const enclosing = lowering.step_before_test;
    lowering.step_before_test = step;
    lowering.lower_condition(test_expr, if_true, if_false);
    lowering.step_before_test = enclosing;
}

pub fn lower_while(lowering: auto, statement: StmtId, test_expr: ExprId, body: StmtId) {
    if (lowering.file.decisions().is_dead_stmt(body)) {
        lower_test_of_dead_loop(lowering, test_expr, body);
        return;
    }
    const step = find_step_before_test(lowering, test_expr);
    if (step_id := step) {
        lowering.lower_taken_value_for_effect(step_id);
    }
    const body_block = lowering.create_block();
    const step_block: BlockId? = if (step != null) lowering.create_block() else null;
    const after = lowering.create_block();
    const repeated: [2]ExprId = [EXPR_NONE, EXPR_NONE];
    const resumed = begin_suspending_loop(lowering, statement, test_expr, repeated, step, body);
    const header = begin_loop(lowering, statement);
    lower_test_after_step(lowering, test_expr, step, body_block, after);
    lowering.continue_in(body_block);

    const enclosing = lowering.suspending_arm;
    let next_arm: SuspendingArm? = null;
    if (info := resumed) { next_arm = info.arm; }
    lowering.suspending_arm = next_arm;
    const continue_target = step_block ?? header;
    lower_loop_body(lowering, statement, body, after, continue_target);
    lowering.suspending_arm = enclosing;

    let end_jump = header;
    if (rest_block := SuspendingLoop.end_of_body(resumed)) {
        end_jump = rest_block;
    } else if (sb := step_block) {
        end_jump = sb;
    }
    lowering.jump(end_jump);

    if (step_id := step) {
        if (sb := step_block) {
            lowering.continue_in(sb);
            lowering.lower_taken_value_for_effect(step_id);
            lowering.jump(header);
        }
    }
    lowering.builder.seal(header);
    if (info := resumed) {
        lowering.continue_in(info.arm.resumed);
        if (step_id := step) {
            lowering.lower_taken_value_for_effect(step_id);
        }
        lowering.jump(info.header);
        lowering.builder.seal(info.header);
    }
    lowering.continue_in(after);
}

fn begin_suspending_loop(
    lowering: auto,
    statement: StmtId,
    test_expr: ExprId,
    repeated_in: [2]ExprId,
    step: ExprId?,
    body: StmtId,
): SuspendingLoop? {
    const update_expr = repeated_in[0];
    const other_expr = repeated_in[1];
    const second = step ?? other_expr;
    const repeated: [2]ExprId = [update_expr, second];

    let part: SuspendingPart = .Arm;
    let found: StmtId = 0;
    if (arm := lowering.find_suspending_arm(repeated, body)) {
        part = .Arm;
        found = arm;
    } else if (rest := lowering.find_suspending_rest(statement, test_expr, repeated, body)) {
        part = .Rest;
        found = rest;
    } else {
        return null;
    }

    const resumed = lowering.create_block();
    const header = begin_loop(lowering, statement);
    return SuspendingLoop{
        header: header,
        arm: SuspendingArm{
            part: part,
            statement: found,
            loop_statement: statement,
            resumed: resumed,
            late_continue: null,
        },
    };
}

fn is_zero_literal(hir: auto, literal: ExprId): bool? {
    const expr = hir.exprAt(literal);
    switch (expr.kind) {
        .False, .Null => return true,
        .True => return false,
        .Number num_idx => return hir.numbers[@as(usize, num_idx)] == 0.0,
        else => return null,
    }
}

fn is_falsy_literal(lowering: auto, expression: ExprId): bool {
    const hir = lowering.file.hir;
    const stripped = lowering.file.skip_type_syntax(expression);
    const expr = hir.exprAt(stripped);
    switch (expr.kind) {
        .Unary un => {
            if (un.op == .Not) {
                const operand = lowering.file.skip_type_syntax(un.operand);
                if (z := is_zero_literal(hir, operand)) {
                    return !z;
                }
                return false;
            }
            if (z := is_zero_literal(hir, stripped)) {
                return z;
            }
            return false;
        }
        else => {
            if (z := is_zero_literal(hir, stripped)) {
                return z;
            }
            return false;
        }
    }
}

fn lower_body_run_once(lowering: auto, statement: StmtId, body: StmtId) {
    lowering.create_functions_before_loop(statement);
    const after = lowering.create_block();
    lower_loop_body(lowering, statement, body, after, after);
    lowering.jump(after);
    lowering.continue_in(after);
}

pub fn lower_do_while(lowering: auto, statement: StmtId, body: StmtId, test_expr: ExprId) {
    if (is_falsy_literal(lowering, test_expr)) {
        lower_body_run_once(lowering, statement, body);
        return;
    }
    const test_block = lowering.create_block();
    const after = lowering.create_block();
    const header = begin_loop(lowering, statement);

    lower_loop_body(lowering, statement, body, after, test_block);
    lowering.jump(test_block);
    lowering.continue_in(test_block);
    lowering.lower_condition(test_expr, header, after);
    lowering.builder.seal(header);
    lowering.continue_in(after);
}

pub fn lower_for(lowering: auto, statement: StmtId, init_stmt: StmtId, dispose_mod: auto) {
    const scope = lowering.enter_own_scope(statement);
    const enclosing_loops = lowering.loose_loops.items.len;
    lowering.collect_loose_loops(statement);
    if (declarations := dispose_mod.find_resource_declarations(lowering.file.hir, init_stmt)) {
        lowering.lower_head_resources_for_loop(declarations, statement);
    } else {
        if (init_id := lowering.stmt_some(init_stmt)) {
            const init_node = lowering.file.hir.stmtAt(init_id);
            switch (init_node.kind) {
                .Expr opening => lowering.lower_taken_value_for_effect(opening),
                else => lowering.lower_statement(init_id),
            }
        }
        if (lowering.loose_loops.items.len == 0 || !lowering.lower_loose_loop(statement)) {
            lower_for_loop(lowering, statement);
        }
    }
    lowering.loose_loops.shrinkRetainingCapacity(enclosing_loops);
    lowering.leave_own_scope(scope);
}

pub fn lower_for_loop(lowering: auto, statement: StmtId) {
    const hir = lowering.file.hir;
    const stmt = hir.stmtAt(statement);
    const for_data = switch (stmt.kind) {
        .For f => f,
        else => unreachable,
    };
    const init_stmt = for_data.init;
    const test_expr = for_data.test_expr;
    const update_expr = for_data.update;
    const body = for_data.body;

    const scope_opt = lowering.file.bound.own_scope(statement);
    const copied_scope = if (scope_opt != null && lowering.is_let_declaration(hir, init_stmt)) scope_opt else null;
    if (sc := copied_scope) {
        lowering.copy_iteration_bindings(sc);
    }
    if (lowering.file.decisions().is_dead_stmt(body)) {
        lower_test_of_dead_loop(lowering, test_expr, body);
        return;
    }
    let step: ExprId? = null;
    if (t := lowering.expr_some(test_expr)) {
        step = find_step_before_test(lowering, t);
    }
    if (step_id := step) {
        lowering.lower_taken_value_for_effect(step_id);
    }
    const body_block = lowering.create_block();
    const update_block = lowering.create_block();
    const after = lowering.create_block();
    const repeated: [2]ExprId = [update_expr, EXPR_NONE];
    const resumed = begin_suspending_loop(lowering, statement, test_expr, repeated, step, body);
    const header = begin_loop(lowering, statement);
    if (t := lowering.expr_some(test_expr)) {
        lower_test_after_step(lowering, t, step, body_block, after);
    } else {
        lowering.jump(body_block);
    }
    lowering.continue_in(body_block);

    const enclosing = lowering.suspending_arm;
    let next_arm: SuspendingArm? = null;
    if (info := resumed) { next_arm = info.arm; }
    lowering.suspending_arm = next_arm;
    lower_loop_body(lowering, statement, body, after, update_block);
    lowering.suspending_arm = enclosing;

    const end_jump = SuspendingLoop.end_of_body(resumed) ?? update_block;
    lowering.jump(end_jump);

    let targets: [2]LoopEndTarget = undefined;
    let target_count: usize = 1;
    targets[0] = LoopEndTarget{ end_block: update_block, header_block: header };
    if (info := resumed) {
        targets[1] = LoopEndTarget{ end_block: info.arm.resumed, header_block: info.header };
        target_count = 2;
    }
    let ti: usize = 0;
    while (ti < target_count) : (ti += 1) {
        const target = targets[ti];
        lowering.continue_in(target.end_block);
        if (sc := copied_scope) {
            lowering.copy_iteration_bindings(sc);
        }
        if (lowering.expr_some(update_expr) != null) {
            lowering.lower_taken_value_for_effect(update_expr);
        }
        if (step_id := step) {
            lowering.lower_taken_value_for_effect(step_id);
        }
        lowering.jump(target.header_block);
        lowering.builder.seal(target.header_block);
    }
    lowering.continue_in(after);
}
