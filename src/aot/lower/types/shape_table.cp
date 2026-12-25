// Source: bun-v1.5.0 src/aot/lower/types/shape_table.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_ids from "../../ir/ids.cp";
import ir_generated from "../../ir/generated.cp";
import ir_name_class from "../../ir/name_class.cp";

pub const BuiltinClass = builtin_id.BuiltinClass;
pub const LayoutId = ir_ids.LayoutId;
pub const TypeId = ir_ids.TypeId;
pub const MAX_TRACKED_INTEGER = ir_generated.MAX_TRACKED_INTEGER;
pub const NameClass = ir_name_class.NameClass;
pub const CheckerTypeId = u32;

const I32_MIN_I64: i64 = -2147483648;
const I32_MAX_I64: i64 = 2147483647;

pub enum EdgeKind {
    Transparent,
    Contents,
}

pub struct TypeEdge {
    kind: EdgeKind,
    target: CheckerTypeId,
}

pub struct MappedResult {
    ty: TypeId,
    is_checked: bool,

    static fn checked(ty: TypeId): MappedResult {
        return MappedResult{ ty: ty, is_checked: true };
    }

    static fn expected(ty: TypeId): MappedResult {
        return MappedResult{ ty: ty, is_checked: false };
    }
}

pub struct NumberLiteralResult {
    is_tracked: bool,
    integer: i64,
}

pub fn classify_number_literal(value: f64): NumberLiteralResult {
    if (std.math.isNan(value) || std.math.isInf(value)) {
        return NumberLiteralResult{ is_tracked: false, integer: 0 };
    }
    if (value < -4611686018427387904.0 || value > 4611686018427387903.0) {
        return NumberLiteralResult{ is_tracked: false, integer: 0 };
    }
    const integer = @as(i64, @intFromFloat(value));
    const roundtrip = f64(integer);
    const is_positive_or_nonzero = integer != 0 || !std.math.signbit(value);
    const max_tracked = i64(MAX_TRACKED_INTEGER);
    const in_range = integer >= -max_tracked && integer <= max_tracked;
    const is_tracked = roundtrip == value && is_positive_or_nonzero && in_range;
    return NumberLiteralResult{
        is_tracked: is_tracked,
        integer: integer,
    };
}

fn intern_number_literal_type(file: auto, value: f64): MappedResult {
    const res = classify_number_literal(value);
    if (res.is_tracked) {
        return intern_checked(file, file.type_factory().integers(res.integer, res.integer));
    }
    return intern_checked(file, file.type_factory().primitive_number());
}

pub fn map_shape(
    allocator: std.mem.Allocator,
    file: auto,
    ty: CheckerTypeId,
    children: auto,
    builtin_mod: auto,
): MappedResult! {
    const shape = file.queries.type_shape(ty) catch return file.mapped_unknown();
    file.types.positions.begin_mapping_shape();

    let mapped: MappedResult = switch (shape.kind) {
        .Anything => file.mapped_unknown(),
        .TypeVariable tv => if (constraint := tv.constraint)
            map_child(file, children, EdgeKind.Transparent, constraint)
        else
            file.mapped_unknown(),
        .Never => MappedResult.checked(file.type_never()),
        .Undefined => MappedResult.checked(file.type_undefined()),
        .Null => MappedResult.checked(file.type_null()),
        .Boolean => MappedResult.checked(file.type_boolean()),
        .BooleanLiteral val => if (val)
            intern_checked(file, file.type_true_val())
        else
            intern_checked(file, file.type_false_val()),
        .Number => MappedResult.checked(file.type_number()),
        .NumberLiteral value => intern_number_literal_type(file, value),
        .NumericEnumMember value => intern_number_literal_type(file, value),
        .BigInt, .BigIntLiteral => MappedResult.checked(file.type_bigint()),
        .String, .TemplateLiteral => MappedResult.checked(file.type_string()),
        .StringLiteral atom => blk: {
            const str_id = file.intern_atom(atom);
            break :blk intern_checked(file, file.type_string_literal_val(str_id));
        },
        .Symbol => MappedResult.checked(file.type_symbol()),
        .AnyObject => blk: {
            if (layout := file.module_type_layout(ty)) {
                break :blk map_object(file, ty, layout);
            }
            break :blk MappedResult.checked(file.type_object());
        },
        .ClassConstructor cls => blk: {
            const fn_ty = file.find_class_function_type(cls);
            break :blk intern_checked(file, file.type_function_val(fn_ty));
        },
        .Function signatures => blk: {
            if (fn_ty := file.find_function_type(signatures.declared)) {
                break :blk intern_checked(file, file.type_function_val(fn_ty));
            }
            break :blk MappedResult.checked(file.type_function());
        },
        .Array arr => blk: {
            const contents = map_child(file, children, EdgeKind.Contents, arr.element);
            const items: [1]MappedResult = [contents];
            break :blk intern_class(allocator, file, BuiltinClass.Array, items[0..])?;
        },
        .Tuple tup => map_tuple(allocator, file, tup.elements, children)?,
        .Builtin b => map_builtin(allocator, file, ty, b.cls, b.arguments, children, builtin_mod)?,
        .Class cls => blk: {
            const layout = file.class_type_layout(cls, ty);
            break :blk map_object(file, ty, layout);
        },
        .ConstructorFunctionInstance func_id => blk: {
            if (layout := file.declare_constructor_function_layout(func_id)) {
                break :blk MappedResult.expected(file.fragment.types.intern_layout(layout));
            }
            break :blk file.mapped_unknown();
        },
        .Object => blk: {
            const layout = file.object_type_layout(ty);
            const obj_mapped = map_object(file, ty, layout);
            if (layout == null) {
                break :blk obj_mapped;
            }
            if (requires_field(file, ty)) {
                const with_builtins = add_accepted_builtin_classes(allocator, file, ty, obj_mapped, builtin_mod)?;
                if (shape.trust.is_trusted()) {
                    break :blk add_accepted_class_constructors(file, ty, with_builtins);
                }
                break :blk with_builtins;
            }
            break :blk MappedResult.expected(obj_mapped.ty);
        },
        .Union members => map_union(allocator, file, members, children)?,
        .Int32 => MappedResult.checked(file.type_int32()),
    };

    file.types.positions.end_mapping_shape();
    if (!shape.trust.is_trusted()) {
        mapped = MappedResult.expected(mapped.ty);
    }
    if (holds_reference(file.fragment.types.get(mapped.ty))) {
        mapped.ty = file.fragment.types.with_nullish(mapped.ty);
    }
    return mapped;
}

fn map_child(file: auto, children: auto, kind: EdgeKind, target: CheckerTypeId): MappedResult {
    return children.map(file, TypeEdge{ kind: kind, target: target });
}

fn intern_checked(file: auto, ty_val: auto): MappedResult {
    return MappedResult.checked(file.fragment.types.intern(ty_val));
}

fn intern_class(
    allocator: std.mem.Allocator,
    file: auto,
    cls: BuiltinClass,
    contents: []const MappedResult,
): MappedResult! {
    let type_ids = std.array_list.Managed(TypeId).init(allocator);
    defer type_ids.deinit();
    for (m of contents) {
        type_ids.append(m.ty)?;
    }
    return intern_checked(file, file.type_class_val(cls, type_ids.items));
}

fn union_all(
    allocator: std.mem.Allocator,
    file: auto,
    members: []const MappedResult,
): MappedResult! {
    let type_ids = std.array_list.Managed(TypeId).init(allocator);
    defer type_ids.deinit();
    let all_checked = true;
    for (m of members) {
        type_ids.append(m.ty)?;
        if (!m.is_checked) {
            all_checked = false;
        }
    }
    const ty = file.fragment.types.union_all_slice(type_ids.items);
    if (all_checked) {
        return MappedResult.checked(ty);
    }
    return MappedResult.expected(ty);
}

fn holds_numbers(file: auto, ty: TypeId): bool {
    const ty_ref = file.fragment.types.get(ty);
    return ty_ref.flags.has_integers() || ty_ref.primitives.has_number();
}

fn is_numeric_enum_member(file: auto, ty: CheckerTypeId): bool {
    const shape = file.queries.type_shape(ty) catch return false;
    return switch (shape.kind) {
        .NumericEnumMember => true,
        else => false,
    };
}

fn map_union(
    allocator: std.mem.Allocator,
    file: auto,
    members: []const CheckerTypeId,
    children: auto,
): MappedResult! {
    let mapped_members = std.array_list.Managed(MappedResult).init(allocator);
    defer mapped_members.deinit();
    mapped_members.ensureTotalCapacity(members.len + 1)?;
    let enum_member_count: usize = 0;
    for (member of members) {
        const mapped = map_child(file, children, EdgeKind.Transparent, member);
        mapped_members.appendAssumeCapacity(mapped);
        if (holds_numbers(file, mapped.ty) && is_numeric_enum_member(file, member)) {
            enum_member_count += 1;
        }
    }
    if (enum_member_count > 1) {
        mapped_members.appendAssumeCapacity(MappedResult.checked(file.type_int32()));
    }
    return union_all(allocator, file, mapped_members.items);
}

fn map_tuple(
    allocator: std.mem.Allocator,
    file: auto,
    elements: auto,
    children: auto,
): MappedResult! {
    let contents = std.array_list.Managed(MappedResult).init(allocator);
    defer contents.deinit();
    contents.ensureTotalCapacity(elements.len)?;
    for (element of elements) {
        const mapped = switch (element.kind) {
            .Required, .Optional, .Rest => map_child(file, children, EdgeKind.Contents, element.ty),
            .Variadic => file.mapped_unknown(),
        };
        contents.appendAssumeCapacity(mapped);
    }
    const combined = union_all(allocator, file, contents.items)?;
    const items: [1]MappedResult = [combined];
    return intern_class(allocator, file, BuiltinClass.Array, items[0..]);
}

fn map_builtin(
    allocator: std.mem.Allocator,
    file: auto,
    ty: CheckerTypeId,
    cls: auto,
    arguments: []const CheckerTypeId,
    children: auto,
    builtin_mod: auto,
): MappedResult! {
    const builtin_class_opt = builtin_mod.builtin_class_of(cls.cls);
    const type_name_opt = builtin_mod.type_name_of(cls);
    if (builtin_class_opt == null || type_name_opt == null) {
        return MappedResult.expected(file.type_object());
    }
    const builtin_class = builtin_class_opt.?;
    const type_name = type_name_opt.?;

    const content_len = builtin_mod.class_data(builtin_class).contents.len;
    let contents = std.array_list.Managed(MappedResult).init(allocator);
    defer contents.deinit();
    contents.ensureTotalCapacity(content_len)?;
    let i: usize = 0;
    while (i < content_len) : (i += 1) {
        contents.appendAssumeCapacity(file.mapped_unknown());
    }

    const arg_count = @min(type_name.type_arguments.len, arguments.len);
    i = 0;
    while (i < arg_count) : (i += 1) {
        const slot_opt = type_name.type_arguments[i];
        if (slot_opt == null) continue;
        const mapped = map_child(file, children, EdgeKind.Contents, arguments[i]);
        if (index := builtin_mod.contents_index(builtin_class, slot_opt.?)) {
            contents.items[index] = mapped;
        }
    }

    const whole = if (is_function_class(builtin_class, builtin_mod))
        MappedResult.checked(file.type_function())
    else
        intern_class(allocator, file, builtin_class, contents.items)?;
    const denoted = switch (cls.denotation) {
        .Exact => whole,
        .View => MappedResult.expected(whole.ty),
    };
    return add_accepted_primitives(file, ty, denoted);
}

fn map_object(file: auto, ty: CheckerTypeId, layout: LayoutId?): MappedResult {
    const layout_type = if (l := layout)
        file.fragment.types.intern_layout(l)
    else
        file.type_object();
    return add_accepted_primitives(file, ty, MappedResult.checked(layout_type));
}

fn add_accepted_primitives(file: auto, ty: CheckerTypeId, mapped: MappedResult): MappedResult {
    const accepted = file.queries.accepted_primitives(ty) catch return MappedResult.expected(mapped.ty);
    let widened = mapped;
    if (accepted.has_string()) widened.ty = file.fragment.types.union_two(widened.ty, file.type_string());
    if (accepted.has_number()) widened.ty = file.fragment.types.union_two(widened.ty, file.type_number());
    if (accepted.has_boolean()) widened.ty = file.fragment.types.union_two(widened.ty, file.type_boolean());
    if (accepted.has_bigint()) widened.ty = file.fragment.types.union_two(widened.ty, file.type_bigint());
    if (accepted.has_symbol()) widened.ty = file.fragment.types.union_two(widened.ty, file.type_symbol());
    return widened;
}

fn requires_field(file: auto, ty: CheckerTypeId): bool {
    const members = file.queries.member_presence(ty) catch return true;
    for (member of members) {
        switch (member.name) {
            .String name => {
                if (!member.is_optional) {
                    const nc = ir_name_class.classify_name(file.queries.atom_bytes(name));
                    const is_special = switch (nc) {
                        .Index, .CanonicalNumericString, .Proto => true,
                        else => false,
                    };
                    if (!is_special) {
                        return true;
                    }
                }
            }
            else => {}
        }
    }
    return false;
}

fn add_accepted_builtin_classes(
    allocator: std.mem.Allocator,
    file: auto,
    ty: CheckerTypeId,
    mapped: MappedResult,
    builtin_mod: auto,
): MappedResult! {
    const builtins = file.queries.accepted_builtins(ty) catch return MappedResult.expected(mapped.ty);
    let widened = mapped;
    for (builtin_item of builtins) {
        const cls_opt: BuiltinClass? = switch (builtin_item) {
            .Array => BuiltinClass.Array,
            .Class c => builtin_mod.builtin_class_of(c.cls),
        };
        if (cls_opt == null) {
            widened.is_checked = false;
            continue;
        }
        const cls = cls_opt.?;
        const data = builtin_mod.class_data(cls);
        let contents = std.array_list.Managed(MappedResult).init(allocator);
        defer contents.deinit();
        let i: usize = 0;
        while (i < data.contents.len) : (i += 1) {
            contents.append(file.mapped_unknown())?;
        }
        const instances = if (is_function_class(cls, builtin_mod))
            file.type_function()
        else
            (intern_class(allocator, file, cls, contents.items)?).ty;
        widened.ty = file.fragment.types.union_two(widened.ty, instances);
        let has_non_view = false;
        for (tn of data.type_names) {
            if (!tn.is_view) {
                has_non_view = true;
                break;
            }
        }
        if (!data.has_instance_test || !has_non_view) {
            widened.is_checked = false;
        }
    }
    return widened;
}

fn add_accepted_class_constructors(
    file: auto,
    ty: CheckerTypeId,
    mapped: MappedResult,
): MappedResult {
    const classes = file.queries.accepted_class_constructors(ty) catch return MappedResult.expected(mapped.ty);
    let widened = mapped;
    for (cls of classes) {
        const fn_type = file.find_class_function_type(cls);
        const ctor = file.fragment.types.intern_function(fn_type);
        widened.ty = file.fragment.types.union_two(widened.ty, ctor);
    }
    return widened;
}

pub fn holds_no_number_outside_int32(file: auto, ty: CheckerTypeId): bool {
    const mapped_id = file.map_type_at(ty).ty;
    const mapped = file.fragment.types.get(mapped_id);
    if (mapped.primitives.has_number()) {
        return false;
    }
    if (range := mapped.integer_range()) {
        return range.minimum >= I32_MIN_I64 && range.maximum <= I32_MAX_I64;
    }
    return true;
}

pub fn holds_reference(ty_ref: auto): bool {
    if (ty_ref.functions.len != 0
        || ty_ref.layouts.len != 0
        || ty_ref.classes.len != 0
        || ty_ref.strings.len != 0
        || ty_ref.builtins.len != 0
        || ty_ref.opaque_type != null
        || ty_ref.environment != null)
    {
        return true;
    }
    return ty_ref.primitives.has_reference_bits() || ty_ref.flags.has_non_integer_bits();
}

pub fn is_function_class(cls: BuiltinClass, builtin_mod: auto): bool {
    let cur_opt: BuiltinClass? = cls;
    while (cur := cur_opt) {
        if (cur == BuiltinClass.Function) return true;
        cur_opt = builtin_mod.class_data(cur).parent;
    }
    return false;
}

pub fn lists_int32(file: auto, ty: CheckerTypeId): bool {
    const shape = file.queries.type_shape(ty) catch return false;
    return switch (shape.kind) {
        .Int32 => true,
        .Union members => blk: {
            let any_int32 = false;
            for (member of members) {
                if (lists_int32(file, member)) {
                    any_int32 = true;
                    break;
                }
            }
            break :blk any_int32 && holds_no_number_outside_int32(file, ty);
        },
        else => false,
    };
}
