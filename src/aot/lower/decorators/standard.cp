// Source: bun-v1.5.0 src/aot/lower/decorators/standard.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import ir_ids from "../../ir/ids.cp";
import ir_types from "../../ir/types.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const BlockId = ir_ids.BlockId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const ValueId = ir_ids.ValueId;
pub const TypeTable = ir_types.TypeTable;
pub const ClassId = u32;
pub const MemberId = u32;

pub struct StandardDecorationResult {
    decorated_class: ValueId?,
    class_initializers: ValueId?,
    static fn empty(): StandardDecorationResult { return StandardDecorationResult{ decorated_class: null, class_initializers: null }; }
}

pub struct DecorationContext { metadata: ValueId, static_method_initializers: ValueId?, lists: []const ValueId }
pub struct ElementNamePair { name: ValueId, private_key: PropertyKeyId? }
pub struct ValueInitializerPair { value: ValueId, extra: ValueId }

pub fn emit_standard_decorations(allocator: std.mem.Allocator, lowering: auto, plan: auto, evaluation: auto, class_mod: auto, layouts_mod: auto): StandardDecorationResult! {
    if (evaluation.class_decorators == null && plan.decorations.items.len == 0) return StandardDecorationResult.empty();
    const class_position = lowering.file.hir.classAt(evaluation.class_id).start;
    lowering.set_position(class_position);
    let base: ValueId = undefined;
    if (heritage := evaluation.heritage) { base = heritage; } else { base = lowering.builder.@"undefined"(); }
    const meta_args: [1]ValueId = [base];
    const metadata = lowering.emit_builtin_call(BuiltinId.CompilerHelpersCreateDecoratorMetadata, meta_args[0..1]);

    let lists = std.array_list.Managed(ValueId).init(allocator);
    defer lists.deinit();
    let idx: u32 = 0;
    while (idx < plan.initializer_list_count) : (idx += 1) lists.append(emit_empty_list(lowering))?;
    if (lists.items.len > 0) {
        const empty_holes: [0]u32 = undefined;
        const state = lowering.builder.new_array(TypeTable.ANYTHING, empty_holes[0..0], lists.items);
        lowering.set_class_slot(evaluation.class_id, .DecoratorState, state);
    }

    let has_static_methods = false;
    for (entry of plan.decorations.items) { if (entry.group() == .StaticMethod) { has_static_methods = true; break; } }
    let static_method_initializers: ValueId? = null;
    if (has_static_methods) static_method_initializers = emit_empty_list(lowering);
    let class_initializers: ValueId? = null;
    if (evaluation.class_decorators != null) class_initializers = emit_empty_list(lowering);

    const context = DecorationContext{ metadata: metadata, static_method_initializers: static_method_initializers, lists: lists.items };
    for (entry of plan.decorations.items) emit_decoration(lowering, plan, evaluation, context, entry, class_mod, layouts_mod);

    lowering.set_position(class_position);
    const class_object = evaluation.class_object;
    let decorated_class: ValueId? = null;
    if (decorators := evaluation.class_decorators) {
        if (initializers := class_initializers) {
            const name_val = lowering.builder.string(evaluation.name);
            const args: [5]ValueId = [decorators, class_object, name_val, metadata, initializers];
            decorated_class = lowering.emit_builtin_call(BuiltinId.CompilerHelpersApplyClassDecorators, args[0..5]);
        }
    } else {
        const args: [2]ValueId = [class_object, metadata];
        * = lowering.emit_builtin_call(BuiltinId.CompilerHelpersSetDecoratorMetadata, args[0..2]);
    }
    if (initializers := static_method_initializers) emit_initializer_run(lowering, initializers, class_object);
    return StandardDecorationResult{ decorated_class: decorated_class, class_initializers: class_initializers };
}

pub fn emit_initializer_run(lowering: auto, initializers: ValueId, receiver: ValueId) {
    const args: [2]ValueId = [initializers, receiver];
    * = lowering.emit_builtin_call(BuiltinId.CompilerHelpersRunInitializers, args[0..2]);
}

pub fn drop_empty_initializer_lists(lowering: auto, cls_id: ClassId) {
    const lists = lowering.get_class_slot(cls_id, .DecoratorState);
    const args: [1]ValueId = [lists];
    const kept = lowering.emit_builtin_call(
        BuiltinId.CompilerHelpersKeepInitializerLists,
        args[0..1],
    );
    lowering.set_class_slot(cls_id, .DecoratorState, kept);
}

fn split_on_initializers(
    lowering: auto,
    cls_id: ClassId,
    initializers: u32,
    join: BlockId,
    unchanged: []const ValueId,
): ValueId {
    const lists = lowering.get_class_slot(cls_id, .DecoratorState);
    const split1 = lowering.split_on_type(lists, TypeTable.UNDEFINED);
    lowering.builder.switch_to(split1.taken);
    lowering.jump_with(join, unchanged);
    lowering.builder.switch_to(split1.not_taken);
    const index = lowering.builder.integer(@as(i64, @intCast(initializers)));
    const list = lowering.builder.elem_get(split1.not_taken_value, index);
    const split2 = lowering.split_on_type(list, TypeTable.UNDEFINED);
    lowering.builder.switch_to(split2.taken);
    lowering.jump_with(join, unchanged);
    lowering.builder.switch_to(split2.not_taken);
    return split2.not_taken_value;
}

pub fn emit_listed_initializer_run(
    lowering: auto,
    cls_id: ClassId,
    initializers: u32,
    receiver: ValueId,
) {
    const join = lowering.create_block();
    const empty_vals: [0]ValueId = undefined;
    const list = split_on_initializers(lowering, cls_id, initializers, join, empty_vals[0..0]);
    emit_initializer_run(lowering, list, receiver);
    lowering.jump_with(join, empty_vals[0..0]);
    lowering.continue_in(join);
}

pub fn emit_listed_value_initializer_run(
    lowering: auto,
    cls_id: ClassId,
    initializers: u32,
    receiver: ValueId,
    value: ValueId,
): ValueId {
    const join = lowering.create_block();
    const result = lowering.builder.add_parameter(join, null);
    const unchanged_arr: [1]ValueId = [value];
    const list = split_on_initializers(lowering, cls_id, initializers, join, unchanged_arr[0..1]);
    const args: [3]ValueId = [list, receiver, value];
    const initialized = lowering.emit_builtin_call(
        BuiltinId.CompilerHelpersRunValueInitializers,
        args[0..3],
    );
    const init_arr: [1]ValueId = [initialized];
    lowering.jump_with(join, init_arr[0..1]);
    lowering.continue_in(join);
    return result;
}

fn emit_empty_list(lowering: auto): ValueId {
    const empty_holes: [0]u32 = undefined;
    const empty_vals: [0]ValueId = undefined;
    return lowering.builder.new_array(TypeTable.ANYTHING, empty_holes[0..0], empty_vals[0..0]);
}

fn emit_decoration(
    lowering: auto,
    plan: auto,
    evaluation: auto,
    context: DecorationContext,
    entry: auto,
    class_mod: auto,
    layouts_mod: auto,
) {
    const member = entry.member;
    lowering.set_position(lowering.file.hir.memberAt(member).name_pos);
    const decorators = class_mod.find_member_value(evaluation.member_decorators, member).?;
    const name_pair = emit_element_name(lowering, evaluation, member, class_mod, layouts_mod);
    const name_val = name_pair.name;
    const private_key = name_pair.private_key;

    const kind_bytes: []const u8 = switch (entry.kind) {
        .Method => "method",
        .Getter => "getter",
        .Setter => "setter",
        .Accessor => "accessor",
        .Field => "field",
    };
    const kind_interned = lowering.file.intern_bytes(kind_bytes);
    const kind_val = lowering.builder.string(kind_interned);
    const is_static = lowering.builder.boolean(entry.side == .Static);
    const is_private = lowering.builder.boolean(entry.is_private);
    const elem_args: [4]ValueId = [kind_val, name_val, is_static, is_private];
    const element = lowering.emit_builtin_call(
        BuiltinId.CompilerHelpersCreateElement,
        elem_args[0..4],
    );

    const class_object = evaluation.class_object;
    const metadata = context.metadata;
    const slot = lowering.private_method_slot(member);

    switch (entry.kind) {
        .Method, .Getter, .Setter => {
            const initializers = find_method_initializers(plan, context, entry);
            if (key := private_key) {
                const source = lowering.file.hir.memberAt(member).func;
                const value = lowering.lower_method(
                    source,
                    lowering.constant_property_name(key),
                    class_object,
                );
                const test_fn = emit_accessor_closure(lowering, member, .PrivateNameTest, class_mod);
                const args: [6]ValueId = [decorators, value, element, test_fn, metadata, initializers];
                const result = lowering.emit_builtin_call(
                    BuiltinId.CompilerHelpersApplyPrivateMethodDecorators,
                    args[0..6],
                );
                lowering.set_class_slot(evaluation.class_id, slot, result);
            } else {
                const holder = emit_holder(lowering, class_object, entry.side);
                const args: [5]ValueId = [decorators, holder, element, metadata, initializers];
                * = lowering.emit_builtin_call(
                    BuiltinId.CompilerHelpersApplyMethodDecorators,
                    args[0..5],
                );
            }
        }
        .Field => {
            const init_pair = find_value_initializers(context, entry);
            if (private_key != null) {
                const storage = emit_private_storage(lowering, member, class_mod);
                const args: [6]ValueId = [decorators, element, storage, metadata, init_pair.value, init_pair.extra];
                * = lowering.emit_builtin_call(
                    BuiltinId.CompilerHelpersApplyPrivateFieldDecorators,
                    args[0..6],
                );
            } else {
                const args: [5]ValueId = [decorators, element, metadata, init_pair.value, init_pair.extra];
                * = lowering.emit_builtin_call(
                    BuiltinId.CompilerHelpersApplyFieldDecorators,
                    args[0..5],
                );
            }
        }
        .Accessor => {
            const init_pair = find_value_initializers(context, entry);
            if (private_key != null) {
                const storage = emit_private_storage(lowering, member, class_mod);
                const args: [6]ValueId = [decorators, element, storage, metadata, init_pair.value, init_pair.extra];
                const pair = lowering.emit_builtin_call(
                    BuiltinId.CompilerHelpersApplyPrivateAccessorDecorators,
                    args[0..6],
                );
                lowering.set_class_slot(evaluation.class_id, slot, pair);
            } else {
                const holder = emit_holder(lowering, class_object, entry.side);
                const args: [6]ValueId = [decorators, holder, element, metadata, init_pair.value, init_pair.extra];
                * = lowering.emit_builtin_call(
                    BuiltinId.CompilerHelpersApplyAccessorDecorators,
                    args[0..6],
                );
            }
        }
    }
}

fn emit_element_name(
    lowering: auto,
    evaluation: auto,
    member: MemberId,
    class_mod: auto,
    layouts_mod: auto,
): ElementNamePair {
    const prop_key = lowering.file.hir.runtime_member_key(member);
    switch (prop_key) {
        .Private => {
            const priv_name = lowering.file.bound.private_name_of_member(member).?;
            const key = layouts_mod.private_key(lowering.file, evaluation.layout, priv_name);
            const text = lowering.file.intern_decorator_context_name(priv_name);
            return ElementNamePair{
                name: lowering.builder.string(text),
                private_key: key,
            };
        }
        .Name atom => {
            const pname = lowering.constant_property_name(lowering.file.name_key(atom));
            return ElementNamePair{
                name: lowering.emit_name_value(pname),
                private_key: null,
            };
        }
        .Computed => {
            const pname = class_mod.find_member_value(evaluation.member_names, member).?;
            return ElementNamePair{
                name: lowering.emit_name_value(pname),
                private_key: null,
            };
        }
        .None => {
            const empty_text = lowering.file.intern_bytes("");
            const pname = lowering.constant_property_name(lowering.file.text_key(empty_text));
            return ElementNamePair{
                name: lowering.emit_name_value(pname),
                private_key: null,
            };
        }
    }
}

pub fn emit_holder(lowering: auto, class_object: ValueId, side: auto): ValueId {
    if (side == .Static) {
        return class_object;
    }
    const prototype_key = lowering.file.name_key(lowering.file.known_prototype());
    return lowering.emit_get(class_object, lowering.constant_property_name(prototype_key));
}

fn emit_accessor_closure(lowering: auto, member: MemberId, kind: auto, class_mod: auto): ValueId {
    const fn_id = class_mod.declare_accessor_function(lowering.file, member, kind);
    return lowering.emit_closure(fn_id, null);
}

fn emit_private_storage(lowering: auto, member: MemberId, class_mod: auto): ValueId {
    const test_fn = emit_accessor_closure(lowering, member, .PrivateNameTest, class_mod);
    const get_fn = emit_accessor_closure(lowering, member, .Getter, class_mod);
    const set_fn = emit_accessor_closure(lowering, member, .Setter, class_mod);
    const args: [3]ValueId = [test_fn, get_fn, set_fn];
    return lowering.emit_builtin_call(
        BuiltinId.CompilerHelpersCreatePrivateStorage,
        args[0..3],
    );
}

fn find_method_initializers(plan: auto, context: DecorationContext, entry: auto): ValueId {
    if (entry.side == .Static) {
        return context.static_method_initializers.?;
    }
    const index = plan.instance_method_initializers.?;
    return context.lists[@as(usize, index)];
}

fn find_value_initializers(context: DecorationContext, entry: auto): ValueInitializerPair {
    const initializers = entry.initializers.?;
    return ValueInitializerPair{
        value: context.lists[@as(usize, initializers.value)],
        extra: context.lists[@as(usize, initializers.extra)],
    };
}
