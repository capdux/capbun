// Source: bun-v1.5.0 src/aot/lower/parameters/binding.rs | Eco: decouple

pub const FnId = u32;
pub const ParamId = u32;
pub const PatId = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const ValueId = u32;

pub struct InitialBindingEntry { binding_key: u64, binding_ref: u64, value: ValueId }

fn contains_value(list: []const ValueId, needle: ValueId): bool {
    for (item of list) { if (item == needle) return true; }
    return false;
}

fn sort_symbols(symbols: []SymbolId) {
    let i: usize = 1;
    while (i < symbols.len) : (i += 1) {
        const cur = symbols[i];
        let j: usize = i;
        while (j > 0) {
            if (symbols[j - 1] <= cur) break;
            symbols[j] = symbols[j - 1];
            j -= 1;
        }
        symbols[j] = cur;
    }
}

fn sort_and_dedup_initial(entries: auto) {
    let left: usize = 0;
    let right: usize = entries.items.len;
    while (left + 1 < right) {
        const tmp = entries.items[left];
        entries.items[left] = entries.items[right - 1];
        entries.items[right - 1] = tmp;
        left += 1;
        right -= 1;
    }
    let i: usize = 1;
    while (i < entries.items.len) : (i += 1) {
        const cur = entries.items[i];
        let j: usize = i;
        while (j > 0) {
            if (entries.items[j - 1].binding_key <= cur.binding_key) break;
            entries.items[j] = entries.items[j - 1];
            j -= 1;
        }
        entries.items[j] = cur;
    }
    if (entries.items.len <= 1) return;
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < entries.items.len) : (read_idx += 1) {
        if (entries.items[read_idx].binding_key != entries.items[write_idx - 1].binding_key) {
            entries.items[write_idx] = entries.items[read_idx];
            write_idx += 1;
        }
    }
    entries.shrinkRetainingCapacity(write_idx);
}

pub fn lower_parameters(
    allocator: std.mem.Allocator,
    lowering: auto,
    source: FnId,
    bind_mod: auto,
    scope_mod: auto,
    pattern_mod: auto,
)! {
    const hir = lowering.file.hir;
    const top = lowering.file.bound.fns[source.idx()].scope;
    const positions = lowering.file.function_positions(source);
    const parameters = hir.fnAt(source).params;
    const count: u32 = @intCast(lowering.builder.function().parameters.len);

    let values = std.array_list.Managed(ValueId).init(allocator);
    defer values.deinit();
    let idx: u32 = 0;
    while (idx < count) : (idx += 1) values.append(lowering.builder.parameter(idx))?;

    let initial = std.array_list.Managed(InitialBindingEntry).init(allocator);
    defer initial.deinit();
    if (obj := lowering.create_arguments_object_for_fn(source, values.items)) {
        const arg_ref = scope_mod.slot_binding_ref(top, .Arguments);
        initial.append(InitialBindingEntry{ binding_key: arg_ref.sort_key(), binding_ref: arg_ref.raw(), value: obj })?;
    }

    if (bind_mod.has_simple_parameter_list(hir, source)) {
        let p_idx: usize = 0;
        for (parameter of parameters.iter()) {
            const node = hir.paramAt(parameter);
            lowering.set_position(node.pos);
            const sym = lowering.file.bound.declared_param_symbol(node.pat);
            switch (lowering.file.scopes.form(sym)) {
                .Stored => {
                    const sym_ref = scope_mod.symbol_binding_ref(sym);
                    initial.append(InitialBindingEntry{ binding_key: sym_ref.sort_key(), binding_ref: sym_ref.raw(), value: values.items[p_idx] })?;
                }
                .NotAValue, .Import, .Callee, .MappedArgument, .ContainerMember => {}
            }
            p_idx += 1;
        }
        sort_and_dedup_initial(&initial);
        lowering.allocate_scope_of_function(top, initial.items);
    } else {
        lowering.allocate_scope_of_function(top, initial.items);
        let p_idx: usize = 0;
        for (parameter of parameters.iter()) {
            const node = hir.paramAt(parameter);
            lowering.set_position(node.pos);
            const val = apply_default(lowering, parameter, values.items[p_idx], positions.parameters[p_idx], pattern_mod);
            switch (hir.patAt(node.pat).kind) {
                .Ident name => lowering.initialize_converted_symbol(lowering.file.bound.declared_param_symbol(node.pat), name, val),
                .Object, .Array => lowering.bind_parameter_pattern(node.pat, val),
                .Missing => {}
            }
            p_idx += 1;
        }
        lowering.destructured_position = null;
    }

    const bound = lowering.file.bound;
    for (copy of bound.runtime.parameter_var_copies()) {
        if (copy.function != source) continue;
        const name = bound.symbol(copy.variable).name;
        const val = if (param_sym := copy.parameter.some())
            lowering.get_symbol_binding(param_sym, name)
        else
            lowering.get_arguments_binding(source, name);
        scope_mod.initialize_symbol_binding(lowering, copy.variable, name, val);
    }
    lowering.instantiate_functions(top);
    list_held_bindings(allocator, lowering, source, scope_mod)?;
}

fn list_held_bindings(allocator: std.mem.Allocator, lowering: auto, source: FnId, scope_mod: auto)! {
    if (!lowering.builder.function().flags.is_async_or_generator()) return;
    const top = lowering.file.bound.fns[source.idx()].scope;
    let symbols = parameter_symbols(allocator, lowering.file.hir, lowering.file.bound, source)?;
    defer symbols.deinit();

    lowering.coroutine.held.clearRetainingCapacity();
    for (sym of symbols.items) lowering.coroutine.held.append(scope_mod.symbol_binding_ref(sym))?;
    lowering.coroutine.held.append(scope_mod.slot_binding_ref(top, .This))?;
    lowering.coroutine.held.append(scope_mod.slot_binding_ref(top, .Arguments))?;
}

pub fn get_held_values(allocator: std.mem.Allocator, lowering: auto): std.array_list.Managed(ValueId)! {
    let values = std.array_list.Managed(ValueId).init(allocator);
    errdefer values.deinit();

    let idx: usize = 0;
    while (idx < lowering.coroutine.held.items.len) : (idx += 1) {
        const binding = lowering.coroutine.held.items[idx];
        let val_opt: ValueId? = null;
        if (local := lowering.scopes.find_local(binding)) {
            val_opt = lowering.builder.read_variable(local.variable);
        } else if (placement := lowering.file.scopes.placement(binding)) {
            switch (placement.storage) {
                .Field f => val_opt = lowering.get_environment(f.scope),
                .Local, .Variable, .Instance => {}
            }
        }
        if (val := val_opt) {
            if (!contains_value(values.items, val)) values.append(val)?;
        }
    }

    const registries = lowering.file.scopes.list_registries();
    let r_idx: usize = 0;
    while (r_idx < registries.len) : (r_idx += 1) {
        const reg = registries[r_idx];
        if (val := find_holder_of_registry(lowering, reg.scope, reg.binding)) {
            if (!contains_value(values.items, val)) values.append(val)?;
        }
    }
    return values;
}

fn find_holder_of_registry(lowering: auto, scope_id: ScopeId, binding: auto): ValueId? {
    if (copy := lowering.find_captured_binding_value(binding)) return copy;
    const placement = lowering.file.scopes.placement(binding) ?? return null;
    switch (placement.storage) {
        .Field f => {
            if (lowering.find_captured_env(f.scope) != null || lowering.scopes.find_environment(f.scope) != null) {
                return lowering.get_environment(f.scope);
            }
            return null;
        }
        .Local => {
            if (!lowering.scopes.is_entered(scope_id)) return null;
            const local = lowering.scopes.find_local(binding) ?? return null;
            if (local.dead_zone != .Uninitialized) return lowering.builder.read_variable(local.variable);
            return null;
        }
        .Variable, .Instance => return null,
    }
}

pub fn parameter_symbols(allocator: std.mem.Allocator, hir: auto, bound: auto, func_id: FnId): std.array_list.Managed(SymbolId)! {
    let symbols = std.array_list.Managed(SymbolId).init(allocator);
    errdefer symbols.deinit();
    let pending = std.array_list.Managed(PatId).init(allocator);
    defer pending.deinit();

    for (parameter of hir.fnAt(func_id).params.iter()) pending.append(hir.paramAt(parameter).pat)?;
    while (pending.items.len > 0) {
        const pattern = pending.pop().?;
        if (pattern.is_none()) continue;
        switch (hir.patAt(pattern).kind) {
            .Ident => {
                switch (bound.initialized_binding(pattern)) {
                    .Symbol sym => symbols.append(sym)?,
                    .Arguments, .CommonJs, .Free => {}
                }
            }
            .Missing => {}
            .Object properties => {
                for (prop of properties.iter()) pending.append(hir.propPatAt(prop).value)?;
            }
            .Array elements => {
                for (elem of elements.iter()) pending.append(hir.arrayPatElemAt(elem).pat)?;
            }
        }
    }
    sort_symbols(symbols.items);
    return symbols;
}

fn apply_default(lowering: auto, parameter: ParamId, value: ValueId, position: auto, pattern_mod: auto): ValueId {
    const node = lowering.file.hir.paramAt(parameter);
    return pattern_mod.apply_parameter_default(lowering, value, node.pat, node.default, position);
}

pub fn parameters_position(file: auto, func_id: FnId): u32 {
    const node = file.hir.fnAt(func_id);
    return if (node.kind == .Arrow) node.text_start else node.anchor;
}
