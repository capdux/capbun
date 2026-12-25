// Source: bun-v1.5.0 src/aot/lower/private_names/access.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import ir_generated from "../../ir/generated.cp";

pub const LayoutId = ir_ids.LayoutId;
pub const ValueId = ir_ids.ValueId;
pub const RuntimeErrorKind = ir_generated.RuntimeErrorKind;
pub const Atom = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const MemberId = u32;
pub const PrivateNameId = u32;

pub struct InstanceHolder {
    layout: LayoutId,
    field: u32,
}

pub union(enum) PrivateHolder {
    Instance: InstanceHolder,
    ClassObject,
}

pub struct StoredValue {
    cls: ClassId,
    member: MemberId,
    holder: PrivateHolder,
    written: PrivateNameId?,

    static fn of_name(cls: ClassId, holder: PrivateHolder, member: MemberId): StoredValue {
        return StoredValue{
            cls: cls,
            member: member,
            holder: holder,
            written: null,
        };
    }

    fn written_as(name: PrivateNameId): StoredValue {
        return StoredValue{
            cls: _.cls,
            member: _.member,
            holder: _.holder,
            written: name,
        };
    }
}

fn get_decorated_accessor_function(
    lowering: auto,
    cls: ClassId,
    member: MemberId,
    name: Atom,
): ValueId {
    const pair = lowering.get_class_private_method_slot(cls, member);
    const key = lowering.file.name_key(name);
    return lowering.emit_get_constant_key(pair, key);
}

pub fn emit_error(lowering: auto, error_kind: RuntimeErrorKind): ValueId {
    lowering.emit_throw_runtime_error(error_kind, null);
    return lowering.builder.emit_undefined();
}

fn emit_class_object_comparison(lowering: auto, cls: ClassId, object: ValueId): ValueId {
    const class_object = lowering.get_class_object_slot(cls);
    return lowering.builder.strict_eq(object, class_object);
}

fn emit_class_object_test(lowering: auto, cls: ClassId, object: ValueId, error_kind: RuntimeErrorKind, field: PrivateNameId?) {
    const is_class_object = emit_class_object_comparison(lowering, cls, object);
    const admitted = lowering.create_block();
    const rejected = lowering.create_block();
    lowering.builder.branch_to(is_class_object, admitted, rejected);

    lowering.continue_in(rejected);
    if (name := field) {
        const split = lowering.split_on_nullish(object);
        lowering.builder.switch_to(split.taken);
        const key = lowering.file.shown_private_key(name);
        * = lowering.builder.prop_get(split.taken_value, key, false, false);
        lowering.builder.emit_unreachable();
        lowering.builder.switch_to(split.not_taken);
    }
    lowering.emit_throw_runtime_error(error_kind, null);
    lowering.continue_in(admitted);
}

fn get_token(lowering: auto, cls: ClassId, layout: LayoutId): ValueId {
    const slot = lowering.file.token_slot(layout);
    return lowering.get_class_slot(cls, slot);
}

fn emit_admission(
    lowering: auto,
    cls: ClassId,
    holder: PrivateHolder,
    object: ValueId,
    error_kind: RuntimeErrorKind,
) {
    switch (holder) {
        .Instance inst => {
            const token = get_token(lowering, cls, inst.layout);
            * = lowering.builder.private_get(object, token, inst.layout, inst.field);
        }
        .ClassObject => {
            emit_class_object_test(lowering, cls, object, error_kind, null);
        }
    }
}

fn get_defined_static_value(
    lowering: auto,
    stored: StoredValue,
    object: ValueId,
    error_kind: RuntimeErrorKind,
): ValueId {
    emit_class_object_test(lowering, stored.cls, object, error_kind, stored.written);
    const value = lowering.get_class_static_field_slot(stored.cls, stored.member);
    const split = lowering.split_on_absent(value);
    lowering.builder.switch_to(split.taken);
    lowering.emit_throw_runtime_error(error_kind, null);
    lowering.builder.switch_to(split.not_taken);
    return split.not_taken_value;
}

pub fn emit_stored_read(
    lowering: auto,
    stored: StoredValue,
    object: ValueId,
): ValueId {
    return switch (stored.holder) {
        .Instance inst => blk: {
            const token = get_token(lowering, stored.cls, inst.layout);
            break :blk lowering.builder.private_get(object, token, inst.layout, inst.field);
        },
        .ClassObject => get_defined_static_value(
            lowering,
            stored,
            object,
            RuntimeErrorKind.InvalidPrivateRead,
        ),
    };
}

pub fn emit_stored_write(
    lowering: auto,
    stored: StoredValue,
    object: ValueId,
    value: ValueId,
    source: ExprId?,
    convert_mod: auto,
    class_mod: auto,
) {
    switch (stored.holder) {
        .Instance inst => {
            const position = lowering.file.field_position(inst.layout, inst.field);
            const converted = convert_mod.convert(lowering, value, position, source);
            const token = get_token(lowering, stored.cls, inst.layout);
            lowering.builder.private_set(object, token, inst.layout, inst.field, converted);
        }
        .ClassObject => {
            * = get_defined_static_value(
                lowering,
                stored,
                object,
                RuntimeErrorKind.InvalidPrivateWrite,
            );
            const position = class_mod.static_field_position(lowering.file, stored.cls, stored.member);
            const converted = convert_mod.convert(lowering, value, position, source);
            lowering.set_class_static_field_slot(stored.cls, stored.member, converted);
        }
    }
}

pub fn emit_stored_definition(
    lowering: auto,
    stored: StoredValue,
    object: ValueId,
    value: ValueId,
) {
    switch (stored.holder) {
        .Instance inst => {
            const token = get_token(lowering, stored.cls, inst.layout);
            lowering.builder.private_define(object, token, inst.layout, inst.field, value);
        }
        .ClassObject => {
            lowering.set_class_static_field_slot(stored.cls, stored.member, value);
        }
    }
}

pub fn emit_name_get(
    lowering: auto,
    object: ValueId,
    name: PrivateNameId,
    call_mod: auto,
): ValueId {
    const binding = lowering.file.resolve_private_name(name);
    const cls = binding.cls;
    const holder = binding.holder;
    let empty_args: [0]ValueId = undefined;
    return switch (binding.members) {
        .AutoAccessor member => blk: {
            if (binding.is_decorated) {
                emit_admission(lowering, cls, holder, object, RuntimeErrorKind.InvalidPrivateRead);
                const getter = get_decorated_accessor_function(
                    lowering,
                    cls,
                    member,
                    lowering.file.known_get_atom(),
                );
                break :blk call_mod.emit_call(lowering, getter, object, empty_args[0..0]);
            }
            const stored = StoredValue.of_name(cls, holder, member).written_as(name);
            break :blk emit_stored_read(lowering, stored, object);
        },
        .Field member => blk: {
            const stored = StoredValue.of_name(cls, holder, member).written_as(name);
            break :blk emit_stored_read(lowering, stored, object);
        },
        .Method member => blk: {
            emit_admission(lowering, cls, holder, object, RuntimeErrorKind.InvalidPrivateBrand);
            break :blk lowering.get_class_private_method_slot(cls, member);
        },
        .Accessor acc => blk: {
            emit_admission(lowering, cls, holder, object, RuntimeErrorKind.InvalidPrivateBrand);
            if (getter_id := acc.getter) {
                const getter = lowering.get_class_private_method_slot(cls, getter_id);
                break :blk call_mod.emit_call(lowering, getter, object, empty_args[0..0]);
            }
            break :blk emit_error(lowering, RuntimeErrorKind.PrivateAccessorWithoutGetter);
        },
    };
}

pub fn emit_name_set(
    lowering: auto,
    object: ValueId,
    name: PrivateNameId,
    value: ValueId,
    source: ExprId?,
    call_mod: auto,
    convert_mod: auto,
    class_mod: auto,
) {
    const binding = lowering.file.resolve_private_name(name);
    const cls = binding.cls;
    const holder = binding.holder;
    const args: [1]ValueId = [value];
    switch (binding.members) {
        .AutoAccessor member => {
            if (binding.is_decorated) {
                emit_admission(lowering, cls, holder, object, RuntimeErrorKind.InvalidPrivateWrite);
                const setter = get_decorated_accessor_function(
                    lowering,
                    cls,
                    member,
                    lowering.file.known_set_atom(),
                );
                * = call_mod.emit_call(lowering, setter, object, args[0..]);
            } else {
                const stored = StoredValue.of_name(cls, holder, member).written_as(name);
                emit_stored_write(lowering, stored, object, value, source, convert_mod, class_mod);
            }
        }
        .Field member => {
            const stored = StoredValue.of_name(cls, holder, member).written_as(name);
            emit_stored_write(lowering, stored, object, value, source, convert_mod, class_mod);
        }
        .Method => {
            emit_admission(lowering, cls, holder, object, RuntimeErrorKind.InvalidPrivateBrand);
            * = emit_error(lowering, RuntimeErrorKind.PrivateMethodWrite);
        }
        .Accessor acc => {
            emit_admission(lowering, cls, holder, object, RuntimeErrorKind.InvalidPrivateBrand);
            if (setter_id := acc.setter) {
                const setter = lowering.get_class_private_method_slot(cls, setter_id);
                * = call_mod.emit_call(lowering, setter, object, args[0..]);
            } else {
                const error_kind = if (is_increment_of_name(lowering.file, source, name))
                    RuntimeErrorKind.PrivateAccessorWithoutGetter
                else
                    RuntimeErrorKind.PrivateAccessorWithoutSetter;
                * = emit_error(lowering, error_kind);
            }
        }
    }
}

fn is_increment_of_name(file: auto, source_opt: ExprId?, name: PrivateNameId): bool {
    if (source_opt == null) return false;
    const source = source_opt.?;
    const unary = switch (file.hir.exprAt(source).kind) {
        .Unary u => u,
        else => return false,
    };
    const is_inc_dec = switch (unary.op) {
        .PreInc, .PreDec, .PostInc, .PostDec => true,
        else => false,
    };
    if (!is_inc_dec) return false;
    const updated = file.skip_type_syntax(unary.operand);
    const ref_name = file.bound.private_name_of_reference(updated);
    return ref_name != null && ref_name.? == name;
}

pub fn emit_name_test(
    lowering: auto,
    object: ValueId,
    name: PrivateNameId,
): ValueId {
    const binding = lowering.file.resolve_private_name(name);
    return switch (binding.holder) {
        .Instance inst => blk: {
            const token = get_token(lowering, binding.cls, inst.layout);
            break :blk lowering.builder.private_has(object, token, inst.layout, inst.field);
        },
        .ClassObject => switch (binding.members) {
            .Field member => emit_static_field_test(lowering, name, binding.cls, member, object),
            .AutoAccessor member => if (!binding.is_decorated)
                emit_static_field_test(lowering, name, binding.cls, member, object)
            else
                emit_static_non_field_test(lowering, binding.cls, object),
            else => emit_static_non_field_test(lowering, binding.cls, object),
        },
    };
}

fn emit_static_non_field_test(lowering: auto, cls: ClassId, object: ValueId): ValueId {
    const checked = lowering.builder.require_object(
        object,
        RuntimeErrorKind.StaticPrivateInNotObject,
    );
    return emit_class_object_comparison(lowering, cls, checked);
}

fn emit_static_field_test(
    lowering: auto,
    name: PrivateNameId,
    cls: ClassId,
    member: MemberId,
    object: ValueId,
): ValueId {
    const split = lowering.split_on_object(object);
    lowering.builder.switch_to(split.not_taken);
    const key = lowering.file.shown_private_key(name);
    * = lowering.builder.prop_has(split.not_taken_value, key);
    lowering.builder.emit_unreachable();

    lowering.builder.switch_to(split.taken);
    const is_class_object = emit_class_object_comparison(lowering, cls, split.taken_value);
    const result = lowering.builder.create_variable(null);
    const admitted = lowering.create_block();
    const join = lowering.create_block();
    lowering.builder.write_variable(result, is_class_object);
    lowering.builder.branch_to(is_class_object, admitted, join);

    lowering.continue_in(admitted);
    const value = lowering.get_class_static_field_slot(cls, member);
    const is_absent = lowering.builder.type_test_absent(value);
    const is_defined = lowering.builder.logical_not(is_absent);
    lowering.builder.write_variable(result, is_defined);
    lowering.jump(join);

    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

pub fn lower_private_in(lowering: auto, expression: ExprId): ValueId {
    const hir = lowering.file.hir;
    const bin = switch (hir.exprAt(expression).kind) {
        .Binary b => b,
        else => return lowering.builder.emit_undefined(),
    };
    const object = lowering.lower_expression(bin.right);
    if (name := lowering.file.bound.private_name_of_reference(bin.left)) {
        return emit_name_test(lowering, object, name);
    }
    return emit_error(lowering, RuntimeErrorKind.UnresolvableReference);
}

pub fn emit_brand_definition(lowering: auto, cls: ClassId, object: ValueId, class_mod: auto, layouts_mod: auto) {
    let has_non_field_instance_private = false;
    for (entry of lowering.file.bound.private_names_of_class(cls)) {
        if (entry.side == .Instance) {
            switch (entry.members) {
                .Field => {}
                else => { has_non_field_instance_private = true; break; }
            }
        }
    }
    const fails_at_first_private_field =
        class_mod.is_derived_class(lowering.file.hir, cls) && !has_non_field_instance_private;
    const layout = lowering.file.own_class_layout(cls);
    emit_brand_of_layout(lowering, cls, layout, object, fails_at_first_private_field, layouts_mod);
    for (first of class_mod.list_more_private_names(lowering.file.hir, cls)) {
        const reference = lowering.file.own_class(cls);
        const more_layout = lowering.file.layout_of_more_private_names(reference, first);
        emit_brand_of_layout(lowering, cls, more_layout, object, fails_at_first_private_field, layouts_mod);
    }
}

fn emit_brand_of_layout(lowering: auto, cls: ClassId, layout: LayoutId, object: ValueId, fails_at_first_private_field: bool, layouts_mod: auto) {
    const brand = layouts_mod.own_fields(lowering.file, layout).brand().?;
    const token = get_token(lowering, cls, layout);
    if (!fails_at_first_private_field) {
        lowering.builder.private_define(object, token, layout, brand, token);
        return;
    }
    const has_brand = lowering.builder.private_has(object, token, layout, brand);
    const define = lowering.create_block();
    const join = lowering.create_block();
    lowering.builder.branch_to(has_brand, join, define);

    lowering.continue_in(define);
    lowering.builder.private_define(object, token, layout, brand, token);
    lowering.jump(join);
    lowering.continue_in(join);
}

pub fn emit_field_definition(
    lowering: auto,
    object: ValueId,
    name: PrivateNameId,
    value: ValueId,
) {
    const binding = lowering.file.resolve_private_name(name);
    switch (binding.members) {
        .Field member => {
            const stored = StoredValue.of_name(binding.cls, binding.holder, member);
            emit_stored_definition(lowering, stored, object, value);
        }
        .AutoAccessor member => {
            const stored = StoredValue.of_name(binding.cls, binding.holder, member);
            emit_stored_definition(lowering, stored, object, value);
        }
        else => {}
    }
}
