// Source: bun-v1.5.0 src/aot/lower/layouts/birth_targets.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import builtins_table from "../../builtins/table.cp";
import ir_ids from "../../ir/ids.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const LayoutId = ir_ids.LayoutId;
pub const ExprId = u32;
pub const CheckerTypeId = u32;

fn returns_first_argument(builtin: BuiltinId): bool {
    return switch (builtins_table.canonical_id(builtin)) {
        .ObjectAssign,
        .ObjectDefineProperties,
        .ObjectDefineProperty,
        .ObjectFreeze,
        .ObjectPreventExtensions,
        .ObjectSeal,
        .ObjectSetPrototypeOf,
        => true,
        else => false,
    };
}

fn find_passage(file: auto, expression: ExprId): ExprId? {
    const parent = switch (file.bound.parent_of_expr(expression)) {
        .Expr p => p,
        else => return null,
    };
    const hir = file.hir;
    if (operand := hir.type_assertion_operand(parent)) {
        if (operand == expression) return parent;
    }
    const call_id = switch (hir.exprAt(parent).kind) {
        .Call c => c,
        else => return null,
    };
    const call = hir.callAt(call_id);
    const args = hir.ids(call.args);
    if (args.len == 0 || args[0] != expression) {
        return null;
    }
    const callee = hir.skip_type_assertions(call.callee);
    const builtin = file.builtins.builtin_of_expression(callee) ?? return null;
    if (returns_first_argument(builtin)) {
        return parent;
    }
    return null;
}

fn find_asserted_layout(file: auto, expression: ExprId): LayoutId? {
    const ty: CheckerTypeId = switch (file.hir.exprAt(expression).kind) {
        .As => file.queries.expression_type(expression) catch return null,
        .Satisfies s => blk: {
            const opt = file.queries.contextual_type(s.expr) catch return null;
            break :blk opt ?? return null;
        },
        else => return null,
    };
    return file.object_type_layout(ty);
}

fn lists_accessors_of_another_literal(
    file: auto,
    ty: CheckerTypeId,
    literal: ExprId,
): bool {
    const origin = file.queries.object_origin(ty);
    const is_own = switch (origin) {
        .ObjectLiteral lit => lit.file == file.file && lit.expression == literal,
        else => false,
    };
    return !is_own && lists_accessors(file, ty);
}

fn lists_accessors(file: auto, ty: CheckerTypeId): bool {
    const listed = file.queries.listed_members(ty) catch return false;
    for (member of listed) {
        switch (member.kind) {
            .Getter, .Setter, .GetterAndSetter => return true,
            else => {}
        }
    }
    return false;
}

fn declares_accessors(file: auto, literal: ExprId): bool {
    const properties = switch (file.hir.exprAt(literal).kind) {
        .Object props => props,
        else => return false,
    };
    for (property of properties.iter()) {
        switch (file.hir.propAt(property).kind) {
            .Getter, .Setter => return true,
            else => {}
        }
    }
    return false;
}

pub fn find_target_layout(file: auto, literal: ExprId): LayoutId? {
    let outer = find_passage(file, literal) ?? return null;
    while (true) {
        if (found := find_asserted_layout(file, outer)) {
            return found;
        }
        if (next := find_passage(file, outer)) {
            outer = next;
        } else {
            break;
        }
    }
    const ctx_opt = file.queries.contextual_type(outer) catch null;
    if (ctx_ty := ctx_opt) {
        if (layout := file.object_type_layout(ctx_ty)) {
            return layout;
        }
    }
    const ty = file.queries.expression_type(outer) catch return null;
    // `Object.assign({}, source)` has the type of the source, whose accessors it reads.
    if (lists_accessors_of_another_literal(file, ty, literal)) {
        return null;
    }
    // `Object.freeze({ get next() { .. } })` has a type that lists values, as the copies of it hold.
    if (declares_accessors(file, literal) && !lists_accessors(file, ty)) {
        return null;
    }
    return file.object_type_layout(ty);
}
