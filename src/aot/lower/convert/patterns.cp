// Source: bun-v1.5.0 src/aot/lower/convert/patterns.rs | Eco: decouple

import ir_declared from "../../ir/declared.cp";
import ir_gen from "../../ir/generated.cp";
import ir_types from "../../ir/types.cp";
import lower_contents from "../types/contents.cp";

pub const ContentsSlot = ir_gen.ContentsSlot;
pub const DeclaredType = ir_declared.DeclaredType;
pub const PositionFlags = ir_declared.PositionFlags;
pub const Primitives = ir_types.Primitives;
pub const CheckerTypeId = u32;
pub const PatId = u32;

const I32_MIN_I64: i64 = -2147483648;
const I32_MAX_I64: i64 = 2147483647;

fn type_read_into_binding(file: auto, pattern: PatId): CheckerTypeId? {
    return switch (file.bound.pat_parent[pattern]) {
        .Prop, .Elem => file.queries.binding_type(pattern) catch null,
        .Var declaration => {
            const var_decl = file.hir.varDeclAt(declaration);
            if (var_decl.ty.is_some()) {
                return null;
            }
            if (var_decl.init.is_none()) {
                return file.queries.binding_type(pattern) catch null;
            }
            const read = file.skip_type_syntax(var_decl.init);
            const is_read = switch (file.hir.exprAt(read).kind) {
                .Dot, .Index => true,
                else => false,
            };
            const is_stated = is_read
                && !file.is_statically_resolved(read)
                && !file.reads_field_that_may_be_absent(read);
            if (is_stated) {
                return file.queries.expression_type(read) catch null;
            }
            return null;
        }
        .Param, .None => null,
    };
}

pub fn position_of_int32_binding(file: auto, pattern: PatId): DeclaredType? {
    const ty = type_read_into_binding(file, pattern) ?? return null;
    const mapped = file.map_type_at(ty);
    const held = file.fragment.types.get(mapped.ty);
    const range = held.integer_range() ?? return null;
    if (mapped.is_checked
        && !held.primitives.contains(Primitives.NUMBER)
        && range.minimum >= I32_MIN_I64
        && range.maximum <= I32_MAX_I64)
    {
        return DeclaredType.new(mapped, null, PositionFlags.default());
    }
    return null;
}

pub fn find_element_type(file: auto, list: CheckerTypeId, index: usize): CheckerTypeId? {
    const stripped_opt = file.queries.without_nullish(list) catch null;
    if (stripped := stripped_opt) {
        const shape_opt = file.queries.type_shape(stripped) catch null;
        if (shape := shape_opt) {
            switch (shape.kind) {
                .Union members => {
                    let common: CheckerTypeId? = null;
                    for (member_list of members) {
                        const element = find_element_type(file, member_list, index) ?? continue;
                        if (prev := common) {
                            if (prev != element) return null;
                        }
                        common = element;
                    }
                    return common;
                }
                else => {}
            }
        }
    }
    const elements_opt = find_tuple_elements(file, list);
    if (elements_opt == null) {
        return lower_contents.find_contents_type(file, list, ContentsSlot.Element);
    }
    const elements = elements_opt.?;
    let first_variable: usize = elements.len;
    let cached_hit = false;
    if (cached := file.types.first_variable_element) {
        if (cached.asked == list) {
            first_variable = cached.position;
            cached_hit = true;
        }
    }
    if (!cached_hit) {
        let pos: usize = 0;
        while (pos < elements.len) : (pos += 1) {
            switch (elements[pos].kind) {
                .Rest, .Variadic => {
                    first_variable = pos;
                    break;
                }
                else => {}
            }
        }
        file.types.first_variable_element = .{ asked: list, position: first_variable };
    }
    const target_idx = @min(index, first_variable);
    if (target_idx >= elements.len) {
        return null;
    }
    const element = elements[target_idx];
    return switch (element.kind) {
        .Required, .Optional, .Rest => element.ty,
        .Variadic => null,
    };
}

pub fn collect_element_types_from(allocator: std.mem.Allocator, file: auto, list: CheckerTypeId, first: usize): std.array_list.Managed(CheckerTypeId)! {
    let types = std.array_list.Managed(CheckerTypeId).init(allocator);
    errdefer types.deinit();
    const elements_opt = find_tuple_elements(file, list);
    if (elements_opt == null) {
        if (elem := lower_contents.find_contents_type(file, list, ContentsSlot.Element)) {
            types.append(elem)?;
        }
        return types;
    }
    const elements = elements_opt.?;
    let position: usize = 0;
    while (position < elements.len) : (position += 1) {
        const element = elements[position];
        switch (element.kind) {
            .Required, .Optional => {
                if (position >= first) {
                    types.append(element.ty)?;
                }
            }
            .Rest => types.append(element.ty)?,
            .Variadic => {
                if (elem := lower_contents.find_contents_type(file, element.ty, ContentsSlot.Element)) {
                    types.append(elem)?;
                }
            }
        }
    }
    return move types;
}

pub fn find_tuple_elements(file: auto, list: CheckerTypeId): (@TypeOf(file.empty_tuple_elements()))? {
    const stripped = file.queries.without_nullish(list) catch return null;
    const shape = file.queries.type_shape(stripped) catch return null;
    return switch (shape.kind) {
        .Tuple t => t.elements,
        else => null,
    };
}
