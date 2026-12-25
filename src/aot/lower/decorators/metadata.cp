// Source: bun-v1.5.0 src/aot/lower/decorators/metadata.rs | Eco: decouple

pub const Atom = u32;
pub const BlockId = u32;
pub const ClassId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const SymbolId = u32;
pub const TypeNodeId = u32;
pub const ValueId = u32;

pub enum MetadataGlobal: u8 { Object, String, Number, Function, Boolean, Array, BigInt, Symbol, Promise }
pub enum DesignKey: u8 { Type, ParameterTypes, ReturnType }
pub enum BuiltinGlobalId: u8 { Object, String, Number, Function, Boolean, Array, BigInt, Symbol, Promise }
pub union(enum) MetadataBinding { Symbol: SymbolId, Arguments: u32, CommonJs: u32, Free: void }

pub struct MetadataRoot {
    binding: MetadataBinding,
    name: Atom,
    member: Atom,
    has_member: bool,
    global: MetadataGlobal?,
}

pub fn global_builtin(global: MetadataGlobal): BuiltinGlobalId {
    return switch (global) {
        .Object => .Object,
        .String => .String,
        .Number => .Number,
        .Function => .Function,
        .Boolean => .Boolean,
        .Array => .Array,
        .BigInt => .BigInt,
        .Symbol => .Symbol,
        .Promise => .Promise,
    };
}

pub fn emit_member_metadata(
    allocator: std.mem.Allocator,
    lowering: auto,
    cls_id: ClassId,
    member: MemberId,
    decorators: auto,
    meta_mod: auto,
)! {
    let entries = meta_mod.collect_member(allocator, lowering.file.hir, member)?;
    defer entries.deinit();
    for (entry of entries.items) {
        const val = switch (entry.value) {
            .Type metadata => serialize_metadata(allocator, lowering, cls_id, metadata, meta_mod)?,
            .Types types => serialize_metadata_array(allocator, lowering, cls_id, types.items, meta_mod)?,
        };
        decorators.push(emit_define_metadata(lowering, entry.key, val))?;
    }
}

pub fn emit_constructor_metadata(allocator: std.mem.Allocator, lowering: auto, cls_id: ClassId, ctor: FnId, meta_mod: auto): ValueId! {
    let parameters = meta_mod.collect_constructor(allocator, lowering.file.hir, cls_id, ctor)?;
    defer parameters.deinit();
    const serialized = serialize_metadata_array(allocator, lowering, cls_id, parameters.items, meta_mod)?;
    return emit_define_metadata(lowering, .ParameterTypes, serialized);
}

fn serialize_metadata(allocator: std.mem.Allocator, lowering: auto, cls_id: ClassId, metadata: auto, meta_mod: auto): ValueId! {
    switch (metadata.serialized()) {
        .Undefined => return lowering.builder.undefined_val(),
        .Global global => return emit_metadata_global(lowering, cls_id, global, meta_mod),
        .GuardedGlobal global => {
            const root = find_global_root(lowering, cls_id, global, meta_mod);
            return serialize_guarded_root(lowering, cls_id, root, meta_mod);
        }
        .GuardedName node => {
            if (root := find_type_name_root(lowering, node, meta_mod)) {
                return serialize_guarded_root(lowering, cls_id, root, meta_mod);
            }
            return emit_metadata_global(lowering, cls_id, .Object, meta_mod);
        }
        .GuardedQualifiedName node => return serialize_qualified_name(lowering, cls_id, node, meta_mod),
    }
}

fn serialize_metadata_array(allocator: std.mem.Allocator, lowering: auto, cls_id: ClassId, entries: auto, meta_mod: auto): ValueId! {
    let values = std.array_list.Managed(ValueId).init(allocator);
    defer values.deinit();
    for (entry of entries) values.append(serialize_metadata(allocator, lowering, cls_id, entry, meta_mod)?)?;
    return lowering.builder.new_array_anything(values.items);
}

fn emit_metadata_global(lowering: auto, cls_id: ClassId, global: MetadataGlobal, meta_mod: auto): ValueId {
    return read_metadata_root(lowering, find_global_root(lowering, cls_id, global, meta_mod), false);
}

fn serialize_guarded_root(lowering: auto, cls_id: ClassId, root: MetadataRoot, meta_mod: auto): ValueId {
    const use_object = lowering.create_block();
    lowering.branch_if_undefined(read_metadata_root(lowering, root, true), use_object);
    return join_metadata_value(lowering, cls_id, read_metadata_root(lowering, root, false), use_object, meta_mod);
}

fn serialize_qualified_name(lowering: auto, cls_id: ClassId, node: TypeNodeId, meta_mod: auto): ValueId {
    const names = meta_mod.entity_names(lowering.file.hir, node);
    const root_opt = find_type_name_root(lowering, node, meta_mod);
    if (root_opt == null) return emit_metadata_global(lowering, cls_id, .Object, meta_mod);
    const root = root_opt.?;
    const use_object = lowering.create_block();
    const total = names.len();
    let count: usize = 1;
    while (count <= total) : (count += 1) {
        lowering.branch_if_undefined(read_metadata_chain(lowering, root, names, count), use_object);
    }
    return join_metadata_value(lowering, cls_id, read_metadata_chain(lowering, root, names, total), use_object, meta_mod);
}

fn join_metadata_value(lowering: auto, cls_id: ClassId, val: ValueId, use_object: BlockId, meta_mod: auto): ValueId {
    const join = lowering.create_block();
    const result = lowering.builder.add_parameter(join, null);
    const val_args: [1]ValueId = [val];
    lowering.jump_with(join, val_args[0..]);
    lowering.continue_in(use_object);
    const obj_args: [1]ValueId = [emit_metadata_global(lowering, cls_id, .Object, meta_mod)];
    lowering.jump_with(join, obj_args[0..]);
    lowering.continue_in(join);
    return result;
}

fn read_metadata_chain(lowering: auto, root: MetadataRoot, names: auto, count: usize): ValueId {
    const hir = lowering.file.hir;
    let val = read_metadata_root(lowering, root, count == 1);
    let idx: usize = 1;
    while (idx < count) : (idx += 1) {
        val = lowering.emit_get_const(val, lowering.file.name_key(hir.nameAt(names.at(idx)).text));
    }
    return val;
}

fn read_metadata_root(lowering: auto, root: MetadataRoot, is_for_typeof: bool): ValueId {
    const val = read_metadata_binding(lowering, root, is_for_typeof);
    if (!root.has_member) return val;
    return lowering.emit_get_const(val, lowering.file.name_key(root.member));
}

fn read_metadata_binding(lowering: auto, root: MetadataRoot, is_for_typeof: bool): ValueId {
    switch (root.binding) {
        .Free => {
            const val = lowering.emit_free_name_get(root.name, is_for_typeof);
            if (global := root.global) return lowering.expect_builtin(val, global_builtin(global));
            return val;
        }
        .CommonJs variable => {
            if (is_for_typeof) return lowering.get_commonjs_variable_for_typeof(variable);
            return lowering.get_commonjs_variable(variable);
        }
        .Symbol sym => {
            if (is_for_typeof && is_unresolvable(lowering, sym)) return lowering.builder.undefined_val();
            return lowering.get_binding_without_expression(root.binding, root.name);
        }
        .Arguments => return lowering.get_binding_without_expression(root.binding, root.name),
    }
}

fn is_unresolvable(lowering: auto, sym: SymbolId): bool {
    return lowering.file.scopes.form(sym) == .NotAValue;
}

fn find_type_name_root(lowering: auto, node: TypeNodeId, meta_mod: auto): MetadataRoot? {
    const hir = lowering.file.hir;
    const found = meta_mod.find_type_name_reference(lowering.file.bound.runtime.implicit_references(), node);
    std.debug.assert(found != null);
    const info = found ?? return null;
    const first_name = meta_mod.entity_names(hir, node).at(0);
    return MetadataRoot{
        binding: info.binding,
        name: hir.nameAt(first_name).text,
        member: info.member,
        has_member: !info.member.is_none(),
        global: null,
    };
}

fn find_global_root(lowering: auto, cls_id: ClassId, global: MetadataGlobal, meta_mod: auto): MetadataRoot {
    const found = meta_mod.find_global_binding(lowering.file.bound.runtime.implicit_references(), cls_id, global);
    return MetadataRoot{
        binding: found ?? MetadataBinding{ Free: undefined },
        name: meta_mod.global_name(global),
        member: 0,
        has_member: false,
        global: global,
    };
}

fn emit_define_metadata(lowering: auto, key: DesignKey, val: ValueId): ValueId {
    const label_bytes: string = switch (key) {
        .Type => "design:type",
        .ParameterTypes => "design:paramtypes",
        .ReturnType => "design:returntype",
    };
    const label_val = lowering.builder.string(lowering.file.intern_bytes(label_bytes));
    const args: [2]ValueId = [label_val, val];
    return lowering.emit_builtin_call(.CompilerHelpersDefineMetadata, args[0..]);
}
