// Source: bun-v1.5.0 src/aot/lower/operator/type_of.rs | Eco: decouple

import builtins_table from "../../builtins/table.cp";
import builtins_resolve from "../../builtins/resolve.cp";
import ir_ids from "../../ir/ids.cp";

pub const Mutability = builtins_table.Mutability;
pub const Resolved = builtins_resolve.Resolved;
pub const ValueId = ir_ids.ValueId;
pub const ExprId = u32;

pub fn lower_typeof_operand(lowering: auto, operand: ExprId): ValueId {
    const hir = lowering.file.hir;
    const target = lowering.file.skip_type_syntax(operand);
    if (is_always_resolvable(lowering.file, target)) {
        return lowering.lower_expression(operand);
    }
    let value: ValueId = undefined;
    switch (lowering.file.decisions().decision(target)) {
        .GlobalPath path => {
            if (path.len != 1) return lowering.lower_expression(operand);
            const name = path[0];
            lowering.set_position(hir.exprAt(target).pos);
            const is_written_as_name = hir.exprAt(target).kind == .Ident;
            const emitted = lowering.emit_free_name_get(name, is_written_as_name);
            value = lowering.expect_resolved_path(target, emitted);
        }
        .Unknown => {
            if (hir.exprAt(target).kind != .Ident) {
                return lowering.lower_expression(operand);
            }
            lowering.set_position(hir.exprAt(target).pos);
            value = lowering.lower_identifier_for_typeof(target);
        }
        else => return lowering.lower_expression(operand),
    }
    return lowering.convert_through_assertions(operand, value);
}

pub fn is_always_resolvable(file: auto, target: ExprId): bool {
    if (resolved := file.builtins.of_pure_expr(target)) {
        return switch (resolved) {
            .Builtin path => switch (path.mutability) {
                .AlwaysLocked => true,
                .ConstantUnlessWritten, .ChangesOnItsOwn => false,
            },
            .Intrinsic => true,
            .DynamicGlobal => false,
        };
    }
    return false;
}
