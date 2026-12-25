// Source: bun-v1.5.0 src/aot/lower/module/body.rs | Eco: decouple

import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";

pub const ColumnAdjustment = ir_generated.ColumnAdjustment;
pub const Function = ir_generated.Function;
pub const FunctionFlags = ir_generated.FunctionFlags;
pub const FunctionKind = ir_generated.FunctionKind;
pub const FunctionSyntax = ir_generated.FunctionSyntax;
pub const ImportPhase = ir_generated.ImportPhase;
pub const ModuleInstance = ir_generated.ModuleInstance;
pub const ModuleLink = ir_generated.ModuleLink;
pub const ModuleRequestKind = ir_generated.ModuleRequestKind;
pub const SourcePositions = ir_generated.SourcePositions;
pub const FunctionId = ir_ids.FunctionId;
pub const ModuleId = ir_ids.ModuleId;
pub const ValueId = ir_ids.ValueId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const VariableKey = ir_keys.VariableKey;
pub const TypeTable = ir_types.TypeTable;

pub const ExprId = u32;
pub const FileId = u32;
pub const ScopeId = u32;
pub const StmtId = u32;

/// `firstLineOfEvaluatedStrings` of the engine.
pub const FIRST_LINE_OF_EVALUATED_STRINGS: u32 = 1 << 30;
/// `lineInEvaluatedStringBits` of the engine.
pub const LINE_IN_EVALUATED_STRING_BITS: u32 = 16;

pub struct ModuleRoots {
    body: FunctionId? = null,
    data: ValueId? = null,
}

pub struct AppendedText {
    start: u32,
    call_at: u32,
}

pub fn declare_module_body(file: auto, commonjs_mod: auto, fn_mod: auto): ModuleRoots {
    commonjs_mod.prepare(file);
    const kind = file.inputs.modules.kind(file.file);
    const key = FunctionKey.makeModuleBody(file.file);
    const body = file.declare_function_with_header(key, create_body_header(file, kind, fn_mod));
    const modules = file.inputs.modules;
    for (export_item of modules.exports(file.file)) {
        const fields_of_instance = modules.instance_layout(file.file);
        switch (export_item.binding) {
            .Variable symbol => {
                if (symbol.file == file.file) {
                    const has_field = if (fields := fields_of_instance) fields.field_of_export(symbol.id) != null else false;
                    if (!has_field) * = file.ensure_variable(VariableKey.makeSymbol(symbol));
                }
            }
            else => {},
        }
    }
    for (callback of modules.inner_modules(file.file)) {
        const module_ref = file.make_inner_module_ref(file.file, callback);
        if (!modules.is_left_out(module_ref)) file.declare_inner_module_body(callback);
    }
    file.declare_facade_body();
    file.declare_check_body();
    declare_instantiation(file, fn_mod);
    const data: ValueId? = switch (kind) {
        .Data => file.declare_module_data(),
        .SourceText, .CommonJs, .RuntimeSource => null,
        .Runtime, .External => unreachable,
    };
    return ModuleRoots{ body: body, data: data };
}

pub fn finish_body(lowering: auto, scope_opt: ScopeId?) {
    if (scope := scope_opt) {
        lowering.leave_scope(scope);
    }
    const undef = lowering.builder.@"undefined"();
    lowering.emit_return(undef, null);
    lowering.finish();
}

pub fn create_body_header(file: auto, kind: auto, fn_mod: auto): Function {
    const function_kind: FunctionKind = switch (kind) {
        .CommonJs => .CommonJsModule,
        .SourceText, .Data, .RuntimeSource => .Module,
        .Runtime, .External => unreachable,
    };
    const key = FunctionKey.makeModuleBody(file.file);
    let header = fn_mod.create_header(file, key, function_kind, 0);
    if (!file.hir.is_strict()) {
        header.flags = header.flags.unionWith(FunctionFlags.IS_SLOPPY);
    }
    if (file.inputs.modules.has_top_level_await(file.file)) {
        header.flags = header.flags.unionWith(FunctionFlags.IS_ASYNC);
    }
    if (kind == .CommonJs) {
        header.flags = header.flags.without(file.scopes.entry_flags(key));
    }
    if (file.body_form() == .Wrapped) {
        header.flags = header.flags.unionWith(FunctionFlags.IS_HIDDEN_IN_STACK_TRACES);
    }
    if (file.inputs.modules.may_run_as_original(file.file)) {
        header.syntax = header.syntax.unionWith(FunctionSyntax.MAY_RUN_AS_ORIGINAL);
    }
    return header;
}

pub fn lower_module_body(
    file: auto,
    function: FunctionId,
    imports_mod: auto,
    scope_mod: auto,
    runtime_value_mod: auto,
) {
    if (imports_mod.holds_mock_in_variable(file.inputs.modules, file.file)) {
        * = file.ensure_variable(VariableKey.makeMockOf(file.file));
    }
    const modules = file.inputs.modules;
    if (modules.is_require_made_by_file_imported(file.file)) {
        * = file.ensure_variable(VariableKey.makeRequiresMadeForOwnFile(file.file));
        * = file.ensure_variable(VariableKey.makeRequiresMadeForOtherFolders(file.file));
    }
    switch (file.inputs.modules.kind(file.file)) {
        .SourceText, .Data => lower_es_module_body(file, function, scope_mod),
        .CommonJs => file.lower_commonjs_body(function),
        .RuntimeSource => lower_runtime_module_body(file, function, runtime_value_mod),
        .Runtime, .External => unreachable,
    }
}

pub fn declare_instantiation(file: auto, fn_mod: auto) {
    if (!file.inputs.modules.is_instantiated_ahead(file.file)) {
        return;
    }
    const key = FunctionKey.makeInstantiation(file.file);
    let header = fn_mod.create_header(file, key, .Plain, 0);
    header.flags = header.flags.unionWith(FunctionFlags.IS_HIDDEN_IN_STACK_TRACES);
    * = file.declare_function_with_header(key, header);
    if (file.inputs.modules.has_instances(file.file)) {
        * = file.ensure_variable(VariableKey.makeInstanceAllocator(file.file));
        * = file.ensure_variable(VariableKey.makeHasSeveralInstances(file.file));
    }
}

fn lower_instance_allocation(file: auto, function: FunctionId, scope_mod: auto) {
    const scope = file.file_scope();
    let lowering = file.begin_function(function);
    const instance = emit_instance_allocation(&lowering, scope_mod);
    lowering.scopes.allocated_instance = instance;
    lowering.enter_scope_made_by(scope, .Instantiation);
    lowering.store_environment_made_ahead(scope);
    finish_body(&lowering, scope);
}

pub fn lower_empty_instance_allocation(file: auto, function: FunctionId, scope_mod: auto) {
    let lowering = file.begin_function(function);
    * = emit_instance_allocation(&lowering, scope_mod);
    finish_body(&lowering, null);
}

pub fn lower_instantiation(file: auto, function: FunctionId, scope_mod: auto) {
    if (file.inputs.modules.has_instances(file.file)) {
        lower_instance_allocation(file, function, scope_mod);
        return;
    }
    const scope = file.file_scope();
    const modules = file.inputs.modules;
    const own_file = file.file;
    let lowering = file.begin_function(function);
    const state = lowering.file.ensure_variable(VariableKey.makeInstantiationState(own_file));
    const is_made = lowering.builder.get_module_variable(state);
    const split = lowering.split_on_type(is_made, TypeTable.UNDEFINED);
    lowering.builder.switch_to(split.not_taken);
    const undef = lowering.builder.@"undefined"();
    lowering.emit_return(undef, null);
    lowering.builder.switch_to(split.taken);
    const is_taken = lowering.builder.boolean(false);
    lowering.builder.put_module_variable(state, is_taken);
    const makes_scope = modules.makes_scope_ahead(own_file);
    if (makes_scope) {
        lowering.enter_scope_made_by(scope, .Instantiation);
        lowering.store_environment_made_ahead(scope);
    }
    emit_instantiation_of_imported_files(&lowering);
    const leave_scope: ScopeId? = if (makes_scope) scope else null;
    finish_body(&lowering, leave_scope);
}

fn lower_es_module_body(file: auto, function: FunctionId, scope_mod: auto) {
    * = scope_mod;
    const scope = file.file_scope();
    const load_failure = file.inputs.modules.load_failure(file.file);
    const makes_scope_ahead = file.inputs.modules.makes_scope_ahead(file.file);
    const has_instances = file.inputs.modules.has_instances(file.file);
    const is_in_rerun_component = file.inputs.modules.is_in_rerun_component(file.file);
    const own_file = file.file;
    const awaits = file.inputs.modules.has_top_level_await(own_file);
    let lowering = file.begin_function(function);

    if (has_instances && (is_in_rerun_component || awaits)) {
        // A body that only returns is not called, and a cycle that may run again calls every body.
        const instance = emit_current_instance(&lowering, own_file);
        // While the body awaits, another instance may become the current one.
        lowering.scopes.allocated_instance = if (awaits) instance else null;
        if (is_in_rerun_component) {
            // On a cycle, this body may run before the body of a file that has no instances.
            emit_instantiation_of_imported_files(&lowering);
        }
    } else if (is_in_rerun_component) {
        emit_instantiation_of_own_file(&lowering);
    }

    lowering.enter_scope_made_by(
        scope,
        if (makes_scope_ahead) .AheadOfBody else .Here,
    );
    if (failure := load_failure) {
        lowering.emit_module_failure(failure, ModuleRequestKind.Import);
    }
    lowering.store_namespaces_found_by_loader();
    lowering.initialize_path_variables();
    lowering.lower_file_statements();
    finish_body(&lowering, scope);
}

fn lower_runtime_module_body(file: auto, function: FunctionId, runtime_value_mod: auto) {
    const module_value = runtime_value_mod.find_module_value(file);
    const scope = file.file_scope();
    const body = file.hir.body;
    let lowering = file.begin_function(function);
    lowering.enter_scope(scope);
    lowering.lower_statements(body);
    const value = runtime_value_mod.emit_module_value(&lowering, module_value);
    lowering.leave_scope(scope);
    lowering.emit_return(value, null);
    lowering.finish();
}

pub fn add_instance_records(allocator: std.mem.Allocator, file: auto, scope_mod: auto)! {
    const modules = file.inputs.modules;
    const fields = modules.instance_layout(file.file) ?? return;
    const module = file.module_id();
    const layout = scope_mod.instance_layout(file);
    const resolved = file.take_resolved_fields();

    file.fragment.add_module_instance(ModuleInstance{
        module: module,
        layout: layout,
        namespace_field: fields.field_of_namespace(ImportPhase.Evaluation),
        deferred_namespace_field: fields.field_of_namespace(ImportPhase.Defer),
    });

    for (linked_file of fields.links()) {
        const target = file.make_file_module_ref(linked_file);
        const link = ModuleLink{
            module: module,
            target: file.fragment.declare_module(target),
            link: fields.field_of_link(linked_file),
            mock: fields.field_of_mock(target),
            path: [],
            rest: 0,
        };
        file.fragment.add_module_link(link);
    }

    for (mock_target of fields.mocks()) {
        const has_link = switch (mock_target) {
            .File f => fields.field_of_link(f) != null,
            else => false,
        };
        if (!has_link) {
            const link = ModuleLink{
                module: module,
                target: file.fragment.declare_module(mock_target),
                link: null,
                mock: fields.field_of_mock(mock_target),
                path: [],
                rest: 0,
            };
            file.fragment.add_module_link(link);
        }
    }

    for (path of fields.reexports()) {
        if (field := fields.field_of_reexport(path)) {
            const target = modules.path_step(path).target;
            const split = modules.split_path(path);
            const path_ids = declare_path(allocator, file, split.files)?;
            const link = ModuleLink{
                module: module,
                target: file.fragment.declare_module(file.make_file_module_ref(target)),
                link: field,
                mock: null,
                path: path_ids,
                rest: split.rest,
            };
            file.fragment.add_module_link(link);
        }
    }

    for (entry of resolved.links.items) {
        const target = modules.path_step(entry.path).target;
        const split = modules.split_path(entry.path);
        const path_ids = declare_path(allocator, file, split.files)?;
        const link = ModuleLink{
            module: module,
            target: file.fragment.declare_module(file.make_file_module_ref(target)),
            link: entry.field,
            mock: null,
            path: path_ids,
            rest: split.rest,
        };
        file.fragment.add_module_link(link);
    }

    for (entry of resolved.words.items) {
        const path_ids = declare_path(allocator, file, entry.holders)?;
        const link = ModuleLink{
            module: module,
            target: file.fragment.declare_module(entry.target),
            link: null,
            mock: entry.field,
            path: path_ids,
            rest: 0,
        };
        file.fragment.add_module_link(link);
    }
}

fn declare_path(allocator: std.mem.Allocator, file: auto, path: []const FileId): []ModuleId! {
    let out = std.array_list.Managed(ModuleId).init(allocator);
    errdefer out.deinit();
    for (f of path) {
        out.append(file.fragment.declare_module(file.make_file_module_ref(f)))?;
    }
    return out.toOwnedSlice()?;
}

fn compare_column_adjustment(ctx: void, a: ColumnAdjustment, b: ColumnAdjustment): bool {
    * = ctx;
    return a.offset < b.offset;
}

/// The engine counts the lines of each string that the program evaluates on its own.
pub fn add_positions_in_known_evaluations(
    allocator: std.mem.Allocator,
    file: auto,
    emit_mod: auto,
    positions: *SourcePositions,
)! {
    const hir = file.hir;
    let index: usize = 0;
    while (index < hir.known_evaluations.len) : (index += 1) {
        const evaluation = hir.known_evaluations[index];
        const text = hir.text[evaluation.text_start..evaluation.end];
        const first_line = FIRST_LINE_OF_EVALUATED_STRINGS + (u32(index) << LINE_IN_EVALUATED_STRING_BITS);
        const own = emit_mod.source_positions(text, emit_mod.compute_ecma_line_starts(text));
        let adjustments = std.array_list.Managed(ColumnAdjustment).init(allocator);
        defer adjustments.deinit();

        let line: usize = 0;
        while (line < own.line_starts.len) : (line += 1) {
            adjustments.append(ColumnAdjustment{ offset: own.line_starts[line], line: u32(line), column: 0 })?;
        }
        for (adj of own.column_adjustments) {
            adjustments.append(adj)?;
        }
        const empty_ctx: void = undefined;
        std.mem.sort(ColumnAdjustment, adjustments.items, empty_ctx, compare_column_adjustment);

        if (evaluation.is_called()) {
            positions.column_adjustments.append(ColumnAdjustment{ offset: evaluation.start, line: first_line, column: 0 })?;
        }
        for (it of adjustments.items) {
            positions.column_adjustments.append(ColumnAdjustment{
                offset: it.offset + evaluation.text_start,
                line: it.line + first_line,
                column: it.column,
            })?;
        }
    }
}

pub fn find_appended_texts(allocator: std.mem.Allocator, file: auto): []AppendedText! {
    const hir = file.hir;
    let out = std.array_list.Managed(AppendedText).init(allocator);
    errdefer out.deinit();
    for (it of hir.known_evaluations) {
        const fn_pos = hir.fnAt(it.function).pos;
        const start = if (it.start < fn_pos) it.start else fn_pos;
        const call_at = hir.exprAt(hir.callAt(it.call).callee).pos;
        out.append(AppendedText{ start: start, call_at: call_at })?;
    }
    return out.toOwnedSlice()?;
}

pub fn finish_module(
    allocator: std.mem.Allocator,
    comptime Fragment: type,
    file: auto,
    roots: ModuleRoots,
    scope_mod: auto,
    emit_mod: auto,
): Fragment! {
    add_instance_records(allocator, file, scope_mod)?;
    const is_placeholder = file.inputs.modules.is_placeholder(file.file);
    const text: []const u8 = if (is_placeholder) "" else file.hir.text[0..file.hir.written_text_end()];
    const embeds_function_source = file.inputs.options.embeds_function_source && !is_placeholder;
    const erased_type_ranges = if (embeds_function_source) file.finish_function_sources() else null;
    let positions = emit_mod.source_positions(text, emit_mod.compute_ecma_line_starts(text));
    if (!is_placeholder) {
        add_positions_in_known_evaluations(allocator, file, emit_mod, &positions)?;
    }
    const quoted = file.take_quoted_sources();
    positions.quoted_sources = quoted.sources;
    positions.quoted_source_text = quoted.text;

    const modules = file.inputs.modules;
    const owners = modules.owners_behind_import_calls(file.file);
    let files_named_without_load = file.fragment.find_files_named_without_load(owners);
    let write_idx: usize = 0;
    for (named of files_named_without_load.items) {
        if (!modules.requests_transitively(file.file, named)) {
            files_named_without_load.items[write_idx] = named;
            write_idx += 1;
        }
    }
    files_named_without_load.items.len = write_idx;
    const appended_texts = find_appended_texts(allocator, file)?;

    return file.make_module_fragment(
        roots.body,
        roots.data,
        positions,
        erased_type_ranges,
        appended_texts,
        false,
        files_named_without_load,
    );
}

pub fn emit_instance_allocation(lowering: auto, scope_mod: auto): ValueId {
    const own_file = lowering.file.file;
    const guard = lowering.file.ensure_variable(VariableKey.makeInstantiationState(own_file));
    const layout = scope_mod.instance_layout(lowering.file);
    const instance = lowering.builder.new_object(layout, [], null, []);
    const variable = lowering.file.ensure_variable(VariableKey.makeInstanceOf(own_file));
    lowering.builder.put_module_variable(variable, instance);
    const is_current = lowering.builder.boolean(true);
    lowering.builder.put_module_variable(guard, is_current);
    return instance;
}

pub fn emit_current_instance(lowering: auto, file: FileId): ValueId {
    const variable = lowering.file.ensure_variable(VariableKey.makeInstanceOf(file));
    return lowering.builder.get_module_variable(variable);
}

/// Those that have no instances: the link makes the instances of the others.
fn emit_instantiation_of_imported_files(lowering: auto) {
    const modules = lowering.file.inputs.modules;
    const own_file = lowering.file.file;
    let imported_buf: [64]FileId = undefined;
    let imported_len: usize = 0;
    for (request of modules.requests_of(lowering.file.make_file_module_ref(own_file))) {
        switch (request.target) {
            .File target => {
                if (target != own_file &&
                    modules.is_instantiated_ahead(target) &&
                    !modules.has_instances(target) &&
                    !modules.is_left_out(request.target))
                {
                    let seen = false;
                    let i: usize = 0;
                    while (i < imported_len) : (i += 1) {
                        if (imported_buf[i] == target) {
                            seen = true;
                            break;
                        }
                    }
                    if (!seen && imported_len < imported_buf.len) {
                        imported_buf[imported_len] = target;
                        imported_len += 1;
                    }
                }
            }
            else => {},
        }
    }
    let idx: usize = 0;
    while (idx < imported_len) : (idx += 1) {
        const target = lowering.file.reference_function(FunctionKey.makeInstantiation(imported_buf[idx]));
        lowering.builder.call_direct(target, []);
    }
}

fn emit_instantiation_of_own_file(lowering: auto) {
    const own_file = lowering.file.file;
    const state = lowering.file.ensure_variable(VariableKey.makeInstantiationState(own_file));
    const is_taken = lowering.builder.get_module_variable(state);
    const makes = lowering.create_block();
    const takes = lowering.create_block();
    const split = lowering.split_on_type(is_taken, TypeTable.UNDEFINED);
    lowering.builder.switch_to(split.taken);
    lowering.jump(makes);
    lowering.builder.switch_to(split.not_taken);
    const truthy = lowering.split_on_truthiness(split.not_taken_value);
    lowering.builder.switch_to(truthy.not_taken);
    lowering.jump(takes);
    lowering.builder.switch_to(truthy.taken);
    const undef = lowering.builder.@"undefined"();
    lowering.builder.put_module_variable(state, undef);
    lowering.jump(makes);
    lowering.continue_in(makes);
    const function = lowering.file.reference_function(FunctionKey.makeInstantiation(own_file));
    lowering.builder.call_direct(function, []);
    lowering.jump(takes);
    lowering.continue_in(takes);
    const taken_flag = lowering.builder.boolean(true);
    lowering.builder.put_module_variable(state, taken_flag);
}

pub fn lower_export_default(
    lowering: auto,
    statement: StmtId,
    expression: ExprId,
    scope_mod: auto,
    known_default: u32,
) {
    const value = if (name := lowering.file.default_export_name())
        lowering.lower_named_evaluation(expression, lowering.make_constant_property_name(lowering.file.text_key(name)))
    else
        lowering.lower_expression(expression);
    const symbol = lowering.file.bound.declared_symbol_export_expr(statement);
    scope_mod.initialize_binding(lowering, lowering.file.make_symbol_binding(symbol), known_default, value);
}
