// Source: bun-v1.5.0 src/aot/lower/convert/flows/parts.rs | Eco: decouple

pub const CheckerTypeId = u32;
pub const LEVELS_BELOW_FLOW: u8 = 2;

pub struct ResolvedValueType {
    ty: CheckerTypeId,
    shape_tag: u8,
}

fn contains_type(list: []const CheckerTypeId, needle: CheckerTypeId): bool {
    for (item of list) {
        if (item == needle) return true;
    }
    return false;
}

fn record_part(
    file: auto,
    source: CheckerTypeId,
    target: CheckerTypeId,
    levels: u8,
    flows_mod: auto,
) {
    if (flow_target := flows_mod.find_flow_target(file, target)) {
        flows_mod.record_flow_at(file, source, flow_target, levels);
    }
}

pub fn find_value_type(
    allocator: std.mem.Allocator,
    file: auto,
    ty: CheckerTypeId,
): (CheckerTypeId?)! {
    let current = ty;
    let visited = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer visited.deinit();
    while (true) {
        current = file.queries.without_nullish(current) catch return null;
        if (contains_type(visited.items, current)) {
            return null;
        }
        visited.append(current)?;
        const shape = file.queries.type_shape(current) catch return null;
        switch (shape.kind) {
            .TypeVariable tv => {
                if (constraint := tv.constraint) {
                    current = constraint;
                } else {
                    return null;
                }
            }
            else => return current,
        }
    }
}

fn find_function_declaration(file: auto, ty: CheckerTypeId): u64? {
    const shape = file.queries.type_shape(ty) catch return null;
    switch (shape.kind) {
        .Function signatures => {
            return file.queries.declaration_of_signatures(signatures.declared);
        }
        else => return null,
    }
}

fn is_one_function(file: auto, one: CheckerTypeId, other: CheckerTypeId): bool {
    const decl_one = find_function_declaration(file, one);
    if (decl_one == null) return false;
    const decl_other = find_function_declaration(file, other);
    if (decl_other == null) return false;
    return decl_one.? == decl_other.?;
}

fn record_symbol_member_flows(
    file: auto,
    source: CheckerTypeId,
    target: CheckerTypeId,
    flows_mod: auto,
) {
    const shape = file.queries.type_shape(source) catch return;
    let cls_id: u32 = 0;
    switch (shape.kind) {
        .Class c => cls_id = c,
        else => { return; }
    }
    const members = file.queries.class_shape(cls_id).members;
    for (member of members) {
        if (member.side != .Instance) continue;
        const sym_name = switch (member.name) {
            .Symbol name => name,
            else => continue,
        };
        const own_opt = file.queries.find_checked_member(source, sym_name) catch continue;
        const read_opt = file.queries.find_checked_member(target, sym_name) catch continue;
        if (own_opt == null || read_opt == null) continue;
        const own = own_opt.?;
        const read_as = read_opt.?;
        if (read_as.kind == .Setter) continue;
        const own_ty = own.checked catch continue;
        const read_ty = read_as.checked catch continue;
        record_part(file, own_ty, read_ty, 0, flows_mod);
    }
}

pub fn record_member_flows(
    file: auto,
    source: CheckerTypeId,
    target: CheckerTypeId,
    flows_mod: auto,
) {
    if (found := file.queries.members_typed_otherwise(source, target) catch null) {
        let methods_followed: usize = 0;
        for (member of found.members) {
            if (member.kind_in_base == .Setter) continue;
            if (member.is_method_above) {
                methods_followed += 1;
            }
            if (!is_one_function(file, member.checked, member.in_base)) {
                record_part(file, member.checked, member.in_base, 0, flows_mod);
            }
        }
        if (methods := found.methods_above) {
            if (methods.count == methods_followed) {
                file.queries.note_methods_followed(methods);
            }
        }
    }
    record_symbol_member_flows(file, source, target, flows_mod);
}

fn shape_has_parts(shape: auto): bool {
    switch (shape.kind) {
        .Class, .Object, .Array, .Tuple, .Builtin => return true,
        .Function sigs => return sigs.declared.len == 1,
        else => return false,
    }
}

pub fn record_flows_of_parts(
    allocator: std.mem.Allocator,
    file: auto,
    source_in: CheckerTypeId,
    target_in: CheckerTypeId,
    levels: u8,
    flows_mod: auto,
    types_mod: auto,
)! {
    const source_opt = find_value_type(allocator, file, source_in)?;
    if (source_opt == null) return;
    const source = source_opt.?;
    const source_shape = file.queries.type_shape(source) catch return;
    if (!shape_has_parts(source_shape)) return;

    const target_opt = find_value_type(allocator, file, target_in)?;
    if (target_opt == null) return;
    const target = target_opt.?;
    if (source == target) return;
    const target_shape = file.queries.type_shape(target) catch return;

    switch (source_shape.kind) {
        .Class, .Object => {
            switch (target_shape.kind) {
                .Object => record_member_flows(file, source, target, flows_mod),
                else => {}
            }
        }
        .Tuple src_tuple => {
            switch (target_shape.kind) {
                .Tuple dst_tuple => {
                    const count = @min(src_tuple.elements.len, dst_tuple.elements.len);
                    let idx: usize = 0;
                    while (idx < count) : (idx += 1) {
                        const elem = src_tuple.elements[idx];
                        const place = dst_tuple.elements[idx];
                        if (elem.kind != .Variadic && place.kind != .Variadic) {
                            record_part(file, elem.ty, place.ty, levels, flows_mod);
                        }
                    }
                }
                .Array, .Builtin => {
                    const held = types_mod.find_contents_type(file, target, .Element) ?? return;
                    for (elem of src_tuple.elements) {
                        if (elem.kind != .Variadic) {
                            record_part(file, elem.ty, held, levels, flows_mod);
                        }
                    }
                }
                else => {}
            }
        }
        .Array, .Builtin => {
            switch (target_shape.kind) {
                .Array, .Builtin => {
                    for (slot of types_mod.all_contents_slots()) {
                        const src_held = types_mod.find_contents_type(file, source, slot);
                        const dst_held = types_mod.find_contents_type(file, target, slot);
                        if (src_held != null && dst_held != null) {
                            record_part(file, src_held.?, dst_held.?, levels, flows_mod);
                        }
                    }
                }
                else => {}
            }
        }
        .Function returning => {
            switch (target_shape.kind) {
                .Function expecting => {
                    if (is_one_function(file, source, target)) return;
                    const ret_sig = file.queries.only_signature(returning) ?? return;
                    const exp_sig = file.queries.only_signature(expecting) ?? return;
                    const returned = file.queries.signature_result(ret_sig) catch return;
                    const expected = file.queries.signature_result(exp_sig) catch return;
                    record_part(file, returned, expected, levels, flows_mod);
                }
                else => {}
            }
        }
        else => {}
    }
}
