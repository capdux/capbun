// Source: bun-v1.5.0 src/aot/lower/data/values.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import ir_types from "../../ir/types.cp";

pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const TypeTable = ir_types.TypeTable;
pub const Atom = u32;
pub const ExprId = u32;
pub const PropId = u32;

const MAX_LINEAR_SEARCH_MEMBERS: usize = 8;

pub union(enum) DataPart { Expression: ExprId, ValueIndex: usize }
pub union(enum) CompositeKind {
    ArrayLiteral: struct { literal: ExprId, items_start: u32, items_len: u32 },
    ObjectLiteral: struct { literal: ExprId, props_start: u32, props_len: u32 },
    ArrayValue: usize,
    ObjectValue: usize,
}

struct WalkFrame {
    composite: CompositeKind,
    next_child: usize,
    first_node: usize,
    fn take_child(*_, hir: auto, data_pool: auto): DataPart? {
        const index = _.next_child;
        _.next_child += 1;
        switch (_.composite) {
            .ArrayLiteral arr => return if (index < @as(usize, arr.items_len)) DataPart{ Expression: hir.id_at_span(arr.items_start, arr.items_len, index) } else null,
            .ObjectLiteral obj => return if (index < @as(usize, obj.props_len)) DataPart{ Expression: hir.propAt(obj.props_start + @as(u32, @intCast(index))).value } else null,
            .ArrayValue arr_ref => { if (elem_idx := data_pool.array_elem(arr_ref, index)) return DataPart{ ValueIndex: elem_idx }; return null; }
            .ObjectValue obj_ref => { if (val_idx := data_pool.object_entry_value(obj_ref, index)) return DataPart{ ValueIndex: val_idx }; return null; }
        }
    }
}

pub struct LayoutMemberEntry { key: PropertyKeyId, is_field: bool }

pub fn create_node(allocator: std.mem.Allocator, file: auto, data_pool: auto, root: DataPart): @TypeOf(file.make_undefined_data_node())! {
    const NodeType = @TypeOf(file.make_undefined_data_node());
    const hir = file.hir;
    let frames = std.array_list.Managed(WalkFrame).init(allocator);
    defer frames.deinit();
    let finished = std.array_list.Managed(NodeType).init(allocator);
    defer finished.deinit();

    visit(allocator, file, data_pool, root, *frames, *finished)?;
    while (frames.items.len > 0) {
        const last_idx = frames.items.len - 1;
        if (child := frames.items[last_idx].take_child(hir, data_pool)) {
            visit(allocator, file, data_pool, child, *frames, *finished)?;
            continue;
        }
        const composite = frames.items[last_idx].composite;
        const first_node = frames.items[last_idx].first_node;
        * = frames.pop();

        let children = std.array_list.Managed(NodeType).init(allocator);
        defer children.deinit();
        children.appendSlice(finished.items[first_node..])?;
        finished.shrinkRetainingCapacity(first_node);

        let node: @TypeOf(file.make_undefined_data_node()) = undefined;
        switch (composite) {
            .ArrayLiteral arr => node = file.make_array_data_node(file.array_literal_contents(arr.literal), children.items),
            .ObjectLiteral obj => node = finish_object_literal(allocator, file, obj.literal, obj.props_start, obj.props_len, children.items)?,
            .ArrayValue => node = file.make_array_data_node(TypeTable.ANYTHING, children.items),
            .ObjectValue obj_ref => node = finish_object_value(allocator, file, data_pool, obj_ref, children.items)?,
        }
        finished.append(node)?;
    }
    return finished.pop().?;
}

fn visit(
    allocator: std.mem.Allocator,
    file: auto,
    data_pool: auto,
    part: DataPart,
    frames: *std.array_list.Managed(WalkFrame),
    finished: auto,
)! {
    const first_node = finished.items.len;
    switch (part) {
        .Expression init_expr => {
            let literal = init_expr;
            while (true) {
                if (node := create_folded_node(allocator, file, data_pool, literal)?) {
                    finished.append(node)?;
                    return;
                }
                if (operand := file.hir.type_assertion_operand(literal)) {
                    literal = operand;
                    continue;
                }
                switch (file.hir.exprAt(literal).kind) {
                    .Array items => {
                        frames.append(WalkFrame{
                            composite: CompositeKind{
                                ArrayLiteral: .{
                                    literal: literal,
                                    items_start: items.start,
                                    items_len: items.len,
                                },
                            },
                            next_child: 0,
                            first_node: first_node,
                        })?;
                        return;
                    }
                    .Object props => {
                        frames.append(WalkFrame{
                            composite: CompositeKind{
                                ObjectLiteral: .{
                                    literal: literal,
                                    props_start: props.start,
                                    props_len: props.len,
                                },
                            },
                            next_child: 0,
                            first_node: first_node,
                        })?;
                        return;
                    }
                    else => {
                        finished.append(file.make_undefined_data_node())?;
                        return;
                    }
                }
            }
        }
        .ValueIndex val_idx => {
            const val = data_pool.get(val_idx);
            switch (val) {
                .Undefined => finished.append(file.make_undefined_data_node())?,
                .Null => finished.append(file.make_null_data_node())?,
                .Boolean b => finished.append(file.make_bool_data_node(b))?,
                .Number n => finished.append(file.make_number_data_node(n))?,
                .String s => finished.append(file.make_string_data_node(file.intern_atom(s)))?,
                .BigInt d => finished.append(file.make_bigint_data_node(file.intern_atom(d)))?,
                .Temporal => unreachable,
                .Array arr_ref => {
                    frames.append(WalkFrame{
                        composite: CompositeKind{ ArrayValue: arr_ref },
                        next_child: 0,
                        first_node: first_node,
                    })?;
                }
                .Object obj_ref => {
                    frames.append(WalkFrame{
                        composite: CompositeKind{ ObjectValue: obj_ref },
                        next_child: 0,
                        first_node: first_node,
                    })?;
                }
            }
        }
    }
}

fn convert_int32_member(lowering: auto, literal: ExprId, property: PropId) {
    const file = lowering.file;
    const layout = file.literal_layout(literal);
    const key = constant_key(file, property);
    const field_opt = file.find_field(layout, key);
    if (field_opt == null) {
        return;
    }
    const value = file.hir.propAt(property).value;
    const position = file.position_of_member(layout, field_opt.?, value);
    switch (file.decisions().constant(file.hir, value)) {
        .Constant constant => {
            if (!position.flags.contains_int32_promise()) {
                return;
            }
            const emitted = lowering.emit_constant(constant);
            lowering.convert_initializer(emitted, position, value);
        }
        else => {}
    }
}

pub fn convert_int32_members(
    allocator: std.mem.Allocator,
    lowering: auto,
    root: ExprId,
    positions_mod: auto,
)! {
    const hir = lowering.file.hir;
    let pending = std.array_list.Managed(ExprId).init(allocator);
    defer pending.deinit();
    pending.append(root)?;

    while (pending.items.len > 0) {
        const expression = pending.pop().?;
        const literal = hir.skip_type_assertions(expression);
        switch (hir.exprAt(literal).kind) {
            .Array items => {
                for (item of hir.ids(items)) {
                    pending.append(item)?;
                }
            }
            .Object properties => {
                const layout = lowering.file.literal_layout(literal);
                lowering.file.make_positions_of_fields(layout);
                const has_promise = positions_mod.has_int32_promise(lowering.file);
                for (property of properties.iter()) {
                    if (has_promise) {
                        convert_int32_member(lowering, literal, property);
                    }
                    pending.append(hir.propAt(property).value)?;
                }
            }
            else => {}
        }
    }
}

fn create_folded_node(
    allocator: std.mem.Allocator,
    file: auto,
    data_pool: auto,
    expression: ExprId,
): (@TypeOf(file.make_undefined_data_node())?)! {
    const decisions = file.decisions();
    switch (decisions.decision(expression)) {
        .Constant constant => return create_leaf(file, constant),
        .Data val_idx => return create_node(allocator, file, data_pool, DataPart{ ValueIndex: val_idx })?,
        .DeferredData, .GlobalPath => return file.make_undefined_data_node(),
        .Unknown => {}
    }
    switch (decisions.constant(file.hir, expression)) {
        .Constant constant => return create_leaf(file, constant),
        .ConstantOutsideDeadZone constant => return create_leaf(file, constant),
        .Unknown => return null,
    }
}

pub fn create_leaf(file: auto, constant: auto): @TypeOf(file.make_undefined_data_node()) {
    switch (constant) {
        .Undefined => return file.make_undefined_data_node(),
        .Null => return file.make_null_data_node(),
        .Boolean value => return file.make_bool_data_node(value),
        .Number value => return file.make_number_data_node(value),
        .String text => return file.make_string_data_node(file.intern_atom(text)),
        .BigInt digits => return file.make_bigint_data_node(file.intern_atom(digits)),
    }
}

pub fn create_deferred_node(
    allocator: std.mem.Allocator,
    file: auto,
    data_pool: auto,
): (@TypeOf(file.make_undefined_data_node())?)! {
    const manifests = file.inputs.page_manifests;
    let lo: usize = 0;
    let hi: usize = manifests.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (manifests[mid].file < file.file) {
            lo = mid + 1;
        } else if (manifests[mid].file > file.file) {
            hi = mid;
        } else {
            return create_node(allocator, file, data_pool, DataPart{ ValueIndex: manifests[mid].value_idx })?;
        }
    }
    return null;
}

pub fn to_property_key(file: auto, constant: auto): PropertyKeyId {
    switch (constant) {
        .String text => return file.name_key(text),
        .Number number => {
            let num_buf: [64]u8 = undefined;
            const formatted = file.number_to_string(number, num_buf[0..64]);
            return intern_text_key(file, formatted);
        }
        .BigInt digits => return file.atom_key(digits),
        .Boolean b => return intern_text_key(file, if (b) "true" else "false"),
        .Null => return intern_text_key(file, "null"),
        .Undefined => return intern_text_key(file, "undefined"),
    }
}

fn finish_object_literal(allocator: std.mem.Allocator, file: auto, literal: ExprId, props_start: u32, props_len: u32, values: auto): @TypeOf(file.make_undefined_data_node())! {
    const layout = file.literal_layout(literal);
    const searches_linearly = @as(usize, props_len) <= MAX_LINEAR_SEARCH_MEMBERS;
    const MemberType = @TypeOf(file.make_data_member(undefined, file.make_undefined_data_node()));
    let members = std.array_list.Managed(MemberType).init(allocator);
    errdefer members.deinit();
    members.ensureTotalCapacity(values.len)?;
    let member_indexes = std.AutoHashMap(PropertyKeyId, usize).init(allocator);
    defer member_indexes.deinit();
    let idx: usize = 0;
    while (idx < values.len) : (idx += 1) {
        const key = constant_key(file, props_start + @as(u32, @intCast(idx)));
        const value = values[idx];
        let target_idx: usize = members.items.len;
        if (searches_linearly) {
            let mi: usize = 0;
            while (mi < members.items.len) : (mi += 1) { if (members.items[mi].key == key) { target_idx = mi; break; } }
        } else if (existing := member_indexes.get(key)) { target_idx = existing; } else { member_indexes.put(key, target_idx)?; }
        if (target_idx < members.items.len) { members.items[target_idx].value = value; } else { members.append(file.make_data_member(key, value))?; }
    }
    return file.make_object_data_node(layout, move members);
}

pub fn create_object_node(
    allocator: std.mem.Allocator,
    file: auto,
    layout: LayoutId,
    entries: auto,
): @TypeOf(file.make_undefined_data_node())! {
    const MemberType = @TypeOf(file.make_data_member(undefined, file.make_undefined_data_node()));
    let members = std.array_list.Managed(MemberType).init(allocator);
    errdefer members.deinit();
    members.ensureTotalCapacity(entries.len)?;

    let places = std.AutoHashMap(PropertyKeyId, usize).init(allocator);
    defer places.deinit();

    for (entry of entries) {
        const key = to_property_key(file, entry.key);
        const value = create_leaf(file, entry.value);
        let place: usize = members.items.len;
        if (existing := places.get(key)) {
            place = existing;
        } else {
            places.put(key, place)?;
        }
        if (place < members.items.len) {
            members.items[place].value = value;
        } else {
            members.append(file.make_data_member(key, value))?;
        }
    }
    return file.make_object_data_node(layout, move members);
}

fn finish_object_value(allocator: std.mem.Allocator, file: auto, data_pool: auto, obj_ref: usize, values: auto): @TypeOf(file.make_undefined_data_node())! {
    let layout_members = std.array_list.Managed(LayoutMemberEntry).init(allocator);
    defer layout_members.deinit();
    layout_members.ensureTotalCapacity(values.len)?;
    let idx: usize = 0;
    while (idx < values.len) : (idx += 1) {
        layout_members.append(LayoutMemberEntry{ key: file.name_key(data_pool.object_entry_name(obj_ref, idx)), is_field: true })?;
    }
    const layout = file.untyped_layout(layout_members.items);
    const MemberType = @TypeOf(file.make_data_member(undefined, file.make_undefined_data_node()));
    let members = std.array_list.Managed(MemberType).init(allocator);
    errdefer members.deinit();
    members.ensureTotalCapacity(values.len)?;
    idx = 0;
    while (idx < values.len) : (idx += 1) members.append(file.make_data_member(layout_members.items[idx].key, values[idx]))?;
    return file.make_object_data_node(layout, move members);
}

fn constant_key(file: auto, property: PropId): PropertyKeyId {
    const runtime_key = file.hir.runtime_property_key(property);
    let folded = file.unknown_folded_value();
    switch (runtime_key) {
        .Name name => return file.name_key(name),
        .Computed key_expr => folded = file.decisions().constant(file.hir, key_expr),
        else => {}
    }
    switch (folded) {
        .Constant constant => return to_property_key(file, constant),
        .ConstantOutsideDeadZone constant => return to_property_key(file, constant),
        .Unknown => return intern_text_key(file, ""),
    }
}

fn intern_text_key(file: auto, text: []const u8): PropertyKeyId {
    const interned = file.intern_bytes(text);
    return file.text_key(interned);
}
