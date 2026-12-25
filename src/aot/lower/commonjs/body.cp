// Source: bun-v1.5.0 src/aot/lower/commonjs/body.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_generated from "../../ir/generated.cp";

pub const FunctionId = ir_ids.FunctionId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const ValueId = ir_ids.ValueId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const FunctionFlags = ir_generated.FunctionFlags;
pub const FunctionKind = ir_generated.FunctionKind;
pub const FunctionSyntax = ir_generated.FunctionSyntax;
pub const ExprId = u32;
pub const FnId = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;

pub struct EntryValueItem {
    binding_key: u64,
    value: ValueId,
}

pub struct RequireOfBody {
    parameter: SymbolId,
    function: SymbolId,
}

pub struct ModuleObjectResult {
    first_exports: ValueId?,
    module_object: ValueId?,
}

pub struct PropertyKeyEntry {
    key: PropertyKeyId,
    is_field: bool,
}

fn entry_value_less_than(ctx: void, a: EntryValueItem, b: EntryValueItem): bool {
    * = ctx;
    return a.binding_key < b.binding_key;
}

fn sort_and_dedup_entry_values(list: *std.array_list.Managed(EntryValueItem)) {
    if (list.items.len <= 1) return;
    const empty_ctx: void = undefined;
    std.mem.sort(EntryValueItem, list.items, empty_ctx, entry_value_less_than);
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < list.items.len) : (read_idx += 1) {
        if (list.items[read_idx].binding_key != list.items[write_idx - 1].binding_key) {
            list.items[write_idx] = list.items[read_idx];
            write_idx += 1;
        }
    }
    list.items.len = write_idx;
}

pub fn lower_commonjs_body(allocator: std.mem.Allocator, file: auto, function: FunctionId, mods: auto)! {
    switch (file.body_form()) {
        .Plain => lower_plain_body(allocator, file, function, mods)?,
        .Wrapped => lower_calling_body(allocator, file, function, mods)?,
        .NotCommonJs => unreachable,
    }
}

fn lower_plain_body(allocator: std.mem.Allocator, file: auto, function: FunctionId, mods: auto)! {
    const scope = mods.module.file_scope(file);
    const own_module = file.own_module_ref();
    let lowering = file.begin_function_lowering(function);
    lowering.note_first_load();
    const first_exports = emit_first_exports(lowering, own_module, mods.object);
    enter_plain_file_scope(allocator, lowering, scope, first_exports, mods.variables)?;
    lowering.emit_loads_of_jsx_modules();
    lowering.lower_file_statements();
    mods.module.finish_body(lowering, scope);
}

fn lower_calling_body(allocator: std.mem.Allocator, file: auto, function: FunctionId, mods: auto)! {
    const key = FunctionKey.make_wrapped_module_body(file.file);
    const wrapped = file.declare_wrapped_module_function(key, mods.function, mods.variables);
    const own_module = file.own_module_ref();
    const may_run_as_original = file.inputs.modules.may_run_as_original(file.file);
    let lowering = file.begin_function_lowering(function);
    if (may_run_as_original) {
        emit_run_as_original(allocator, lowering, wrapped, mods.variables)?;
    }
    lowering.note_first_load();
    const first_exports_opt = emit_first_exports(lowering, own_module, mods.object);
    const first_exports = if (first_exports_opt != null) first_exports_opt.? else lowering.builder.emit_undefined();
    let values = std.array_list.Managed(ValueId).init(allocator);
    defer values.deinit();
    for (variable of mods.variables.WRAPPER_PARAMETERS) {
        const val = if (variable == .Exports)
            first_exports
        else if (lowering.file.is_passed_by_wrapper(variable))
            lowering.emit_passed_value(variable)
        else
            lowering.builder.emit_undefined();
        values.append(val)?;
    }
    lowering.emit_direct_call_args(wrapped, first_exports, null, values.items);
    mods.module.finish_body(lowering, null);
}

pub fn lower_wrapped_body(allocator: std.mem.Allocator, file: auto, function: FunctionId, mods: auto)! {
    const scope = mods.module.file_scope(file);
    let lowering = file.begin_function_lowering(function);
    enter_wrapped_file_scope(allocator, lowering, scope, mods)?;
    lowering.emit_loads_of_jsx_modules();
    lowering.lower_file_statements();
    mods.module.finish_body(lowering, scope);
}

pub fn declare_inner_module_body(file: auto, callback: FnId, fn_mod: auto): FunctionId {
    return fn_mod.declare_inner_commonjs_callback(file, callback);
}

fn find_require_of_body(file: auto, callback: FnId): RequireOfBody? {
    const wrapped = file.inputs.modules.wrapped();
    const cb_info = wrapped.of_callback(file.file, callback);
    if (cb_info == null) return null;
    const param_opt = cb_info.?.require_parameter;
    if (param_opt == null) return null;
    const req_fn_opt = wrapped.require_function(file.file);
    if (req_fn_opt == null) return null;
    return RequireOfBody{
        parameter: param_opt.?,
        function: req_fn_opt.?,
    };
}

pub fn declare_module_request(file: auto, call: ExprId, fn_mod: auto): FunctionId {
    const key = FunctionKey.make_module_request(file.file, call);
    const position = file.hir.exprAt(call).pos;
    return fn_mod.declare_hidden_native_arrow(file, key, position);
}

pub fn lower_module_request(file: auto, function: FunctionId, call: ExprId) {
    let lowering = file.begin_function_lowering(function);
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    const exports = lowering.emit_requested_module(call);
    lowering.emit_return(exports, null);
    lowering.finish();
}

pub fn lower_inner_module_body(
    allocator: std.mem.Allocator,
    file: auto,
    function: FunctionId,
    callback: FnId,
    mods: auto,
)! {
    const module = file.inputs.modules.inner_module(file.file, callback).?;
    const scope = file.bound.fns[usize(callback)].scope;
    const inner_params = file.inner_parameters(callback);
    const exports_name = inner_params[0];
    const module_name = inner_params[1];
    const inner = file.inputs.modules.wrapped().of_callback(file.file, callback);
    const reads_this = if (info := inner) info.reads_this else false;
    const exports_variable = if (info := inner) info.exports_variable else null;
    const module_variable = if (info := inner) info.module_variable else null;
    const id = if (info := inner) info.id else null;

    let lowering = file.begin_function_lowering(function);
    const mod_res: ModuleObjectResult = if (module_variable != null)
        emit_module_object(allocator, lowering, module, id, mods.object)?
    else
        ModuleObjectResult{
            first_exports: emit_first_exports(lowering, module, mods.object),
            module_object: null,
        };
    const first_exports = mod_res.first_exports;
    const module_object = mod_res.module_object;

    if (reads_this) {
        lowering.scopes.entry_this = first_exports.?;
    }

    let entry_values = std.array_list.Managed(EntryValueItem).init(allocator);
    defer entry_values.deinit();

    if (symbol := exports_name) {
        if (lowering.file.scopes.is_stored(symbol)) {
            const val = if (first_exports != null) first_exports.? else lowering.builder.boolean(true);
            entry_values.append(EntryValueItem{ binding_key: lowering.file.encode_symbol_binding(symbol), value: val })?;
        }
    }
    if (symbol := module_name) {
        if (lowering.file.scopes.is_stored(symbol)) {
            entry_values.append(EntryValueItem{ binding_key: lowering.file.encode_symbol_binding(symbol), value: lowering.builder.null_val() })?;
        }
    }
    if (variable := exports_variable) {
        if (lowering.file.scopes.is_stored(variable)) {
            entry_values.append(EntryValueItem{ binding_key: lowering.file.encode_symbol_binding(variable), value: first_exports.? })?;
        }
    }
    if (variable := module_variable) {
        if (mod_obj := module_object) {
            if (lowering.file.scopes.is_stored(variable)) {
                entry_values.append(EntryValueItem{ binding_key: lowering.file.encode_symbol_binding(variable), value: mod_obj })?;
            }
        }
    }
    if (req := find_require_of_body(lowering.file, callback)) {
        if (lowering.file.scopes.is_stored(req.parameter)) {
            const name = lowering.file.bound.symbol(req.function).name;
            const value = lowering.get_symbol_binding(req.function, name);
            entry_values.append(EntryValueItem{ binding_key: lowering.file.encode_symbol_binding(req.parameter), value: value })?;
        }
    }

    sort_and_dedup_entry_values(*entry_values);
    lowering.allocate_scope_entries(scope, entry_values.items);
    lowering.instantiate_functions(scope);
    switch (lowering.file.hir.fnAt(callback).body) {
        .Block statements => lowering.lower_statements(statements),
        .Expr value => lowering.lower_taken_value_for_effect(value),
        .None => {}
    }
    if (module_variable != null) {
        emit_mark_of_module(lowering, module);
    }
    mods.module.finish_body(lowering, scope);
}

/// Where the run time runs the file as the original of its mock, it passes what a wrapper function gets. Nothing of
/// the file's own run changes.
fn emit_run_as_original(
    allocator: std.mem.Allocator,
    lowering: auto,
    wrapped: FunctionId,
    variables_mod: auto,
)! {
    const module = lowering.file.module_id();
    const exports = lowering.builder.original_argument(module, 0);
    const own_run = lowering.create_block();
    const split = lowering.split_on_undefined(exports);
    lowering.builder.switch_to(split.taken);
    lowering.jump(own_run);
    lowering.builder.switch_to(split.not_taken);

    const defined_exports = split.not_taken_value;
    let values = std.array_list.Managed(ValueId).init(allocator);
    defer values.deinit();
    values.append(defined_exports)?;
    let idx: u32 = 1;
    const param_count = u32(variables_mod.WRAPPER_PARAMETERS.len);
    while (idx < param_count) : (idx += 1) {
        values.append(lowering.builder.original_argument(module, idx))?;
    }
    lowering.emit_direct_call_args(wrapped, defined_exports, null, values.items);
    const undef = lowering.builder.emit_undefined();
    lowering.emit_return(undef, null);
    lowering.continue_in(own_run);
}

/// The exports and the object of a module whose object escapes: the variable of the exports holds the object.
fn emit_module_object(
    allocator: std.mem.Allocator,
    lowering: auto,
    module: auto,
    id: auto,
    object_mod: auto,
): ModuleObjectResult! {
    const file = lowering.file.file;
    const form = lowering.file.inputs.modules.wrapped().module_object(file).?;
    const variable = lowering.file.ensure_whole_exports_variable(module).?;
    const hir = lowering.file.hir;
    const properties = switch (hir.exprAt(form.literal).kind) {
        .Object props => props,
        else => unreachable,
    };
    const layout = switch (module) {
        .Inner inner => lowering.file.inner_module_exports_layout(inner.callback),
        else => lowering.file.empty_untyped_layout(),
    };
    const exports_builder = lowering.begin_object(layout);
    const first_exports = object_mod.finish_object(lowering, exports_builder);

    let keys = std.array_list.Managed(PropertyKeyEntry).init(allocator);
    defer keys.deinit();
    let prop_iter = properties.iter();
    while (property := prop_iter.next()) {
        const name = switch (hir.propAt(property).key) {
            .Name n => n,
            else => unreachable,
        };
        keys.append(PropertyKeyEntry{
            key: lowering.file.name_key(name),
            is_field: true,
        })?;
    }

    const obj_layout = lowering.file.untyped_field_layout(keys.items);
    let obj_builder = lowering.begin_object(obj_layout);
    let idx: usize = 0;
    let fill_iter = properties.iter();
    while (property := fill_iter.next()) {
        const key = keys.items[idx].key;
        idx += 1;
        const val_expr = hir.propAt(property).value;
        const folded_const = switch (lowering.file.decisions().constant(hir, val_expr)) {
            .Constant c => c,
            else => id,
        };
        const value = switch (hir.exprAt(val_expr).kind) {
            .Object => first_exports,
            else => lowering.emit_constant_or_undefined(folded_const),
        };
        lowering.add_constant_property(*obj_builder, key, value, null);
    }
    const module_object = object_mod.finish_object(lowering, obj_builder);
    lowering.builder.put_module_variable(variable, module_object);
    return ModuleObjectResult{
        first_exports: first_exports,
        module_object: module_object,
    };
}

/// `module.loaded = true`
fn emit_mark_of_module(lowering: auto, module: auto) {
    const form_opt = lowering.file.inputs.modules.wrapped().module_object(lowering.file.file);
    if (form_opt == null) return;
    const mark_opt = form_opt.?.mark;
    if (mark_opt == null) return;
    const mark_info = mark_opt.?;
    const variable_opt = lowering.file.ensure_whole_exports_variable(module);
    if (variable_opt == null) return;
    const object = lowering.builder.get_module_variable(variable_opt.?);
    const key = lowering.file.name_key(mark_info.mark);
    const value = lowering.builder.boolean(true);
    lowering.emit_set_constant_in_mode(object, key, value, mark_info.mode);
}

fn emit_first_exports(lowering: auto, module: auto, object_mod: auto): ValueId? {
    const variable_opt = lowering.file.ensure_whole_exports_variable(module);
    if (variable_opt == null) return null;
    const variable = variable_opt.?;
    const layout_opt = switch (module) {
        .File f => blk: {
            const is_seen = lowering.file.is_wrapped_body_form() || lowering.file.begins_with_exports_object();
            if (!is_seen) return null;
            break :blk lowering.file.module_exports_layout(f);
        },
        .Inner inner => lowering.file.inner_module_exports_layout(inner.callback),
        else => null,
    };
    const layout = if (layout_opt != null) layout_opt.? else lowering.file.empty_untyped_layout();
    const builder = lowering.begin_object(layout);
    const created = object_mod.finish_object(lowering, builder);
    lowering.builder.put_module_variable(variable, created);
    return created;
}

pub fn set_own_exports(lowering: auto, value: ValueId) {
    const own_module = lowering.file.own_module_ref();
    if (variable := lowering.file.ensure_whole_exports_variable(own_module)) {
        lowering.builder.put_module_variable(variable, value);
    }
}

fn enter_plain_file_scope(
    allocator: std.mem.Allocator,
    lowering: auto,
    scope: ScopeId,
    first_exports: ValueId?,
    variables_mod: auto,
)! {
    let entry_values = std.array_list.Managed(EntryValueItem).init(allocator);
    defer entry_values.deinit();

    if (lowering.file.scopes.has_this_placement(scope)) {
        const val = if (first_exports != null) first_exports.? else lowering.builder.emit_undefined();
        entry_values.append(EntryValueItem{ binding_key: lowering.file.encode_this_slot(scope), value: val })?;
    }
    for (variable of variables_mod.WRAPPER_PARAMETERS) {
        if (!lowering.file.scopes.has_commonjs_placement(scope, variable)) {
            continue;
        }
        const val = switch (variable) {
            .Exports => if (first_exports != null) first_exports.? else lowering.builder.emit_undefined(),
            .Module, .Require => lowering.emit_passed_value(variable),
            else => lowering.builder.emit_undefined(),
        };
        entry_values.append(EntryValueItem{ binding_key: lowering.file.encode_commonjs_slot(scope, variable), value: val })?;
    }
    lowering.allocate_scope_entries(scope, entry_values.items);
    lowering.instantiate_functions(scope);
}

fn enter_wrapped_file_scope(
    allocator: std.mem.Allocator,
    lowering: auto,
    scope: ScopeId,
    mods: auto,
)! {
    let entry_values = std.array_list.Managed(EntryValueItem).init(allocator);
    defer entry_values.deinit();

    let values = std.array_list.Managed(ValueId).init(allocator);
    defer values.deinit();
    let idx: u32 = 0;
    const param_count = u32(mods.variables.WRAPPER_PARAMETERS.len);
    while (idx < param_count) : (idx += 1) {
        values.append(lowering.builder.parameter(idx))?;
    }
    if (arg_obj := lowering.create_file_arguments_object(values.items)) {
        entry_values.append(EntryValueItem{
            binding_key: lowering.file.encode_arguments_slot(scope),
            value: arg_obj,
        })?;
    }
    for (variable of mods.variables.WRAPPER_PARAMETERS) {
        if (!lowering.file.scopes.has_commonjs_placement(scope, variable)) {
            continue;
        }
        const val = mods.variables.emit_entry_value(lowering, variable);
        entry_values.append(EntryValueItem{
            binding_key: lowering.file.encode_commonjs_slot(scope, variable),
            value: val,
        })?;
    }
    const bound = lowering.file.bound;
    for (entry of bound.runtime.redeclared_commonjs_variables()) {
        if (!lowering.file.scopes.has_symbol_placement(entry.symbol)) {
            continue;
        }
        if (!mods.resolve.reads_what_wrapper_hands_in(lowering.file.hir, bound, entry.symbol)) {
            continue;
        }
        const raw_val = mods.variables.emit_entry_value(lowering, entry.variable);
        const position = lowering.file.binding_position(entry.symbol);
        const val = mods.convert.convert(lowering, raw_val, position, null);
        entry_values.append(EntryValueItem{
            binding_key: lowering.file.encode_symbol_binding(entry.symbol),
            value: val,
        })?;
    }
    lowering.allocate_scope_entries(scope, entry_values.items);
    if (lowering.file.keeps_requires_of_runs()) {
        const require_val = mods.variables.emit_entry_value(lowering, .Require);
        lowering.add_to_own_requires_set(lowering.file.file, require_val);
    }
    lowering.instantiate_functions(scope);
}

pub fn configure_wrapped_header(file: auto, header: auto, wrapper_param_count: u32) {
    header.add_flags(file.scopes.module_body_entry_flags(file.file));
    header.add_flags(FunctionFlags.HAS_THIS);
    header.add_syntax(FunctionSyntax.IS_WRAPPED_MODULE_BODY);
    if (!file.hir.is_strict()) {
        header.add_flags(FunctionFlags.IS_SLOPPY);
    }
    header.length = wrapper_param_count;
    header.set_untyped_parameters(wrapper_param_count);
}
