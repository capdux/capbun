// Source: bun-v1.5.0 src/aot/lower/class/fields.rs | Eco: decouple

import ir_declared from "../../ir/declared.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";

pub const DeclaredType = ir_declared.DeclaredType;
pub const Field = ir_generated.Field;
pub const FieldFlags = ir_generated.FieldFlags;
pub const FunctionFlags = ir_generated.FunctionFlags;
pub const FunctionKind = ir_generated.FunctionKind;
pub const OperandKind = ir_generated.OperandKind;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const ValueId = ir_ids.ValueId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const TypeTable = ir_types.TypeTable;

pub const ClassId = u32;
pub const FileId = u32;
pub const MemberId = u32;
pub const ParamId = u32;
pub const PrivateNameId = u32;

pub union(enum) FieldPropertyName {
    Constant: PropertyKeyId,
    Computed: ValueId,
}

pub union(enum) FieldTarget {
    Property: FieldPropertyName,
    Private: PrivateNameId,
}

pub enum FieldSemantics: u8 {
    Define,
    Assign,
}

pub fn static_field_position(file: auto, cls_id: ClassId, member: MemberId): DeclaredType {
    const written = written_static_field_position(file, cls_id, member);
    const starts_undefined = file.hir.memberAt(member).init == null;
    return if (starts_undefined) file.add_undefined(written) else written;
}

fn written_static_field_position(file: auto, cls_id: ClassId, member: MemberId): DeclaredType {
    const shape = file.queries.class_shape(file.own_class(cls_id));
    const entry_idx = file.get_or_build_class_member_entry(cls_id, member, shape);
    if (idx := entry_idx) {
        const entry = shape.members[idx];
        return file.create_written_position(entry.types);
    }
    return member_annotation_position(file, member);
}

pub fn member_field_position(
    file: auto,
    cls_id: ClassId,
    member: MemberId,
    class_mod: auto,
    layouts_mod: auto,
): DeclaredType {
    const hir = file.hir;
    if (hir.memberAt(member).flags.contains(.STATIC)) {
        return static_field_position(file, cls_id, member);
    }
    const layout = switch (hir.runtime_member_key(member)) {
        .Private => file.layout_of_private_storage(cls_id, member),
        .Name, .Computed, .None => file.own_class_layout(cls_id),
    };
    if (class_mod.is_auto_accessor(hir, member)) {
        const storage_layout = file.layout_of_private_storage(cls_id, member);
        const field_opt = layouts_mod.own_fields(file, storage_layout).find_accessor_storage(member);
        if (field := field_opt) {
            return file.field_position(storage_layout, field);
        }
        return member_annotation_position(file, member);
    }
    if (field := find_named_field(file, layout, member, layouts_mod)) {
        return file.field_position(layout, field);
    }
    return member_annotation_position(file, member);
}

fn find_named_field(
    file: auto,
    layout: LayoutId,
    member: MemberId,
    layouts_mod: auto,
): u32? {
    const key = switch (file.hir.runtime_member_key(member)) {
        .Name name => file.name_key(name),
        .Private => blk: {
            const name = file.bound.private_name_of_member(member) ?? return null;
            break :blk layouts_mod.private_key(file, layout, name);
        },
        .Computed, .None => return null,
    };
    return file.find_field(layout, key);
}

fn member_annotation_position(file: auto, member: MemberId): DeclaredType {
    if (annotation := file.hir.memberAt(member).ty) {
        return file.annotation_position(annotation);
    }
    return DeclaredType.untyped();
}

pub fn private_state_fields(
    allocator: std.mem.Allocator,
    file: auto,
    layout: LayoutId,
    home: FileId,
    owner: auto,
    layouts_mod: auto,
): std.array_list.Managed(Field)! {
    let out = std.array_list.Managed(Field).init(allocator);
    errdefer out.deinit();
    const inputs = file.inputs;
    const files = file.queries.files();
    const states_opt = inputs.known_helpers.private_states(files, inputs.modules, home);
    const states = states_opt ?? return out;
    for (state of states.states_of_owner(owner)) {
        const key = layouts_mod.private_state_key(file, layout, home, state.symbol);
        out.append(Field{
            key: key,
            declared: DeclaredType.untyped(),
            flags: FieldFlags.IS_PRIVATE.unionWith(FieldFlags.IS_HIDDEN),
            variable_name: null,
        })?;
    }
    return out;
}

pub fn lower_initializer(
    file: auto,
    function: FunctionId,
    cls_id: ClassId,
    side: auto,
    class_mod: auto,
    layouts_mod: auto,
    fn_mod: auto,
) {
    const plan = file.class_plan(cls_id);
    const elements = switch (side) {
        .Static => plan.static_elements,
        .Instance => plan.instance_elements,
    };
    let lowering = file.begin_function(function);
    let receiver = lowering.builder.this_value().?;
    if (lowering.builder.function().kind != FunctionKind.Initializer) {
        const split = lowering.split_on_type(receiver, TypeTable.OBJECT);
        lowering.builder.switch_to(split.not_taken);
        const undef = lowering.builder.@"undefined"();
        lowering.emit_return(undef, null);
        lowering.builder.switch_to(split.taken);
        receiver = split.taken_value;
    } else {
        receiver = lowering.claim_operand_kind(receiver, OperandKind.Object);
    }
    for (element of elements) {
        emit_class_element(&lowering, cls_id, element, receiver, class_mod, layouts_mod, fn_mod);
    }
    const undef = lowering.builder.@"undefined"();
    lowering.emit_return(undef, null);
    lowering.finish();
}

pub fn is_called_by_evaluated_text(file: auto, cls_id: ClassId, class_mod: auto): bool {
    const evals = file.bound.runtime.eval_scopes();
    if (evals.len == 0 || !class_mod.is_derived_class(file.hir, cls_id)) {
        return false;
    }
    const constructor = file.class_plan(cls_id).constructor ?? return false;
    for (entry of evals) {
        const owner = file.scopes.lexical_owner(entry.eval.scope);
        if (file.bound.code_unit(owner).isFunction(constructor)) {
            return true;
        }
    }
    return false;
}

pub fn declare_initializer(
    file: auto,
    cls_id: ClassId,
    side: auto,
    class_mod: auto,
    fn_mod: auto,
): FunctionId {
    const reference = file.own_class(cls_id);
    const key = switch (side) {
        .Static => FunctionKey.makeStaticInitializer(reference),
        .Instance => FunctionKey.makeInstanceInitializer(reference),
    };
    let kind: FunctionKind = FunctionKind.Initializer;
    let this_type = DeclaredType.untyped();
    switch (side) {
        .Static => {
            kind = FunctionKind.Initializer;
            this_type = DeclaredType.from_compiler(TypeTable.FUNCTION);
        }
        .Instance => {
            if (is_called_by_evaluated_text(file, cls_id, class_mod)) {
                kind = FunctionKind.Method;
                this_type = DeclaredType.untyped();
            } else {
                kind = FunctionKind.Initializer;
                this_type = file.class_this_type(reference, null);
            }
        }
    }
    const position = file.hir.classAt(cls_id).name_pos;
    let header = fn_mod.create_header(file, key, kind, position);
    header.flags = header.flags.unionWith(FunctionFlags.HAS_THIS).unionWith(FunctionFlags.IS_HIDDEN_IN_STACK_TRACES);
    header.this_type = this_type;
    return file.declare_function_with_header(key, header);
}

pub fn emit_call_on(lowering: auto, function: FunctionId, receiver: ValueId) {
    lowering.emit_direct_call_with_this(function, receiver);
}

pub fn emit_class_element(
    lowering: auto,
    cls_id: ClassId,
    element: auto,
    receiver: ValueId,
    class_mod: auto,
    layouts_mod: auto,
    fn_mod: auto,
) {
    const caller_position = lowering.position();
    switch (element) {
        .Brand => lowering.emit_brand_definition(cls_id, receiver),
        .ParameterPropertyField parameter => emit_parameter_property_field(lowering, parameter, receiver),
        .Field f => lower_field(lowering, cls_id, f.member, f.value, FieldSemantics.Define, receiver, class_mod, layouts_mod),
        .AssignedField f => lower_field(lowering, cls_id, f.member, .Initializer, FieldSemantics.Assign, receiver, class_mod, layouts_mod),
        .AccessorStorage storage => {
            const function_name = find_name_under_field(lowering, cls_id, storage.member, layouts_mod);
            const value = lower_field_value(lowering, cls_id, storage.member, storage.value, function_name, receiver, class_mod, layouts_mod);
            lowering.set_position(lowering.file.hir.memberAt(storage.member).name_pos);
            const stored = lowering.file.resolve_accessor_storage(storage.member);
            lowering.emit_stored_definition(stored, receiver, value);
        }
        .RunInitializers run => lowering.emit_listed_initializer_run(cls_id, run.initializers, receiver),
        .StaticBlock member => lower_static_block(lowering, member, receiver, fn_mod),
    }
    lowering.set_position(caller_position);
}

pub fn emit_field_born_with(
    lowering: auto,
    cls_id: ClassId,
    member: MemberId,
    value: ValueId,
    receiver: ValueId,
) {
    const caller_position = lowering.position();
    const target = find_field_target(lowering, cls_id, member);
    lowering.set_position(lowering.file.hir.memberAt(member).name_pos);
    switch (target) {
        .Property name => lowering.emit_define(receiver, name, value),
        .Private name => lowering.emit_field_definition(receiver, name, value),
    }
    lowering.set_position(caller_position);
}

fn emit_parameter_property_field(lowering: auto, parameter: ParamId, receiver: ValueId) {
    const hir = lowering.file.hir;
    const param = hir.paramAt(parameter);
    let name: u32 = 0;
    switch (hir.patAt(param.pat).kind) {
        .Ident ident => name = ident,
        .Missing, .Object, .Array => { return; },
    }
    lowering.set_position(param.pos);
    const key = lowering.file.name_key(name);
    const undef = lowering.builder.@"undefined"();
    lowering.emit_define(receiver, FieldPropertyName.Constant(key), undef);
}

pub fn lower_value_of_defined_field(
    lowering: auto,
    cls_id: ClassId,
    member: MemberId,
    class_mod: auto,
    layouts_mod: auto,
): ValueId {
    const function_name = name_under_field(lowering, cls_id, member, layouts_mod);
    const initial = lower_field_initializer_expression(lowering, member, function_name);
    return convert_initial_value(lowering, cls_id, member, initial, class_mod, layouts_mod);
}

fn lower_field(
    lowering: auto,
    cls_id: ClassId,
    member: MemberId,
    value_spec: auto,
    semantics: FieldSemantics,
    receiver: ValueId,
    class_mod: auto,
    layouts_mod: auto,
) {
    const target = find_field_target(lowering, cls_id, member);
    const function_name = switch (semantics) {
        .Define => switch (target) {
            .Property name => lowering.name_under_member_opt(member, name),
            .Private name => name_under_private_name_opt(lowering, cls_id, name, layouts_mod),
        },
        .Assign => find_name_of_decorated_value(lowering, member),
    };
    const value = lower_field_value(lowering, cls_id, member, value_spec, function_name, receiver, class_mod, layouts_mod);
    lowering.set_position(lowering.file.hir.memberAt(member).name_pos);
    switch (target) {
        .Property name => {
            if (semantics == FieldSemantics.Define) {
                lowering.emit_define(receiver, name, value);
            } else {
                lowering.emit_set(receiver, name, value);
            }
        }
        .Private name => {
            if (semantics == FieldSemantics.Define) {
                lowering.emit_field_definition(receiver, name, value);
            } else {
                const source = lowering.file.hir.memberAt(member).init;
                lowering.emit_name_set(receiver, name, value, source);
            }
        }
    }
}

fn find_name_under_field(lowering: auto, cls_id: ClassId, member: MemberId, layouts_mod: auto): FieldPropertyName? {
    if (lowering.file.hir.memberAt(member).init == null) {
        return null;
    }
    return name_under_field(lowering, cls_id, member, layouts_mod);
}

fn name_under_field(lowering: auto, cls_id: ClassId, member: MemberId, layouts_mod: auto): FieldPropertyName? {
    return switch (find_field_target(lowering, cls_id, member)) {
        .Property name => lowering.name_under_member_opt(member, name),
        .Private name => name_under_private_name_opt(lowering, cls_id, name, layouts_mod),
    };
}

fn find_name_of_decorated_value(lowering: auto, member: MemberId): FieldPropertyName? {
    const node = lowering.file.hir.memberAt(member);
    const name = switch (node.key) {
        .Name n => n,
        else => return null,
    };
    const is_number = node.flags.contains(.LITERAL_NAME) && !node.flags.contains(.STRING_NAME);
    const value = node.init ?? return null;
    if (is_number || node.flags.contains(.COMPUTED_NAME) || !lowering.file.is_class_named_by_its_declaration(value)) {
        return null;
    }
    return FieldPropertyName.Constant(lowering.file.name_key(name));
}

fn name_under_private_name_opt(
    lowering: auto,
    cls_id: ClassId,
    name: PrivateNameId,
    layouts_mod: auto,
): FieldPropertyName? {
    const layout = lowering.file.own_class_layout(cls_id);
    const key = layouts_mod.private_key(lowering.file, layout, name);
    return FieldPropertyName.Constant(key);
}

fn find_field_target(lowering: auto, cls_id: ClassId, member: MemberId): FieldTarget {
    return switch (lowering.file.hir.runtime_member_key(member)) {
        .Private => FieldTarget.Private(lowering.file.bound.private_name_of_member(member).?),
        .Name name => FieldTarget.Property(FieldPropertyName.Constant(lowering.file.name_key(name))),
        .Computed => blk: {
            if (key := lowering.file.classes.get_constant_key(member)) {
                break :blk FieldTarget.Property(FieldPropertyName.Constant(key));
            }
            const computed = lowering.get_class_computed_key_slot(cls_id, member);
            break :blk FieldTarget.Property(FieldPropertyName.Computed(computed));
        },
        .None => blk: {
            const text = lowering.file.intern_bytes("");
            break :blk FieldTarget.Property(FieldPropertyName.Constant(lowering.file.text_key(text)));
        },
    };
}

fn lower_field_value(
    lowering: auto,
    cls_id: ClassId,
    member: MemberId,
    value_spec: auto,
    function_name: auto,
    receiver: ValueId,
    class_mod: auto,
    layouts_mod: auto,
): ValueId {
    const source = lowering.file.hir.memberAt(member).init;
    const initial = switch (value_spec) {
        .Undefined => return lowering.builder.@"undefined"(),
        .Initializer => lower_field_initializer_expression(lowering, member, function_name),
        .Decorated dec_info => blk: {
            const undecorated = if (source != null)
                lower_field_initializer_expression(lowering, member, function_name)
            else
                lowering.builder.@"undefined"();
            break :blk lowering.emit_listed_value_initializer_run(cls_id, dec_info.initializers, receiver, undecorated);
        },
    };
    return convert_initial_value(lowering, cls_id, member, initial, class_mod, layouts_mod);
}

fn convert_initial_value(
    lowering: auto,
    cls_id: ClassId,
    member: MemberId,
    initial: ValueId,
    class_mod: auto,
    layouts_mod: auto,
): ValueId {
    const position = member_field_position(lowering.file, cls_id, member, class_mod, layouts_mod);
    const source = lowering.file.hir.memberAt(member).init;
    return lowering.convert_initializer(initial, position, source);
}

fn lower_field_initializer_expression(
    lowering: auto,
    member: MemberId,
    function_name: auto,
): ValueId {
    const initializer = lowering.file.hir.memberAt(member).init.?;
    const scope_opt = lowering.file.bound.field_initializer_scope(member);
    if (scope := scope_opt) {
        const count: u32 = u32(lowering.builder.function().parameters.items.len);
        let params_buf: [16]ValueId = undefined;
        let p_len: usize = 0;
        let idx: u32 = 0;
        while (idx < count && p_len < params_buf.len) : (idx += 1) {
            params_buf[p_len] = lowering.builder.parameter(idx);
            p_len += 1;
        }
        const unit = lowering.file.bound.make_field_initializer_unit(member);
        const args_obj = lowering.create_arguments_object(unit, params_buf[0..p_len]);
        lowering.allocate_field_initializer_scope(scope, args_obj);
        lowering.instantiate_functions(scope);
    }
    const value = if (name := function_name)
        lowering.lower_named_evaluation(initializer, name)
    else
        lowering.lower_expression(initializer);
    if (scope := scope_opt) {
        lowering.leave_scope(scope);
    }
    return value;
}

fn lower_static_block(lowering: auto, member: MemberId, receiver: ValueId, fn_mod: auto) {
    const function = lowering.file.hir.memberAt(member).func.?;
    if (lowering.file.decisions().is_dead_function(function)) {
        return;
    }
    const block = fn_mod.declare_source_function(lowering.file, function, null);
    emit_call_on(lowering, block, receiver);
}
