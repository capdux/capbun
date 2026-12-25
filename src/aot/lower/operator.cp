// Source: bun-v1.5.0 src/aot/lower/operator.rs | Eco: decouple

pub import delete_mod from "./operator/delete.cp";
pub import type_of_mod from "./operator/type_of.cp";

import ir_ids from "../ir/ids.cp";
import member_mod from "./member.cp";

pub const ValueId = ir_ids.ValueId;
pub const PropertyName = member_mod.PropertyName;
pub const ExprId = u32;

pub enum EqualityKind {
    Strict,
    Loose,
}

pub struct EqualityInfo {
    kind: EqualityKind,
    is_negated: bool,
}

pub union(enum) OperatorClass {
    Plain,
    Ordering,
    Equality: EqualityInfo,
    InOp,
    ControlFlow,
}

pub struct SpineEntry {
    node: ExprId,
    op: u8,
    right: ExprId,
}

pub struct ComparisonResult {
    value: ValueId,
    is_negated: bool,
}

pub fn classify_operator(op: auto): OperatorClass {
    return switch (op) {
        .Lt, .Le, .Gt, .Ge => OperatorClass.Ordering,
        .EqEq => OperatorClass{ Equality: EqualityInfo{ kind: EqualityKind.Loose, is_negated: false } },
        .NotEq => OperatorClass{ Equality: EqualityInfo{ kind: EqualityKind.Loose, is_negated: true } },
        .EqEqEq => OperatorClass{ Equality: EqualityInfo{ kind: EqualityKind.Strict, is_negated: false } },
        .NotEqEq => OperatorClass{ Equality: EqualityInfo{ kind: EqualityKind.Strict, is_negated: true } },
        .In => OperatorClass.InOp,
        .And, .Or, .Nullish, .Comma => OperatorClass.ControlFlow,
        else => OperatorClass.Plain,
    };
}

pub fn lower_unary(lowering: auto, expression: ExprId): ValueId {
    const hir = lowering.file.hir;
    const expr_node = hir.exprAt(expression);
    switch (expr_node.kind) {
        .Unary u => {
            return switch (u.op) {
                .Plus => blk: {
                    const value = lowering.lower_expression(u.operand);
                    lowering.set_position(expr_node.pos);
                    break :blk lowering.builder.to_number(value);
                },
                .Minus => blk: {
                    const value = lowering.lower_expression(u.operand);
                    lowering.set_position(expr_node.pos);
                    break :blk lowering.builder.negate(value);
                },
                .BitNot => blk: {
                    const value = lowering.lower_expression(u.operand);
                    lowering.set_position(expr_node.pos);
                    break :blk lowering.builder.bit_not(value);
                },
                .Not => blk: {
                    if (lowering.file.is_test_of_several(u.operand)) {
                        break :blk lowering.lower_condition_as_value(expression);
                    }
                    const value = lowering.lower_expression(u.operand);
                    const boolean = lowering.builder.to_boolean(value);
                    break :blk lowering.builder.logical_not(boolean);
                },
                .Typeof => blk: {
                    const value = lowering.lower_typeof_operand(u.operand);
                    lowering.set_position(expr_node.pos);
                    break :blk lowering.builder.type_of(value);
                },
                .Void => blk: {
                    lowering.lower_operand_of_taken_void(u.operand);
                    break :blk lowering.builder.@"undefined"();
                },
                .Delete => delete_mod.lower_delete(lowering, u.operand),
                .PreInc, .PreDec, .PostInc, .PostDec => blk: {
                    std.debug.assert(false);
                    break :blk lowering.lower_expression(u.operand);
                },
            };
        }
        else => {
            std.debug.assert(false);
            return lowering.builder.@"undefined"();
        }
    }
}

pub fn lower_binary(lowering: auto, expression: ExprId): ValueId {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    switch (hir.exprAt(expression).kind) {
        .Binary b => {
            switch (classify_operator(b.op)) {
                .Equality => {
                    if (lowering.file.settled_main_module_operand(hir, bound, expression) != null) {
                        return lower_main_module_comparison(lowering, expression, b.op);
                    }
                    if (comparison := lowering.file.find_path_comparison(expression)) {
                        const sides: [2]ExprId = [b.left, b.right];
                        return lowering.lower_path_comparison(comparison, b.op, sides);
                    }
                    if (test_val := lowering.try_lower_test_value(expression)) {
                        return test_val;
                    }
                }
                .InOp => return lower_in(lowering, expression, b.left, b.right),
                .Ordering => {
                    if (test_val := lowering.try_lower_test_value(expression)) {
                        return test_val;
                    }
                }
                .Plain, .ControlFlow => {}
            }
            return lower_binary_spine(lowering, expression, b.op, b.left, b.right);
        }
        else => {
            std.debug.assert(false);
            return lowering.builder.@"undefined"();
        }
    }
}

pub fn emit_binary(lowering: auto, op: auto, left: ValueId, right: ValueId): ValueId {
    return switch (op) {
        .Add => lowering.builder.add(left, right),
        .Sub => lowering.builder.sub(left, right),
        .Mul => lowering.builder.mul(left, right),
        .Div => lowering.builder.div(left, right),
        .Rem => lowering.builder.mod_value(left, right),
        .Pow => lowering.builder.pow(left, right),
        .Shl => lowering.builder.l_shift(left, right),
        .Shr => lowering.builder.r_shift(left, right),
        .UShr => lowering.builder.ur_shift(left, right),
        .BitAnd => lowering.builder.bit_and(left, right),
        .BitOr => lowering.builder.bit_or(left, right),
        .BitXor => lowering.builder.bit_xor(left, right),
        .Instanceof => lowering.builder.instance_of(left, right),
        .In => lowering.builder.elem_has(right, left),
        .And, .Or, .Nullish, .Comma => blk: {
            std.debug.assert(false);
            break :blk right;
        },
        else => blk: {
            const cmp = emit_comparison(lowering, op, left, right);
            if (cmp.is_negated) {
                break :blk lowering.builder.logical_not(cmp.value);
            }
            break :blk cmp.value;
        },
    };
}

pub fn lower_main_module_comparison(lowering: auto, expression: ExprId, op: auto): ValueId {
    lowering.set_position(lowering.file.hir.exprAt(expression).pos);
    const meta = lowering.lower_import_meta();
    const key = lowering.file.atom_key(lowering.file.known_main_atom());
    const is_main = lowering.emit_get(meta, PropertyName{ Constant: key });
    switch (classify_operator(op)) {
        .Equality eq => {
            if (!eq.is_negated) {
                return is_main;
            }
            const boolean = lowering.builder.to_boolean(is_main);
            return lowering.builder.logical_not(boolean);
        }
        else => {
            std.debug.assert(false);
            return is_main;
        }
    }
}

pub fn lower_binary_spine(
    lowering: auto,
    outermost: ExprId,
    op: auto,
    left: ExprId,
    right: ExprId,
): ValueId {
    const hir = lowering.file.hir;
    const OpType = @TypeOf(op);
    const Entry = struct {
        node: ExprId,
        op: OpType,
        right: ExprId,
    };
    let spine = std.array_list.Managed(Entry).init(lowering.allocator);
    defer spine.deinit();
    spine.append(Entry{ node: outermost, op: op, right: right }) catch unreachable;
    let innermost = left;
    while (true) {
        switch (hir.exprAt(innermost).kind) {
            .Binary b => {
                const is_spine_op = switch (classify_operator(b.op)) {
                    .Plain, .Ordering => true,
                    .Equality, .InOp, .ControlFlow => false,
                };
                if (!is_spine_op
                    || lowering.file.is_statically_resolved(innermost)
                    || lowering.file.decisions().constant(hir, innermost) != .Unknown)
                {
                    break;
                }
                spine.append(Entry{ node: innermost, op: b.op, right: b.right }) catch unreachable;
                innermost = b.left;
            }
            else => break,
        }
    }
    let value = lowering.lower_expression(innermost);
    let idx: usize = spine.items.len;
    while (idx > 0) {
        idx -= 1;
        const entry = spine.items[idx];
        const right_value = lowering.lower_expression(entry.right);
        switch (entry.op) {
            .Instanceof => lowering.report_at_operator(entry.node),
            else => lowering.set_position(hir.exprAt(entry.node).pos),
        }
        value = emit_binary(lowering, entry.op, value, right_value);
    }
    return value;
}

pub fn lower_in(lowering: auto, expression: ExprId, left: ExprId, right: ExprId): ValueId {
    const hir = lowering.file.hir;
    if (hir.exprAt(left).kind == .PrivateIdentifier) {
        return lowering.lower_private_in(expression);
    }
    const name = lowering.lower_computed_key(left);
    const object = lowering.lower_expression(right);
    lowering.report_at_operator(expression);
    return lowering.emit_has(object, name);
}

pub fn emit_comparison(
    lowering: auto,
    op: auto,
    left: ValueId,
    right: ValueId,
): ComparisonResult {
    return switch (op) {
        .Lt => ComparisonResult{ value: lowering.builder.less(left, right), is_negated: false },
        .Le => ComparisonResult{ value: lowering.builder.less_eq(left, right), is_negated: false },
        .Gt => ComparisonResult{ value: lowering.builder.greater(left, right), is_negated: false },
        .Ge => ComparisonResult{ value: lowering.builder.greater_eq(left, right), is_negated: false },
        .EqEq => ComparisonResult{ value: lowering.builder.eq(left, right), is_negated: false },
        .NotEq => ComparisonResult{ value: lowering.builder.eq(left, right), is_negated: true },
        .EqEqEq => ComparisonResult{ value: lowering.builder.strict_eq(left, right), is_negated: false },
        .NotEqEq => ComparisonResult{ value: lowering.builder.strict_eq(left, right), is_negated: true },
        else => blk: {
            std.debug.assert(false);
            break :blk ComparisonResult{ value: lowering.builder.strict_eq(left, right), is_negated: false };
        },
    };
}
