// Source: bun-v1.5.0 src/aot/link/literal_slots.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_declared from "../ir/declared.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_types from "../ir/types.cp";
import load_proj from "../load/project.cp";
import unit_mod from "./unit.cp";

pub const BuiltinClass = builtins_id.BuiltinClass;
pub const PositionFlags = ir_declared.PositionFlags;
pub const MAX_TRACKED_INTEGER = ir_gen.MAX_TRACKED_INTEGER;
pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const TypeId = ir_ids.TypeId;
pub const InParallel = ir_parallel.InParallel;
pub const Primitives = ir_types.Primitives;
pub const TypeFlags = ir_types.TypeFlags;
pub const TypeRef = ir_types.TypeRef;
pub const TypeTable = ir_types.TypeTable;
pub const ProjectId = load_proj.ProjectId;
pub const LinkUnit = unit_mod.LinkUnit;

pub const FIELD_FORM_IS_ACCESSOR: u32 = 1 << 0;
const DATA_IN_A_TASK: usize = 256;

pub struct DeclaredSlot {
    ty: TypeId,
    flags: u32 = 0,
    fn isExpected(): bool { return (_.flags & PositionFlags.IS_EXPECTED) != 0; }
    fn markExpected(*_) { _.flags = (_.flags & ~PositionFlags.IS_INT32_PROMISE) | PositionFlags.IS_EXPECTED; }
}

pub struct LiteralFieldView { key: PropertyKeyId? = null, form: u32 = 0, declared: DeclaredSlot }
pub struct LiteralLayoutView { is_plain_record: bool = false, fields: []LiteralFieldView = [] }
pub struct UnitLayoutMap { layouts: []const LayoutId? }
pub type DataNodePtr = *const DataNode!;
pub struct DataMember { key: PropertyKeyId, value: DataNodePtr }
pub struct DataArrayPayload { elements: []const DataNode }
pub struct DataObjectPayload { layout: LayoutId, members: []const DataMember }

pub union(enum) DataNode {
    Undefined,
    Null,
    Hole,
    Boolean: bool,
    Number: f64,
    String: StringId,
    BigInt: u64,
    Array: DataArrayPayload,
    Object: DataObjectPayload,
}

pub struct DataRecord { root: DataNode }

pub struct LiteralSlotInput {
    layout_count: usize,
    units: []const LinkUnit,
    table_layouts: []const UnitLayoutMap,
    in_parallel: InParallel,
}

fn findLiteralLayouts(allocator: std.mem.Allocator, input: LiteralSlotInput): (std.array_list.Managed(bool))! {
    const count = input.layout_count;
    let in_checked = std.array_list.Managed(bool).init(allocator);
    defer in_checked.deinit();
    in_checked.resize(count)?;
    @memset(in_checked.items, false);

    let in_other = std.array_list.Managed(bool).init(allocator);
    defer in_other.deinit();
    in_other.resize(count)?;
    @memset(in_other.items, false);

    for (u of input.units) {
        const ids = input.table_layouts[@as(usize, u.tables)];
        const checked_app = u.is_checked && u.file.project.eql(.Application);
        for (layout of u.allocated_layouts.items) {
            if (id := ids.layouts[layout.index()]) {
                if (checked_app) in_checked.items[id.index()] = true else in_other.items[id.index()] = true;
            }
        }
    }

    let result = std.array_list.Managed(bool).init(allocator);
    errdefer result.deinit();
    result.resize(count)?;
    let idx: usize = 0;
    while (idx < count) : (idx += 1) {
        result.items[idx] = in_checked.items[idx] && !in_other.items[idx];
    }
    return move result;
}

fn keepsTypedSlot(ty: TypeRef): bool {
    const unboxed = Primitives.NUMBER | Primitives.BOOLEAN;
    const nullish_only = ty.primitives & Primitives.NULLISH;
    if (ty.primitives == nullish_only
        && ty.flags == 0
        && ty.opaque == null
        && ty.environment == null
        && ty.strings.len == 0
        && ty.builtins.len == 0
        && ty.functions.len == 0
        && ty.layouts.len == 0
        && ty.classes.len == 0)
    {
        return false;
    }
    return (ty.primitives & ~(unboxed | Primitives.NULLISH)) == 0
        && (ty.flags & ~TypeFlags.HAS_INTEGERS) == 0
        && ty.opaque == null
        && ty.environment == null
        && ty.strings.len == 0
        && ty.builtins.len == 0
        && ty.functions.len == 0;
}

pub fn widenLiteralSlots(
    allocator: std.mem.Allocator,
    layouts: []LiteralLayoutView,
    input: LiteralSlotInput,
    types: *const TypeTable,
)! {
    let is_literal = findLiteralLayouts(allocator, input)?;
    defer is_literal.deinit();

    let idx: usize = 0;
    while (idx < layouts.len) : (idx += 1) {
        if (!is_literal.items[idx] || !layouts[idx].is_plain_record) continue;
        for (*field of layouts[idx].fields) {
            if (field.declared.ty.eql(TypeTable.ANYTHING)) continue;
            if (keepsTypedSlot(types.get(field.declared.ty))) continue;
            field.declared.markExpected();
        }
    }
}

pub fn isIntegerWithin(minimum: i64, maximum: i64, number: f64): bool {
    const bound = @as(f64, @floatFromInt(MAX_TRACKED_INTEGER + 1));
    if (!(@abs(number) < bound)) return false;
    const integer = @as(i64, @intFromFloat(number));
    const is_integer = @as(f64, @floatFromInt(integer)) == number;
    const is_neg_zero = number == 0.0 && std.math.signbit(number);
    return is_integer && !is_neg_zero && integer >= minimum && integer <= maximum;
}

fn mayHold(layouts: []const LiteralLayoutView, ty: TypeRef, value: DataNode): bool {
    for (id of ty.layouts) {
        if (id.index() >= layouts.len) return true;
    }
    const may_hold_any_object = (ty.flags & TypeFlags.ANY_OBJECT) != 0 || ty.layouts.len > 0;
    return switch (value) {
        .Undefined => (ty.primitives & Primitives.UNDEFINED) != 0,
        .Null => (ty.primitives & Primitives.NULL) != 0,
        .Hole => (ty.primitives & Primitives.ABSENT) != 0,
        .Boolean b => if (b) (ty.primitives & Primitives.TRUE) != 0 else (ty.primitives & Primitives.FALSE) != 0,
        .Number num => blk: {
            if ((ty.primitives & Primitives.NUMBER) != 0) break :blk true;
            if (rng := ty.integerRange()) break :blk isIntegerWithin(rng.minimum, rng.maximum, num);
            break :blk false;
        },
        .String sid => blk: {
            if ((ty.primitives & Primitives.STRING) != 0) break :blk true;
            for (s of ty.strings) { if (s.eql(sid)) break :blk true; }
            break :blk false;
        },
        .BigInt => (ty.primitives & Primitives.BIG_INT) != 0,
        .Array => blk: {
            if (may_hold_any_object) break :blk true;
            for (part of ty.classes) { if (part.builtin_class == BuiltinClass.Array) break :blk true; }
            break :blk false;
        },
        .Object => may_hold_any_object,
    };
}

struct FilledSlot { layout: LayoutId, field_index: usize }

fn findFieldsFilledWithOtherData(
    allocator: std.mem.Allocator,
    layouts: []const LiteralLayoutView,
    data: []const DataRecord,
    types: *const TypeTable,
): (std.array_list.Managed(FilledSlot))! {
    let filled = std.array_list.Managed(FilledSlot).init(allocator);
    errdefer filled.deinit();
    let pending = std.array_list.Managed(DataNodePtr).init(allocator);
    defer pending.deinit();

    for (*rec of data) pending.append(unsafe { @ptrCast(rec) })?;
    while (pending.items.len > 0) {
        const node_ptr = pending.pop().?;
        const node = unsafe { node_ptr.* };
        switch (node) {
            .Array arr => {
                for (*elem of arr.elements) pending.append(unsafe { @ptrCast(elem) })?;
            },
            .Object obj => {
                for (member of obj.members) pending.append(member.value)?;
                const fields = layouts[obj.layout.index()].fields;
                let f_idx: usize = 0;
                while (f_idx < fields.len) : (f_idx += 1) {
                    const field = fields[f_idx];
                    if (field.declared.isExpected()
                        || field.declared.ty.eql(TypeTable.ANYTHING)
                        || (field.form & FIELD_FORM_IS_ACCESSOR) != 0) continue;
                    const fkey = field.key ?? continue;
                    for (member of obj.members) {
                        if (member.key.eql(fkey)) {
                            const val = unsafe { member.value.* };
                            if (!mayHold(layouts, types.get(field.declared.ty), val)) {
                                filled.append(FilledSlot{ layout: obj.layout, field_index: f_idx })?;
                            }
                            break;
                        }
                    }
                }
            },
            else => {},
        }
    }
    return move filled;
}

pub fn expectFieldsFilledWithOtherData(
    allocator: std.mem.Allocator,
    layouts: []LiteralLayoutView,
    data: []const DataRecord,
    types: *const TypeTable,
    in_parallel: InParallel,
)! {
    * = in_parallel;
    let offset: usize = 0;
    while (offset < data.len) {
        const end = @min(offset + DATA_IN_A_TASK, data.len);
        let filled = findFieldsFilledWithOtherData(allocator, layouts, data[offset..end], types)?;
        defer filled.deinit();
        for (slot of filled.items) {
            layouts[slot.layout.index()].fields[slot.field_index].declared.markExpected();
        }
        offset = end;
    }
}
