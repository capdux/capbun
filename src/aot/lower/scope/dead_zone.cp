// Source: bun-v1.5.0 src/aot/lower/scope/dead_zone.rs | Eco: decouple

import builtins_names from "../../builtins/names.cp";
import ir_ids from "../../ir/ids.cp";
import state_mod from "./state.cp";

pub const Atom = builtins_names.Atom;
pub const ValueId = ir_ids.ValueId;
pub const DeadZone = state_mod.DeadZone;
pub const SymbolId = u32;

/// The constant that a variable is initialized with, if nothing else stores it and its declaration is a statement of the
/// body: whatever runs behind the declaration finds the constant.
pub fn find_constant_initializer(
    hir: auto,
    bound: auto,
    decisions: auto,
    symbol: SymbolId,
): (@TypeOf(decisions.default_constant()))? {
    const is_variable = switch (bound.binding_kind(symbol)) {
        .Var, .Let, .Const => true,
        else => false,
    };
    if (!is_variable || !bound.is_stable_binding(symbol)) {
        return null;
    }
    const value = switch (bound.binding_initializer(hir, symbol)) {
        .Expression expr => expr,
        else => return null,
    };
    const constant = switch (decisions.constant(hir, value)) {
        .Constant c => c,
        else => return null,
    };
    const declaration = switch (bound.parent_of_expr(value)) {
        .VarInit d => d,
        else => return null,
    };
    const is_plain_name = hir.patAt(hir.varDeclAt(declaration).pat).kind == .Ident;
    const statement = bound.var_stmt[declaration].some() ?? return null;
    const runs_in_order = switch (bound.parent_of_stmt(statement)) {
        .File, .FnBody => true,
        else => false,
    };
    if (is_plain_name && runs_in_order) {
        return constant;
    }
    return null;
}

pub fn has_dead_zone(file: auto, binding: auto): bool {
    return switch (binding) {
        .Symbol symbol => switch (file.bound.initial_state(symbol)) {
            .Uninitialized => true,
            .Undefined, .Initialized => false,
        },
        .Slot s => switch (s.slot) {
            .This => switch (file.bound.scopes[s.scope].kind) {
                .Fn function => file.is_derived_constructor(function),
                else => false,
            },
            .Class class_slot => switch (class_slot) {
                .StaticField member => file.has_private_static_storage(member),
                .ClassObject,
                .ClassToken,
                .ComputedKey,
                .PrivateMethod,
                .DecoratorState,
                .TokenOfMorePrivateNames,
                => false,
            },
            .NewTarget,
            .Callee,
            .HomeObject,
            .Arguments,
            .ArgumentsBinding,
            .CommonJs,
            .WithObject,
            .EvalVariables,
            .ParameterEvalVariables,
            .ModuleInstance,
            .TemplateObject,
            => false,
        },
    };
}

pub fn get_checked(lowering: auto, symbol: SymbolId, name: Atom): ValueId {
    const binding = lowering.file.make_symbol_ref(symbol);
    const local_opt = lowering.scopes.find_local(binding);
    if (local_opt == null) {
        if (lowering.file.scopes.is_initialized_holder(lowering.key, symbol)) {
            const hir = lowering.file.hir;
            const bound = lowering.file.bound;
            const decisions = lowering.file.decisions();
            if (constant := find_constant_initializer(hir, bound, decisions, symbol)) {
                return lowering.emit_constant(constant);
            }
            return lowering.builder.boolean(true);
        }
        const value = lowering.get_stored(binding);
        if (!has_dead_zone(lowering.file, binding) && !lowering.file.is_export_that_code_fills(symbol)) {
            return value;
        }
        return emit_initialization_check(lowering, value, symbol, name);
    }
    const local = local_opt.?;
    return switch (local.dead_zone) {
        .Never, .Initialized => lowering.builder.read_variable(local.variable),
        .Uninitialized => {
            const absent = lowering.builder.absent();
            return emit_initialization_check(lowering, absent, symbol, name);
        }
        .DecidedAtRunTime => {
            const value = lowering.builder.read_variable(local.variable);
            const checked = emit_initialization_check(lowering, value, symbol, name);
            lowering.builder.write_variable(local.variable, checked);
            return checked;
        }
    };
}

pub fn check_before_store(lowering: auto, symbol: SymbolId, name: Atom) {
    const binding = lowering.file.make_symbol_ref(symbol);
    if (!has_dead_zone(lowering.file, binding)) {
        return;
    }
    if (local := lowering.scopes.find_local(binding)) {
        switch (local.dead_zone) {
            .Never, .Initialized => { return; }
            .Uninitialized, .DecidedAtRunTime => {}
        }
    }
    * = get_checked(lowering, symbol, name);
}

pub fn is_tested_before_value(lowering: auto, symbol: SymbolId): bool {
    const binding = lowering.file.make_symbol_ref(symbol);
    if (!has_dead_zone(lowering.file, binding)) {
        return false;
    }
    if (placement := lowering.file.scopes.placement(binding)) {
        return placement.is_shared;
    }
    return false;
}

pub fn emit_initialization_check(
    lowering: auto,
    value: ValueId,
    symbol: SymbolId,
    name: Atom,
): ValueId {
    const interned = lowering.file.intern_binding_name(.{ Symbol: symbol }, name);
    return lowering.builder.check_initialized(value, interned);
}
