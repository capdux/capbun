// Source: bun-v1.5.0 src/aot/lower/convert/members.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import lower_patterns from "./patterns.cp";

pub const TypeId = ir_ids.TypeId;
pub const ValueId = ir_ids.ValueId;
pub const CheckerTypeId = u32;
pub const ExprId = u32;

pub struct FoundMember {
    types: u64,
    is_optional: bool,
}

fn classify_lookup(file: auto, lookup: auto): FoundMember? {
    const ok_val = lookup catch return null;
    return switch (ok_val) {
        .Member member => FoundMember{ types: file.encode_position_types(member.types), is_optional: member.is_optional },
        .Index signature => FoundMember{ types: file.encode_position_types(signature.types), is_optional: false },
        .Absent => null,
    };
}

fn look_up_member(file: auto, access: ExprId): FoundMember? {
    const found = resolve_member(file, access);
    const written: CheckerTypeId? = if (f := found) file.written_of_position_types(f.types) else null;
    file.types.conversions.written_expressions.put(access, written) catch {};
    return found;
}

fn resolve_member(file: auto, access: ExprId): FoundMember? {
    const pair_opt = file.hir.member_key(access);
    if (pair_opt == null) return null;
    const pair = pair_opt.?;
    const object = pair.object;
    return switch (pair.key) {
        .Name name => {
            if (written := find_written_type(file, object)) {
                const stripped = file.queries.without_nullish(written) catch null;
                if (receiver := stripped) {
                    const hit = classify_lookup(file, file.queries.find_member(receiver, name));
                    if (hit != null) return hit;
                }
            }
            return classify_lookup(file, file.queries.member_access(access));
        }
        .Computed index => {
            const hit = classify_lookup(file, file.queries.member_access(access));
            if (hit != null) return hit;
            return look_up_element(file, object, index);
        }
        .PrivateName => null,
    };
}

fn look_up_element(file: auto, object: ExprId, index: ExprId): FoundMember? {
    const written_obj = find_written_type(file, object);
    if (written_obj == null) return null;
    if (!has_number_type_inline(file, index)) {
        return null;
    }
    const is_any_element = file.find_constant(index) == null;
    const contents = find_contents_type(file, written_obj.?, is_any_element);
    if (contents == null) return null;
    return FoundMember{
        types: file.make_written_only_position_types(contents.?),
        is_optional: false,
    };
}

pub fn find_array_element_type(file: auto, container: CheckerTypeId): CheckerTypeId? {
    const present = file.queries.without_nullish(container) catch return null;
    const shape = file.queries.type_shape(present) catch return null;
    return switch (shape.kind) {
        .Array arr => arr.element,
        .Int32 info => find_array_element_type(file, info.base),
        else => null,
    };
}

fn has_number_type(allocator: std.mem.Allocator, file: auto, expression: ExprId): bool {
    const ty = file.queries.expression_type(expression) catch return false;
    let pending = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer pending.deinit();
    pending.append(ty) catch return false;
    while (pending.items.len > 0) {
        const current = pending.pop();
        const shape = file.queries.type_shape(current) catch return false;
        switch (shape.kind) {
            .Number, .NumberLiteral, .NumericEnumMember => {}
            .Union members => {
                pending.appendSlice(members) catch return false;
            }
            .Int32 info => {
                pending.append(info.base) catch return false;
            }
            else => return false,
        }
    }
    return true;
}

fn has_number_type_inline(file: auto, expression: ExprId): bool {
    const ty = file.queries.expression_type(expression) catch return false;
    let stack: [16]CheckerTypeId = undefined;
    let sp: usize = 0;
    stack[sp] = ty;
    sp += 1;
    while (sp > 0) {
        sp -= 1;
        const current = stack[sp];
        const shape = file.queries.type_shape(current) catch return false;
        switch (shape.kind) {
            .Number, .NumberLiteral, .NumericEnumMember => {}
            .Union members => {
                for (m of members) {
                    if (sp >= stack.len) return false;
                    stack[sp] = m;
                    sp += 1;
                }
            }
            .Int32 info => {
                if (sp >= stack.len) return false;
                stack[sp] = info.base;
                sp += 1;
            }
            else => return false,
        }
    }
    return true;
}

fn is_added_by_an_interface_to_what_it_extends(file: auto, read: ExprId): bool {
    const pair_opt = file.hir.member_key(read);
    if (pair_opt == null) return false;
    const pair = pair_opt.?;
    const name = switch (pair.key) {
        .Name n => n,
        else => return false,
    };
    const ty = file.queries.expression_type(pair.object) catch return false;
    const present = file.queries.without_nullish(ty) catch return false;
    const iface = switch (file.queries.object_origin(present)) {
        .Symbol sym => sym,
        else => return false,
    };
    const bases = file.queries.declared_base_types(iface) catch return false;
    if (bases.len == 0) return false;
    for (base of bases) {
        const lookup = file.queries.find_member(base, name) catch continue;
        switch (lookup) {
            .Member => return false,
            else => {}
        }
    }
    return true;
}

pub fn find_objects_expected_of_member_read(file: auto, object: ExprId): TypeId? {
    if (!file.is_checked()) {
        return null;
    }
    let read = object;
    while (true) {
        switch (file.hir.exprAt(read).kind) {
            .NonNull operand => { read = operand; }
            else => break,
        }
    }
    if (!is_added_by_an_interface_to_what_it_extends(file, read)) {
        return null;
    }
    const checked = file.queries.expression_type(object);
    const expected = file.create_member_position(file.make_unwritten_position_types(checked)).ty;
    const names_layouts = file.fragment.types.get(expected).layouts.len > 0;
    if (names_layouts) return expected;
    return null;
}

pub fn find_written_type(file: auto, expression: ExprId): CheckerTypeId? {
    if (cached := file.types.conversions.written_expressions.get(expression)) {
        return cached;
    }
    const written = compute_written_type(file, expression);
    file.types.conversions.written_expressions.put(expression, written) catch {};
    return written;
}

fn compute_written_type(file: auto, expression: ExprId): CheckerTypeId? {
    return switch (file.hir.exprAt(expression).kind) {
        .Ident => switch (file.bound.binding(expression)) {
            .Symbol symbol => {
                const canonical = file.queries.canonical_symbol(file.file, symbol);
                return file.queries.written_variable_type(canonical).written();
            }
            .Arguments, .CommonJs, .Free => null,
        },
        .Dot, .Index => {
            const found = look_up_member(file, expression);
            if (f := found) return file.written_of_position_types(f.types);
            return null;
        }
        .Call, .New, .TaggedTemplate => {
            const target_opt = file.queries.resolved_call(expression) catch return null;
            if (target := target_opt) return target.result.written.written();
            return null;
        }
        .As info => file.queries.written_type(info.ty).written(),
        .Satisfies info => find_written_type(file, info.expr),
        .NonNull inner => find_written_type(file, inner),
        .AsConst inner => find_written_type(file, inner),
        .Instantiation info => find_written_type(file, info.expr),
        .Await operand => {
            const operand_type = find_written_type(file, operand);
            if (operand_type == null) return null;
            return file.queries.awaited_type(operand_type.?) catch null;
        }
        else => null,
    };
}

fn find_contents_type(file: auto, container: CheckerTypeId, is_any_element: bool): CheckerTypeId? {
    const element = find_array_element_type(file, container);
    if (element != null || !is_any_element) {
        return element;
    }
    if (lower_patterns.find_tuple_elements(file, container) == null) {
        return null;
    }
    const held = file.collect_element_types_from(container, 0);
    if (held.len == 0) return null;
    return file.queries.union_of(held) catch null;
}

pub fn claim_member_read_like_an_object(func: auto, object: ExprId, value: ValueId): ValueId {
    if (expected := find_objects_expected_of_member_read(func.file, object)) {
        return func.expect_type(value, expected);
    }
    return value;
}

pub fn convert_to_member(func: auto, access: ExprId, value: ValueId, source: ExprId?): ValueId {
    const found_opt = look_up_member(func.file, access);
    if (found_opt == null) return value;
    const found = found_opt.?;
    const decoded = func.file.decode_position_types(found.types);
    const pos_opt = func.file.find_int32_position(decoded, decoded.written, found.is_optional);
    if (pos_opt == null) return value;
    const position = pos_opt.?;
    func.describe_int32_flow_into_member(position, access, source);
    return func.convert(value, position, source);
}
