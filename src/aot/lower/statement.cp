// Source: bun-v1.5.0 src/aot/lower/statement.rs | Eco: decouple

pub import declarations from "./statement/declarations.cp";
pub import loops from "./statement/loops.cp";
pub import loose_loops from "./statement/loose_loops.cp";
pub import suspending_loops from "./statement/suspending_loops.cp";

import commonjs from "./commonjs.cp";
import control from "./control.cp";
import dispose from "./dispose.cp";
import module_mod from "./module.cp";
import scope from "./scope.cp";
import ir_ids from "../ir/ids.cp";
import builtins_mod from "../builtins/mod.cp";

pub const LooseLoop = loose_loops.LooseLoop;
pub const SuspendingArm = suspending_loops.SuspendingArm;
pub const SuspendingPart = suspending_loops.SuspendingPart;
pub const BreakTargetKind = control.BreakTargetKind;
pub const BlockId = ir_ids.BlockId;
pub const SourceDialect = builtins_mod.SourceDialect;

pub const ExprId = u32;
pub const ScopeId = u32;
pub const StmtId = u32;
pub const VarDeclId = u32;

pub struct StmtIdList {
    start: u32,
    len: u32,

    static fn empty(): StmtIdList {
        return StmtIdList{ start: 0, len: 0 };
    }
}

pub fn statements_behind(list: auto, index: u32): @TypeOf(list) {
    const passed = index + 1;
    return @TypeOf(list).new(list.start + passed, list.len - passed);
}

pub fn lower_statements(lowering: auto, statements: auto) {
    const hir = lowering.file.hir;
    const typeof_variables_around = lowering.typeof_variables.items.len;
    let index: u32 = 0;
    while (index < statements.len) : (index += 1) {
        const stmt = hir.id_at(statements, @as(usize, index));
        lowering.enter_suspending_rest(stmt);
        lowering.move_environments_put_off(statements.start + index);
        if (lowering.file.decisions().is_dead_stmt(stmt)) {
            lowering.count_statement(stmt);
            continue;
        }
        if (lowering.lower_store_at_birth(stmt)) {
            continue;
        }
        if (dispose.find_resource_declarations(hir, stmt) != null) {
            const rest = @TypeOf(statements).new(statements.start + index, statements.len - index);
            dispose.lower_statements_with_resources(lowering, rest);
            break;
        }
        lowering.file.queries.note_idle_between_statements();
        lowering.begin_appended_piece(statements, index);
        lower_statement_in_list(lowering, stmt, statements_behind(statements, index));
        lowering.end_appended_piece(stmt);
    }
    lowering.typeof_variables.shrinkRetainingCapacity(typeof_variables_around);
}

fn note_typeof_variable(lowering: auto, declaration: VarDeclId) {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    const decl = hir.varDeclAt(declaration);
    if (hir.patAt(decl.pat).kind != .Ident || hir.is_expr_none(decl.init)) {
        return;
    }
    const initializer = lowering.file.skip_type_syntax(decl.init);
    let operand_raw: ExprId = 0;
    switch (hir.exprAt(initializer).kind) {
        .Unary u => {
            if (u.op != .Typeof) {
                return;
            }
            operand_raw = u.operand;
        }
        else => { return; }
    }
    const operand = lowering.file.skip_type_syntax(operand_raw);
    const sym = bound.declared_symbol(.{ Var: decl.pat });
    if (hir.exprAt(operand).kind == .Ident) {
        if (found := scope.find_tested_local(lowering, operand)) {
            if (!bound.is_stable_binding(found)) {
                const value = lowering.read_local(found);
                lowering.push_typeof_variable(sym, .{ found, lowering.builder.value_behind_tests(value) }, false);
                return;
            }
        }
    }
    lowering.push_typeof_variable(sym, null, false);
}

pub fn lower_file_statements(lowering: auto) {
    const hir = lowering.file.hir;
    lowering.count_file_body();
    let idx: u32 = 0;
    while (idx < hir.body.len) : (idx += 1) {
        const stmt = hir.id_at(hir.body, @as(usize, idx));
        if (module_mod.is_moved_to_file_start(lowering.file, stmt)
            && !lowering.file.decisions().is_dead_stmt(stmt))
        {
            lower_statement_in_place(lowering, stmt, @TypeOf(hir.body).EMPTY);
        }
    }
    lower_statements(lowering, hir.body);
}

pub fn lower_statement(lowering: auto, stmt: StmtId) {
    const typeof_variables_around = lowering.typeof_variables.items.len;
    lower_statement_in_list(lowering, stmt, lowering.file.hir.empty_stmt_list());
    lowering.typeof_variables.shrinkRetainingCapacity(typeof_variables_around);
}

pub fn lower_statement_in_list(lowering: auto, stmt: StmtId, behind: auto) {
    if (!module_mod.is_moved_to_file_start(lowering.file, stmt)) {
        lower_statement_in_place(lowering, stmt, behind);
    }
}

fn lower_checks_of_left_out_store(lowering: auto, stmt: StmtId) {
    const hir = lowering.file.hir;
    let expression: ExprId = 0;
    switch (hir.stmtAt(stmt).kind) {
        .Expr e => expression = e,
        else => { return; }
    }
    while (true) {
        const stripped = hir.skip_type_assertions(expression);
        switch (hir.exprAt(stripped).kind) {
            .Assign a => {
                if (a.op != null) {
                    return;
                }
                expression = a.value;
            }
            .Class cls => {
                lowering.lower_checks_of_left_out_class(cls);
                return;
            }
            else => { return; }
        }
    }
}

fn is_export_definition(lowering: auto, stmt: StmtId): bool {
    const hir = lowering.file.hir;
    let expression: ExprId = 0;
    switch (hir.stmtAt(stmt).kind) {
        .Expr e => expression = e,
        else => return false,
    }
    const call = lowering.file.skip_type_syntax(expression);
    if (hir.exprAt(call).kind != .Call) {
        return false;
    }
    const member_opt = lowering.file.inputs.modules.member(lowering.file.file, call);
    if (member_opt == null) {
        return false;
    }
    return member_opt.? != .OnObject;
}

fn lower_read_of_unmade_callee(lowering: auto, stmt: StmtId) {
    const hir = lowering.file.hir;
    if (lowering.file.inputs.modules.is_placeholder(lowering.file.file)) {
        return;
    }
    switch (hir.stmtAt(stmt).kind) {
        .Expr expression => {
            const stripped = lowering.file.skip_type_syntax(expression);
            switch (hir.exprAt(stripped).kind) {
                .Call site => {
                    lowering.set_position(hir.stmtAt(stmt).start);
                    lowering.lower_read_of_locked_path(lowering.file.skip_type_syntax(hir.callAt(site).callee));
                }
                else => {}
            }
        }
        else => {}
    }
}

fn lower_statement_in_place(lowering: auto, stmt: StmtId, behind: auto) {
    if (lowering.file.hir.is_in_jsdoc(lowering.file.hir.stmtAt(stmt).start)) {
        return;
    }
    if (lowering.file.counted_places != null) {
        lowering.count_statement(stmt);
    }
    if (commonjs.is_erased(lowering.file, stmt)) {
        lower_read_of_unmade_callee(lowering, stmt);
        return;
    }
    const left_out = lowering.file.inputs.library_functions.left_out_declarations();
    if (left_out.is_statement_left_out(lowering.file.file, stmt)) {
        if (is_export_definition(lowering, stmt)) {
            lower_read_of_unmade_callee(lowering, stmt);
        }
        lower_checks_of_left_out_store(lowering, stmt);
        return;
    }
    const stmt_node = lowering.file.hir.stmtAt(stmt);
    if (!lowering.enter_nesting(stmt_node.start)) {
        return;
    }
    lowering.set_position(stmt_node.start);
    if (!lowering.try_lower_loop_by_case(stmt)) {
        switch (stmt_node.kind) {
            .Empty, .Debugger, .Directive, .Interface, .TypeAlias, .ExportNamed, .ExportStar, .ExportAsNamespace => {}
            .Import imp => lowering.lower_import(imp),
            .Expr expression => {
                if (!lowering.try_lower_exports_statement(expression)) {
                    lowering.lower_expression_for_effect(expression);
                }
            }
            .Var decls => {
                let d_idx: u32 = 0;
                while (d_idx < decls.len) : (d_idx += 1) {
                    const decl_id = decls.at(d_idx);
                    lowering.lower_variable_declaration_in_list(decl_id, behind);
                    note_typeof_variable(lowering, decl_id);
                }
            }
            .Fn func => {
                const implicit_block = enter_own_scope(lowering, stmt);
                lowering.lower_function_declaration(func);
                leave_own_scope(lowering, implicit_block);
            }
            .Class cls => lowering.lower_class_statement(stmt, cls),
            .Enum decl => lowering.lower_enum(decl),
            .Module decl => lowering.lower_namespace(decl),
            .ImportEquals decl => lowering.lower_import_equals(decl),
            .ExportAssign expression => lowering.lower_export_assignment(expression),
            .ExportDefault expression => lowering.lower_export_default(stmt, expression),
            .Return expression => lower_return(lowering, expression),
            .If cond => {
                let handled = false;
                if (arm := lowering.suspending_arm) {
                    if (arm.part == SuspendingPart.Arm && arm.statement == stmt) {
                        lowering.lower_suspending_arm(arm, .{ cond.test_expr, cond.yes, cond.no }, behind);
                        handled = true;
                    }
                }
                if (!handled) {
                    lower_if(lowering, cond.test_expr, cond.yes, cond.no);
                }
            }
            .For f => lowering.lower_for(stmt, f.init),
            .While w => lowering.lower_while(stmt, w.test_expr, w.body),
            .DoWhile dw => lowering.lower_do_while(stmt, dw.body, dw.test_expr),
            .ForIn => lowering.lower_for_in(stmt),
            .ForOf => lowering.lower_for_of(stmt),
            .Switch sw => lowering.lower_switch(stmt, sw.expr, sw.cases),
            .Try t => lowering.lower_try(stmt, t.block, t.param, t.handler, t.finalizer),
            .Throw expression => {
                const value = lowering.lower_expression(expression);
                lowering.set_position(lowering.file.last_token_position_of(expression));
                lowering.emit_throw(value);
            }
            .Break => lowering.lower_break(stmt),
            .Continue => lowering.lower_continue(stmt),
            .Block statements => {
                const own = lowering.file.bound.own_scope(stmt);
                if (!lowering.file.bound.is_scope_none(own)) {
                    lowering.enter_scope_made_by(own, scope.MakerOfScope.HereWhenAskedFor);
                    lowering.give_list_to_scope(own, statements);
                }
                lower_statements(lowering, statements);
                leave_own_scope(lowering, own);
            }
            .Labeled lb => lower_labeled(lowering, stmt, lb.body),
            .With w => lower_with(lowering, stmt, w.object, w.body),
        }
    }
    lowering.leave_nesting();
}

pub fn enter_own_scope(lowering: auto, stmt: StmtId): ScopeId {
    const own_scope = lowering.file.bound.own_scope(stmt);
    if (!lowering.file.bound.is_scope_none(own_scope)) {
        lowering.enter_scope(own_scope);
    }
    return own_scope;
}

pub fn leave_own_scope(lowering: auto, own_scope: ScopeId) {
    if (!lowering.file.bound.is_scope_none(own_scope)) {
        lowering.leave_scope(own_scope);
    }
}

fn lower_return(lowering: auto, expression: ExprId) {
    if (lowering.file.hir.is_expr_none(expression)) {
        lowering.emit_empty_return();
        return;
    }
    if (lowering.drops_returned_value()) {
        lowering.lower_taken_value_for_effect(expression);
        lowering.emit_empty_return();
        return;
    }
    const raw_value = lowering.lower_tail_expression(expression);
    const value = lowering.await_in_async_generator(raw_value);
    lowering.emit_return(value, expression);
}

fn holds_nothing(hir: auto, arm: StmtId): bool {
    if (hir.is_stmt_none(arm)) {
        return true;
    }
    return switch (hir.stmtAt(arm).kind) {
        .Empty => true,
        .Block statements => statements.len == 0,
        else => false,
    };
}

fn lower_if(lowering: auto, test_expr: ExprId, yes: StmtId, no: StmtId) {
    const hir = lowering.file.hir;
    if (holds_nothing(hir, yes)
        && holds_nothing(hir, no)
        && lowering.file.reads_only_what_bun_run_leaves_out_of_empty_if(test_expr))
    {
        return;
    }
    if (answer := lowering.find_answer_of_case(test_expr)) {
        const taken = if (answer) yes else no;
        if (!hir.is_stmt_none(taken)) {
            lower_statement(lowering, taken);
        }
        return;
    }
    const decisions = lowering.file.decisions();
    const has_no = !hir.is_stmt_none(no);
    const has_live_else = has_no && !decisions.is_dead_stmt(no);
    if (decisions.is_dead_stmt(yes)) {
        const in_bun_run = decisions.as_folded_by_bun_run();
        lowering.lower_test_with_known_answer(test_expr, in_bun_run.is_dead_stmt(yes));
        if (has_live_else) {
            lower_statement(lowering, no);
        }
        return;
    }
    if (has_no && !has_live_else) {
        const in_bun_run = decisions.as_folded_by_bun_run();
        lowering.lower_test_with_known_answer(test_expr, in_bun_run.is_dead_stmt(no));
        lower_statement(lowering, yes);
        return;
    }

    const then_block = create_block_of_arm(lowering, yes);
    const after = lowering.create_block();
    let else_block: BlockId? = null;
    if (has_no) {
        else_block = create_block_of_arm(lowering, no);
    }
    lowering.begin_late_continue(test_expr, yes);
    const false_target = else_block ?? after;
    lowering.lower_condition(test_expr, then_block, false_target);
    lower_if_arm(lowering, then_block, yes, after);
    lowering.end_late_continue(test_expr, yes);
    if (eb := else_block) {
        lower_if_arm(lowering, eb, no, after);
    }
    lowering.continue_in(after);
}

fn create_block_of_arm(lowering: auto, arm: StmtId): BlockId {
    const hir = lowering.file.hir;
    if (lowering.file.source.dialect() == SourceDialect.Runtime) {
        switch (hir.stmtAt(arm).kind) {
            .Block statements => {
                if (statements.len != 0) {
                    const first_stmt = hir.id_at(statements, 0);
                    let first_expr: ExprId? = null;
                    switch (hir.stmtAt(first_stmt).kind) {
                        .Expr e => first_expr = e,
                        .Directive d => first_expr = d.expr,
                        else => {}
                    }
                    if (fe := first_expr) {
                        switch (hir.exprAt(fe).kind) {
                            .String text => {
                                if (std.mem.eql(u8, lowering.file.queries.atom_bytes(text), "unlikely")) {
                                    return lowering.create_unlikely_block();
                                }
                            }
                            else => {}
                        }
                    }
                }
            }
            else => {}
        }
    }
    return lowering.create_block();
}

fn lower_if_arm(lowering: auto, block: BlockId, stmt: StmtId, after: BlockId) {
    lowering.continue_in(block);
    lower_statement(lowering, stmt);
    lowering.jump(after);
}

fn lower_labeled(lowering: auto, stmt: StmtId, body: StmtId) {
    if (lowering.file.decisions().is_dead_stmt(body)) {
        return;
    }
    const after = lowering.create_block();
    lowering.push_break_target(stmt, BreakTargetKind.Label, after);
    lower_statement(lowering, body);
    lowering.pop_jump_target();
    lowering.jump(after);
    lowering.continue_in(after);
}

fn lower_with(lowering: auto, stmt: StmtId, object: ExprId, body: StmtId) {
    const value = lowering.lower_expression(object);
    const obj = lowering.builder.to_object(value, null);
    const own_scope = lowering.file.bound.own_scope(stmt);
    lowering.enter_with_scope(own_scope, obj);
    lower_statement(lowering, body);
    lowering.leave_scope(own_scope);
}
