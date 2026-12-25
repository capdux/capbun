// Source: bun-v1.5.0 src/aot/lower/scope/enter.rs | Eco: decouple

import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";
import state_mod from "./state.cp";
import dead_zone from "./dead_zone.cp";

pub const GlobalDeclarationStep = ir_gen.GlobalDeclarationStep;
pub const BlockId = ir_ids.BlockId;
pub const ValueId = ir_ids.ValueId;
pub const ClassSlot = ir_keys.ClassSlot;
pub const VariableKey = ir_keys.VariableKey;
pub const TypeTable = ir_types.TypeTable;
pub const EnteredScope = state_mod.EnteredScope;
pub const EnvironmentPutOff = state_mod.EnvironmentPutOff;

pub const Atom = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const StmtId = u32;
pub const LocalVariable = u32;

pub struct InitialBindingValue {
    binding: u64,
    value: ValueId,
}

pub struct EntryBindingValue {
    binding: u64,
    value: ValueId?,
}

pub struct GlobalScriptEntry {
    name: Atom,
    is_function: bool,
}

struct ScopeEntry {
    scope: ScopeId,
    initial_in_order: []const InitialBindingValue,
    initial_unsorted: []const InitialBindingValue,
    undefined_val: ValueId?,
    absent_val: ValueId?,

    static fn init(scope: ScopeId, initial_values: []const InitialBindingValue): ScopeEntry {
        let sorted = true;
        let idx: usize = 1;
        while (idx < initial_values.len) : (idx += 1) {
            if (initial_values[idx - 1].binding >= initial_values[idx].binding) {
                sorted = false;
                break;
            }
        }
        return ScopeEntry{
            scope: scope,
            initial_in_order: if (sorted) initial_values else initial_values[0..0],
            initial_unsorted: if (sorted) initial_values[0..0] else initial_values,
            undefined_val: null,
            absent_val: null,
        };
    }

    fn find_initial(binding: u64): ValueId? {
        if (_.initial_in_order.len > 0) {
            let lo: usize = 0;
            let hi: usize = _.initial_in_order.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const cur = _.initial_in_order[mid].binding;
                if (cur == binding) return _.initial_in_order[mid].value;
                if (cur < binding) { lo = mid + 1; } else { hi = mid; }
            }
            return null;
        }
        for (entry of _.initial_unsorted) {
            if (entry.binding == binding) return entry.value;
        }
        return null;
    }
}

fn is_born_undefined(file: auto, binding: u64): bool {
    return file.is_private_method_or_decorator_state_slot(binding);
}

pub enum MakerOfScope {
    HereWhenAskedFor,
    Here,
    Instantiation,
    AheadOfBody,
}

pub fn enter_scope(allocator: std.mem.Allocator, func: auto, scope: ScopeId)! {
    const empty: [0]InitialBindingValue = undefined;
    allocate_scope(allocator, func, scope, empty[0..0])?;
    instantiate_functions(func, scope);
}

pub fn leave_scope(func: auto, scope: ScopeId) {
    const left = func.scopes.entered.pop();
    const depth = func.scopes.entered.items.len;
    if (func.scopes.environments_put_off.items.len > 0) {
        let w: usize = 0;
        let r: usize = 0;
        while (r < func.scopes.environments_put_off.items.len) : (r += 1) {
            if (func.scopes.environments_put_off.items[r].depth < depth) {
                if (w != r) {
                    func.scopes.environments_put_off.items[w] = func.scopes.environments_put_off.items[r];
                }
                w += 1;
            } else {
                func.scopes.environments_put_off.items[r].~init();
            }
        }
        func.scopes.environments_put_off.items.len = w;
    }
    * = left;
    * = scope;
}

pub fn enter_container_scope(allocator: std.mem.Allocator, func: auto, scope: ScopeId, object_in: ValueId)! {
    const parameter = func.file.bound.container_parameter(scope);
    const position = func.file.binding_position(parameter);
    const object = func.convert_initializer(object_in, position, null);
    const init_pair: [1]InitialBindingValue = [
        InitialBindingValue{ binding: func.file.encode_symbol_binding(parameter), value: object },
    ];
    allocate_scope(allocator, func, scope, &init_pair)?;
    instantiate_functions(func, scope);
}

pub fn enter_with_scope(allocator: std.mem.Allocator, func: auto, scope: ScopeId, object: ValueId)! {
    const binding = func.file.encode_with_object_slot(scope);
    const init_pair: [1]InitialBindingValue = [
        InitialBindingValue{ binding: binding, value: object },
    ];
    allocate_scope(allocator, func, scope, &init_pair)?;
}

pub fn allocate_scope(
    allocator: std.mem.Allocator,
    func: auto,
    scope: ScopeId,
    initial: []const InitialBindingValue,
)! {
    allocate_scope_made_by(allocator, func, scope, initial, .Here)?;
}

pub fn allocate_scope_of_function(
    allocator: std.mem.Allocator,
    func: auto,
    scope: ScopeId,
    initial: []const InitialBindingValue,
)! {
    allocate_scope_made_by(allocator, func, scope, initial, .HereWhenAskedFor)?;
}

pub fn enter_scope_made_by(allocator: std.mem.Allocator, func: auto, scope: ScopeId, maker: MakerOfScope)! {
    const empty: [0]InitialBindingValue = undefined;
    allocate_scope_made_by(allocator, func, scope, empty[0..0], maker)?;
    instantiate_functions_made_by(func, scope, maker);
}

fn allocate_scope_made_by(
    allocator: std.mem.Allocator,
    func: auto,
    scope: ScopeId,
    initial: []const InitialBindingValue,
    maker: MakerOfScope,
)! {
    if (func.scopes.innermost_scope() == null) {
        func.bind_captures();
    }
    let entry = ScopeEntry.init(scope, initial);
    let values = std.array_list.Managed(EntryBindingValue).init(allocator);
    defer values.deinit();
    const binding_count = func.file.scopes.bindings(scope).len;
    values.ensureTotalCapacity(binding_count)?;
    let idx: usize = 0;
    while (idx < binding_count) : (idx += 1) {
        const binding = func.file.scopes.bindings(scope)[idx];
        const value = emit_entry_value(func, *entry, binding);
        values.append(EntryBindingValue{ binding: binding, value: value })?;
    }
    let environment: LocalVariable? = null;
    switch (maker) {
        .HereWhenAskedFor => environment = put_off_environment(allocator, func, entry, values.items)?,
        .Here => environment = allocate_environment(allocator, func, entry, values.items)?,
        .Instantiation => environment = allocate_environment(allocator, func, entry, values.items)?,
        .AheadOfBody => environment = take_environment_made_ahead(func, scope),
    }
    func.scopes.entered.append(EnteredScope{ scope: scope, environment: environment })?;

    for (ev of values.items) {
        const binding = ev.binding;
        const val_opt = ev.value;
        const placement_opt = func.file.scopes.placement_encoded(binding);
        if (placement_opt == null) continue;
        const placement = placement_opt.?;
        if (placement.has_local) {
            create_local(func, *entry, binding, val_opt)?;
        }
        switch (placement.storage) {
            .Variable key => {
                const variable = func.file.ensure_variable(key);
                const may_be_reeval = func.file.inputs.modules.may_be_reevaluated(func.file.file);
                const is_sym = func.file.is_symbol_binding(binding);
                const is_stored_at_entry = if (is_sym)
                    (may_be_reeval || entry.find_initial(binding) != null)
                else
                    true;
                let store_val = val_opt;
                if (store_val == null && is_sym && may_be_reeval && dead_zone.has_dead_zone(func.file, binding)) {
                    store_val = get_entry_absent(func, *entry);
                }
                if (v := store_val) {
                    if (is_stored_at_entry && maker != .AheadOfBody) {
                        func.builder.put_module_variable(variable, v);
                    }
                }
            }
            .Instance inst => {
                if (v := val_opt) {
                    if (maker != .AheadOfBody) {
                        const instance = func.get_module_instance();
                        const layout = func.file.instance_layout();
                        func.builder.put_environment_field(instance, layout, inst.field, v);
                    }
                }
            }
            .Field fld => {
                if (fld.scope != scope) {
                    if (v := val_opt) {
                        const env = func.get_environment(fld.scope);
                        const layout = func.file.environment_layout(fld.scope);
                        func.builder.put_environment_field(env, layout, fld.field, v);
                    }
                }
            }
            .Local => {}
        }
    }
}

pub fn instantiate_functions(func: auto, scope: ScopeId) {
    instantiate_functions_made_by(func, scope, .Here);
}

/// EvalDeclarationInstantiation, in the order of the engine.
fn declare_globals_of_script(func: auto, globals: []const GlobalScriptEntry) {
    declare_global_step(func, globals, .FindDuplicate, false);
    declare_global_step(func, globals, .FindDuplicate, true);
    declare_global_step(func, globals, .CheckProperty, true);
    declare_global_step(func, globals, .CheckProperty, false);
    declare_global_step(func, globals, .Create, true);
    declare_global_step(func, globals, .Create, false);
}

fn declare_global_step(
    func: auto,
    globals: []const GlobalScriptEntry,
    step: GlobalDeclarationStep,
    is_function: bool,
) {
    for (entry of globals) {
        if (entry.is_function == is_function) {
            const key = func.file.atom_key(entry.name);
            func.file.fragment.note_write(key);
            func.builder.declare_global(key, step, is_function);
        }
    }
}

fn instantiate_functions_made_by(func: auto, scope: ScopeId, maker: MakerOfScope) {
    const globals = func.file.list_globals_of_script(scope);
    declare_globals_of_script(func, globals);
    const hoisted_count = func.file.scopes.hoisted_functions(scope).len;
    let index: usize = 0;
    while (index < hoisted_count) : (index += 1) {
        const pair = func.file.scopes.hoisted_functions(scope)[index];
        const symbol = pair.symbol;
        const function = pair.function;
        if (globals.len > 0) {
            const id = func.file.declare_source_function(function, null);
            const closure = func.emit_closure(id, null);
            const name = func.file.bound.symbol(symbol).name;
            func.emit_free_name_set(name, closure);
            continue;
        }
        if (func.file.scopes.initial_function(symbol) != null) continue;
        const placement = func.file.scopes.placement_symbol(symbol);
        const is_local = if (p := placement) p.storage == .Local else true;
        const is_made_here = switch (maker) {
            .Here => true,
            .HereWhenAskedFor => true,
            .Instantiation => !is_local,
            .AheadOfBody => is_local,
        };
        if (!is_made_here) continue;
        func.file.queries.note_idle_between_statements();
        const id = func.file.declare_source_function(function, null);
        const bound = func.file.bound;
        const is_name_in_fn = switch (bound.code_unit(bound.symbol_scope(symbol))) {
            .Function => true,
            else => false,
        };
        const is_left_out = is_local && func.file.inputs.library_functions.is_left_out_fn(func.file.file, function);
        if (((is_name_in_fn && is_local) || is_left_out)
            && !bound.is_visible_to_eval(symbol)
            && func.file.scopes.is_never_named(symbol))
        {
            continue;
        }
        if (func.file.scopes.is_created_at_each_read(symbol)) continue;
        if (func.file.scopes.function_made_at_first_read(symbol) != null) {
            const name = bound.symbol(symbol).name;
            const nothing = func.builder.undefined_val();
            if (is_local) {
                func.initialize_converted_symbol(symbol, name, nothing);
            } else {
                func.initialize_symbol_binding_raw(symbol, name, nothing);
            }
            continue;
        }
        const closure = func.emit_closure(id, null);
        const name = func.file.bound.symbol(symbol).name;
        func.initialize_symbol_binding_raw(symbol, name, closure);
    }
}

pub fn create_functions_before_loop(allocator: std.mem.Allocator, func: auto, statement: StmtId)! {
    const created_slice = func.file.scopes.functions_created_before_loop(statement);
    let created = std.array_list.Managed(SymbolId).init(allocator);
    defer created.deinit();
    created.ensureTotalCapacity(created_slice.len)?;
    for (entry of created_slice) {
        created.append(entry.symbol)?;
    }
    for (symbol of created.items) {
        * = func.get_symbol_binding(symbol, func.file.bound.symbol(symbol).name);
    }
}

pub fn create_loop_header(allocator: std.mem.Allocator, func: auto, statement: StmtId): BlockId! {
    create_functions_before_loop(allocator, func, statement)?;
    const block = func.create_block();
    let modified = std.array_list.Managed(LocalVariable).init(allocator);
    defer modified.deinit();
    const stored = func.file.scopes.stored_in_loop(statement);
    for (binding of stored) {
        if (local := func.scopes.find_local(binding)) {
            modified.append(local.variable)?;
        }
    }
    for (whole of func.whole_strings_of(stored)) {
        if (local := func.scopes.find_local(whole)) {
            modified.append(local.variable)?;
        }
    }
    switch (func.file.hir.stmtAt(statement).kind) {
        .For => {
            const scope = func.file.bound.own_scope(statement);
            if (env := func.scopes.find_environment(scope)) {
                modified.append(env)?;
            }
        }
        else => {}
    }
    func.builder.declare_loop_header(block, modified.items);
    return block;
}

pub fn copy_iteration_bindings(allocator: std.mem.Allocator, func: auto, scope: ScopeId)! {
    const var_opt = func.scopes.find_environment(scope);
    if (var_opt == null) return;
    const variable = var_opt.?;
    const layout = func.file.environment_layout(scope);
    const field_count = @as(u32, @intCast(func.file.scopes.environment_fields(scope).len));
    const previous = func.builder.read_variable(variable);
    let fields = std.array_list.Managed(u32).init(allocator);
    defer fields.deinit();
    let values = std.array_list.Managed(ValueId).init(allocator);
    defer values.deinit();
    fields.ensureTotalCapacity(@as(usize, field_count))?;
    values.ensureTotalCapacity(@as(usize, field_count))?;
    let f: u32 = 0;
    while (f < field_count) : (f += 1) {
        fields.append(f)?;
        values.append(func.builder.get_environment_field(previous, layout, f))?;
    }
    const copy = func.builder.new_object(layout, fields.items, null, values.items);
    func.builder.write_variable(variable, copy);
}

fn get_entry_undefined(func: auto, entry: *ScopeEntry): ValueId {
    if (v := entry.undefined_val) return v;
    const v = func.builder.undefined_val();
    entry.undefined_val = v;
    return v;
}

fn get_entry_absent(func: auto, entry: *ScopeEntry): ValueId {
    if (v := entry.absent_val) return v;
    const v = func.builder.absent();
    entry.absent_val = v;
    return v;
}

fn create_entry_this(func: auto, entry: *ScopeEntry): ValueId? {
    const kind = func.file.bound.scopes[@as(usize, entry.scope)].kind;
    switch (kind) {
        .FieldInitializer => return func.get_this(),
        .Fn function => {
            if (func.file.is_derived_constructor(function)) {
                return get_entry_absent(func, entry);
            }
            if (func.file.hir.runtime_function_kind(function) == .Constructor) {
                return func.scopes.entry_this;
            }
        }
        else => {}
    }
    const this_val = func.get_entry_this();
    if (func.file.bound.is_strict_scope(entry.scope)) {
        return this_val;
    }
    const coerced = func.builder.to_this(this_val);
    const binding = func.file.encode_this_slot(entry.scope);
    const position = func.file.stored_position_encoded(binding);
    if (position.is_expected()) {
        return func.expect_type(coerced, position.ty);
    }
    if (position.flags.is_from_compiler() || position.ty == TypeTable.ANYTHING) {
        return coerced;
    }
    return func.convert_value(coerced, position, null);
}

fn take_environment_made_ahead(func: auto, scope: ScopeId): LocalVariable? {
    if (!func.file.scopes.has_environment(scope)) return null;
    let made: ValueId = undefined;
    if (inst_fields := func.file.inputs.modules.instance_layout(func.file.file)) {
        const field = inst_fields.field_of_scope();
        const instance = func.get_module_instance();
        const layout = func.file.instance_layout();
        made = func.builder.get_environment_field(instance, layout, field);
    } else {
        const key = VariableKey.environment_made_ahead(func.file.file);
        const var_id = func.file.ensure_variable(key);
        made = func.builder.get_module_variable(var_id);
    }
    const layout = func.file.environment_layout(scope);
    const ty = func.file.fragment.types.intern_environment(layout);
    const variable = func.builder.create_variable(ty);
    func.builder.write_variable(variable, made);
    return variable;
}

pub fn store_environment_made_ahead(func: auto, scope: ScopeId) {
    * = scope;
    if (func.scopes.entered.items.len == 0) return;
    const env_opt = func.scopes.entered.items[func.scopes.entered.items.len - 1].environment;
    if (env_opt == null) return;
    const made = func.builder.read_variable(env_opt.?);
    if (inst_fields := func.file.inputs.modules.instance_layout(func.file.file)) {
        const field = inst_fields.field_of_scope();
        const instance = func.get_module_instance();
        const layout = func.file.instance_layout();
        func.builder.put_environment_field(instance, layout, field, made);
        return;
    }
    const key = VariableKey.environment_made_ahead(func.file.file);
    const variable = func.file.ensure_variable(key);
    func.builder.put_module_variable(variable, made);
}

fn allocate_environment(
    allocator: std.mem.Allocator,
    func: auto,
    entry: ScopeEntry,
    values: []const EntryBindingValue,
): LocalVariable?! {
    const var_opt = put_off_environment(allocator, func, entry, values)?;
    if (var_opt == null) return null;
    make_environment_put_off(func, entry.scope);
    return var_opt;
}

fn find_entry_value(values: []const EntryBindingValue, binding: u64): ValueId? {
    let lo: usize = 0;
    let hi: usize = values.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = values[mid].binding;
        if (cur == binding) return values[mid].value;
        if (cur < binding) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn put_off_environment(
    allocator: std.mem.Allocator,
    func: auto,
    entry: ScopeEntry,
    values: []const EntryBindingValue,
): LocalVariable?! {
    if (!func.file.scopes.has_environment(entry.scope)) return null;
    const layout = func.file.environment_layout(entry.scope);
    const bindings = func.file.scopes.environment_fields(entry.scope);
    let fields = std.array_list.Managed(u32).init(allocator);
    errdefer fields.deinit();
    let field_values = std.array_list.Managed(ValueId).init(allocator);
    errdefer field_values.deinit();
    let field_idx: u32 = 0;
    for (binding of bindings) {
        const f = field_idx;
        field_idx += 1;
        if (dead_zone.has_dead_zone(func.file, binding)) continue;
        let val_opt = find_entry_value(values, binding);
        if (val_opt == null && is_born_undefined(func.file, binding)) {
            val_opt = func.builder.undefined_val();
        }
        if (v := val_opt) {
            fields.append(f)?;
            field_values.append(v)?;
        }
    }
    const ty = func.file.fragment.types.intern_environment(layout);
    const variable = func.builder.create_variable(ty);
    func.scopes.environments_put_off.append(EnvironmentPutOff{
        scope: entry.scope,
        depth: func.scopes.entered.items.len,
        variable: variable,
        layout: layout,
        fields: fields,
        values: field_values,
        place: func.builder.place(),
        list_start: 0,
        list_len: 0,
    })?;
    return variable;
}

pub fn make_environment_put_off(func: auto, scope: ScopeId) {
    const put_off = *func.scopes.environments_put_off;
    let found_idx: usize? = null;
    let idx = put_off.items.len;
    while (idx > 0) {
        idx -= 1;
        if (put_off.items[idx].scope == scope) {
            found_idx = idx;
            break;
        }
    }
    if (found_idx == null) return;
    let it = put_off.orderedRemove(found_idx.?);
    defer it.~init();
    const object = func.builder.new_object_at(it.place, it.layout, it.fields.items, null, it.values.items);
    func.builder.write_variable_at(it.place, it.variable, object);
}

pub fn give_list_to_scope(func: auto, scope: ScopeId, list_start: u32, list_len: u32) {
    for (*it of func.scopes.environments_put_off.items) {
        if (it.scope == scope) {
            it.list_start = list_start;
            it.list_len = list_len;
        }
    }
}

pub fn move_environments_put_off(func: auto, position: u32) {
    for (*it of func.scopes.environments_put_off.items) {
        if ((position -% it.list_start) < it.list_len) {
            it.place = func.builder.place();
        }
    }
}

fn create_local(func: auto, entry: *ScopeEntry, binding: u64, value_opt: ValueId?)! {
    let dz = state_mod.DeadZone.Never;
    let holds_absent = false;
    if (sym_id := func.file.decode_symbol(binding)) {
        switch (func.file.bound.initial_state(sym_id)) {
            .Uninitialized => {
                if (func.file.scopes.is_switch_scope(entry.scope)) {
                    dz = .DecidedAtRunTime;
                    holds_absent = true;
                } else {
                    dz = .Uninitialized;
                }
            }
            .Undefined => dz = .Never,
            .Initialized => dz = .Never,
        }
    } else {
        holds_absent = dead_zone.has_dead_zone(func.file, binding);
        dz = .Never;
    }
    const position = func.file.stored_position_encoded(binding);
    const ty = if (position.is_expected()) TypeTable.ANYTHING else position.ty;
    const declared = if (ty == TypeTable.ANYTHING)
        null
    else if (holds_absent)
        func.file.fragment.types.union_types(ty, TypeTable.ABSENT)
    else
        ty;
    const variable = func.builder.create_variable(declared);
    func.scopes.insert_local(binding, variable, dz)?;
    if (v := value_opt) {
        func.builder.write_variable(variable, v);
    } else if (dz == .DecidedAtRunTime) {
        func.builder.write_variable(variable, get_entry_absent(func, entry));
    }
}

fn emit_entry_value(func: auto, entry: *ScopeEntry, binding: u64): ValueId? {
    if (value := entry.find_initial(binding)) {
        return value;
    }
    if (symbol := func.file.decode_symbol(binding)) {
        if (func.file.bound.initial_state(symbol) == .Undefined) {
            return get_entry_undefined(func, entry);
        }
        return null;
    }
    const scope = func.file.slot_scope_of(binding);
    const slot = func.file.slot_kind_of(binding);
    switch (slot) {
        .This => return create_entry_this(func, entry),
        .NewTarget => return func.builder.new_target(),
        .Callee => return func.builder.callee(),
        .HomeObject => return func.find_captured_value_binding(binding),
        .ModuleInstance => return func.get_module_instance(),
        .TemplateObject => return get_entry_undefined(func, entry),
        .Class cls_slot => {
            if (func.file.is_class_slot_filled_by_decorators(cls_slot)) {
                return get_entry_undefined(func, entry);
            }
            return null;
        }
        .ArgumentsBinding => return entry.find_initial(func.file.encode_arguments_slot(scope)),
        .EvalVariables => return make_null_proto_object(func),
        .ParameterEvalVariables => return make_null_proto_object(func),
        else => return null,
    }
}

fn make_null_proto_object(func: auto): ValueId {
    const empty_fields: [0]u32 = undefined;
    const empty_vals: [0]ValueId = undefined;
    const layout = func.file.untyped_empty_layout();
    const head = func.builder.new_object(layout, empty_fields[0..0], null, empty_vals[0..0]);
    const null_val = func.builder.null_val();
    func.builder.set_literal_prototype(head, null_val, false);
    return func.builder.finish_object(head);
}
