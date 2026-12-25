// Source: bun-v1.5.0 src/aot/lower/scope/environments.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_declared from "../../ir/declared.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const DeclaredType = ir_declared.DeclaredType;
pub const Mapped = ir_declared.Mapped;
pub const PositionFlags = ir_declared.PositionFlags;
pub const Field = ir_generated.Field;
pub const FieldFlags = ir_generated.FieldFlags;
pub const Layout = ir_generated.Layout;
pub const LayoutKind = ir_generated.LayoutKind;
pub const LayoutId = ir_ids.LayoutId;
pub const StringId = ir_ids.StringId;
pub const TypeId = ir_ids.TypeId;
pub const LayoutKey = ir_keys.LayoutKey;
pub const OpaqueKind = ir_types.OpaqueKind;
pub const Primitives = ir_types.Primitives;
pub const TypeTable = ir_types.TypeTable;

pub const Atom = u32;
pub const FileId = u32;
pub const ReexportPath = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;

pub struct ResolvedLinkEntry {
    path: ReexportPath,
    field: u32,
}

pub struct ResolvedWordEntry {
    holders: std.array_list.Managed(FileId),
    target_tag: u8,
    target_id: u32,
    field: u32,

    ~init() { _.holders.deinit(); }
}

pub struct WordFieldKey {
    path: ReexportPath,
    target_tag: u8,
    target_id: u32,
}

/// The fields after the layout of the file's module instance that its code has requested: the links that lead along a
/// path of files to the instance of the last one, and copies of the mock words that the instance of the last file of a
/// path holds for a module. A path begins with a module that the file itself requests.
pub struct ResolvedFields {
    links: std.array_list.Managed(ResolvedLinkEntry),
    words: std.array_list.Managed(ResolvedWordEntry),
    import_meta: u32? = null,
    fields_of_links: std.AutoHashMap(ReexportPath, u32),
    fields_of_words: std.AutoHashMap(WordFieldKey, u32),

    static fn init(allocator: std.mem.Allocator): ResolvedFields {
        return ResolvedFields{
            links: std.array_list.Managed(ResolvedLinkEntry).init(allocator),
            words: std.array_list.Managed(ResolvedWordEntry).init(allocator),
            import_meta: null,
            fields_of_links: std.AutoHashMap(ReexportPath, u32).init(allocator),
            fields_of_words: std.AutoHashMap(WordFieldKey, u32).init(allocator),
        };
    }

    ~init() {
        _.links.deinit();
        for (*w of _.words.items) {
            w.~init();
        }
        _.words.deinit();
        _.fields_of_links.deinit();
        _.fields_of_words.deinit();
    }

    fn is_used(): bool {
        return _.links.items.len > 0 || _.words.items.len > 0 || _.import_meta != null;
    }
}

pub fn environment_layout(
    allocator: std.mem.Allocator,
    file: auto,
    scope: ScopeId,
    dead_zone_mod: auto,
    class_mod: auto,
): LayoutId! {
    const layout = file.fragment.declare_layout(LayoutKey.makeEnvironment(file.file, scope));
    if (file.fragment.is_layout_defined(layout)) {
        return layout;
    }
    const bindings = file.scopes.environment_fields(scope);
    let copied = std.array_list.Managed(@TypeOf(bindings[0])).init(allocator);
    defer copied.deinit();
    for (b of bindings) {
        copied.append(b)?;
    }

    let fields = std.array_list.Managed(Field).init(allocator);
    errdefer fields.deinit();
    let index: usize = 0;
    while (index < copied.items.len) : (index += 1) {
        const field = create_environment_field(file, copied.items[index], index, dead_zone_mod, class_mod);
        fields.append(field)?;
    }

    if (!file.fragment.is_layout_defined(layout)) {
        const definition = file.make_environment_layout(
            LayoutKind.Environment,
            file.module_id(),
            fields,
            file.scopes.bindings_declared_in_front_of(scope),
        );
        file.fragment.define_layout(layout, definition);
    } else {
        fields.deinit();
    }
    return layout;
}

pub fn instance_layout(
    allocator: std.mem.Allocator,
    file: auto,
    dead_zone_mod: auto,
    class_mod: auto,
): LayoutId! {
    const key = LayoutKey.makeModuleInstance(file.file);
    const layout = file.fragment.declare_layout(key);
    if (file.fragment.is_layout_defined(layout)) {
        return layout;
    }
    const modules = file.inputs.modules;
    const fields_of_instance = modules.instance_layout(file.file).?;
    const scope = file.bound.scope_of_file_declaration(file.hir);
    let fields = std.array_list.Managed(Field).init(allocator);
    errdefer fields.deinit();

    for (symbol of fields_of_instance.exports()) {
        let field = create_environment_field(file, file.make_symbol_binding_ref(symbol), fields.items.len, dead_zone_mod, class_mod);
        field.flags = field.flags.without(FieldFlags.IS_REQUIRED);
        if (!field.flags.contains(FieldFlags.IS_IMMUTABLE) && file.is_replaceable(symbol)) {
            field.flags = field.flags.unionWith(FieldFlags.IS_REPLACEABLE);
        }
        let is_hoisted = false;
        for (it of file.scopes.hoisted_functions(scope)) {
            if (it.symbol == symbol) {
                is_hoisted = true;
                break;
            }
        }
        const stays_declared_function = field.flags.contains(FieldFlags.IS_IMMUTABLE) && is_hoisted;
        if (file.is_export_that_code_fills(symbol) && !stays_declared_function) {
            field.declared.ty = file.fragment.types.unionTypes(field.declared.ty, TypeTable.ABSENT);
        }
        fields.append(field)?;
    }

    for (target of fields_of_instance.links()) {
        fields.append(create_link_field(file, fields.items.len, target))?;
    }
    for (mock_item of fields_of_instance.mocks()) {
        * = mock_item;
        fields.append(create_word_field(file, fields.items.len))?;
    }

    const scope_field_idx: usize = fields_of_instance.field_of_scope();
    while (fields.items.len < scope_field_idx) {
        const ty = file.fragment.types.unionTypes(TypeTable.ANYTHING, TypeTable.ABSENT);
        fields.append(create_hidden_field(file, fields.items.len, ty))?;
    }

    let scope_ty = TypeTable.ABSENT;
    if (file.scopes.has_environment(scope)) {
        const env_layout = environment_layout(allocator, file, scope, dead_zone_mod, class_mod)?;
        scope_ty = file.fragment.types.intern_environment(env_layout);
    }
    fields.append(create_immutable_field(file, fields.items.len, scope_ty))?;

    for (path of fields_of_instance.reexports()) {
        const target = file.inputs.modules.path_step(path).target;
        fields.append(create_link_field(file, fields.items.len, target))?;
    }

    if (!file.fragment.is_layout_defined(layout)) {
        const definition = file.make_environment_layout(
            LayoutKind.Environment,
            file.module_id(),
            fields,
            0,
        );
        file.fragment.define_layout(layout, definition);
    } else {
        fields.deinit();
    }
    return layout;
}

fn create_link_field(file: auto, index: usize, target: FileId): Field {
    const linked = file.fragment.declare_layout(LayoutKey.makeModuleInstance(target));
    const ty = file.fragment.types.intern_environment(linked);
    return create_immutable_field(file, index, ty);
}

fn create_word_field(file: auto, index: usize): Field {
    return create_immutable_field(file, index, TypeTable.ANYTHING);
}

fn create_immutable_field(file: auto, index: usize, ty: TypeId): Field {
    let field = create_hidden_field(file, index, ty);
    field.flags = field.flags.unionWith(FieldFlags.IS_IMMUTABLE);
    return field;
}

fn count_instance_fields(file: auto): usize {
    const fields = file.inputs.modules.instance_layout(file.file).?;
    const resolved = file.resolved_fields.links.items.len + file.resolved_fields.words.items.len;
    const import_meta: usize = if (file.resolved_fields.import_meta != null) 1 else 0;
    return usize(fields.field_of_scope()) + 1 + fields.reexports().len + resolved + import_meta;
}

pub fn ensure_import_meta_field(
    allocator: std.mem.Allocator,
    file: auto,
    dead_zone_mod: auto,
    class_mod: auto,
): u32! {
    if (field := file.resolved_fields.import_meta) {
        return field;
    }
    const layout = instance_layout(allocator, file, dead_zone_mod, class_mod)?;
    const ty = file.fragment.types.unionTypes(TypeTable.ANYTHING, TypeTable.ABSENT);
    const hidden = create_hidden_field(file, count_instance_fields(file), ty);
    const field = file.fragment.add_layout_field(layout, hidden);
    file.resolved_fields.import_meta = field;
    return field;
}

pub fn ensure_link_along(
    allocator: std.mem.Allocator,
    file: auto,
    path_slice: []const FileId,
    dead_zone_mod: auto,
    class_mod: auto,
): u32! {
    const modules = file.inputs.modules;
    const path = modules.intern_path(path_slice).?;
    if (field := modules.field_of_path(file.file, path)) {
        return field;
    }
    if (known := file.resolved_fields.fields_of_links.get(path)) {
        return known;
    }
    const layout = instance_layout(allocator, file, dead_zone_mod, class_mod)?;
    const target = modules.path_step(path).target;
    const link_field = create_link_field(file, count_instance_fields(file), target);
    const field = file.fragment.add_layout_field(layout, link_field);
    file.resolved_fields.fields_of_links.put(path, field)?;
    file.resolved_fields.links.append(ResolvedLinkEntry{
        path: path,
        field: field,
    })?;
    return field;
}

/// The field that holds the mock of `target` for the last file of `path`. An empty path means the file itself.
pub fn ensure_mock_word(
    allocator: std.mem.Allocator,
    file: auto,
    path_slice: []const FileId,
    target: auto,
    dead_zone_mod: auto,
    class_mod: auto,
): u32?! {
    const modules = file.inputs.modules;
    const holder = if (path_slice.len > 0) path_slice[path_slice.len - 1] else file.file;
    const holder_layout = modules.instance_layout(holder) ?? return null;
    const of_holder = holder_layout.field_of_mock(target) ?? return null;
    const known_path = modules.intern_path(path_slice) ?? return of_holder;

    const key = WordFieldKey{
        path: known_path,
        target_tag: target.tag_id(),
        target_id: target.raw_id(),
    };
    if (known := file.resolved_fields.fields_of_words.get(key)) {
        return known;
    }
    const layout = instance_layout(allocator, file, dead_zone_mod, class_mod)?;
    const word_field = create_word_field(file, count_instance_fields(file));
    const field = file.fragment.add_layout_field(layout, word_field);
    file.resolved_fields.fields_of_words.put(key, field)?;

    let holders = std.array_list.Managed(FileId).init(allocator);
    errdefer holders.deinit();
    for (f of path_slice) {
        holders.append(f)?;
    }
    file.resolved_fields.words.append(ResolvedWordEntry{
        holders: holders,
        target_tag: target.tag_id(),
        target_id: target.raw_id(),
        field: field,
    })?;
    return field;
}

fn create_hidden_field(file: auto, index: usize, ty: TypeId): Field {
    let buf: [32]u8 = undefined;
    const label_bytes = std.fmt.bufPrint(&buf, "{d}", .{index}) catch "0";
    const label = file.intern_bytes(label_bytes);
    const key = file.fragment.intern_engine_private_name(label);
    return Field{
        key: key,
        declared: DeclaredType.from_compiler(ty),
        flags: FieldFlags.empty(),
        variable_name: null,
    };
}

pub fn stored_position(file: auto, binding: auto, class_mod: auto): DeclaredType {
    const symbol = switch (binding) {
        .Symbol s => s,
        .Slot s => return slot_position(file, s.scope, s.slot, class_mod),
    };
    if (file.inputs.modules.holder(file.file, symbol) != null || file.is_replaceable(symbol)) {
        return DeclaredType.untyped();
    }
    const position = file.binding_position(symbol);
    const path = file.builtins.of_symbol(symbol);
    return expect_builtin_path(file, position, path);
}

pub fn location_position(
    file: auto,
    binding: auto,
    dead_zone_mod: auto,
    class_mod: auto,
): DeclaredType {
    let position = stored_position(file, binding, class_mod);
    switch (binding) {
        .Symbol id => {
            if (file.holds_prototype_of_maker(id)) {
                position = DeclaredType.untyped();
            } else if (position.ty == TypeTable.ANYTHING && file.inputs.modules.holder(file.file, id) == null) {
                position = file.compute_inferred_position_sym(file.file, id);
            }
        }
        else => {},
    }
    if (dead_zone_mod.has_dead_zone(file, binding)) {
        position.ty = file.fragment.types.unionTypes(position.ty, TypeTable.ABSENT);
    }
    return position;
}

/// Whether an outer scope's environment holds the binding.
fn is_held_by_outer_scope(file: auto, binding: auto): bool {
    const declaring_opt: ScopeId? = switch (binding) {
        .Symbol symbol => file.bound.symbol_scope_opt(symbol),
        .Slot s => s.scope,
    };
    const declaring = declaring_opt ?? return false;
    const placement = file.scopes.placement(binding) ?? return false;
    return switch (placement.storage) {
        .Field f => f.scope != declaring,
        else => false,
    };
}

pub fn is_listed_at_allocation(file: auto, binding: auto, dead_zone_mod: auto): bool {
    if (dead_zone_mod.has_dead_zone(file, binding) || is_held_by_outer_scope(file, binding)) return false;
    return switch (binding) {
        .Symbol symbol => switch (file.bound.initial_state(symbol)) {
            .Uninitialized => false,
            .Undefined => true,
            .Initialized => is_simple_parameter(file, symbol),
        },
        .Slot s => switch (s.slot) {
            .Class => false,
            else => true,
        },
    };
}

fn is_simple_parameter(file: auto, symbol: SymbolId): bool {
    const bound = file.bound;
    if (bound.binding_kind(symbol) != .Parameter) {
        return false;
    }
    const scope = bound.symbol_scope(symbol);
    return switch (bound.scope_kind(scope)) {
        .Fn function => bound.has_simple_parameter_list(file.hir, function),
        else => false,
    };
}

fn create_environment_field(
    file: auto,
    binding: auto,
    index: usize,
    dead_zone_mod: auto,
    class_mod: auto,
): Field {
    let buf: [32]u8 = undefined;
    const label_bytes = std.fmt.bufPrint(&buf, "{d}", .{index}) catch "0";
    const label = file.intern_bytes(label_bytes);
    const key = file.fragment.intern_engine_private_name(label);
    const placement_opt = file.scopes.placement(binding);
    let flags = FieldFlags.empty();
    if (is_listed_at_allocation(file, binding, dead_zone_mod)) {
        flags = flags.unionWith(FieldFlags.IS_REQUIRED);
    }
    if (placement := placement_opt) {
        if (placement.is_immutable) {
            flags = flags.unionWith(FieldFlags.IS_IMMUTABLE);
        }
    }
    const declared = location_position(file, binding, dead_zone_mod, class_mod);
    return Field{
        key: key,
        declared: mark_variable_of_module(file, binding, declared),
        flags: flags,
        variable_name: written_name(file, binding),
    };
}

pub fn mark_variable_of_module(file: auto, binding: auto, declared_in: DeclaredType): DeclaredType {
    let declared = declared_in;
    const symbol = switch (binding) {
        .Symbol s => s,
        else => return declared,
    };
    const file_scope = file.bound.scope_of_file_declaration(file.hir);
    const scope = file.bound.symbol_scope_opt(symbol) ?? file_scope;
    if (scope == file_scope && file.inputs.modules.kind(file.file) == .SourceText) {
        declared.flags = declared.flags.unionWith(PositionFlags.IS_VARIABLE_OF_MODULE);
    }
    return declared;
}

pub fn written_name(file: auto, binding: auto): StringId? {
    return switch (binding) {
        .Symbol symbol => blk: {
            const name = file.bound.symbol(symbol).name;
            if (name == 0) {
                break :blk null;
            }
            if (short := file.short_binding_name(file.make_symbol_binding(symbol))) {
                break :blk short;
            }
            break :blk file.intern_atom(name);
        },
        .Slot s => switch (s.slot) {
            .This => file.intern_bytes("this"),
            .Arguments => file.intern_bytes("arguments"),
            else => null,
        },
    };
}

fn slot_position(file: auto, scope: ScopeId, slot: auto, class_mod: auto): DeclaredType {
    return switch (slot) {
        .This => this_position(file, scope, class_mod),
        .NewTarget, .ArgumentsBinding, .TemplateObject => DeclaredType.untyped(),
        .Callee => DeclaredType.from_compiler(TypeTable.FUNCTION),
        .CommonJs variable => blk: {
            if (variable == .Exports) {
                if (pos := own_exports_position(file)) {
                    break :blk pos;
                }
            }
            const path = file.builtins.commonjs_variable(variable);
            break :blk expect_builtin_path(file, DeclaredType.untyped(), path);
        },
        .ModuleInstance => blk: {
            const layout = file.fragment.declare_layout(LayoutKey.makeModuleInstance(file.file));
            break :blk DeclaredType.from_compiler(file.fragment.types.intern_environment(layout));
        },
        .Class cls_slot => switch (cls_slot) {
            .DecoratorState, .PrivateMethod => DeclaredType.untyped(),
            .ClassObject => blk: {
                const cls_id = switch (file.bound.scope_kind(scope)) {
                    .Class c => c,
                    else => unreachable,
                };
                break :blk file.class_object_position(cls_id);
            },
            .ClassToken, .TokenOfMorePrivateNames => DeclaredType.from_compiler(file.fragment.types.intern_opaque(OpaqueKind.ClassToken)),
            .ComputedKey => DeclaredType.from_compiler(file.fragment.types.unionTypes(TypeTable.STRING, TypeTable.SYMBOL)),
            .StaticField member => blk: {
                const cls_id = switch (file.bound.scope_kind(scope)) {
                    .Class c => c,
                    else => unreachable,
                };
                break :blk class_mod.static_field_position(file, cls_id, member);
            },
        },
        else => DeclaredType.from_compiler(TypeTable.OBJECT),
    };
}

fn own_exports_position(file: auto): DeclaredType? {
    const layout = file.module_exports_layout(file.file) ?? return null;
    const exports = Mapped.expected(file.fragment.types.intern_layout(layout));
    return DeclaredType.new(exports, null, PositionFlags.empty());
}

fn converted_this_position(file: auto, entry: DeclaredType): DeclaredType {
    const objects = file.fragment.types.without_primitives(entry.ty, Primitives.ALL);
    if (objects == TypeTable.OBJECT || objects == TypeTable.NEVER) {
        return DeclaredType.from_compiler(TypeTable.OBJECT);
    }
    const mapped = if (entry.is_expected()) Mapped.expected(objects) else Mapped.checked(objects);
    return DeclaredType.new(mapped, entry.site, PositionFlags.empty());
}

fn expect_builtin_path(file: auto, position: DeclaredType, path_opt: auto): DeclaredType {
    const path = path_opt ?? return position;
    if (!path.is_constant_unless_written_or_stronger()) {
        return position;
    }
    const is_expected = position.is_expected();
    if (!is_expected && position.ty != TypeTable.ANYTHING) {
        return position;
    }
    let builtin_ty: TypeId? = null;
    if (path.id == BuiltinId.ModuleObjectExports) {
        if (exports := own_exports_position(file)) {
            builtin_ty = exports.ty;
        }
    }
    if (builtin_ty == null) {
        builtin_ty = file.fragment.types.intern_value_of_builtin(path.id);
    }
    const resolved_ty = builtin_ty ?? return position;
    const expected = if (is_expected)
        file.fragment.types.unionTypes(position.ty, resolved_ty)
    else
        resolved_ty;
    return DeclaredType.new(Mapped.expected(expected), position.site, position.flags);
}

fn this_position(file: auto, scope: ScopeId, class_mod: auto): DeclaredType {
    const bound = file.bound;
    return switch (bound.scope_kind(scope)) {
        .Fn function => blk: {
            const position = file.function_positions(function).this_type;
            if (bound.is_strict_scope(scope)) {
                break :blk position;
            }
            break :blk converted_this_position(file, position);
        },
        .FieldInitializer member => blk: {
            const cls_id = bound.member_class(member).?;
            const is_static = file.hir.memberAt(member).flags.contains(.STATIC);
            if (!is_static && class_mod.is_called_by_evaluated_text(file, cls_id)) {
                break :blk DeclaredType.untyped();
            }
            break :blk file.class_this_type_for(file.file, cls_id, member);
        },
        .File => own_exports_position(file) ?? DeclaredType.untyped(),
        else => DeclaredType.untyped(),
    };
}
