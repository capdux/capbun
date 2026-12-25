// Source: bun-v1.5.0 src/aot/lower/decorators/legacy.rs | Eco: decouple

pub const ClassId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const ValueId = u32;

pub struct DecoratorList {
    items: std.array_list.Managed(ValueId),
    static fn init(allocator: std.mem.Allocator): DecoratorList {
        return DecoratorList{ items: std.array_list.Managed(ValueId).init(allocator) };
    }
    ~init() { _.items.deinit(); }
    fn push(*_, val: ValueId)! { _.items.append(val)?; }
    fn is_empty(): bool { return _.items.items.len == 0; }
    fn slice(): []const ValueId { return _.items.items; }
}

fn take_decorated_fields(allocator: std.mem.Allocator, hir: auto, elements: auto, meta_mod: auto): std.array_list.Managed(u32)! {
    let assigned = std.array_list.Managed(u32).init(allocator);
    errdefer assigned.deinit();
    let write_idx: usize = 0;
    let read_idx: usize = 0;
    while (read_idx < elements.items.len) : (read_idx += 1) {
        const elem = elements.items[read_idx];
        let keep = true;
        switch (elem) {
            .Field f => {
                if (meta_mod.is_field_moved_by_legacy_decorators(hir, f.member)) {
                    keep = false;
                    switch (f.value) {
                        .Initializer => assigned.append(f.member)?,
                        .Undefined => {}
                        .Decorated => unreachable,
                    }
                }
            }
            else => {}
        }
        if (keep) { elements.items[write_idx] = elem; write_idx += 1; }
    }
    elements.shrinkRetainingCapacity(write_idx);
    return assigned;
}

pub fn move_decorated_fields(allocator: std.mem.Allocator, hir: auto, plan: auto, meta_mod: auto)! {
    let assigned = take_decorated_fields(allocator, hir, &plan.instance_elements, meta_mod)?;
    defer assigned.deinit();
    for (member of assigned.items) plan.push_assigned_instance_field(member)?;
    let static_assigned = take_decorated_fields(allocator, hir, &plan.static_elements, meta_mod)?;
    defer static_assigned.deinit();
    plan.replace_elements_behind_class(static_assigned.items)?;
}

pub fn has_legacy_decorators(hir: auto, cls_id: ClassId, class_mod: auto, meta_mod: auto): bool {
    const cls_node = hir.classAt(cls_id);
    if (class_mod.has_decorators(hir, cls_node.modifiers)) return true;
    for (member of cls_node.members.iter()) {
        if (meta_mod.is_legacy_decorated_member(hir, member)) return true;
    }
    return false;
}

pub fn apply_legacy_decorators(
    allocator: std.mem.Allocator,
    lowering: auto,
    plan: auto,
    evaluation: auto,
    class_mod: auto,
    meta_mod: auto,
): (ValueId?)! {
    const hir = lowering.file.hir;
    const cls_id = evaluation.class_id;
    const cls_node = hir.classAt(cls_id);

    const sides: [2]bool = [false, true];
    for (on_class_object of sides) {
        for (member of cls_node.members.iter()) {
            if (!meta_mod.is_legacy_decorated_member(hir, member)) continue;
            if (hir.runtime_member_kind(member) == .Constructor) continue;
            if (hir.memberAt(member).flags.contains(.STATIC) == on_class_object) {
                decorate_member(allocator, lowering, evaluation, member, class_mod)?;
            }
        }
    }

    let list = DecoratorList.init(allocator);
    defer list.~init();
    lower_decorator_list(lowering, cls_node.modifiers, &list, class_mod)?;
    if (ctor := plan.constructor) lower_parameter_decorators(lowering, ctor, &list, class_mod)?;
    if (list.is_empty()) return null;
    lowering.set_position(cls_node.name_pos);
    if (ctor := plan.constructor) {
        if (lowering.file.compiled.settings.emits_decorator_metadata) {
            list.push(lowering.emit_constructor_metadata(cls_id, ctor))?;
        }
    }
    const decorators = lowering.builder.new_array_anything(list.slice());
    const arguments: [2]ValueId = [decorators, evaluation.class_object];
    return lowering.emit_builtin_call(.CompilerHelpersDecorateClass, arguments[0..]);
}

fn lower_decorator_list(lowering: auto, modifiers: auto, list: *DecoratorList, class_mod: auto)! {
    for (decorator of class_mod.decorators_of(lowering.file.hir, modifiers)) {
        list.push(lowering.lower_expression(decorator))?;
    }
}

fn lower_parameter_decorators(lowering: auto, func_id: FnId, list: *DecoratorList, class_mod: auto)! {
    const hir = lowering.file.hir;
    let index: usize = 0;
    for (parameter of hir.fnAt(func_id).params.iter()) {
        for (decorator of class_mod.decorators_of(hir, hir.param_modifiers(parameter))) {
            const args: [2]ValueId = [lowering.builder.integer(@intCast(index)), lowering.lower_expression(decorator)];
            list.push(lowering.emit_builtin_call(.CompilerHelpersDecorateParameter, args[0..]))?;
        }
        index += 1;
    }
}

fn emit_key_as_written(lowering: auto, evaluation: auto, member: MemberId, class_mod: auto): ValueId {
    if (unconverted := class_mod.find_member_value(evaluation.unconverted_keys, member)) return unconverted;
    if (constant := lowering.file.find_constant_written_as_key(member)) return lowering.emit_constant(constant);
    const name = class_mod.find_member_value(evaluation.member_names, member)
        ?? lowering.lower_property_name(lowering.file.hir.runtime_member_key(member));
    return lowering.emit_name_value(name);
}

fn decorate_member(allocator: std.mem.Allocator, lowering: auto, evaluation: auto, member: MemberId, class_mod: auto)! {
    const hir = lowering.file.hir;
    const node = hir.memberAt(member);
    const is_method_or_accessor = switch (node.kind) {
        .Method, .Getter, .Setter => true,
        else => false,
    };

    let list = DecoratorList.init(allocator);
    defer list.~init();
    lower_decorator_list(lowering, node.modifiers, &list, class_mod)?;
    if (is_method_or_accessor) lower_parameter_decorators(lowering, node.func, &list, class_mod)?;
    std.debug.assert(!list.is_empty());
    lowering.set_position(node.name_pos);
    if (lowering.file.compiled.settings.emits_decorator_metadata) {
        lowering.emit_member_metadata(evaluation.class_id, member, &list);
    }

    const decorators = lowering.builder.new_array_anything(list.slice());
    const target = lowering.emit_holder(evaluation.class_object, node.flags.class_side());
    const key = emit_key_as_written(lowering, evaluation, member, class_mod);
    const has_descriptor = is_method_or_accessor
        || (class_mod.is_auto_accessor(hir, member) && !class_mod.is_declaration_only(hir, member));
    const args: [3]ValueId = [decorators, target, key];
    if (has_descriptor) {
        * = lowering.emit_builtin_call(.CompilerHelpersDecorateMethod, args[0..]);
    } else {
        * = lowering.emit_builtin_call(.CompilerHelpersDecorateProperty, args[0..]);
    }
}
