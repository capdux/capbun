// Source: bun-v1.5.0 src/aot/lower/function/closures.rs | Eco: decouple

pub const FnId = u32;
pub const FunctionId = u32;
pub const PropertyKeyId = u32;
pub const ValueId = u32;
pub const StringId = u32;

pub union(enum) PropertyName { Constant: PropertyKeyId, Computed: ValueId }
pub struct GivenName { name: PropertyName, is_under_computed_key: bool, name_that_key_spells: StringId? }
pub struct EntryArguments { this_val: ValueId?, new_target: ValueId?, parameters: []const ValueId }

pub fn lower_function_expression(lowering: auto, func_id: FnId, name: GivenName?, fn_mod: auto, member_mod: auto): ValueId {
    const hir = lowering.file.hir;
    if (!hir.is_evaluated_function(func_id)) {
        return create_named_closure(lowering, func_id, name, null, fn_mod, member_mod);
    }
    if (lowering.file.inputs.may_replace_evaluators) {
        if (replaced := hir.replaced_evaluation_of(func_id)) {
            return lowering.lower_evaluated_function_in_place(replaced, func_id, name);
        }
    }
    lowering.set_position(hir.replaced_callee_position(hir.fnAt(func_id).start));
    lowering.emit_test_of_replaced_function_callee();
    lowering.builder.check_evaluation(true);
    return create_named_closure(lowering, func_id, name, null, fn_mod, member_mod);
}

pub fn lower_method(lowering: auto, func_id: FnId, name: GivenName, home: ValueId, fn_mod: auto, member_mod: auto): ValueId {
    return create_named_closure(lowering, func_id, name, home, fn_mod, member_mod);
}

pub fn emit_closure(allocator: std.mem.Allocator, lowering: auto, func_id: FunctionId, home: ValueId?): ValueId! {
    const key = lowering.file.function_key(func_id);
    let values = lowering.collect_capture_values(allocator, key, home)?;
    defer values.deinit();
    return lowering.builder.new_closure(func_id, values.items);
}

pub fn emit_direct_call(
    allocator: std.mem.Allocator,
    lowering: auto,
    func_id: FunctionId,
    arguments: EntryArguments,
    header_mod: auto,
    convert_mod: auto,
): ValueId! {
    const key = lowering.file.function_key(func_id);
    header_mod.complete_header(lowering.file, func_id);
    const header = lowering.file.function_header(func_id);
    const flags = header.flags;
    const this_type = header.this_type;
    const parameters = header.parameters;
    const values = arguments.parameters;

    const has_rest_parameter = flags.has_rest_parameter();
    let operands = std.array_list.Managed(ValueId).init(allocator);
    defer operands.deinit();

    if (flags.has_capture_entry()) {
        let captures = lowering.collect_capture_values(allocator, key, null)?;
        defer captures.deinit();
        for (cap of captures.items) operands.append(cap)?;
    }
    if (flags.has_this_entry()) {
        const this_arg = arguments.this_val ?? lowering.builder.undefined_val();
        operands.append(convert_mod.convert(lowering, this_arg, this_type, null))?;
    }
    if (flags.has_callee_entry()) {
        operands.append(emit_closure(allocator, lowering, func_id, null)?)?;
    }
    if (flags.has_new_target_entry()) {
        operands.append(arguments.new_target ?? lowering.builder.undefined_val())?;
    }
    if (flags.has_argument_count_entry()) {
        operands.append(lowering.builder.integer(@intCast(values.len)))?;
    }
    if (flags.has_parameter_entry()) {
        std.debug.assert(!has_rest_parameter || parameters.len > 0);
        const rest_sub: usize = if (has_rest_parameter) 1 else 0;
        const positional = if (parameters.len >= rest_sub) parameters.len - rest_sub else 0;
        let idx: usize = 0;
        while (idx < positional) : (idx += 1) {
            const val = if (idx < values.len) values[idx] else lowering.builder.undefined_val();
            operands.append(convert_mod.convert(lowering, val, parameters[idx], null))?;
        }
        if (positional < parameters.len) {
            const rest_slice = if (positional < values.len) values[positional..] else values[values.len..];
            operands.append(convert_mod.convert(lowering, emit_argument_list(lowering, rest_slice), parameters[positional], null))?;
        }
    }
    if (flags.has_hidden_rest_entry()) {
        const rest_slice = if (parameters.len < values.len) values[parameters.len..] else values[values.len..];
        operands.append(emit_argument_list(lowering, rest_slice))?;
    }
    return lowering.builder.call_direct(func_id, operands.items);
}

pub fn create_named_closure(
    lowering: auto,
    func_id: FnId,
    name: GivenName?,
    home: ValueId?,
    fn_mod: auto,
    member_mod: auto,
): ValueId {
    const func = lowering.file.hir.fnAt(func_id);
    const has_own_name = switch (func.kind) {
        .Decl, .Expr => lowering.file.shows_own_name(func_id),
        else => false,
    };
    const inferred_name: GivenName? = if (!has_own_name) name else null;
    let constant_key: PropertyKeyId? = null;
    if (given := inferred_name) {
        switch (given.name) {
            .Constant key => constant_key = key,
            .Computed => {}
        }
    }
    let text_name: StringId? = null;
    if (key := constant_key) text_name = member_mod.find_function_name(lowering.file, key);
    let name_under_computed_key: StringId? = null;
    if (tname := text_name) {
        if (given := inferred_name) {
            if (given.is_under_computed_key) name_under_computed_key = tname;
        }
    } else if (key := constant_key) {
        name_under_computed_key = lowering.file.find_name_under_symbol(key);
    }

    if (computed_name := name_under_computed_key) {
        const id = fn_mod.declare_source_function_named_by_computed_key(lowering.file, func_id, computed_name);
        return lowering.emit_closure_sync(id, home);
    }

    let spelled_name: StringId? = null;
    if (given := inferred_name) spelled_name = given.name_that_key_spells;
    const id = if (sname := spelled_name)
        fn_mod.declare_source_function_named_by_computed_key(lowering.file, func_id, sname)
    else
        fn_mod.declare_source_function(lowering.file, func_id, text_name);

    const closure = lowering.emit_closure_sync(id, home);
    if (given := inferred_name) {
        if (text_name == null && lowering.file.names_functions_by_keys()) {
            const key_val = lowering.emit_name_value(given.name);
            const method_kind = switch (func.kind) {
                .Getter => .Getter,
                .Setter => .Setter,
                else => .Method,
            };
            lowering.builder.set_function_name(closure, key_val, method_kind);
        }
    }
    return closure;
}

pub fn declare_function_named_by(lowering: auto, func_id: FnId, given: GivenName, fn_mod: auto, member_mod: auto) {
    let text_name: StringId? = null;
    switch (given.name) {
        .Constant key => text_name = member_mod.find_function_name(lowering.file, key),
        .Computed => {}
    }
    * = fn_mod.declare_source_function(lowering.file, func_id, text_name);
}

fn emit_argument_list(lowering: auto, values: []const ValueId): ValueId {
    return lowering.builder.new_array_anything(values);
}
