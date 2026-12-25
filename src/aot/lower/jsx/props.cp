// Source: bun-v1.5.0 src/aot/lower/jsx/props.rs | Eco: decouple

pub const Atom = u32;
pub const ExprId = u32;
pub const JsxId = u32;
pub const PropId = u32;
pub const LayoutId = u32;
pub const PropertyKeyId = u32;
pub const ValueId = u32;
pub const CheckerTypeId = u32;

pub struct Element { expression: ExprId, jsx: JsxId, position: u32 }
pub struct MemberSpec { key: PropertyKeyId, is_field: bool }
pub struct LoweredChildren { value: ValueId, source: ExprId? }

fn collect_attributes(allocator: std.mem.Allocator, hir: auto, jsx: JsxId, sites_mod: auto): std.array_list.Managed(PropId)! {
    let attrs = std.array_list.Managed(PropId).init(allocator);
    errdefer attrs.deinit();
    for (attribute of hir.jsxAt(jsx).attrs.iter()) {
        if (!sites_mod.is_ignored_key(hir, attribute)) attrs.append(attribute)?;
    }
    return attrs;
}

fn find_props_literal(hir: auto, attributes: []const PropId): ExprId? {
    if (attributes.len != 1) return null;
    let property = attributes[0];
    let found: ExprId? = null;
    while (true) {
        const prop = hir.propAt(property);
        if (prop.kind != .Spread) return found;
        const inner = hir.skip_type_assertions(prop.value);
        switch (hir.exprAt(inner).kind) {
            .Object properties => {
                found = prop.value;
                if (properties.len() != 1) return found;
                property = properties.at(0);
            }
            else => return found,
        }
    }
}

pub fn find_props_type(file: auto, element: Element): CheckerTypeId? {
    return file.queries.jsx_attributes_type(element.expression) catch null;
}

pub fn find_props_layout(
    allocator: std.mem.Allocator,
    file: auto,
    props_type: CheckerTypeId?,
    attributes: []const PropId,
    has_children: bool,
    known_children: Atom,
): LayoutId! {
    if (ty := props_type) {
        if (layout := file.object_type_layout(ty)) return layout;
    }
    const hir = file.hir;
    let members = std.array_list.Managed(MemberSpec).init(allocator);
    defer members.deinit();
    for (attribute of attributes) {
        switch (hir.propAt(attribute).key) {
            .Name name => members.append(MemberSpec{ key: file.name_key(name), is_field: true })?,
            .None, .Private, .Computed => {}
        }
    }
    if (has_children) members.append(MemberSpec{ key: file.name_key(known_children), is_field: true })?;
    return file.untyped_layout(members.items);
}

pub fn lower_attribute_value(lowering: auto, attribute: PropId): ValueId {
    const hir = lowering.file.hir;
    const prop = hir.propAt(attribute);
    lowering.set_position(prop.pos);
    const value = prop.value.some() ?? return lowering.builder.boolean(true);
    switch (hir.exprAt(value).kind) {
        .String => return lowering.emit_string_constant(hir.jsx_attribute_text(value)),
        else => return lowering.lower_expression(value),
    }
}

fn lower_property_value(lowering: auto, attribute: PropId, name: Atom): ValueId {
    const hir = lowering.file.hir;
    const prop = hir.propAt(attribute);
    if (value := prop.value.some()) {
        switch (hir.exprAt(value).kind) {
            .String => return lower_attribute_value(lowering, attribute),
            else => {
                lowering.set_position(prop.pos);
                return lowering.lower_named_evaluation_const(value, lowering.file.name_key(name));
            }
        }
    }
    return lower_attribute_value(lowering, attribute);
}

fn add_named_property(lowering: auto, object: auto, name: Atom, value: ValueId, source: ExprId?) {
    lowering.add_constant_property(object, lowering.file.name_key(name), value, source);
}

fn add_attributes(lowering: auto, object: auto, attributes: []const PropId, known_proto: Atom, object_mod: auto) {
    const hir = lowering.file.hir;
    for (attribute of attributes) {
        const prop = hir.propAt(attribute);
        if (prop.kind == .Spread) {
            const source = lowering.lower_expression(prop.value);
            lowering.set_position(prop.pos);
            lowering.add_spread(object, source);
            continue;
        }
        switch (prop.key) {
            .Name name => {
                if (name == known_proto) {
                    const value = lower_attribute_value(lowering, attribute);
                    lowering.set_position(prop.pos);
                    object_mod.set_prototype(lowering, object, value);
                } else {
                    const value = lower_property_value(lowering, attribute, name);
                    lowering.set_position(prop.pos);
                    add_named_property(lowering, object, name, value, prop.value.some());
                }
            }
            else => std.debug.assert(false),
        }
    }
}

fn lower_children(allocator: std.mem.Allocator, lowering: auto, element: Element, known_children: Atom, sites_mod: auto): (LoweredChildren?)! {
    const hir = lowering.file.hir;
    let children = std.array_list.Managed(ExprId).init(allocator);
    defer children.deinit();
    for (child_expr of sites_mod.jsx_children(hir, element.jsx)) children.append(child_expr)?;
    if (sites_mod.has_static_children(hir, element.jsx)) {
        const empty_prefix: [0]ValueId = [];
        const list = lowering.lower_argument_list(empty_prefix[0..0], children.items, element.position);
        return LoweredChildren{ value: list, source: null };
    }
    if (children.items.len == 0) return null;
    const only = children.items[0];
    return LoweredChildren{
        value: lowering.lower_named_evaluation_const(only, lowering.file.name_key(known_children)),
        source: only,
    };
}

pub fn lower_runtime_props(
    allocator: std.mem.Allocator,
    lowering: auto,
    element: Element,
    known_children: Atom,
    known_proto: Atom,
    sites_mod: auto,
    object_mod: auto,
): ValueId! {
    const hir = lowering.file.hir;
    let attributes = collect_attributes(allocator, hir, element.jsx, sites_mod)?;
    defer attributes.deinit();
    let write_idx: usize = 0;
    for (attr of attributes.items) {
        if (!sites_mod.is_named_key(hir.propAt(attr))) {
            attributes.items[write_idx] = attr;
            write_idx += 1;
        }
    }
    attributes.shrinkRetainingCapacity(write_idx);

    if (literal := find_props_literal(hir, attributes.items)) {
        const props = lowering.lower_expression(literal);
        if (lowered := lower_children(allocator, lowering, element, known_children, sites_mod)?) {
            lowering.set_position(element.position);
            lowering.emit_define_const(props, lowering.file.name_key(known_children), lowered.value);
        }
        return props;
    }

    const props_type = find_props_type(lowering.file, element);
    const has_children = sites_mod.has_any_jsx_children(hir, element.jsx);
    const layout = find_props_layout(allocator, lowering.file, props_type, attributes.items, has_children, known_children)?;
    let object = lowering.begin_object(layout);
    add_attributes(lowering, &object, attributes.items, known_proto, object_mod);
    if (lowered := lower_children(allocator, lowering, element, known_children, sites_mod)?) {
        lowering.set_position(element.position);
        add_named_property(lowering, &object, known_children, lowered.value, lowered.source);
    }
    lowering.set_position(element.position);
    return object_mod.finish_object(lowering, move object);
}

pub fn lower_create_element_props(
    allocator: std.mem.Allocator,
    lowering: auto,
    element: Element,
    known_children: Atom,
    known_proto: Atom,
    sites_mod: auto,
    object_mod: auto,
): ValueId! {
    let attributes = collect_attributes(allocator, lowering.file.hir, element.jsx, sites_mod)?;
    defer attributes.deinit();
    if (attributes.items.len == 0) {
        lowering.set_position(element.position);
        return lowering.builder.null_val();
    }
    const props_type = find_props_type(lowering.file, element);
    const layout = find_props_layout(allocator, lowering.file, props_type, attributes.items, false, known_children)?;
    let object = lowering.begin_object(layout);
    add_attributes(lowering, &object, attributes.items, known_proto, object_mod);
    lowering.set_position(element.position);
    return object_mod.finish_object(lowering, move object);
}
