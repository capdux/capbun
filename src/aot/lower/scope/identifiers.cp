// Source: bun-v1.5.0 src/aot/lower/scope/identifiers.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import ir_ids from "../../ir/ids.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const ValueId = ir_ids.ValueId;
pub const Atom = u32;
pub const ExprId = u32;
pub const PatId = u32;
pub const SymbolId = u32;

pub enum BindingRead {
    Value,
    TypeOf,
}

pub struct IdentifierCalleePair {
    function: ValueId,
    receiver: ValueId?,
}

pub fn lower_identifier(lowering: auto, identifier: ExprId, bindings_mod: auto): ValueId {
    return read_identifier(lowering, identifier, .Value, bindings_mod);
}

pub fn lower_identifier_for_typeof(lowering: auto, identifier: ExprId, bindings_mod: auto): ValueId {
    return read_identifier(lowering, identifier, .TypeOf, bindings_mod);
}

pub fn read_stored_identifier(lowering: auto, identifier: ExprId, bindings_mod: auto): ValueId {
    return read_identifier(lowering, identifier, .Value, bindings_mod);
}

pub fn lower_identifier_callee(
    lowering: auto,
    identifier: ExprId,
    bindings_mod: auto,
): IdentifierCalleePair {
    let object: ValueId = undefined;
    if (dyn_id := find_dynamic_identifier(lowering, identifier)) {
        switch (dyn_id) {
            .Name found => {
                const function_val = lowering.get_dynamic_value(identifier, found.holder, .Value);
                return IdentifierCalleePair{
                    function: function_val,
                    receiver: found.with_base,
                };
            }
            .MemberOf obj => object = obj,
        }
    } else if (container := find_member_container(lowering.file, identifier)) {
        object = lowering.get_container_object(container);
    } else {
        return IdentifierCalleePair{
            function: lower_identifier(lowering, identifier, bindings_mod),
            receiver: null,
        };
    }
    const name = identifier_name(lowering.file, identifier);
    const key = lowering.file.name_key(name);
    const function_val = lowering.emit_get(object, lowering.constant_property_name(key));
    return IdentifierCalleePair{
        function: function_val,
        receiver: object,
    };
}

pub fn resolve_pattern_target(lowering: auto, pattern: PatId): @TypeOf(lowering.make_binding_target(undefined, 0, true)) {
    const name = pattern_name(lowering.file, pattern);
    const bound = lowering.file.bound;
    const binding = bound.initialized_binding(pattern);
    if (start := bound.dynamic_lookup_scope_pat(pattern)) {
        const found = lowering.resolve_dynamic_pattern_name(start, pattern, binding, name);
        return lowering.make_dynamic_target(binding, name, found.holder);
    }
    return lowering.make_binding_target(binding, name, true);
}

pub fn get_identifier_target(lowering: auto, target: auto): ValueId {
    switch (target) {
        .Binding b => return lowering.get_binding(b.binding, b.name),
        .Dynamic d => return lowering.get_dynamic_target(d.binding, d.name, d.holder),
        .MemberOf m => {
            const key = lowering.file.name_key(m.name);
            return lowering.emit_get(m.container, lowering.constant_property_name(key));
        }
    }
}

pub fn set_identifier_target(
    lowering: auto,
    target: auto,
    value: ValueId,
    source: ExprId?,
) {
    switch (target) {
        .Binding b => lowering.store_binding(b.binding, b.name, value, source, !b.is_dead_zone_tested),
        .Dynamic d => lowering.store_dynamic_binding(d.binding, d.name, d.holder, value),
        .MemberOf m => lowering.store_member_of(m.container, m.binding, m.name, value, source),
    }
}

pub fn initialize_pattern_name(
    lowering: auto,
    pattern: PatId,
    value: ValueId,
    source: ExprId?,
    bindings_mod: auto,
) {
    const name = pattern_name(lowering.file, pattern);
    const bound = lowering.file.bound;
    const binding = bound.initialized_binding(pattern);
    if (start := bound.dynamic_lookup_scope_pat(pattern)) {
        const found = lowering.resolve_dynamic_pattern_name(start, pattern, binding, name);
        lowering.store_dynamic_binding(binding, name, found.holder, value);
    } else {
        bindings_mod.initialize_binding(lowering, binding, name, value, source);
    }
}

pub fn read_local(lowering: auto, symbol: SymbolId): ValueId {
    const local = lowering.scopes.find_local_symbol(symbol).?;
    return lowering.builder.read_variable(local.variable);
}

pub fn rebind_local(lowering: auto, symbol: SymbolId, value: ValueId) {
    const local = lowering.scopes.find_local_symbol(symbol).?;
    lowering.builder.write_variable(local.variable, value);
}

pub fn rebind_narrowed_local(
    lowering: auto,
    symbol: SymbolId,
    narrowed: ValueId,
    value: ValueId,
) {
    const local = lowering.scopes.find_local_symbol(symbol).?;
    if (lowering.file.bound.is_stable_binding(symbol)) {
        lowering.builder.narrow_stable_variable(local.variable, narrowed, value);
        return;
    }
    lowering.builder.write_narrowed_variable(local.variable, narrowed, value);
}

pub fn read_binding(
    lowering: auto,
    binding: auto,
    name: Atom,
    read: BindingRead,
    bindings_mod: auto,
): ValueId {
    switch (read) {
        .Value => return lowering.get_binding(binding, name),
        .TypeOf => {
            const norm = bindings_mod.normalize_binding(lowering.file, binding);
            switch (norm) {
                .Free => return lowering.emit_free_name_get(name, true),
                .CommonJs variable => return lowering.get_commonjs_variable_for_typeof(variable),
                .Symbol symbol => {
                    if (lowering.file.scopes.form(symbol) == .NotAValue) {
                        return lowering.builder.@"undefined"();
                    }
                    return lowering.get_binding(binding, name);
                }
                .Arguments => return lowering.get_binding(binding, name),
            }
        }
    }
}

pub fn delete_binding(
    lowering: auto,
    binding: auto,
    name: Atom,
    bindings_mod: auto,
): ValueId {
    const norm = bindings_mod.normalize_binding(lowering.file, binding);
    switch (norm) {
        .Free => return lowering.emit_free_name_delete(name),
        .Symbol symbol => {
            switch (lowering.file.scopes.form(symbol)) {
                .ContainerMember cm => {
                    const object = lowering.get_container_object(cm.container);
                    const key = lowering.file.name_key(name);
                    return lowering.emit_delete(object, lowering.constant_property_name(key));
                }
                else => return lowering.builder.boolean(false),
            }
        }
        .Arguments, .CommonJs => return lowering.builder.boolean(false),
    }
}

fn find_dynamic_identifier(lowering: auto, identifier: ExprId): (@TypeOf(lowering.resolve_dynamic_identifier_inner(identifier)))? {
    if (lowering.file.bound.dynamic_lookup_scope_expr(identifier) == null) {
        return null;
    }
    return lowering.resolve_dynamic_identifier(identifier);
}

fn read_identifier(
    lowering: auto,
    identifier: ExprId,
    read: BindingRead,
    bindings_mod: auto,
): ValueId {
    if (dyn_id := find_dynamic_identifier(lowering, identifier)) {
        switch (dyn_id) {
            .Name found => return lowering.get_dynamic_value(identifier, found.holder, read),
            .MemberOf object => {
                const key = lowering.file.name_key(identifier_name(lowering.file, identifier));
                return lowering.emit_get(object, lowering.constant_property_name(key));
            }
        }
    }
    const name = identifier_name(lowering.file, identifier);
    const binding = lowering.file.bound.binding(identifier);
    switch (binding) {
        .Free => {
            if (builtin_id := find_locked_global(lowering.file, identifier)) {
                return lowering.emit_locked_builtin(builtin_id);
            }
            const value = read_binding(lowering, binding, name, read, bindings_mod);
            return lowering.expect_resolved_path(identifier, value);
        }
        .Symbol symbol => {
            if (read == .Value
                && lowering.file.is_constant_zero(symbol)
                && !lowering.file.may_be_answered_by_mock(symbol))
            {
                * = read_binding(lowering, binding, name, read, bindings_mod);
                return lowering.builder.integer(0);
            }
            return read_binding(lowering, binding, name, read, bindings_mod);
        }
        .Arguments, .CommonJs => return read_binding(lowering, binding, name, read, bindings_mod),
    }
}

pub fn resolve_identifier_target(lowering: auto, identifier: ExprId): @TypeOf(lowering.make_binding_target(undefined, 0, false)) {
    const name = identifier_name(lowering.file, identifier);
    const binding = lowering.file.bound.binding(identifier);
    if (dyn_id := find_dynamic_identifier(lowering, identifier)) {
        switch (dyn_id) {
            .Name found => return lowering.make_dynamic_target(binding, name, found.holder),
            .MemberOf container => return lowering.make_member_of_target(binding, name, container),
        }
    }
    let is_dead_zone_tested = false;
    switch (binding) {
        .Symbol symbol => {
            if (is_plain_assignment_target(lowering.file, symbol, identifier)) {
                is_dead_zone_tested = test_dead_zone_before_value(lowering, symbol, name);
            }
        }
        else => {}
    }
    return lowering.make_binding_target(binding, name, is_dead_zone_tested);
}

fn test_dead_zone_before_value(lowering: auto, symbol: SymbolId, name: Atom): bool {
    switch (lowering.file.scopes.form(symbol)) {
        .Import => {
            * = lowering.get_symbol_binding(symbol, name);
            return true;
        }
        .Stored => {
            if (lowering.is_tested_before_value(symbol)) {
                * = lowering.get_checked(symbol, name);
                return true;
            }
            return false;
        }
        else => return false,
    }
}

pub fn find_tested_local(lowering: auto, expression: ExprId): SymbolId? {
    const file = lowering.file;
    let tested = file.skip_type_syntax(expression);
    switch (file.hir.exprAt(tested).kind) {
        .Assign a => {
            if (a.op == null) {
                tested = file.skip_type_syntax(a.target);
            }
        }
        else => {}
    }
    switch (file.hir.exprAt(tested).kind) {
        .Ident => {}
        else => return null,
    }
    if (file.bound.dynamic_lookup_scope_expr(tested) != null) {
        return null;
    }
    let symbol: SymbolId = 0;
    switch (file.bound.binding(tested)) {
        .Symbol s => symbol = s,
        else => return null,
    }
    const local_opt = lowering.scopes.find_local_symbol(symbol);
    if (local_opt == null) {
        return null;
    }
    switch (local_opt.?.dead_zone) {
        .Never, .Initialized => return symbol,
        .Uninitialized, .DecidedAtRunTime => return null,
    }
}

fn is_plain_assignment_target(file: auto, symbol: SymbolId, identifier: ExprId): bool {
    const stores = file.bound.stores_to(symbol);
    let lo: usize = 0;
    let hi: usize = stores.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (stores[mid].target < identifier) {
            lo = mid + 1;
        } else if (stores[mid].target > identifier) {
            hi = mid;
        } else {
            return stores[mid].kind == .Assign;
        }
    }
    return false;
}

fn find_locked_global(file: auto, identifier: ExprId): BuiltinId? {
    const resolved_opt = file.builtins.of_expr(identifier);
    if (resolved_opt == null) {
        return null;
    }
    switch (resolved_opt.?) {
        .Builtin path => return path.locked_builtin(),
        else => return null,
    }
}

pub fn find_member_container(file: auto, identifier: ExprId): SymbolId? {
    let symbol: SymbolId = 0;
    switch (file.bound.binding(identifier)) {
        .Symbol s => symbol = s,
        else => return null,
    }
    switch (file.scopes.form(symbol)) {
        .ContainerMember cm => return cm.container,
        else => return null,
    }
}

pub fn identifier_name(file: auto, identifier: ExprId): Atom {
    switch (file.hir.exprAt(identifier).kind) {
        .Ident name => return name,
        else => unreachable,
    }
}

fn pattern_name(file: auto, pattern: PatId): Atom {
    switch (file.hir.patAt(pattern).kind) {
        .Ident name => return name,
        else => unreachable,
    }
}
