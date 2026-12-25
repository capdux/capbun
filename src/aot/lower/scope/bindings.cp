// Source: bun-v1.5.0 src/aot/lower/scope/bindings.rs | Eco: decouple

import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";

pub const ECMAMode = ir_generated.ECMAMode;
pub const RuntimeErrorKind = ir_generated.RuntimeErrorKind;
pub const LocalVariable = ir_ids.LocalVariable;
pub const ValueId = ir_ids.ValueId;
pub const FunctionKey = ir_keys.FunctionKey;

pub const Atom = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const ScopeId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;

pub enum BindingStore: u8 {
    Initialize,
    Assign,
}

pub struct RestoredLocal {
    variable: LocalVariable,
    value: ValueId,
}

pub fn code_unit_slot(comptime BindingRefT: type, file: auto, unit: auto, slot: auto): BindingRefT {
    return file.make_slot_binding_ref(file.bound.top_scope(file.hir, unit), slot);
}

pub fn instance_slot(comptime BindingRefT: type, file: auto): BindingRefT {
    return code_unit_slot(BindingRefT, file, file.bound.make_file_code_unit(), .ModuleInstance);
}

pub fn normalize_binding(file: auto, binding: auto): @TypeOf(binding) {
    return switch (binding) {
        .Arguments unit => if (unit.isFile() && !file.scopes.has_wrapper_parameters())
            file.make_free_binding()
        else
            binding,
        .Symbol, .CommonJs, .Free => binding,
    };
}

pub fn get_environment(lowering: auto, scope: ScopeId): ValueId {
    lowering.make_environment_put_off(scope);
    if (variable := lowering.scopes.find_environment(scope)) {
        return lowering.builder.read_variable(variable);
    }
    return lowering.find_captured_environment(scope).?;
}

pub fn reaches_stored(lowering: auto, binding: auto): bool {
    if (lowering.scopes.find_local(binding) != null || lowering.find_captured_value_binding(binding) != null) {
        return true;
    }
    const placement = lowering.file.scopes.placement(binding) ?? return false;
    return switch (placement.storage) {
        .Field field => lowering.scopes.find_environment(field.scope) != null ||
            lowering.find_captured_environment(field.scope) != null,
        .Variable => true,
        .Instance => reaches_stored(lowering, instance_slot(@TypeOf(binding), lowering.file)),
        .Local => false,
    };
}

pub fn get_module_instance(lowering: auto, env_mod: auto): ValueId {
    if (instance := lowering.scopes.allocated_instance) {
        return instance;
    }
    const slot = lowering.file.make_slot_binding_ref(
        lowering.file.bound.top_scope(lowering.file.hir, lowering.file.bound.make_file_code_unit()),
        .ModuleInstance,
    );
    if (reaches_stored(lowering, slot)) {
        return get_stored(lowering, slot, env_mod);
    }
    return lowering.emit_current_instance(lowering.file.file);
}

pub fn get_stored(lowering: auto, binding: auto, env_mod: auto): ValueId {
    if (local := lowering.scopes.find_local(binding)) {
        return lowering.builder.read_variable(local.variable);
    }
    if (value := lowering.find_captured_value_binding(binding)) {
        return value;
    }
    const placement = lowering.file.scopes.placement(binding).?;
    return switch (placement.storage) {
        .Field f => blk: {
            const environment = get_environment(lowering, f.scope);
            const layout = env_mod.environment_layout(lowering.file, f.scope);
            break :blk lowering.builder.get_environment_field(environment, layout, f.field);
        },
        .Variable key => blk: {
            const variable = lowering.file.ensure_variable(key);
            break :blk lowering.builder.get_module_variable(variable);
        },
        .Instance inst => blk: {
            const instance = get_module_instance(lowering, env_mod);
            const layout = env_mod.instance_layout(lowering.file);
            break :blk lowering.builder.get_environment_field(instance, layout, inst.field);
        },
        .Local => unreachable,
    };
}

pub fn read_what_was_stored_under_handlers(
    allocator: std.mem.Allocator,
    lowering: auto,
    statement: StmtId,
    env_mod: auto,
)! {
    const bindings = lowering.file.scopes.stored_under_handlers(statement);
    let copied = std.array_list.Managed(@TypeOf(bindings[0])).init(allocator);
    defer copied.deinit();
    for (b of bindings) {
        copied.append(b)?;
    }

    let read = std.array_list.Managed(RestoredLocal).init(allocator);
    defer read.deinit();

    for (binding of copied.items) {
        const local = lowering.scopes.find_local(binding) ?? continue;
        const placement = lowering.file.scopes.placement(binding) ?? continue;
        const field_info = switch (placement.storage) {
            .Field f => f,
            else => continue,
        };
        const symbol = switch (binding) {
            .Symbol s => s,
            else => continue,
        };
        if (local.dead_zone == .Uninitialized) {
            continue;
        }
        const environment = get_environment(lowering, field_info.scope);
        const layout = env_mod.environment_layout(lowering.file, field_info.scope);
        let value = lowering.builder.get_environment_field(environment, layout, field_info.field);
        if (local.dead_zone == .Initialized) {
            const name = lowering.file.bound.symbol(symbol).name;
            value = lowering.emit_initialization_check(value, symbol, name);
        }
        read.append(RestoredLocal{
            variable: local.variable,
            value: value,
        })?;
    }

    for (entry of read.items) {
        lowering.builder.write_variable(entry.variable, entry.value);
    }
}

pub fn set_stored(lowering: auto, binding: auto, value: ValueId, env_mod: auto) {
    const placement = lowering.file.scopes.placement(binding) ?? return;
    if (local := lowering.scopes.find_local(binding)) {
        const keep_in_field = switch (placement.storage) {
            .Field => !lowering.coroutine.held.contains(binding),
            else => false,
        };
        if (keep_in_field) {
            lowering.builder.write_variable_kept_in_field(local.variable, value);
        } else {
            lowering.builder.write_variable(local.variable, value);
        }
    }
    switch (placement.storage) {
        .Field f => {
            const environment = get_environment(lowering, f.scope);
            const layout = env_mod.environment_layout(lowering.file, f.scope);
            lowering.builder.put_environment_field(environment, layout, f.field, value);
        }
        .Variable key => {
            const variable = lowering.file.ensure_variable(key);
            lowering.builder.put_module_variable(variable, value);
        }
        .Instance inst => {
            const instance = get_module_instance(lowering, env_mod);
            const layout = env_mod.instance_layout(lowering.file);
            lowering.builder.put_environment_field(instance, layout, inst.field, value);
        }
        .Local => {},
    }
}

pub fn get_binding(
    lowering: auto,
    binding: auto,
    name: Atom,
    env_mod: auto,
    owners_mod: auto,
    fn_mod: auto,
): ValueId {
    return switch (normalize_binding(lowering.file, binding)) {
        .Symbol symbol => get_symbol(lowering, symbol, name, env_mod, owners_mod, fn_mod),
        .Arguments unit => get_stored(
            lowering,
            lowering.file.make_slot_binding_ref(lowering.file.bound.top_scope(lowering.file.hir, unit), .ArgumentsBinding),
            env_mod,
        ),
        .CommonJs variable => lowering.get_commonjs_variable(variable),
        .Free => lowering.emit_free_name_get(name, false),
    };
}

pub fn get_binding_without_expression(
    lowering: auto,
    binding: auto,
    name: Atom,
    env_mod: auto,
    owners_mod: auto,
    fn_mod: auto,
): ValueId {
    return get_binding(lowering, binding, name, env_mod, owners_mod, fn_mod);
}

pub fn initialize_converted_symbol(
    lowering: auto,
    symbol: SymbolId,
    name: Atom,
    value: ValueId,
    env_mod: auto,
    owners_mod: auto,
    fn_mod: auto,
) {
    write_symbol(lowering, symbol, name, value, BindingStore.Initialize, null, env_mod, owners_mod, fn_mod);
}

pub fn get_arguments_object(lowering: auto, unit: auto, env_mod: auto): ValueId {
    const slot = lowering.file.make_slot_binding_ref(lowering.file.bound.top_scope(lowering.file.hir, unit), .Arguments);
    return get_stored(lowering, slot, env_mod);
}

pub fn get_mapped_argument(lowering: auto, unit: auto, index: u32, env_mod: auto): ValueId {
    const arguments = get_arguments_object(lowering, unit, env_mod);
    return lowering.builder.get_mapped_argument(arguments, index);
}

pub fn set_mapped_argument(
    lowering: auto,
    unit: auto,
    index: u32,
    value: ValueId,
    env_mod: auto,
) {
    const arguments = get_arguments_object(lowering, unit, env_mod);
    lowering.builder.set_mapped_argument(arguments, index, value);
}

pub fn get_container_object(
    lowering: auto,
    container: SymbolId,
    env_mod: auto,
    owners_mod: auto,
    fn_mod: auto,
): ValueId {
    const bound = lowering.file.bound;
    const binding = owners_mod.find_container_binding(bound, lowering.scopes.innermost_scope(), container);
    return get_symbol(lowering, binding, bound.symbol(binding).name, env_mod, owners_mod, fn_mod);
}

pub fn emit_binding_error(
    lowering: auto,
    error_kind: RuntimeErrorKind,
    binding: auto,
    name: Atom,
) {
    const interned = lowering.file.intern_binding_name(binding, name);
    lowering.emit_throw_runtime_error(error_kind, interned);
}

pub fn store_parameter(
    lowering: auto,
    parameter: SymbolId,
    name: Atom,
    value: ValueId,
    source: ExprId?,
    env_mod: auto,
    owners_mod: auto,
    convert_mod: auto,
    fn_mod: auto,
) {
    store_binding(
        lowering,
        lowering.file.make_symbol_binding(parameter),
        name,
        value,
        source,
        false,
        env_mod,
        owners_mod,
        convert_mod,
        fn_mod,
    );
}

pub fn store_binding(
    lowering: auto,
    binding: auto,
    name: Atom,
    value: ValueId,
    source: ExprId?,
    tests_dead_zone: bool,
    env_mod: auto,
    owners_mod: auto,
    convert_mod: auto,
    fn_mod: auto,
) {
    store_binding_in(
        lowering,
        null,
        binding,
        name,
        value,
        source,
        tests_dead_zone,
        env_mod,
        owners_mod,
        convert_mod,
        fn_mod,
    );
}

pub fn store_member_of(
    lowering: auto,
    container: ValueId,
    binding: auto,
    name: Atom,
    value: ValueId,
    source: ExprId?,
    env_mod: auto,
    owners_mod: auto,
    convert_mod: auto,
    fn_mod: auto,
) {
    store_binding_in(
        lowering,
        container,
        binding,
        name,
        value,
        source,
        false,
        env_mod,
        owners_mod,
        convert_mod,
        fn_mod,
    );
}

fn store_binding_in(
    lowering: auto,
    container: ValueId?,
    binding: auto,
    name: Atom,
    value: ValueId,
    source: ExprId?,
    tests_dead_zone: bool,
    env_mod: auto,
    owners_mod: auto,
    convert_mod: auto,
    fn_mod: auto,
) {
    let symbol: SymbolId = 0;
    switch (normalize_binding(lowering.file, binding)) {
        .Symbol s => symbol = s,
        .Arguments unit => {
            const slot = lowering.file.make_slot_binding_ref(lowering.file.bound.top_scope(lowering.file.hir, unit), .ArgumentsBinding);
            set_stored(lowering, slot, value, env_mod);
            return;
        }
        .CommonJs variable => {
            lowering.set_commonjs_variable(variable, value);
            return;
        }
        .Free => {
            lowering.emit_free_name_set(name, value);
            return;
        }
    }

    let err_kind: RuntimeErrorKind? = null;
    switch (lowering.file.bound.binding_kind(symbol)) {
        .Const, .ClassInnerName => {
            if (tests_dead_zone) {
                * = get_symbol(lowering, symbol, name, env_mod, owners_mod, fn_mod);
            }
            err_kind = RuntimeErrorKind.ConstantAssignment;
        }
        .FunctionName => {
            if (lowering.mode() == ECMAMode.Strict) {
                err_kind = RuntimeErrorKind.ConstantAssignment;
            } else {
                return;
            }
        }
        .Import => {
            err_kind = RuntimeErrorKind.ImportAssignment;
        }
        .NoBinding,
        .TypeScriptContainer,
        .Var,
        .Let,
        .SimpleCatchParameter,
        .Class,
        .Function,
        .Parameter,
        => {},
    }

    if (kind := err_kind) {
        emit_binding_error(lowering, kind, lowering.file.make_symbol_binding(symbol), name);
        return;
    }

    const position = lowering.file.binding_position(symbol);
    lowering.describe_int32_flow_into_binding(position, symbol, source);
    const converted = convert_mod.convert(lowering, value, position, source);
    if (tests_dead_zone && lowering.file.scopes.form(symbol) == .Stored) {
        lowering.check_before_store(symbol, name);
    }
    write_symbol(lowering, symbol, name, converted, BindingStore.Assign, container, env_mod, owners_mod, fn_mod);
}

fn get_symbol(
    lowering: auto,
    symbol: SymbolId,
    name: Atom,
    env_mod: auto,
    owners_mod: auto,
    fn_mod: auto,
): ValueId {
    return switch (lowering.file.scopes.form(symbol)) {
        .NotAValue => blk: {
            emit_binding_error(lowering, RuntimeErrorKind.UnresolvableReference, lowering.file.make_free_binding(), name);
            break :blk lowering.builder.@"undefined"();
        },
        .Import => lowering.get_import(symbol),
        .Callee c => get_callee_binding(lowering, c.function, env_mod, fn_mod),
        .MappedArgument m => get_mapped_argument(lowering, m.unit, m.index, env_mod),
        .ContainerMember cm => blk: {
            const object = get_container_object(lowering, cm.container, env_mod, owners_mod, fn_mod);
            const key = lowering.file.name_key(name);
            break :blk lowering.emit_get(object, lowering.make_constant_property_name(key));
        },
        .Stored => if (function := lowering.file.scopes.function_made_at_first_read(symbol))
            get_function_made_at_first_read(lowering, symbol, name, function, env_mod, owners_mod, fn_mod)
        else
            lowering.get_checked(symbol, name),
    };
}

fn get_function_made_at_first_read(
    lowering: auto,
    symbol: SymbolId,
    name: Atom,
    function: FnId,
    env_mod: auto,
    owners_mod: auto,
    fn_mod: auto,
): ValueId {
    if (lowering.file.scopes.is_created_at_each_read(symbol)) {
        const id = fn_mod.declare_source_function(lowering.file, function, null);
        return lowering.emit_closure(id, null);
    }
    const held = lowering.get_checked(symbol, name);
    if (lowering.builder.is_new_closure(held)) {
        return held;
    }
    if (cached := lowering.scopes.get_created_function(symbol)) {
        if (cached == held) {
            return held;
        }
    }
    if (lowering.builder.is_undefined_or_null(held)) {
        const id = fn_mod.declare_source_function(lowering.file, function, null);
        const closure = lowering.emit_closure(id, null);
        write_symbol(lowering, symbol, name, closure, BindingStore.Assign, null, env_mod, owners_mod, fn_mod);
        return closure;
    }

    const closure = lowering.lower_function_made_at_first_read_branch(held, symbol, name, function);
    if (local := lowering.scopes.find_local(lowering.file.make_symbol_binding_ref(symbol))) {
        lowering.builder.write_variable(local.variable, closure);
        lowering.scopes.set_created_function(symbol, closure);
    }
    return closure;
}

fn write_symbol(
    lowering: auto,
    symbol: SymbolId,
    name: Atom,
    value: ValueId,
    store: BindingStore,
    container_in_hand: ValueId?,
    env_mod: auto,
    owners_mod: auto,
    fn_mod: auto,
) {
    switch (lowering.file.scopes.form(symbol)) {
        .Stored => {
            const binding = lowering.file.make_symbol_binding_ref(symbol);
            set_stored(lowering, binding, value, env_mod);
            if (store == BindingStore.Initialize) {
                lowering.scopes.end_dead_zone(binding);
            }
        }
        .MappedArgument m => {
            set_mapped_argument(lowering, m.unit, m.index, value, env_mod);
        }
        .ContainerMember cm => {
            const object = container_in_hand ?? get_container_object(lowering, cm.container, env_mod, owners_mod, fn_mod);
            const key = lowering.file.name_key(name);
            lowering.emit_set(object, lowering.make_constant_property_name(key), value);
        }
        .NotAValue => {
            if (store == BindingStore.Assign) {
                emit_binding_error(lowering, RuntimeErrorKind.UnresolvableReference, lowering.file.make_free_binding(), name);
            }
        }
        .Callee, .Import => {},
    }
}

fn get_callee_binding(
    lowering: auto,
    function: FnId,
    env_mod: auto,
    fn_mod: auto,
): ValueId {
    const bound = lowering.file.bound;
    const top = bound.fn_scope(function);
    let scope_opt: ScopeId? = lowering.scopes.innermost_scope();
    while (scope := scope_opt) {
        if (scope == top) {
            return get_stored(lowering, lowering.file.make_slot_binding_ref(top, .Callee), env_mod);
        }
        scope_opt = bound.scope_parent(scope);
    }
    const declared = fn_mod.declare_source_function(lowering.file, function, null);
    return lowering.emit_closure(declared, null);
}

pub fn initialize_binding(
    lowering: auto,
    binding: auto,
    name: Atom,
    value: ValueId,
    source: ExprId?,
    env_mod: auto,
    owners_mod: auto,
    convert_mod: auto,
    fn_mod: auto,
) {
    switch (binding) {
        .Symbol symbol => {
            const position = lowering.file.binding_position(symbol);
            if (source == null) {
                lowering.describe_int32_flow_into_binding(position, symbol, null);
            }
            const converted = lowering.convert_initializer(value, position, source);
            write_symbol(lowering, symbol, name, converted, BindingStore.Initialize, null, env_mod, owners_mod, fn_mod);
        }
        .Arguments, .CommonJs, .Free => {
            store_binding(lowering, binding, name, value, source, true, env_mod, owners_mod, convert_mod, fn_mod);
        }
    }
}
