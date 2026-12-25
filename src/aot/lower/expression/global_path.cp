// Source: bun-v1.5.0 src/aot/lower/expression/global_path.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import builtins_names from "../../builtins/names.cp";
import ir_ids from "../../ir/ids.cp";

pub const Atom = builtins_names.Atom;
pub const BuiltinId = builtins_id.BuiltinId;
pub const ValueId = ir_ids.ValueId;
pub const ExprId = u32;

pub struct GlobalPathMember {
    holder: ValueId?,
    name: Atom,
}

pub fn lower_global_path(lowering: auto, expression: ExprId, path: []const Atom): ValueId {
    if (resolved := lowering.file.builtins.of_pure_expr(expression)) {
        switch (resolved) {
            .Builtin b => {
                if (b.locked_builtin() != null) {
                    return lowering.emit_locked_builtin(b.id);
                }
            }
            .DynamicGlobal, .Intrinsic => {}
        }
    }
    const member = lower_global_path_holder(lowering, path);
    const value = emit_global_path_member(lowering, member.holder, member.name);
    return lowering.expect_resolved_path(expression, value);
}

pub fn lower_global_path_holder(lowering: auto, path: []const Atom): GlobalPathMember {
    std.debug.assert(path.len > 0);
    const last_idx = path.len - 1;
    const name = path[last_idx];
    let holder: ValueId? = null;
    let idx: usize = 0;
    while (idx < last_idx) : (idx += 1) {
        holder = emit_global_path_member(lowering, holder, path[idx]);
    }
    return GlobalPathMember{ holder: holder, name: name };
}

pub fn sees_script_bindings(lowering: auto): bool {
    return switch (lowering.file.source.dialect()) {
        .Program => true,
        .Runtime => false,
    };
}

pub fn emit_free_name_get(
    lowering: auto,
    name: Atom,
    is_for_type_of: bool,
): ValueId {
    if (!is_for_type_of) {
        report_global_without_support(lowering, name);
    }
    const key = lowering.file.atom_key(name);
    const is_free_name = sees_script_bindings(lowering);
    const global = lowering.builder.builtin(BuiltinId.GlobalThis, false);
    return lowering.builder.prop_get(global, key, is_free_name, is_for_type_of);
}

fn report_global_without_support(lowering: auto, name: Atom) {
    if (name == lowering.file.known_shadow_realm() && sees_script_bindings(lowering)) {
        const span = lowering.file.span_at(lowering.position());
        let empty_args: [0]string = undefined;
        lowering.file.diagnostics.report(.ShadowRealmIsAbsent, span, empty_args[0..0]);
    }
}

pub fn emit_free_name_set(lowering: auto, name: Atom, value: ValueId) {
    const key = lowering.file.atom_key(name);
    const mode = lowering.mode();
    const is_free_name = sees_script_bindings(lowering);
    const global = lowering.builder.builtin(BuiltinId.GlobalThis, false);
    lowering.file.fragment.note_write(key);
    lowering.builder.prop_set(global, key, mode, value, null, is_free_name);
}

pub fn emit_free_name_delete(lowering: auto, name: Atom): ValueId {
    const key = lowering.file.atom_key(name);
    const mode = lowering.mode();
    const is_free_name = sees_script_bindings(lowering);
    const global = lowering.builder.builtin(BuiltinId.GlobalThis, false);
    return lowering.builder.prop_delete(global, key, mode, is_free_name);
}

fn emit_global_path_member(lowering: auto, holder: ValueId?, name: Atom): ValueId {
    if (h := holder) {
        const key = lowering.file.atom_key(name);
        return lowering.emit_get(h, .{ Constant: key });
    }
    return emit_free_name_get(lowering, name, false);
}
