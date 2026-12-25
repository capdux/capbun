// Source: bun-v1.5.0 src/aot/lower/expression/assignment.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";

pub const ValueId = ir_ids.ValueId;
pub const ExprId = u32;
pub const PropId = u32;
pub const Atom = u32;
pub const Binding = u64;

pub struct IdentTargetInfo {
    identifier: ExprId,
    name: Atom,
}

pub struct AssignedFnName {
    binding: Binding,
    name: Atom,
}

pub union(enum) AssignmentTarget {
    Elision,
    Identifier: IdentTargetInfo,
    ArrayPattern: u64,
    ObjectPattern: u64,
    Expression,
}

pub enum LogicalOperator {
    And,
    Or,
    Nullish,
}

pub enum ResultUsage {
    Value,
    Effect,
}

pub enum UpdateStep {
    Increment,
    Decrement,
}

pub enum UpdateValue {
    Old,
    New,

    fn pick(old: ValueId, updated: ValueId): ValueId {
        return switch (_) {
            .Old => old,
            .New => updated,
        };
    }
}

pub fn names_assigned_function(file: auto, target: ExprId): bool {
    return find_assigned_function_name(file, target) != null;
}

/// A name in parentheses names no function that is assigned to it.
pub fn is_parenthesized_for_the_engine(file: auto, target: ExprId): bool {
    const is_paren = file.hir.expr_flags(target).is_parenthesized();
    return is_paren && stands_as_written(file, file.hir.exprAt(target).pos);
}

pub fn stands_as_written(file: auto, position: u32): bool {
    return file.has_transpiled_mark() || file.hir.is_in_known_evaluation(position);
}

pub fn find_assigned_function_name(file: auto, target: ExprId): AssignedFnName? {
    if (is_parenthesized_for_the_engine(file, target)) {
        return null;
    }
    const ident = switch (classify_assignment_target(file, target)) {
        .Identifier info => info,
        else => return null,
    };
    const binding = file.bound.binding(ident.identifier);
    const is_container_member = switch (binding) {
        .Symbol symbol => switch (file.scopes.form(symbol)) {
            .ContainerMember => true,
            else => false,
        },
        .Arguments, .CommonJs, .Free => false,
    };
    if (!is_container_member) {
        return AssignedFnName{ binding: binding.encode(), name: ident.name };
    }
    return null;
}

pub fn classify_assignment_target(file: auto, target: ExprId): AssignmentTarget {
    const hir = file.hir;
    let erased = target;
    let is_parenthesized = hir.expr_flags(erased).is_parenthesized();
    while (operand := hir.type_assertion_operand(erased)) {
        erased = operand;
        if (hir.expr_flags(erased).is_parenthesized()) {
            is_parenthesized = true;
        }
    }
    return switch (hir.exprAt(erased).kind) {
        .Missing => AssignmentTarget.Elision,
        .Ident name => classify_identifier_target(file, erased, name),
        .Array elements => if (!is_parenthesized)
            AssignmentTarget{ ArrayPattern: elements.encode() }
        else
            AssignmentTarget.Expression,
        .Object properties => if (!is_parenthesized)
            AssignmentTarget{ ObjectPattern: properties.encode() }
        else
            AssignmentTarget.Expression,
        else => AssignmentTarget.Expression,
    };
}

fn classify_identifier_target(file: auto, identifier: ExprId, name: Atom): AssignmentTarget {
    return switch (file.decisions().decision(identifier)) {
        .GlobalPath path => if (path.len == 1)
            AssignmentTarget{ Identifier: IdentTargetInfo{ identifier: identifier, name: path[0] } }
        else
            AssignmentTarget.Expression,
        .Unknown, .Constant, .Data, .DeferredData =>
            AssignmentTarget{ Identifier: IdentTargetInfo{ identifier: identifier, name: name } },
    };
}

pub fn lower_assignment(
    func: auto,
    expression: ExprId,
    op_opt: auto,
    target: ExprId,
    value: ExprId,
    usage: ResultUsage,
): ValueId {
    if (op_opt == null) {
        return lower_plain_assignment(func, target, value, usage);
    }
    const op = op_opt.?;
    return switch (op) {
        .And => lower_logical_assignment(func, expression, LogicalOperator.And, target, value, usage),
        .Or => lower_logical_assignment(func, expression, LogicalOperator.Or, target, value, usage),
        .Nullish => lower_logical_assignment(func, expression, LogicalOperator.Nullish, target, value, usage),
        .Add, .Sub, .Mul, .Div, .Rem, .Pow, .Shl, .Shr, .UShr, .BitAnd, .BitOr, .BitXor => {
            if (op == .Add) {
                if (stored := func.try_lower_append_to_piece(expression, target, value)) {
                    return stored;
                }
            }
            const reference = func.lower_reference_once(target);
            const old_raw = func.get_reference(reference);
            const old = func.convert_through_assertions(target, old_raw);
            const right = func.lower_expression(value);
            const updated = func.emit_binary(op, old, right);
            func.set_position(func.file.hir.exprAt(target).pos);
            return func.put_reference(reference, updated, expression);
        }
        .Lt, .Le, .Gt, .Ge, .EqEq, .NotEq, .EqEqEq, .NotEqEq, .In, .Instanceof, .Comma => {
            std.debug.assert(false);
            return lower_plain_assignment(func, target, value, usage);
        }
    };
}

fn is_call_stored_in_variable(func: auto, reference: auto, value: ExprId): bool {
    const hir = func.file.hir;
    const symbol = switch (reference) {
        .Identifier info => switch (info.target) {
            .Binding bind_info => switch (bind_info.binding) {
                .Symbol sym => sym,
                else => return false,
            },
            else => return false,
        },
        else => return false,
    };
    const is_call = switch (hir.exprAt(hir.skip_type_assertions(value)).kind) {
        .Call => true,
        else => false,
    };
    if (!is_call) return false;
    const is_stored = switch (func.file.scopes.form(symbol)) {
        .Stored => true,
        else => false,
    };
    if (!is_stored) return false;
    return switch (func.file.bound.binding_kind(symbol)) {
        .Var, .Let => true,
        else => false,
    };
}

fn lower_plain_assignment(func: auto, target: ExprId, value: ExprId, usage: ResultUsage): ValueId {
    return switch (classify_assignment_target(func.file, target)) {
        .ArrayPattern, .ObjectPattern => {
            const assigned = func.lower_expression(value);
            func.assign_pattern(target, assigned, value);
            return assigned;
        }
        else => {
            const reference = func.lower_reference_at_access(target);
            const assigned = lower_assigned_value(func, target, value);
            func.set_position(func.file.hir.exprAt(target).pos);
            const stored = func.put_reference(reference, assigned, value);
            if (usage == ResultUsage.Value && is_call_stored_in_variable(func, reference, value)) {
                return func.get_reference(reference);
            }
            return stored;
        }
    };
}

fn lower_assigned_value(func: auto, target: ExprId, value: ExprId): ValueId {
    if (found := find_assigned_function_name(func.file, target)) {
        const given = func.file.name_given_by_binding(found.binding, found.name);
        return func.lower_named_evaluation(value, given);
    }
    return func.lower_expression(value);
}

fn lower_logical_assignment(
    func: auto,
    expression: ExprId,
    operator: LogicalOperator,
    target: ExprId,
    value: ExprId,
    usage: ResultUsage,
): ValueId {
    const hir = func.file.hir;
    const reference = func.lower_reference_once(target);
    const old = func.get_reference(reference);
    const result_var = if (usage == ResultUsage.Value) func.builder.create_variable(null) else null;
    const assign_blk = func.create_block();
    const join_blk = func.create_block();
    func.set_position(hir.exprAt(expression).pos);
    func.branch_on_logical_operator(old, operator, result_var, assign_blk, join_blk);

    func.continue_in(assign_blk);
    const assigned = lower_assigned_value(func, target, value);
    func.set_position(hir.exprAt(target).pos);
    const stored = func.put_reference(reference, assigned, value);
    if (res_var := result_var) {
        const final_val = if (is_call_stored_in_variable(func, reference, value))
            func.get_reference(reference)
        else
            stored;
        func.builder.write_variable(res_var, final_val);
    }
    func.jump(join_blk);

    func.continue_in(join_blk);
    if (res_var := result_var) {
        return func.builder.read_variable(res_var);
    }
    return old;
}

pub fn lower_update(
    func: auto,
    expression: ExprId,
    op: auto,
    operand: ExprId,
    usage: ResultUsage,
): ValueId {
    const step_first: UpdateStep = switch (op) {
        .PreInc, .PostInc => .Increment,
        else => .Decrement,
    };
    const is_postfix_first = switch (op) {
        .PostInc, .PostDec => true,
        else => false,
    };
    const yielded_first: UpdateValue = if (is_postfix_first && usage == ResultUsage.Value) .Old else .New;
    if (val := func.try_lower_update_of_private_state(operand, step_first, yielded_first)) {
        return val;
    }
    const reference = func.lower_reference_once(operand);
    const old_raw = func.get_reference(reference);
    const old = func.convert_through_assertions(operand, old_raw);

    let step = UpdateStep.Increment;
    let is_postfix = false;
    switch (op) {
        .PreInc => { step = .Increment; is_postfix = false; }
        .PreDec => { step = .Decrement; is_postfix = false; }
        .PostInc => { step = .Increment; is_postfix = true; }
        .PostDec => { step = .Decrement; is_postfix = true; }
        else => {
            std.debug.assert(false);
            return old;
        }
    }
    const yielded: UpdateValue = if (is_postfix && usage == ResultUsage.Value) .Old else .New;
    const stepped = func.emit_step(old, step, yielded);
    const stored = func.put_reference(reference, stepped.updated, expression);
    return yielded.pick(stepped.old, stored);
}
