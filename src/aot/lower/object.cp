// Source: bun-v1.5.0 src/aot/lower/object.rs | Eco: decouple

pub import builder from "./object/builder.cp";
pub import emitted_enum from "./object/emitted_enum.cp";
pub import literal from "./object/literal.cp";
import ir_ids from "../ir/ids.cp";

pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const ValueId = ir_ids.ValueId;

pub const MOST_VALUES_THAT_WAIT_IN_REGISTERS = builder.MOST_VALUES_THAT_WAIT_IN_REGISTERS;
pub const set_prototype = builder.set_prototype;
pub const EnumsThatStayAsBorn = emitted_enum.EnumsThatStayAsBorn;
pub const lower_object_literal = literal.lower_object_literal;
pub const ListsInside = literal.ListsInside;
pub const is_born_level_by_level = literal.is_born_level_by_level;
pub const is_empty_without_prototype = literal.is_empty_without_prototype;

pub struct WaitingElement { key: PropertyKeyId, value: ValueId, position: u32 }

pub struct InitialFields {
    fields: std.array_list.Managed(u32),
    values: std.array_list.Managed(ValueId),
    present: std.array_list.Managed(u64),
    prototype: ValueId?,

    static fn init(allocator: std.mem.Allocator): InitialFields {
        return InitialFields{
            fields: std.array_list.Managed(u32).init(allocator),
            values: std.array_list.Managed(ValueId).init(allocator),
            present: std.array_list.Managed(u64).init(allocator),
            prototype: null,
        };
    }

    ~init() { _.fields.deinit(); _.values.deinit(); _.present.deinit(); }

    fn contains(field: u32): bool {
        const idx = @as(usize, @intCast(field)) / 64;
        if (idx >= _.present.items.len) return false;
        const shift = @as(u6, @intCast(field % 64));
        return (_.present.items[idx] & (@as(u64, 1) << shift)) != 0;
    }

    fn add(*_, field: u32, value: ValueId)! {
        std.debug.assert(!_.contains(field));
        const word = @as(usize, @intCast(field)) / 64;
        while (_.present.items.len <= word) {
            _.present.append(0)?;
        }
        const shift = @as(u6, @intCast(field % 64));
        _.present.items[word] |= @as(u64, 1) << shift;
        _.fields.append(field)?;
        _.values.append(value)?;
    }
}

pub union(enum) ObjectState {
    Pending: InitialFields,
    Open: ValueId,
    Finished: ValueId,
}

pub struct ObjectBuilder {
    layout: LayoutId,
    state: ObjectState,
    waiting_elements: std.array_list.Managed(WaitingElement),
    waiting_names: std.array_list.Managed(WaitingElement),

    ~init() {
        switch (_.state) {
            .Pending *fields => fields.~init(),
            else => {},
        }
        _.waiting_elements.deinit();
        _.waiting_names.deinit();
    }
}

pub fn begin_object(allocator: std.mem.Allocator, layout: LayoutId): ObjectBuilder {
    return ObjectBuilder{
        layout: layout,
        state: ObjectState{ Pending: InitialFields.init(allocator) },
        waiting_elements: std.array_list.Managed(WaitingElement).init(allocator),
        waiting_names: std.array_list.Managed(WaitingElement).init(allocator),
    };
}

pub fn begin_dictionary(allocator: std.mem.Allocator, lowering: auto): ObjectBuilder {
    const head = lowering.builder.new_dictionary();
    let empty_members: [0]u8 = undefined;
    return ObjectBuilder{
        layout: lowering.file.untyped_layout(empty_members[0..0]),
        state: ObjectState{ Finished: head },
        waiting_elements: std.array_list.Managed(WaitingElement).init(allocator),
        waiting_names: std.array_list.Managed(WaitingElement).init(allocator),
    };
}

pub fn begin_copy(allocator: std.mem.Allocator, lowering: auto, source: ValueId): ObjectBuilder {
    let empty_u8: [0]u8 = undefined;
    const head = lowering.builder.copy_object(source, empty_u8[0..0], empty_u8[0..0], false);
    return ObjectBuilder{
        layout: lowering.file.untyped_layout(empty_u8[0..0]),
        state: ObjectState{ Finished: head },
        waiting_elements: std.array_list.Managed(WaitingElement).init(allocator),
        waiting_names: std.array_list.Managed(WaitingElement).init(allocator),
    };
}

pub fn add_spread(lowering: auto, object: *ObjectBuilder, source: ValueId) {
    lowering.define_waiting_elements(object);
    const head = lowering.open_head(object);
    let empty_u8: [0]u8 = undefined;
    lowering.builder.copy_data_properties(head, source, empty_u8[0..0], empty_u8[0..0]);
}

pub fn finish_object(lowering: auto, object: *ObjectBuilder): ValueId {
    lowering.finish_head(object);
    return lowering.open_head(object);
}
