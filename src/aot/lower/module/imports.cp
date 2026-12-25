// Source: bun-v1.5.0 src/aot/lower/module/imports.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const ImportPhase = ir_generated.ImportPhase;
pub const ModuleKind = ir_generated.ModuleKind;
pub const BlockId = ir_ids.BlockId;
pub const LayoutId = ir_ids.LayoutId;
pub const ModuleId = ir_ids.ModuleId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;
pub const LayoutKey = ir_keys.LayoutKey;
pub const VariableKey = ir_keys.VariableKey;
pub const TypeTable = ir_types.TypeTable;

pub const Atom = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const ImportId = u32;
pub const SymbolId = u32;
pub const SyntheticExportId = u32;

/// `word` is the namespace object of the mock, `exports` the object that holds the mock's exports. Code in `unmocked`
/// sees the module itself.
pub struct MockSplit {
    word: ValueId,
    exports: ValueId,
    mocked: BlockId,
    unmocked: BlockId,
}

pub struct WrittenImport {
    file: FileId,
    name: Atom,
}

pub struct FileIdList {
    items: std.array_list.Managed(FileId),
    static fn init(allocator: std.mem.Allocator): FileIdList {
        return FileIdList{
            items: std.array_list.Managed(FileId).init(allocator),
        };
    }
    ~init() { _.items.deinit(); }
}

/// What a read of an imported name requests: the module that the statement names and the name there; the file that
/// exports the namespace object if the name is a member of one; and the files on the path to that object.
pub struct RequestedImport {
    request: WrittenImport? = null,
    passed_by: FileId? = null,
    holders: []const FileId,
    static fn by_statement(request: WrittenImport?): RequestedImport {
        let empty: [0]FileId = undefined;
        return RequestedImport{
            request: request,
            passed_by: null,
            holders: empty[0..0],
        };
    }
    /// The files from the one that the statement of `reader` names to `target`; none if they are not known. Only a reader
    /// with instances has links.
    fn find_path_to(allocator: std.mem.Allocator, modules: auto, reader: FileId, target: FileId): FileIdList! {
        let out = FileIdList.init(allocator);
        if (modules.has_instances(reader)) {
            if (req := _.request) {
                if (path := modules.find_path_to_module(req.file, req.name, target)) {
                    out.items.appendSlice(_.holders)?;
                    out.items.appendSlice(path)?;
                }
            }
        }
        return move out;
    }
    /// The files from the one that the statement of `reader` names to `module`, or to the file that requests it if it is
    /// not a file of the program.
    fn find_path_to_namespace(allocator: std.mem.Allocator, modules: auto, reader: FileId, module_ref: auto): FileIdList! {
        switch (module_ref) {
            .File target => return _.find_path_to(allocator, modules, reader, target),
            else => {},
        }
        let out = FileIdList.init(allocator);
        if (modules.has_instances(reader)) {
            if (req := _.request) {
                if (rest := modules.find_module_holders(req.file, req.name, module_ref)) {
                    out.items.appendSlice(_.holders)?;
                    out.items.appendSlice(rest)?;
                }
            }
        }
        return move out;
    }
}

pub enum ReadWithoutMockKind {
    Binding,
    SyntheticMember,
}

pub struct ReadWithoutMock {
    kind: ReadWithoutMockKind,
    name: StringId = 0,
    has_path: bool = false,
    path_id: BuiltinId = BuiltinId.Object,
    path_mutability: u8 = 0,
    export_id: SyntheticExportId = 0,
    access: ExprId = 0,
    static fn makeBinding(name: StringId, path_opt: auto): ReadWithoutMock {
        if (path := path_opt) {
            return ReadWithoutMock{
                kind: .Binding,
                name: name,
                has_path: true,
                path_id: path.id,
                path_mutability: @intFromEnum(path.mutability),
            };
        }
        return ReadWithoutMock{
            kind: .Binding,
            name: name,
            has_path: false,
        };
    }
    static fn makeSyntheticMember(export_id: SyntheticExportId, access: ExprId): ReadWithoutMock {
        return ReadWithoutMock{
            kind: .SyntheticMember,
            export_id: export_id,
            access: access,
        };
    }
}

pub enum SyntheticVarKind {
    Key,
    Value,
}

pub struct SyntheticVarResult {
    kind: SyntheticVarKind,
    key: VariableKey = VariableKey.makeModuleExports(0),
    value: ValueId = 0,
}

pub fn get_import(allocator: std.mem.Allocator, lowering: auto, symbol: SymbolId, mods: auto): ValueId! {
    if (constant := lowering.file.find_data_variable_read(symbol)) { return lowering.emit_constant(constant); }
    const file = lowering.file;
    const binding = file.inputs.modules.import_binding(file.file, symbol);
    switch (binding) {
        .BuiltinMember => {
            const path_opt = file.builtins.of_symbol(symbol);
            const variable = file.ensure_variable(imported_copy_key(file, symbol));
            const value = lowering.builder.get_module_variable(variable);
            if (path := path_opt) {
                switch (path.mutability) {
                    .AlwaysLocked, .ConstantUnlessWritten => {
                        return lowering.expect_builtin(value, mods.table.canonical_id(path.id));
                    }
                    .ChangesOnItsOwn => return value,
                }
            }
            return value;
        }
        else => {},
    }
    const local_name = file.bound.symbol(symbol).name;
    const name = file.intern_symbol_binding_name(symbol, local_name);
    const path_opt = file.builtins.of_symbol(symbol);
    const asked = find_written_import(file, symbol, mods);
    return emit_import_binding_asked(allocator, lowering, binding, name, path_opt, asked, mods);
}

pub fn lower_import(lowering: auto, import_id: ImportId, mods: auto) {
    const file = lowering.file;
    lower_import_decl(lowering, mods.decl_import_namespace(import_id), mods);
    lower_import_decl(lowering, mods.decl_import_default(import_id), mods);
    const named = file.hir.importAt(import_id).named;
    for (spec of named) { lower_import_decl(lowering, mods.decl_import_spec(spec), mods); }
}

fn lower_import_decl(lowering: auto, declaration: auto, mods: auto) {
    const file = lowering.file;
    const symbol_opt = file.bound.declared_symbol(declaration);
    if (symbol_opt == null) return;
    const symbol = symbol_opt.?;
    const key = imported_copy_key(file, symbol);
    const modules = file.inputs.modules;
    let value_opt: ValueId? = null;
    switch (modules.import_binding(file.file, symbol)) {
        .BuiltinMember bm => {
            const object = lowering.builder.builtin(bm.holder, false);
            value_opt = emit_named_read(lowering, object, bm.name, mods);
        }
        .Builtin object_id => {
            if (is_exported_variable(file, key)) {
                value_opt = emit_builtin_import(lowering, object_id, null, mods);
            } else if (mods.table.entry(object_id).is_added_at_first_read) {
                * = emit_export_read(lowering, object_id, mods);
                return;
            } else { return; }
        }
        .CapturedBuiltin cb => {
            if (mods.table.entry(cb.member).is_added_at_first_read) {
                const variable = file.ensure_variable(VariableKey.makeSyntheticExport(cb.export_id));
                * = lowering.builder.get_module_variable(variable);
            }
            return;
        }
        else => { return; }
    }
    if (val := value_opt) {
        const variable = file.ensure_variable(key);
        lowering.builder.put_module_variable(variable, val);
    }
}

pub fn emit_variable_read(lowering: auto, key: VariableKey, name: StringId): ValueId {
    const variable = lowering.file.ensure_variable(key);
    const value = lowering.builder.get_module_variable(variable);
    return lowering.builder.check_initialized(value, name);
}

pub fn emit_exported_variable_read(
    lowering: auto,
    symbol: auto,
    name: StringId,
    path_opt: ([]const FileId)?,
    mods: auto,
): ValueId {
    const modules = lowering.file.inputs.modules;
    const exporter = modules.instance_layout(symbol.file);
    let field_opt: u32? = null;
    if (fields := exporter) { field_opt = fields.field_of_export(symbol.id); }
    if (field_opt == null) { return emit_variable_read(lowering, VariableKey.makeSymbol(symbol), name); }
    const field = field_opt.?;
    const has_path = path_opt != null && modules.has_instances(lowering.file.file);
    if (!has_path) { return emit_current_variable_read(lowering, symbol, field, name); }
    const instance = emit_linked_instance(lowering, symbol.file, path_opt.?, mods);
    const key = LayoutKey.makeModuleInstance(symbol.file);
    const layout = lowering.file.fragment.declare_layout(key);
    const value = lowering.builder.get_environment_field(instance, layout, field);
    return lowering.builder.check_initialized(value, name);
}

/// Reads an exported variable of the latest instance of its file, which has none before it is loaded. The guard is
/// undefined until then.
fn emit_current_variable_read(lowering: auto, symbol: auto, field: u32, name: StringId): ValueId {
    const guard_key = VariableKey.makeInstantiationState(symbol.file);
    const guard = lowering.file.ensure_variable(guard_key);
    const state = lowering.builder.get_module_variable(guard);
    const result = lowering.builder.create_variable(null);
    const join = lowering.create_block();
    const split = lowering.split_on_type(state, TypeTable.UNDEFINED);
    lowering.builder.switch_to(split.taken);
    const absent = lowering.builder.absent();
    lowering.builder.write_variable(result, absent);
    lowering.jump(join);
    lowering.builder.switch_to(split.not_taken);
    const instance = lowering.emit_current_instance(symbol.file);
    const layout_key = LayoutKey.makeModuleInstance(symbol.file);
    const layout = lowering.file.fragment.declare_layout(layout_key);
    const value = lowering.builder.get_environment_field(instance, layout, field);
    lowering.builder.write_variable(result, value);
    lowering.jump(join);
    lowering.continue_in(join);
    const read_val = lowering.builder.read_variable(result);
    return lowering.builder.check_initialized(read_val, name);
}

/// The instance of `target` that the instance of this code is linked to: by its own link, or along `path`, the
/// files from the one that the statement names to `target`.
fn emit_linked_instance(lowering: auto, target: FileId, path: []const FileId, mods: auto): ValueId {
    const own_instance = lowering.get_module_instance();
    if (target == lowering.file.file) { return own_instance; }
    const single_target: [1]FileId = [ target ];
    const field: u32 = if (path.len > 0 && path[path.len - 1] == target)
        lowering.file.ensure_link_along(path)
    else
        lowering.file.ensure_link_along(single_target[0..]);
    const own_layout = mods.scope.instance_layout(lowering.file);
    return lowering.builder.get_environment_field(own_instance, own_layout, field);
}

/// The namespace object of the instance of `target` that the instance of this code is linked to.
pub fn emit_linked_namespace(
    lowering: auto,
    target: FileId,
    phase: ImportPhase,
    path: []const FileId,
    mods: auto,
): ValueId {
    const modules = lowering.file.inputs.modules;
    const fields = modules.instance_layout(target).?;
    const field = fields.field_of_namespace(phase);
    const instance = emit_linked_instance(lowering, target, path, mods);
    const layout_key = LayoutKey.makeModuleInstance(target);
    const layout = lowering.file.fragment.declare_layout(layout_key);
    const made = lowering.builder.get_environment_field(instance, layout, field);
    const result = lowering.builder.create_variable(null);
    const first_use = lowering.create_unlikely_block();
    const join = lowering.create_block();
    const split = lowering.split_on_type(made, TypeTable.ABSENT);
    lowering.builder.switch_to(split.not_taken);
    lowering.builder.write_variable(result, split.not_taken_value);
    lowering.jump(join);
    lowering.builder.switch_to(split.taken);
    lowering.jump(first_use);
    lowering.continue_in(first_use);
    const mod_id = lowering.file.fragment.declare_module(modules.makeFileModuleRef(target));
    const object = lowering.builder.instance_namespace(instance, layout, mod_id, phase);
    lowering.builder.write_variable(result, object);
    lowering.jump(join);
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

/// The `import.meta` of the instance of this code.
pub fn emit_instance_import_meta(lowering: auto, mods: auto): ValueId {
    const field = lowering.file.ensure_import_meta_field();
    const instance = lowering.get_module_instance();
    const layout = mods.scope.instance_layout(lowering.file);
    const made = lowering.builder.get_environment_field(instance, layout, field);
    const result = lowering.builder.create_variable(null);
    const first_use = lowering.create_unlikely_block();
    const join = lowering.create_block();
    const split = lowering.split_on_type(made, TypeTable.ABSENT);
    lowering.builder.switch_to(split.not_taken);
    lowering.builder.write_variable(result, split.not_taken_value);
    lowering.jump(join);
    lowering.builder.switch_to(split.taken);
    lowering.jump(first_use);
    lowering.continue_in(first_use);
    const mod_id = lowering.file.module_id();
    const object = lowering.builder.instance_import_meta(instance, layout, mod_id);
    lowering.builder.put_environment_field(instance, layout, field, object);
    lowering.builder.write_variable(result, object);
    lowering.jump(join);
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

/// Splits on whether the instance of this code, or the instance at the end of `path`, sees a mock of `target`.
pub fn split_on_mock(lowering: auto, path: []const FileId, target: auto, mods: auto): MockSplit? {
    const field_opt = lowering.file.ensure_mock_word(path, target);
    if (field_opt == null) return null;
    const own_instance = lowering.get_module_instance();
    const own_layout = mods.scope.instance_layout(lowering.file);
    const word_raw = lowering.builder.get_environment_field(own_instance, own_layout, field_opt.?);
    const mocked = lowering.create_block();
    const unmocked = lowering.create_block();
    const split1 = lowering.split_on_type(word_raw, TypeTable.UNDEFINED);
    lowering.builder.switch_to(split1.taken);
    lowering.jump(unmocked);
    lowering.builder.switch_to(split1.not_taken);
    const word = split1.not_taken_value;
    const exports_raw = lowering.builder.linked_mock(word);
    const split2 = lowering.split_on_type(exports_raw, TypeTable.UNDEFINED);
    lowering.builder.switch_to(split2.taken);
    lowering.jump(unmocked);
    lowering.builder.switch_to(split2.not_taken);
    lowering.jump(mocked);
    return MockSplit{
        word: word,
        exports: split2.not_taken_value,
        mocked: mocked,
        unmocked: unmocked,
    };
}

fn find_synthetic_variable(lowering: auto, export_id: SyntheticExportId, mods: auto): SyntheticVarResult {
    const modules = lowering.file.inputs.modules;
    const synthetic = modules.synthetic_export(export_id);
    switch (modules.shape(synthetic.module)) {
        .AsToday, .EsModule => {
            return SyntheticVarResult{
                kind: .Key,
                key: VariableKey.makeSyntheticExport(export_id),
            };
        }
        .Names, .Value => {},
    }
    if (modules.settled(synthetic.module, synthetic.name)) {
        if (val := mods.commonjs.read_imported_name(lowering, synthetic.module, synthetic.name, mods)) {
            return SyntheticVarResult{
                kind: .Value,
                value: val,
            };
        }
    }
    return SyntheticVarResult{
        kind: .Key,
        key: VariableKey.makeCopy(export_id),
    };
}

fn emit_synthetic_read(lowering: auto, export_id: SyntheticExportId, name: StringId, mods: auto): ValueId {
    const may_stay_empty = lowering.file.inputs.modules.commonjs().may_stay_empty(export_id);
    const found = find_synthetic_variable(lowering, export_id, mods);
    if (found.kind == .Value) return found.value;
    if (may_stay_empty) { return emit_read_of_copy_that_may_stay_empty(lowering, found.key); }
    return emit_variable_read(lowering, found.key, name);
}

fn emit_read_of_copy_that_may_stay_empty(lowering: auto, key: VariableKey): ValueId {
    const variable = lowering.file.ensure_variable(key);
    const value = lowering.builder.get_module_variable(variable);
    const result = lowering.builder.create_variable(null);
    const join = lowering.create_block();
    const split = lowering.split_on_type(value, TypeTable.ABSENT);
    lowering.builder.switch_to(split.taken);
    const undef = lowering.builder.@"undefined"();
    lowering.builder.write_variable(result, undef);
    lowering.jump(join);
    lowering.builder.switch_to(split.not_taken);
    lowering.builder.write_variable(result, split.not_taken_value);
    lowering.jump(join);
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

fn emit_synthetic_member_read(allocator: std.mem.Allocator, lowering: auto, export_id: SyntheticExportId, access: ExprId, mods: auto): ValueId! {
    const found = find_synthetic_variable(lowering, export_id, mods);
    if (found.kind == .Value) return found.value;
    const variable = lowering.file.ensure_variable(found.key);
    const value = lowering.builder.get_module_variable(variable);
    const result = lowering.builder.create_variable(null);
    const join = lowering.create_block();
    const split = lowering.split_on_type(value, TypeTable.ABSENT);
    lowering.builder.switch_to(split.taken);
    let fallback: ValueId = undefined;
    if (pair := lowering.file.hir.member_key(access)) {
        switch (pair.key) {
            .Name name => {
                const namespace = lower_namespace_receiver(allocator, lowering, pair.object, mods)?;
                fallback = emit_named_read(lowering, namespace, name, mods);
            }
            else => { fallback = lowering.builder.@"undefined"(); }
        }
    } else { fallback = lowering.builder.@"undefined"(); }
    lowering.builder.write_variable(result, fallback);
    lowering.jump(join);
    lowering.builder.switch_to(split.not_taken);
    lowering.builder.write_variable(result, split.not_taken_value);
    lowering.jump(join);
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

/// The namespace object of `module`, which the last one of `holders` requests.
fn emit_namespace_below(
    allocator: std.mem.Allocator,
    lowering: auto,
    holders: []const FileId,
    module_ref: auto,
    phase: ImportPhase,
    mods: auto,
): ValueId! {
    let path = FileIdList.init(allocator);
    path.items.appendSlice(holders)?;
    switch (module_ref) {
        .File target => { path.items.append(target)?; }
        else => {},
    }
    return emit_module_namespace(lowering, module_ref, phase, path.items.items, mods);
}

/// `path` leads to a file, as for a variable that the file declares, and to the file that requests another module.
fn emit_module_namespace(
    lowering: auto,
    module_ref: auto,
    phase: ImportPhase,
    path: []const FileId,
    mods: auto,
): ValueId {
    const modules = lowering.file.inputs.modules;
    switch (module_ref) {
        .File target => {
            if (modules.has_instances(lowering.file.file)) {
                return emit_namespace_through_instance(lowering, target, phase, path, mods);
            }
        }
        else => {},
    }
    if (phase == ImportPhase.Evaluation && modules.is_absent_module(module_ref)) {
        if (object := emit_absent_module_namespace(lowering, path, module_ref, mods)) { return object; }
    }
    if (phase == ImportPhase.Evaluation && modules.is_made_by_mocks_alone(module_ref)) {
        return emit_current_mock_namespace(lowering, module_ref);
    }
    if (phase == ImportPhase.Evaluation && path.len == 0) {
        if (object := emit_namespace_found_by_loader(lowering, module_ref, mods)) { return object; }
    }
    let mocked_file: FileId? = null;
    switch (module_ref) {
        .File file_id => {
            if (phase == ImportPhase.Evaluation && holds_mock_in_variable(modules, file_id)) { mocked_file = file_id; }
        }
        else => {},
    }
    let mocked_built_in = mods.none_runtime_module();
    switch (module_ref) {
        .Runtime built_in => {
            if (phase == ImportPhase.Evaluation) {
                const reader = lowering.file.file;
                const is_code_of_bun = modules.kind(reader) == ModuleKind.RuntimeSource || modules.is_library(reader);
                if (!is_code_of_bun && modules.is_named_by_mock(module_ref)) { mocked_built_in = built_in; }
            }
        }
        else => {},
    }
    let effective = module_ref;
    if (fac := modules.facade(module_ref)) { effective = fac; }
    const mod_id = lowering.file.fragment.declare_module(effective);
    if (built_in := mocked_built_in) {
        if (modules.has_instances(lowering.file.file)) { return emit_built_in_namespace(lowering, path, built_in, mods); }
        const result = lowering.builder.create_variable(null);
        const join = lowering.create_block();
        const key = VariableKey.makeMockOfRuntimeModule(built_in);
        const variable = lowering.file.ensure_variable(key);
        const word = lowering.builder.get_module_variable(variable);
        const split = lowering.split_on_type(word, TypeTable.ABSENT);
        lowering.builder.switch_to(split.taken);
        const obj_unmocked = lowering.builder.module_namespace(mod_id, phase, false, false);
        lowering.builder.write_variable(result, obj_unmocked);
        lowering.jump(join);
        lowering.builder.switch_to(split.not_taken);
        const importer = lowering.file.module_id();
        const obj_mocked = lowering.builder.namespace_seen_by(mod_id, importer, importer);
        lowering.builder.write_variable(result, obj_mocked);
        lowering.jump(join);
        lowering.continue_in(join);
        return lowering.builder.read_variable(result);
    }
    if (mocked := mocked_file) {
        const importer = lowering.file.module_id();
        return emit_namespace_behind_mock(lowering, mocked, mod_id, importer, mods);
    }
    return lowering.builder.module_namespace(mod_id, phase, false, false);
}

fn emit_namespace_found_by_loader(lowering: auto, module_ref: auto, mods: auto): ValueId? {
    const fields_opt = lowering.file.inputs.modules.instance_layout(lowering.file.file);
    if (fields_opt == null) return null;
    let found_field: u32? = null;
    for (entry of fields_opt.?.fields_found_by_loader()) {
        if (mods.module_ref_eql(entry.module, module_ref)) {
            found_field = entry.field;
            break;
        }
    }
    if (found_field == null) return null;
    const instance = lowering.get_module_instance();
    const layout = mods.scope.instance_layout(lowering.file);
    const made = lowering.builder.get_environment_field(instance, layout, found_field.?);
    const result = lowering.builder.create_variable(null);
    const first_use = lowering.create_unlikely_block();
    const join = lowering.create_block();
    const split = lowering.split_on_type(made, TypeTable.ABSENT);
    lowering.builder.switch_to(split.not_taken);
    lowering.builder.write_variable(result, split.not_taken_value);
    lowering.jump(join);
    lowering.builder.switch_to(split.taken);
    lowering.jump(first_use);
    lowering.continue_in(first_use);
    const id = lowering.file.fragment.declare_module(module_ref);
    const object = lowering.builder.module_namespace(id, ImportPhase.Evaluation, false, false);
    lowering.builder.write_variable(result, object);
    lowering.jump(join);
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

pub fn store_namespaces_found_by_loader(lowering: auto, mods: auto) {
    const fields_opt = lowering.file.inputs.modules.instance_layout(lowering.file.file);
    if (fields_opt == null) return;
    for (entry of fields_opt.?.fields_found_by_loader()) {
        const id = lowering.file.fragment.declare_module(entry.module);
        const object = lowering.builder.module_namespace(id, ImportPhase.Evaluation, false, false);
        const instance = lowering.get_module_instance();
        const layout = mods.scope.instance_layout(lowering.file);
        lowering.builder.put_environment_field(instance, layout, entry.field, object);
    }
}

fn emit_current_mock_namespace(lowering: auto, module_ref: auto): ValueId {
    const specifier = switch (module_ref) {
        .External ext => ext.specifier,
        else => unreachable,
    };
    const id = lowering.file.fragment.declare_module(module_ref);
    const referrer = lowering.file.module_id();
    const spec_str = lowering.file.intern_atom(specifier);
    return lowering.builder.require_module(id, referrer, spec_str, null, false);
}

/// The namespace object of the mock that the instance at the end of `holders` is linked to.
fn emit_absent_module_namespace(lowering: auto, holders: []const FileId, module_ref: auto, mods: auto): ValueId? {
    if (!lowering.file.inputs.modules.has_instances(lowering.file.file)) { return null; }
    const field_opt = lowering.file.ensure_mock_word(holders, module_ref);
    if (field_opt == null) return null;
    const own_instance = lowering.get_module_instance();
    const own_layout = mods.scope.instance_layout(lowering.file);
    const word = lowering.builder.get_environment_field(own_instance, own_layout, field_opt.?);
    const result = lowering.builder.create_variable(null);
    const join = lowering.create_block();
    const split = lowering.split_on_type(word, TypeTable.UNDEFINED);
    lowering.builder.switch_to(split.not_taken);
    lowering.builder.write_variable(result, split.not_taken_value);
    lowering.jump(join);
    lowering.builder.switch_to(split.taken);
    const object: ValueId = if (lowering.file.inputs.modules.is_made_by_mocks_alone(module_ref))
        emit_current_mock_namespace(lowering, module_ref)
    else blk: {
        const id = lowering.file.fragment.declare_module(module_ref);
        break :blk lowering.builder.module_namespace(id, ImportPhase.Evaluation, false, false);
    };
    lowering.builder.write_variable(result, object);
    lowering.jump(join);
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

/// The namespace object of a built-in module that a mock may name, as the instance at the end of `holders` sees it.
pub fn emit_built_in_namespace(lowering: auto, holders: []const FileId, built_in: auto, mods: auto): ValueId {
    const target = lowering.file.inputs.modules.makeRuntimeModuleRef(built_in);
    const mod_id = lowering.file.fragment.declare_module(target);
    const phase = ImportPhase.Evaluation;
    if (mock := split_on_mock(lowering, holders, target, mods)) {
        const result = lowering.builder.create_variable(null);
        const join = lowering.create_block();
        lowering.continue_in(mock.mocked);
        lowering.builder.write_variable(result, mock.word);
        lowering.jump(join);
        lowering.continue_in(mock.unmocked);
        const object = lowering.builder.module_namespace(mod_id, phase, true, false);
        lowering.builder.write_variable(result, object);
        lowering.jump(join);
        lowering.continue_in(join);
        return lowering.builder.read_variable(result);
    }
    const importer = lowering.file.module_id();
    return lowering.builder.namespace_seen_by(mod_id, importer, importer);
}

fn emit_namespace_through_instance(
    lowering: auto,
    target: FileId,
    phase: ImportPhase,
    path: []const FileId,
    mods: auto,
): ValueId {
    const modules = lowering.file.inputs.modules;
    let empty_holders: [0]FileId = undefined;
    const holders: []const FileId = if (path.len > 0) path[0 .. path.len - 1] else empty_holders[0..0];
    const mock_opt: MockSplit? = switch (phase) {
        .Evaluation => split_on_mock(lowering, holders, modules.makeFileModuleRef(target), mods),
        .Defer => null,
    };
    const sees_itself = mock_opt != null;
    if (mock := mock_opt) {
        const result = lowering.builder.create_variable(null);
        const join = lowering.create_block();
        lowering.continue_in(mock.mocked);
        lowering.builder.write_variable(result, mock.word);
        lowering.jump(join);
        lowering.continue_in(mock.unmocked);
        const object = emit_unmocked_instance_namespace(lowering, target, phase, path, sees_itself, mods);
        lowering.builder.write_variable(result, object);
        lowering.jump(join);
        lowering.continue_in(join);
        return lowering.builder.read_variable(result);
    }
    return emit_unmocked_instance_namespace(lowering, target, phase, path, sees_itself, mods);
}

fn emit_unmocked_instance_namespace(
    lowering: auto,
    target: FileId,
    phase: ImportPhase,
    path: []const FileId,
    sees_itself: bool,
    mods: auto,
): ValueId {
    const modules = lowering.file.inputs.modules;
    if (modules.has_instances(target)) { return emit_linked_namespace(lowering, target, phase, path, mods); }
    const file_mod = modules.makeFileModuleRef(target);
    let effective = file_mod;
    if (fac := modules.facade(file_mod)) { effective = fac; }
    const mod_id = lowering.file.fragment.declare_module(effective);
    return lowering.builder.module_namespace(mod_id, phase, sees_itself, false);
}

pub fn emit_namespace_asked_by_name(lowering: auto, module_ref: auto, mods: auto): ValueId {
    let mocked_file: FileId? = null;
    switch (module_ref) {
        .File file_id => {
            if (holds_mock_in_variable(lowering.file.inputs.modules, file_id)) { mocked_file = file_id; }
        }
        else => {},
    }
    const mod_id = lowering.file.fragment.declare_module(module_ref);
    if (mocked := mocked_file) { return emit_namespace_behind_mock(lowering, mocked, mod_id, null, mods); }
    return lowering.builder.module_namespace(mod_id, ImportPhase.Evaluation, false, false);
}

fn emit_namespace_behind_mock(
    lowering: auto,
    mocked: FileId,
    mod_id: ModuleId,
    importer_opt: ModuleId?,
    mods: auto,
): ValueId {
    const phase = ImportPhase.Evaluation;
    const result = lowering.builder.create_variable(null);
    const join = lowering.create_block();
    const variable = lowering.file.ensure_variable(VariableKey.makeMockOf(mocked));
    const mock = lowering.builder.get_module_variable(variable);
    const split = lowering.split_on_type(mock, TypeTable.ABSENT);
    lowering.builder.switch_to(split.taken);
    const unmocked_obj = lowering.builder.module_namespace(mod_id, phase, false, false);
    lowering.builder.write_variable(result, unmocked_obj);
    lowering.jump(join);
    lowering.builder.switch_to(split.not_taken);
    if (importer := importer_opt) {
        const target = lowering.file.fragment.declare_module(lowering.file.inputs.modules.makeFileModuleRef(mocked));
        const sees_mock = lowering.builder.sees_mock_of(target, importer, importer, false);
        const of_mock = lowering.create_block();
        const own = lowering.create_block();
        lowering.builder.branch(sees_mock, mods.edge_to(of_mock), mods.edge_to(own));
        lowering.continue_in(own);
        const own_obj = lowering.builder.module_namespace(mod_id, phase, true, false);
        lowering.builder.write_variable(result, own_obj);
        lowering.jump(join);
        lowering.continue_in(of_mock);
    }
    const final_obj: ValueId = if (importer := importer_opt)
        lowering.builder.namespace_seen_by(mod_id, importer, importer)
    else
        lowering.builder.module_namespace(mod_id, phase, false, true);
    lowering.builder.write_variable(result, final_obj);
    lowering.jump(join);
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

pub fn emit_named_read(lowering: auto, object: ValueId, name: Atom, mods: auto): ValueId {
    const key = lowering.file.name_key(name);
    return lowering.emit_get(object, mods.make_constant_property_name(key));
}

pub fn emit_builtin_import(lowering: auto, id: BuiltinId, path_opt: auto, mods: auto): ValueId {
    if (path := path_opt) {
        switch (path.mutability) {
            .AlwaysLocked => {
                if (mods.table.is_legal_builtin_constant(path.id)) { return lowering.builder.builtin(path.id, false); }
                return emit_export_read(lowering, id, mods);
            }
            .ChangesOnItsOwn => return emit_export_read(lowering, id, mods),
            .ConstantUnlessWritten => {
                const value = emit_export_read(lowering, id, mods);
                return lowering.expect_builtin(value, mods.table.canonical_id(id));
            }
        }
    }
    const value = emit_export_read(lowering, id, mods);
    return lowering.expect_builtin(value, mods.table.canonical_id(id));
}

fn emit_export_read(lowering: auto, id: BuiltinId, mods: auto): ValueId {
    const entry = mods.table.entry(id);
    if (entry.module == null) {
        if (holder := entry.holder) {
            const object = lowering.builder.builtin(holder, false);
            const key = text_key_of_name(lowering.file, entry.name, mods);
            return lowering.builder.prop_get(object, key, false, false);
        }
    }
    return lowering.builder.builtin(id, false);
}

pub fn lower_namespace_receiver(allocator: std.mem.Allocator, lowering: auto, object: ExprId, mods: auto): ValueId! {
    const file = lowering.file;
    const name = file.hir.skip_type_assertions(object);
    const is_ident = file.hir.isIdent(name);
    let binding = mods.local_import_binding();
    if (is_ident) {
        switch (file.bound.binding(name)) {
            .Symbol symbol => { binding = file.inputs.modules.import_binding(file.file, symbol); }
            else => {},
        }
    } else {
        if (mb := file.inputs.modules.member_binding(file.file, name)) {
            switch (mb) {
                .Namespace => { binding = mb; }
                else => {},
            }
        }
    }
    const is_member = !is_ident;
    switch (binding) {
        .Namespace ns => {
            if (file.inputs.modules.is_left_out(ns.module)) { return lowering.builder.@"undefined"(); }
            if (is_member) {
                let holders = find_object_holders(allocator, file, object, ns.module, mods)?;
                return emit_namespace_below(allocator, lowering, holders.items.items, ns.module, ns.phase, mods);
            }
        }
        else => {},
    }
    if (view := mods.commonjs.find_view(file, name)) {
        switch (view) {
            .Namespace mod_ref => {
                let holders = find_object_holders(allocator, file, object, mod_ref, mods)?;
                return emit_namespace_below(allocator, lowering, holders.items.items, mod_ref, ImportPhase.Evaluation, mods);
            }
            .Exports => {},
        }
    }
    return lowering.lower_expression(object);
}

pub fn lower_namespace_member(allocator: std.mem.Allocator, lowering: auto, access: ExprId, mods: auto): (ValueId?)! {
    const file = lowering.file;
    const binding_opt = file.inputs.modules.member_binding(file.file, access);
    if (binding_opt == null) return null;
    const binding = binding_opt.?;
    const written_on = file.inputs.modules.find_module_accessed(file.file, access);
    const pair_opt = file.hir.member_key(access);
    let asked_req: WrittenImport? = null;
    if (mod_ref := written_on) {
        if (pair := pair_opt) {
            switch (mod_ref) {
                .File mod_file => {
                    switch (pair.key) {
                        .Name n => {
                            asked_req = WrittenImport{ file: mod_file, name: n };
                        }
                        else => {},
                    }
                }
                else => {},
            }
        }
    }
    let name: StringId = undefined;
    if (pair := pair_opt) {
        switch (pair.key) {
            .Name n => {
                switch (binding) {
                    .Variable variable => { name = file.intern_name_of_variable(variable, n); }
                    else => { name = file.intern_atom(n); }
                }
            }
            else => {
                std.debug.assert(false);
                return null;
            }
        }
    } else {
        std.debug.assert(false);
        return null;
    }
    let path_opt = mods.none_builtin_path();
    if (resolved := file.builtins.of_expr(access)) {
        switch (resolved) {
            .Builtin p => { path_opt = p; }
            .DynamicGlobal, .Intrinsic => {},
        }
    }
    const position = file.hir.exprAt(access).pos;
    const handed_on_by = find_file_that_hands_on_object(lowering, access, mods);
    let holders = FileIdList.init(allocator);
    if (mod_ref := written_on) {
        if (pair := pair_opt) {
            let found = find_object_holders(allocator, file, pair.object, mod_ref, mods)?;
            holders.items.appendSlice(found.items.items)?;
        }
    }
    const asked = RequestedImport{
        request: asked_req,
        passed_by: handed_on_by,
        holders: holders.items.items,
    };
    mods.commonjs.check_member_root(lowering, access, mods);
    lowering.set_position(position);
    const modules = lowering.file.inputs.modules;
    const bound_by = if (modules.is_member_of_import(lowering.file.file, access))
        mods.bound_by_statement()
    else
        mods.bound_by_call();
    switch (binding) {
        .Synthetic export_id => {
            if (!modules.synthetic_export(export_id).is_known_member) {
                const read = ReadWithoutMock.makeSyntheticMember(export_id, access);
                return emit_behind_mocks(allocator, lowering, binding, asked, bound_by, read, mods)?;
            }
        }
        else => {},
    }
    const read = ReadWithoutMock.makeBinding(name, path_opt);
    return emit_behind_mocks(allocator, lowering, binding, asked, bound_by, read, mods)?;
}

fn find_file_that_hands_on_object(lowering: auto, access: ExprId, mods: auto): FileId? {
    const file = lowering.file;
    const pair_opt = file.hir.member_key(access);
    if (pair_opt == null) return null;
    const object = file.hir.skip_type_assertions(pair_opt.?.object);
    if (file.hir.isIdent(object)) {
        switch (file.bound.binding(object)) {
            .Symbol symbol => {
                if (written := find_written_import(file, symbol, mods)) { return written.file; }
                return null;
            }
            else => {},
        }
    }
    if (accessed := file.inputs.modules.find_module_accessed(file.file, object)) {
        return switch (accessed) {
            .File holder => holder,
            else => null,
        };
    }
    return null;
}

pub fn holds_mock_in_variable(modules: auto, file_id: FileId): bool {
    return modules.holds_mock_in_variable(file_id);
}

fn find_written_import(file: auto, symbol: SymbolId, mods: auto): WrittenImport? {
    const decls = file.bound.symbol(symbol).decls;
    if (decls.len != 1) return null;
    let import_id: ImportId = 0;
    let name: Atom = 0;
    switch (decls[0]) {
        .ImportSpec specifier => {
            const spec = file.hir.importSpecAt(specifier);
            import_id = spec.import_id;
            name = spec.imported;
        }
        .ImportDefault imp => {
            import_id = imp;
            name = mods.known.default;
        }
        else => return null,
    }
    const site = mods.import_site_kind_import(import_id);
    if (answer := file.inputs.modules.find_site_answer(file.file, site)) {
        switch (answer) {
            .Module mod_ref => {
                return switch (mod_ref) {
                    .File mod_file => WrittenImport{ file: mod_file, name: name },
                    else => null,
                };
            }
            else => return null,
        }
    }
    return null;
}

pub fn emit_import_binding(
    allocator: std.mem.Allocator,
    lowering: auto,
    binding: auto,
    name: StringId,
    path_opt: auto,
    mods: auto,
): ValueId! { return emit_import_binding_asked(allocator, lowering, binding, name, path_opt, null, mods); }

pub fn emit_import_binding_asked(
    allocator: std.mem.Allocator,
    lowering: auto,
    binding: auto,
    name: StringId,
    path_opt: auto,
    asked_opt: WrittenImport?,
    mods: auto,
): ValueId! {
    const read = ReadWithoutMock.makeBinding(name, path_opt);
    const asked = RequestedImport.by_statement(asked_opt);
    return emit_behind_mocks(allocator, lowering, binding, asked, mods.bound_by_statement(), read, mods);
}

pub fn emit_binding_asked_by_call(
    allocator: std.mem.Allocator,
    lowering: auto,
    binding: auto,
    name: StringId,
    asked_opt: WrittenImport?,
    mods: auto,
): ValueId! {
    const read = ReadWithoutMock.makeBinding(name, mods.none_builtin_path());
    const asked = RequestedImport.by_statement(asked_opt);
    return emit_behind_mocks(allocator, lowering, binding, asked, mods.bound_by_call(), read, mods);
}

fn emit_read_without_mock(
    allocator: std.mem.Allocator,
    lowering: auto,
    binding: auto,
    asked: RequestedImport,
    bound_by: auto,
    read: ReadWithoutMock,
    mods: auto,
): ValueId! {
    return switch (read.kind) {
        .Binding => emit_unmocked_binding(allocator, lowering, binding, asked, bound_by, read, mods),
        .SyntheticMember => emit_synthetic_member_read(allocator, lowering, read.export_id, read.access, mods),
    };
}

fn emit_behind_mocks(
    allocator: std.mem.Allocator,
    lowering: auto,
    binding: auto,
    asked: RequestedImport,
    bound_by: auto,
    read: ReadWithoutMock,
    mods: auto,
): ValueId! {
    const modules = lowering.file.inputs.modules;
    switch (binding) {
        .Namespace ns => {
            if (ns.phase == ImportPhase.Evaluation) {
                switch (ns.module) {
                    .File target => {
                        if (req := asked.request) {
                            if (req.file != target && holds_mock_in_variable(modules, target)) {
                                let path = FileIdList.init(allocator);
                                path.items.appendSlice(asked.holders)?;
                                path.items.append(req.file)?;
                                const holder_ref = modules.makeFileModuleRef(req.file);
                                const holder = emit_module_namespace(lowering, holder_ref, ImportPhase.Evaluation, path.items.items, mods);
                                return emit_named_read(lowering, holder, req.name, mods);
                            }
                        }
                    }
                    else => {},
                }
            }
        }
        else => {},
    }
    return mods.test_run_ways.emit_behind_stations(
        allocator,
        lowering,
        binding,
        asked,
        bound_by,
        read,
        mods,
    );
}

pub fn emit_unmocked_binding(
    allocator: std.mem.Allocator,
    lowering: auto,
    binding: auto,
    asked: RequestedImport,
    bound_by: auto,
    read: ReadWithoutMock,
    mods: auto,
): ValueId! {
    const modules = lowering.file.inputs.modules;
    const reader = lowering.file.file;
    switch (binding) {
        .Variable symbol => {
            if (mods.is_bound_by_statement(bound_by)) {
                let files = asked.find_path_to(allocator, modules, reader, symbol.file)?;
                return emit_exported_variable_read(lowering, symbol, read.name, files.items.items, mods);
            }
            return emit_exported_variable_read(lowering, symbol, read.name, null, mods);
        }
        .Synthetic export_id => { return emit_synthetic_read(lowering, export_id, read.name, mods); }
        .Namespace ns => {
            let files = asked.find_path_to_namespace(allocator, modules, reader, ns.module)?;
            return emit_module_namespace(lowering, ns.module, ns.phase, files.items.items, mods);
        }
        .Builtin id => {
            if (read.has_path) {
                const path = mods.make_builtin_path(read.path_id, read.path_mutability);
                return emit_builtin_import(lowering, id, path, mods);
            }
            return emit_builtin_import(lowering, id, mods.none_builtin_path(), mods);
        }
        .CapturedBuiltin cb => {
            const value = emit_variable_read(lowering, VariableKey.makeSyntheticExport(cb.export_id), read.name);
            if (read.has_path && mods.is_mutability_changes_on_its_own(read.path_mutability)) { return value; }
            return lowering.expect_builtin(value, mods.table.canonical_id(cb.member));
        }
        .BuiltinMember bm => {
            const object = lowering.builder.builtin(bm.holder, false);
            return emit_named_read(lowering, object, bm.name, mods);
        }
        .NamespaceRead nr => {
            let files = asked.find_path_to_namespace(allocator, modules, reader, nr.module)?;
            const namespace = emit_module_namespace(lowering, nr.module, ImportPhase.Evaluation, files.items.items, mods);
            return emit_named_read(lowering, namespace, nr.name, mods);
        }
        .Exports exp => {
            if (val := mods.commonjs.emit_module_value(lowering, exp.module, mods)) { return val; }
            return lowering.builder.boolean(true);
        }
        .Unbound => return lowering.builder.@"undefined"(),
        .Unused, .Local => {
            std.debug.assert(false);
            return lowering.builder.@"undefined"();
        }
    }
}

/// The files by which a statement reaches the request of `module`, whose namespace object `object` evaluates to. None
/// are needed if the file itself requests it.
fn find_object_holders(allocator: std.mem.Allocator, file: auto, object_expr: ExprId, module_ref: auto, mods: auto): FileIdList! {
    const modules = file.inputs.modules;
    if (!modules.has_instances(file.file)) { return FileIdList.init(allocator); }
    let out = FileIdList.init(allocator);
    const object = file.hir.skip_type_assertions(object_expr);
    let handled_ident = false;
    if (file.hir.isIdent(object)) {
        switch (file.bound.binding(object)) {
            .Symbol symbol => {
                handled_ident = true;
                if (written := find_written_import(file, symbol, mods)) {
                    if (found := modules.find_module_holders(written.file, written.name, module_ref)) {
                        out.items.appendSlice(found)?;
                    }
                }
            }
            else => {},
        }
    }
    if (!handled_ident) {
        if (accessed := modules.find_module_accessed(file.file, object)) {
            switch (accessed) {
                .File holder => {
                    if (pair := file.hir.member_key(object)) {
                        switch (pair.key) {
                            .Name name => {
                                let outer = find_object_holders(allocator, file, pair.object, modules.makeFileModuleRef(holder), mods)?;
                                if (rest := modules.find_module_holders(holder, name, module_ref)) {
                                    out.items.appendSlice(outer.items.items)?;
                                    out.items.appendSlice(rest)?;
                                }
                            }
                            else => {},
                        }
                    }
                }
                else => {},
            }
        }
    }
    return move out;
}

pub fn may_be_answered_by_mock(file: auto, symbol: SymbolId, mods: auto): bool {
    const modules = file.inputs.modules;
    const asked = find_written_import(file, symbol, mods);
    const binding = modules.import_binding(file.file, symbol);
    const end = mods.test_run_ways.find_what_binding_leads_to(modules, binding);
    const kept = file.modules.borrow_kept_between_ways();
    if (start := asked) {
        const way = mods.test_run_ways.find_way_to_declaration(modules, kept, file.file, start);
        if (mods.test_run_ways.has_station(way)) return true;
    }
    if (start := end) {
        const way = mods.test_run_ways.find_way_to_declaration(modules, kept, file.file, start);
        if (mods.test_run_ways.has_station(way)) return true;
    }
    return false;
}

pub fn imported_copy_key(file: auto, symbol: SymbolId): VariableKey {
    return VariableKey.makeSymbolParts(file.file, symbol);
}

pub fn is_exported_variable(file: auto, key: VariableKey): bool {
    for (export_item of file.inputs.modules.exports(file.file)) {
        switch (export_item.binding) {
            .Variable symbol => { if (VariableKey.makeSymbol(symbol).eql(key)) return true; }
            else => {},
        }
    }
    return false;
}

pub fn text_key_of_name(file: auto, name: auto, mods: auto): PropertyKeyId {
    std.debug.assert(!mods.table.is_symbol_name(name));
    const text = file.intern_bytes(mods.table.text_of_name(name));
    return file.text_key(text);
}
