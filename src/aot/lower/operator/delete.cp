// Source: bun-v1.5.0 src/aot/lower/operator/delete.rs | Eco: decouple

import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";

pub const RuntimeErrorKind = ir_gen.RuntimeErrorKind;
pub const BlockId = ir_ids.BlockId;
pub const ValueId = ir_ids.ValueId;
pub const ExprId = u32;

pub fn lower_delete(lowering: auto, operand: ExprId): ValueId {
    const hir = lowering.file.hir;
    const target = lowering.file.skip_type_syntax(operand);
    if (hir.exprAt(target).kind == .Ident) {
        return lowering.delete_identifier(target);
    }
    switch (lowering.file.decisions().decision(target)) {
        .Constant, .Data, .DeferredData => {
            return lowering.builder.boolean(true);
        }
        .GlobalPath path => {
            return delete_global_path(lowering, path);
        }
        .Unknown => {}
    }
    const member_opt = hir.member_key(target);
    if (member_opt == null) {
        lowering.lower_taken_value_for_effect(target);
        return lowering.builder.boolean(true);
    }
    const member = member_opt.?;
    if (hir.exprAt(member.object).kind == .Super) {
        return delete_super_member(lowering, member.key);
    }
    if (deleted := lowering.try_lower_exports_deletion(target)) {
        return deleted;
    }
    if (lowering.file.is_chain_root(target)) {
        return lowering.lower_in_chain_delete(.True, target, delete_member);
    }
    return delete_member(lowering, target, null);
}

pub fn delete_global_path(lowering: auto, path: auto): ValueId {
    const last = lowering.lower_global_path_holder(path);
    if (holder := last.holder) {
        const key = lowering.file.atom_key(last.name);
        return lowering.emit_delete(holder, .{ Constant: key });
    }
    return lowering.emit_free_name_delete(last.name);
}

pub fn delete_super_member(lowering: auto, key: auto): ValueId {
    * = lowering.get_this();
    switch (key) {
        .Computed computed => {
            * = lowering.lower_expression(computed);
        }
        .Name, .PrivateName => {}
    }
    lowering.emit_throw_runtime_error(RuntimeErrorKind.DeleteSuperProperty, null);
    return lowering.builder.boolean(true);
}

pub fn delete_member(lowering: auto, access: ExprId, exit: BlockId?): ValueId {
    const hir = lowering.file.hir;
    const member_opt = hir.member_key(access);
    if (member_opt == null) {
        std.debug.assert(false);
        return lowering.builder.boolean(true);
    }
    const member = member_opt.?;
    const base = lowering.lower_member_base(access, member.object, exit);
    const name = switch (member.key) {
        .Name, .Computed => lowering.lower_member_key(member.key),
        .PrivateName => return lowering.builder.boolean(true),
    };
    lowering.report_at_deletion(access);
    return lowering.emit_delete(base, name);
}
