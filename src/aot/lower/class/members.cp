// Source: bun-v1.5.0 src/aot/lower/class/members.rs | Eco: decouple

import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";

pub const ClassSide = ir_gen.ClassSide;
pub const MethodKind = ir_gen.MethodKind;
pub const RuntimeErrorKind = ir_gen.RuntimeErrorKind;
pub const ClassSlot = ir_keys.ClassSlot;
pub const LayoutId = ir_ids.LayoutId;
pub const ValueId = ir_ids.ValueId;
pub const TypeTable = ir_types.TypeTable;
pub const ClassId = u32;
pub const MemberId = u32;
pub const PropertyName = u64;

pub struct MemberValuePair {
    member: MemberId,
    value: ValueId,
}

pub struct MemberNamePair {
    member: MemberId,
    name: PropertyName,
}

pub struct MemberValues {
    decorators: std.array_list.Managed(MemberValuePair),
    names: std.array_list.Managed(MemberNamePair),
    unconverted_keys: std.array_list.Managed(MemberValuePair),

    static fn init(allocator: std.mem.Allocator): MemberValues {
        return MemberValues{
            decorators: std.array_list.Managed(MemberValuePair).init(allocator),
            names: std.array_list.Managed(MemberNamePair).init(allocator),
            unconverted_keys: std.array_list.Managed(MemberValuePair).init(allocator),
        };
    }

    ~init() {
        _.decorators.deinit();
        _.names.deinit();
        _.unconverted_keys.deinit();
    }
}

pub struct ClassHead {
    cls_id: ClassId,
    layout: LayoutId,
    value: ValueId,
}

pub enum AccessorFunction {
    Getter,
    Setter,
}

pub fn emit_decorator_array(allocator: std.mem.Allocator, func: auto, modifiers: auto): ValueId! {
    let decorators = std.array_list.Managed(ValueId).init(allocator);
    defer decorators.deinit();
    for (decorator of func.file.decorators_of(modifiers)) {
        decorators.append(func.lower_expression(decorator))?;
    }
    const empty_holes: [0]u32 = undefined;
    return func.builder.new_array(TypeTable.ANYTHING, empty_holes[0..0], decorators.items);
}

pub fn define_members(allocator: std.mem.Allocator, func: auto, head: ClassHead, plan: auto): MemberValues! {
    const hir = func.file.hir;
    let values = MemberValues.init(allocator);
    errdefer values.~init();
    let next_method_index: u32 = 0;
    for (member of func.file.runtime_members(head.cls_id)) {
        define_private_method(func, head, plan.transform, member);
    }
    for (member of func.file.runtime_members(head.cls_id)) {
        const modifiers = hir.memberAt(member).modifiers;
        if (plan.transform == .Standard && func.file.has_decorators(modifiers)) {
            const decorators = emit_decorator_array(allocator, func, modifiers)?;
            values.decorators.append(MemberValuePair{ member: member, value: decorators })?;
        }
        if (name := lower_member_name(func, head, member, *values)?) {
            define_member(func, head, member, name, *next_method_index);
        }
    }
    return move values;
}

fn define_private_method(func: auto, head: ClassHead, transform: auto, member: MemberId) {
    const hir = func.file.hir;
    const node = hir.memberAt(member);
    switch (hir.runtime_member_key(member)) {
        .Private => {}
        else => { return; }
    }
    const is_method = switch (hir.runtime_member_kind(member)) {
        .Method, .Getter, .Setter => true,
        else => false,
    };
    if (!is_method || (transform == .Standard && func.file.has_decorators(node.modifiers))) {
        return;
    }
    const name_opt = func.file.bound.private_name_of_member(member);
    if (name_opt == null) return;
    const key = func.file.private_key(head.layout, name_opt.?);
    func.set_position(node.name_pos);
    const closure = func.lower_method(node.func, func.file.constant_property_name(key), head.value);
    func.set_class_slot(head.cls_id, ClassSlot.privateMethod(member), closure);
}

fn lower_member_name(
    func: auto,
    head: ClassHead,
    member: MemberId,
    values: *MemberValues,
): (PropertyName?)! {
    return switch (func.file.hir.runtime_member_key(member)) {
        .Name name => func.file.constant_property_name(func.file.name_key(name)),
        .Computed computed => {
            const lowered = func.lower_computed_property_name(computed);
            values.names.append(MemberNamePair{ member: member, name: lowered.name })?;
            if (unconv := lowered.unconverted) {
                values.unconverted_keys.append(MemberValuePair{ member: member, value: unconv })?;
            }
            return lowered.name;
        }
        .Private => {
            const name_opt = func.file.bound.private_name_of_member(member);
            if (name_opt == null) return null;
            const key = func.file.private_key(head.layout, name_opt.?);
            return func.file.constant_property_name(key);
        }
        .None => null,
    };
}

fn check_static_field_key(func: auto, name: PropertyName) {
    switch (func.file.decode_property_name(name)) {
        .Constant key => {
            if (key == func.file.name_key(func.file.known_prototype_atom())) {
                func.emit_throw_runtime_error(RuntimeErrorKind.StaticPrototypeKey, null);
            }
        }
        .Computed value => {
            const prototype_str = func.file.intern_atom(func.file.known_prototype_atom());
            const prototype_val = func.builder.string(prototype_str);
            const is_prototype = func.builder.strict_eq(value, prototype_val);
            const invalid = func.create_block();
            const valid = func.create_block();
            func.builder.branch_blocks(is_prototype, invalid, valid);
            func.continue_in(invalid);
            func.emit_throw_runtime_error(RuntimeErrorKind.StaticPrototypeKey, null);
            func.continue_in(valid);
        }
    }
}

fn emit_method_definition(
    func: auto,
    head: ClassHead,
    side: ClassSide,
    kind: MethodKind,
    name: PropertyName,
    closure: ValueId,
    next_method_index: *u32,
) {
    const operands = func.file.key_operands(name);
    if (key := operands.constant) {
        func.file.fragment.note_write(key);
    }
    func.builder.define_method(
        head.value,
        closure,
        operands.computed,
        head.layout,
        side,
        kind,
        next_method_index.*,
        operands.constant,
    );
    next_method_index.* += 1;
}

fn define_method(
    func: auto,
    head: ClassHead,
    member: MemberId,
    name: PropertyName,
    next_method_index: *u32,
) {
    const node = func.file.hir.memberAt(member);
    const kind: MethodKind = switch (func.file.hir.runtime_member_kind(member)) {
        .Method => .Method,
        .Getter => .Getter,
        .Setter => .Setter,
        else => {
            std.debug.assert(false);
            return;
        }
    };
    func.set_position(node.name_pos);
    const given = func.name_under_member(member, name);
    const closure = func.lower_method(node.func, given, head.value);
    const side = class_side(node);
    emit_method_definition(func, head, side, kind, name, closure, next_method_index);
}

fn define_accessor_pair(
    func: auto,
    head: ClassHead,
    member: MemberId,
    name: PropertyName,
    next_method_index: *u32,
) {
    const hir = func.file.hir;
    const node = hir.memberAt(member);
    func.set_position(node.name_pos);
    const computed_name: ValueId? = switch (hir.runtime_member_key(member)) {
        .Computed => if (func.file.names_functions_by_keys()) func.emit_name_value(name) else null,
        .Name, .Private, .None => null,
    };
    const side = class_side(node);
    const getter_id = func.file.declare_accessor_function(member, AccessorFunction.Getter);
    const getter_closure = func.emit_closure(getter_id, null);
    if (key := computed_name) {
        func.builder.set_function_name(getter_closure, key, MethodKind.Getter);
    }
    emit_method_definition(func, head, side, MethodKind.Getter, name, getter_closure, next_method_index);

    const setter_id = func.file.declare_accessor_function(member, AccessorFunction.Setter);
    const setter_closure = func.emit_closure(setter_id, null);
    if (key := computed_name) {
        func.builder.set_function_name(setter_closure, key, MethodKind.Setter);
    }
    emit_method_definition(func, head, side, MethodKind.Setter, name, setter_closure, next_method_index);
}

fn define_member(
    func: auto,
    head: ClassHead,
    member: MemberId,
    name: PropertyName,
    next_method_index: *u32,
) {
    const hir = func.file.hir;
    const node = hir.memberAt(member);
    const key = hir.runtime_member_key(member);
    const is_private = switch (key) {
        .Private => true,
        else => false,
    };
    switch (hir.runtime_member_kind(member)) {
        .Property => {
            if (func.file.is_declaration_only(member)) return;
            func.set_position(node.name_pos);
            if (node.flags.is_accessor()) {
                if (!is_private) {
                    define_accessor_pair(func, head, member, name, next_method_index);
                }
            } else if (node.flags.is_static()) {
                check_static_field_key(func, name);
            }
            switch (key) {
                .Computed => {
                    switch (func.file.decode_property_name(name)) {
                        .Constant const_key => {
                            func.file.classes.constant_keys.put(member, const_key) catch {};
                        }
                        .Computed => {}
                    }
                    const value = func.emit_name_value(name);
                    func.set_class_slot(head.cls_id, ClassSlot.computedKey(member), value);
                }
                else => {}
            }
        }
        .Method, .Getter, .Setter => {
            if (!is_private) {
                define_method(func, head, member, name, next_method_index);
            }
        }
        .Constructor, .StaticBlock, .CallSignature, .ConstructSignature, .IndexSignature => {}
    }
}

fn class_side(node: auto): ClassSide {
    if (node.flags.is_static()) {
        return ClassSide.Static;
    }
    return ClassSide.Prototype;
}
