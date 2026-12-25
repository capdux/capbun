// Source: bun-v1.5.0 src/aot/lower/iteration.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_gen from "../ir/generated.cp";
import ir_ssa from "../ir/ssa.cp";

pub const ValueId = ir_ids.ValueId;
pub const ForInStepResult = ir_gen.ForInStepResult;
pub const IteratorCompletion = ir_gen.IteratorCompletion;
pub const IteratorKind = ir_gen.IteratorKind;
pub const IteratorResumeResult = ir_gen.IteratorResumeResult;
pub const ResumeMode = ir_gen.ResumeMode;
pub const Edge = ir_ssa.Edge;

pub const ExprId = u32;
pub const StmtId = u32;

pub struct IteratorStep {
    done: ValueId,
    value: ValueId,
}

pub struct PatternShape {
    element_count: u32,
    has_rest: bool,
}

pub fn emit_iterator_open(
    lowering: auto,
    iterable: ValueId,
    kind: IteratorKind,
    pattern: PatternShape?,
): ValueId {
    const element_count = if (shape := pattern) shape.element_count else null;
    const has_rest = if (shape := pattern) shape.has_rest else false;
    return lowering.builder.iterator_open(
        iterable,
        kind,
        element_count,
        pattern != null,
        has_rest,
        false,
    );
}

pub fn emit_iterator_step(
    lowering: auto,
    iterator: ValueId,
    kind: IteratorKind,
    step_index: u32?,
): IteratorStep {
    let empty_vals: [0]ValueId = undefined;
    const held = if (kind == IteratorKind.Async) lowering.get_held_values() else empty_vals[0..0];
    const results = lowering.builder.iterator_resume(
        iterator,
        null,
        kind,
        ResumeMode.Next,
        step_index,
        held,
        false,
    );
    return read_step_results(lowering, results);
}

pub fn emit_iterator_resume(
    lowering: auto,
    iterator: ValueId,
    kind: IteratorKind,
    mode: ResumeMode,
    sent: ValueId,
): IteratorStep {
    let empty_vals: [0]ValueId = undefined;
    const held = if (kind == IteratorKind.Async) lowering.get_held_values() else empty_vals[0..0];
    const results = lowering.builder.iterator_resume(
        iterator,
        sent,
        kind,
        mode,
        null,
        held,
        true,
    );
    return read_step_results(lowering, results);
}

pub fn emit_iterator_close(
    lowering: auto,
    iterator: ValueId,
    kind: IteratorKind,
    completion: IteratorCompletion,
) {
    let empty_vals: [0]ValueId = undefined;
    const held = if (kind == IteratorKind.Async) lowering.get_held_values() else empty_vals[0..0];
    lowering.builder.iterator_close(iterator, kind, completion, held);
}

fn read_step_results(lowering: auto, results: ValueId): IteratorStep {
    return IteratorStep{
        done: lowering.builder.result_at(results, IteratorResumeResult.Done.to_wire()),
        value: lowering.builder.result_at(results, IteratorResumeResult.Value.to_wire()),
    };
}

pub fn lower_for_in(lowering: auto, statement: StmtId) {
    let left: StmtId = 0;
    let expr: ExprId = 0;
    let body: StmtId = 0;
    switch (lowering.file.hir.stmtAt(statement).kind) {
        .ForIn fi => {
            left = fi.left;
            expr = fi.expr;
            body = fi.body;
        }
        else => unreachable,
    }
    lower_head_initializer(lowering, left);
    const object = lower_loop_subject(lowering, statement, expr);
    const enumerator = lowering.builder.for_in_open(object);
    const header = lowering.begin_loop(statement);
    const body_block = lowering.create_block();
    const after = lowering.create_block();
    const step = lowering.builder.for_in_step(enumerator, object);
    const done = lowering.builder.result_at(step, ForInStepResult.Done.to_wire());
    const key = lowering.builder.result_at(step, ForInStepResult.Key.to_wire());
    lowering.builder.branch(done, Edge.to(after), Edge.to(body_block));
    lowering.continue_in(body_block);

    lowering.push_break_target(statement, .Loop, after);
    lowering.push_continue_target(statement, header);
    lower_iteration_body(lowering, statement, left, key, body);
    lowering.jump(header);
    lowering.pop_jump_target();
    lowering.pop_jump_target();
    lowering.builder.seal(header);
    lowering.continue_in(after);
}

fn lower_head_initializer(lowering: auto, left: StmtId) {
    const hir = lowering.file.hir;
    switch (hir.stmtAt(left).kind) {
        .Var declarations => {
            let it = declarations.iter();
            if (declaration := it.next()) {
                const head = hir.varDeclAt(declaration);
                if (head.kind == .Var && lowering.expr_is_some(head.init)) {
                    lowering.lower_variable_declaration(declaration);
                }
            }
        }
        else => {}
    }
}

pub fn lower_for_of(lowering: auto, statement: StmtId) {
    let left: StmtId = 0;
    let expr: ExprId = 0;
    let body: StmtId = 0;
    let is_await = false;
    switch (lowering.file.hir.stmtAt(statement).kind) {
        .ForOf fo => {
            left = fo.left;
            expr = fo.expr;
            body = fo.body;
            is_await = fo.is_await;
        }
        else => unreachable,
    }
    const kind = if (is_await) IteratorKind.Async else IteratorKind.Sync;
    lowering.file.intern_keys_of_written_list(expr);
    const iterable = lower_loop_subject(lowering, statement, expr);
    lowering.set_position(lowering.file.loop_head_position(statement, left));
    lowering.quote_head_of_loop_if_next_fails(left, expr);
    const iterator = emit_iterator_open(lowering, iterable, kind, null);
    const header = lowering.begin_loop(statement);
    const body_block = lowering.create_block();
    const after = lowering.create_block();
    const step = emit_iterator_step(lowering, iterator, kind, null);
    lowering.builder.branch(step.done, Edge.to(after), Edge.to(body_block));
    lowering.continue_in(body_block);

    lowering.push_break_target(statement, .Loop, after);
    lowering.begin_cleanup_iteration(iterator);
    lowering.push_continue_target(statement, header);
    const stepped = expect_type_of_declared_head(lowering, left, step.value);
    lower_iteration_body(lowering, statement, left, stepped, body);
    lowering.jump(header);
    lowering.pop_jump_target();

    lowering.set_position(lowering.file.loop_head_position(statement, left));
    lowering.end_cleanup_iteration_close(iterator, kind);
    lowering.builder.seal(header);
    lowering.pop_jump_target();
    lowering.continue_in(after);
}

fn expect_type_of_declared_head(lowering: auto, left: StmtId, stepped: ValueId): ValueId {
    const hir = lowering.file.hir;
    switch (hir.stmtAt(left).kind) {
        .Var declarations => {
            let it = declarations.iter();
            if (declaration := it.next()) {
                const checked = lowering.file.queries.binding_type(hir.varDeclAt(declaration).pat) catch return stepped;
                const expected = lowering.file.map_type_at(checked).ty;
                return lowering.expect_type(stepped, expected);
            }
            return stepped;
        }
        else => return stepped,
    }
}

fn lower_loop_subject(lowering: auto, statement: StmtId, subject: ExprId): ValueId {
    const scope = lowering.file.bound.own_scope(statement);
    lowering.enter_scope(scope);
    const value = lowering.lower_expression(subject);
    lowering.leave_scope(scope);
    lowering.set_position(lowering.file.hir.stmtAt(statement).start);
    return value;
}

fn lower_iteration_body(
    lowering: auto,
    statement: StmtId,
    left: StmtId,
    value: ValueId,
    body: StmtId,
) {
    const hir = lowering.file.hir;
    const scope = lowering.file.bound.own_scope(statement);
    lowering.enter_scope(scope);
    switch (hir.stmtAt(left).kind) {
        .Var declarations => {
            let it = declarations.iter();
            if (declaration := it.next()) {
                const decl = hir.varDeclAt(declaration);
                switch (decl.kind) {
                    .Using, .AwaitUsing => {
                        lowering.lower_loop_resource_body(declaration, value, body);
                    }
                    else => {
                        lowering.bind_pattern(decl.pat, value, null);
                        lowering.lower_statement(body);
                    }
                }
            } else {
                lowering.lower_statement(body);
            }
        }
        .Expr target => {
            lowering.assign_pattern(target, value, null);
            lowering.lower_statement(body);
        }
        else => lowering.lower_statement(body),
    }
    lowering.leave_scope(scope);
}
