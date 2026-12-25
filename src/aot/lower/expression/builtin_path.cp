// Source: bun-v1.5.0 src/aot/lower/expression/builtin_path.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import builtins_table from "../../builtins/table.cp";
import builtins_resolve from "../../builtins/resolve.cp";
import ir_ids from "../../ir/ids.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const Scope = builtins_table.Scope;
pub const Mutability = builtins_table.Mutability;
pub const BuiltinPath = builtins_resolve.BuiltinPath;
pub const Resolved = builtins_resolve.Resolved;
pub const ValueId = ir_ids.ValueId;
pub const ExprId = u32;

pub fn emit_locked_builtin(lowering: auto, builtin: BuiltinId): ValueId {
    return switch (builtins_table.entry(builtin).scope) {
        .Realm => lowering.builder.builtin(builtin, false),
        .Module => lowering.emit_module_builtin(builtin),
    };
}

pub fn emit_builtin_itself(lowering: auto, builtin: BuiltinId): ValueId {
    return switch (builtins_table.entry(builtin).scope) {
        .Realm => lowering.builder.builtin(builtin, true),
        .Module => lowering.emit_module_builtin(builtin),
    };
}

pub fn expect_resolved_path(lowering: auto, expression: ExprId, value: ValueId): ValueId {
    if (resolved := lowering.file.builtins.of_expr(expression)) {
        return switch (resolved) {
            .Builtin path => expect_path(lowering, path, value),
            .DynamicGlobal, .Intrinsic => value,
        };
    }
    return value;
}

pub fn expect_path(lowering: auto, path: BuiltinPath, value: ValueId): ValueId {
    return switch (path.mutability) {
        .ConstantUnlessWritten => lowering.expect_builtin(value, path.id),
        .AlwaysLocked, .ChangesOnItsOwn => value,
    };
}
