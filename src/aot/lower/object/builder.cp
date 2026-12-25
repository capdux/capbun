// Source: bun-v1.5.0 src/aot/lower/object/builder.rs | Eco: decouple

pub const ExprId = u32;
pub const LayoutId = u32;
pub const PropertyKeyId = u32;
pub const ValueId = u32;
pub const FieldIndex = u32;
pub const MOST_VALUES_THAT_WAIT_IN_REGISTERS: usize = 8;

pub union(enum) PropertyName { Constant: PropertyKeyId, Computed: ValueId }
pub struct WaitingElement { key: PropertyKeyId, value: ValueId, position: u32 }

pub struct PendingInitial {
    fields: std.array_list.Managed(FieldIndex),
    values: std.array_list.Managed(ValueId),
    prototype: ValueId?,

    static fn init(allocator: std.mem.Allocator): PendingInitial {
        return PendingInitial{
            fields: std.array_list.Managed(FieldIndex).init(allocator),
            values: std.array_list.Managed(ValueId).init(allocator),
            prototype: null,
        };
    }
    ~init() { _.fields.deinit(); _.values.deinit(); }
    fn contains(field: FieldIndex): bool {
        for (existing of _.fields.items) { if (existing == field) return true; }
        return false;
    }
    fn add(*_, field: FieldIndex, val: ValueId)! {
        _.fields.append(field)?;
        _.values.append(val)?;
    }
}

pub union(enum) ObjectState {
    Pending: PendingInitial,
    Open: ValueId,
    Finished: ValueId,
    ~init() {
        switch (_.*) {
            .Pending => _.Pending.~init(),
            .Open, .Finished => {}
        }
    }
}

pub struct ObjectBuilder {
    layout: LayoutId,
    state: ObjectState,
    waiting_names: std.array_list.Managed(WaitingElement),
    waiting_elements: std.array_list.Managed(WaitingElement),

    static fn init(allocator: std.mem.Allocator, layout: LayoutId): ObjectBuilder {
        return ObjectBuilder{
            layout: layout,
            state: ObjectState{ Pending: PendingInitial.init(allocator) },
            waiting_names: std.array_list.Managed(WaitingElement).init(allocator),
            waiting_elements: std.array_list.Managed(WaitingElement).init(allocator),
        };
    }
    ~init() { _.state.~init(); _.waiting_names.deinit(); _.waiting_elements.deinit(); }
}

pub fn costs_no_word_while_it_waits(lowering: auto, value: ValueId): bool {
    if (lowering.builder.is_constant(value)) return true;
    const kind = lowering.builder.function().kind;
    return kind == .Module || kind == .CommonJsModule;
}

pub fn open_head(lowering: auto, object: *ObjectBuilder): ValueId {
    switch (object.state) {
        .Open head => return head,
        .Finished head => return head,
        .Pending => {}
    }
    lowering.file.fragment.note_allocation(object.layout);
    const head = lowering.builder.new_object(
        object.layout, object.state.Pending.fields.items, null, object.state.Pending.values.items,
    );
    if (prototype := object.state.Pending.prototype) lowering.builder.set_literal_prototype(head, prototype, false);
    object.state.~init();
    object.state = ObjectState{ Open: head };
    return head;
}

fn define_waiting_names(lowering: auto, object: *ObjectBuilder) {
    if (object.waiting_names.items.len == 0) return;
    const head = open_head(lowering, object);
    const saved_pos = lowering.position();
    for (entry of object.waiting_names.items) {
        lowering.set_position(entry.position);
        lowering.emit_define(head, PropertyName{ Constant: entry.key }, entry.value);
    }
    object.waiting_names.clearRetainingCapacity();
    lowering.set_position(saved_pos);
}

pub fn define_waiting_elements(lowering: auto, object: *ObjectBuilder) {
    define_waiting_names(lowering, object);
    if (object.waiting_elements.items.len == 0) return;
    const head = open_head(lowering, object);
    const saved_pos = lowering.position();
    for (element of object.waiting_elements.items) {
        lowering.set_position(element.position);
        lowering.emit_define(head, PropertyName{ Constant: element.key }, element.value);
    }
    object.waiting_elements.clearRetainingCapacity();
    lowering.set_position(saved_pos);
}

pub fn finish_head(lowering: auto, object: *ObjectBuilder) {
    define_waiting_elements(lowering, object);
    const head = open_head(lowering, object);
    switch (object.state) {
        .Finished => { return; }
        else => {}
    }
    object.state = ObjectState{ Finished: lowering.builder.finish_object(head) };
}

pub fn emit_object_rest(allocator: std.mem.Allocator, lowering: auto, source: ValueId, excluded: []const PropertyName, layout_opt: LayoutId?): ValueId! {
    let excluded_keys = std.array_list.Managed(PropertyKeyId).init(allocator);
    defer excluded_keys.deinit();
    let excluded_values = std.array_list.Managed(ValueId).init(allocator);
    defer excluded_values.deinit();
    for (name of excluded) {
        switch (name) {
            .Constant key => excluded_keys.append(key)?,
            .Computed val => excluded_values.append(val)?,
        }
    }
    let active_layout: LayoutId? = null;
    if (layout := layout_opt) {
        if (lowering.file.lists_some_field(layout)) active_layout = layout;
    }
    if (active_layout == null) {
        return lowering.builder.copy_object(source, excluded_keys.items, excluded_values.items, false);
    }
    const layout = active_layout.?;
    lowering.file.fragment.note_allocation(layout);
    const empty_fields: [0]FieldIndex = [];
    const empty_vals: [0]ValueId = [];
    const head = lowering.builder.new_object(layout, empty_fields[0..0], null, empty_vals[0..0]);
    lowering.builder.copy_data_properties(head, source, excluded_keys.items, excluded_values.items);
    return lowering.builder.finish_object(head);
}

pub fn set_prototype(lowering: auto, object: *ObjectBuilder, prototype: ValueId) {
    switch (object.state) {
        .Pending => {
            if (object.state.Pending.prototype == null) {
                object.state.Pending.prototype = prototype;
                return;
            }
        }
        else => {}
    }
    lowering.builder.set_literal_prototype(open_head(lowering, object), prototype, false);
}

pub fn add_property(lowering: auto, object: *ObjectBuilder, name: PropertyName, initial_value: ValueId, source: ExprId?, convert_mod: auto)! {
    let value = initial_value;
    let field_opt: FieldIndex? = null;
    switch (name) {
        .Constant key => {
            if (lowering.file.find_element_index(key) != null) {
                lowering.file.fragment.note_write(key);
                object.waiting_elements.append(WaitingElement{ key: key, value: value, position: lowering.position() })?;
                const fits = costs_no_word_while_it_waits(lowering, value)
                    || object.waiting_elements.items.len <= MOST_VALUES_THAT_WAIT_IN_REGISTERS;
                if (!fits || !lowering.may_wait_with(object.waiting_elements.items.len)) define_waiting_elements(lowering, object);
                return;
            }
            lowering.file.fragment.note_write(key);
            field_opt = lowering.file.find_field(object.layout, key);
        }
        .Computed => define_waiting_elements(lowering, object),
    }

    const costs_no_word = costs_no_word_while_it_waits(lowering, value);
    if (field := field_opt) {
        const position = lowering.file.position_of_member(object.layout, field, source);
        value = lowering.convert_initializer(value, position, source);
        switch (object.state) {
            .Pending => {
                const count = object.state.Pending.values.items.len;
                if ((costs_no_word || count < MOST_VALUES_THAT_WAIT_IN_REGISTERS)
                    && object.waiting_names.items.len == 0
                    && convert_mod.establishes_type(position)
                    && !object.state.Pending.contains(field)
                    && lowering.may_wait_with(count))
                {
                    object.state.Pending.add(field, value)?;
                    return;
                }
            }
            else => {}
        }
    }

    switch (object.state) {
        .Pending => {
            switch (name) {
                .Constant key => {
                    const waiting = object.state.Pending.values.items.len + object.waiting_names.items.len;
                    if ((costs_no_word || waiting < MOST_VALUES_THAT_WAIT_IN_REGISTERS) && lowering.may_wait_with(waiting)) {
                        object.waiting_names.append(WaitingElement{ key: key, value: value, position: lowering.position() })?;
                        return;
                    }
                }
                .Computed => {}
            }
        }
        else => {}
    }

    define_waiting_names(lowering, object);
    lowering.emit_define(open_head(lowering, object), name, value);
}
