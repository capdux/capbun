// Source: bun-v1.5.0 src/aot/lower/module/facades.rs | Eco: decouple

pub const BlockId = u32;
pub const FileId = u32;
pub const FunctionId = u32;
pub const VariableId = u32;
pub const SyntheticExportId = u32;
pub const ModuleFailureId = u32;
pub const Atom = u32;

pub struct CheckedKey { export_id: SyntheticExportId, failure_id: ModuleFailureId? }
pub struct AskedExport { exporter: FileId, name: Atom }
pub struct RequestedImportInfo { request: AskedExport?, passed_by: FileId? }

fn declare_body(file: auto, key: auto, function_mod: auto) {
    file.declare_hidden_module_function(key, function_mod);
}

pub fn copy_name_off_object(lowering: auto, export_id: SyntheticExportId, copy: VariableId, commonjs_mod: auto): BlockId? {
    const modules = lowering.file.inputs.modules;
    const copied = modules.synthetic_export(export_id);
    if (!modules.commonjs().is_left_out_by_capture_of_executable(copied.module, copied.name)) return null;
    const obj = commonjs_mod.emit_module_value(lowering, copied.module) ?? return null;
    const found = lowering.create_block();
    const missing = lowering.create_block();
    lowering.go_on_if(lowering.builder.type_test_object(obj), true, missing);
    const name_val = lowering.builder.string(lowering.file.intern_atom(copied.name));
    lowering.go_on_if(lowering.emit_own_property_test(obj, name_val), true, missing);
    lowering.builder.put_module_variable(copy, lowering.emit_named_read(obj, copied.name));
    lowering.jump(found);
    lowering.continue_in(missing);
    return found;
}

pub fn go_on_where_no_mock_answers(lowering: auto, export_id: SyntheticExportId, written: auto, stations_mod: auto): BlockId {
    const asks_mocks = lowering.create_block();
    const fails = lowering.create_block();
    const passed = lowering.create_block();

    const importer = lowering.file.fragment.declare_module(lowering.file.file_module_ref(written.importer));
    const is_linked = lowering.builder.is_linked_below(importer, lowering.file.module_id());
    lowering.builder.branch_to(is_linked, asks_mocks, passed);
    lowering.continue_in(asks_mocks);

    let asked: AskedExport? = null;
    switch (written.kind) {
        .ExportMayBeAbsent info => {
            switch (info.exporter) {
                .File exporter_file => asked = AskedExport{ exporter: exporter_file, name: info.name },
                else => {}
            }
        }
        else => {}
    }

    const req = RequestedImportInfo{ request: asked, passed_by: written.importer };
    stations_mod.emit_behind_stations_for_check(lowering, export_id, req, fails);
    lowering.jump(passed);
    lowering.continue_in(fails);
    return passed;
}

pub fn declare_facade_body(file: auto, function_mod: auto) {
    if (file.inputs.modules.facade(file.file_module_ref(file.file)) != null) {
        declare_body(file, file.facade_body_key(), function_mod);
    }
}

pub fn declare_check_body(file: auto, function_mod: auto) {
    if (file.inputs.modules.checks_of(file.file).len > 0) {
        declare_body(file, file.check_body_key(), function_mod);
    }
}

pub fn lower_facade_body(file: auto, func_id: FunctionId, module_mod: auto) {
    const modules = file.inputs.modules;
    const own_file = file.file;
    let lowering = file.begin_function_lowering(func_id);
    const facade = lowering.file.fragment.declare_module(lowering.file.facade_module_ref(own_file));
    lowering.builder.evaluate_module(lowering.file.module_id(), facade, true, false);

    for (owner of modules.facade_dependencies(own_file)) {
        const owner_mod = lowering.file.fragment.declare_module(lowering.file.facade_module_ref(owner));
        lowering.builder.evaluate_module(owner_mod, facade, true, false);
    }

    for (export_id of modules.commonjs().copies(own_file)) {
        const copied = modules.synthetic_export(export_id);
        let skip = false;
        switch (copied.module) {
            .File owner_file => {
                if (modules.commonjs().has_capturing_facade(owner_file)
                    && !modules.commonjs().is_getter_that_no_loop_sees(copied.module, copied.name))
                {
                    skip = true;
                }
            }
            else => {}
        }
        if (skip) continue;
        if (val := lowering.read_name_at_link(copied.module, copied.name)) {
            lowering.builder.put_module_variable(lowering.file.ensure_copy_variable(export_id), val);
        }
    }
    module_mod.finish_body(move lowering, null);
}

pub fn lower_check_body(
    allocator: std.mem.Allocator,
    file: auto,
    func_id: FunctionId,
    module_mod: auto,
    commonjs_mod: auto,
    stations_mod: auto,
)! {
    const modules = file.inputs.modules;
    const own_file = file.file;
    let lowering = file.begin_function_lowering(func_id);
    let checked = std.AutoHashMap(CheckedKey, void).init(allocator);
    defer checked.deinit();

    const mocks_may_answer = modules.reaches_mock(own_file);
    for (entry of modules.checks_of(own_file)) {
        const export_id = entry.export_id;
        const failure = entry.failure_id;
        const written = modules.failure(failure);
        const importer_ref = lowering.file.file_module_ref(written.importer);
        const owner_ref = modules.synthetic_export(export_id).module;
        if (modules.is_left_out(importer_ref) || modules.is_left_out(owner_ref)) continue;
        if (exporter_ref := written.exporter()) {
            if (modules.is_left_out(exporter_ref)) continue;
        }
        const key = CheckedKey{ export_id: export_id, failure_id: if (mocks_may_answer) failure else null };
        if (checked.contains(key)) continue;
        checked.put(key, undefined)?;

        const copy = lowering.file.ensure_copy_variable(export_id);
        const split = lowering.split_on_absent(lowering.builder.get_module_variable(copy));
        lowering.builder.switch_to(split.taken);
        const found = copy_name_off_object(&lowering, export_id, copy, commonjs_mod);
        let passed: BlockId? = null;
        if (mocks_may_answer) passed = go_on_where_no_mock_answers(&lowering, export_id, written, stations_mod);
        lowering.builder.throw_module_failure(lowering.file.fragment.declare_module_failure(failure), false);
        lowering.builder.unreachable_inst();
        lowering.builder.switch_to(split.not_taken);
        if (next := found) { lowering.jump(next); lowering.continue_in(next); }
        if (next := passed) { lowering.jump(next); lowering.continue_in(next); }
    }
    module_mod.finish_body(move lowering, null);
}
