// Source: bun-v1.5.0 src/aot/ir/type_union.rs | Eco: standalone

import gen from "./generated.cp";
import ids from "./ids.cp";
import types from "./types.cp";

pub const MAX_TRACKED_INTEGER = gen.MAX_TRACKED_INTEGER;
pub const TypeId = ids.TypeId;
pub const ClassPart = types.ClassPart;
pub const Primitives = types.Primitives;
pub const Type = types.Type;
pub const TypeFlags = types.TypeFlags;
pub const TypeRef = types.TypeRef;
pub const TypeTable = types.TypeTable;
pub const Types = types.Types;

pub fn normalizeType(table: *TypeTable, ty: *Type)! {
    if (!normalizeWithoutTable(ty)) {
        mergeClassParts(table, &ty.classes)?;
    }
}

fn sortAndDedupIds(comptime T: type, list: *std.array_list.Managed(T)) {
    if (list.items.len <= 1) return;
    const empty_ctx: void = undefined;
    std.mem.sort(T, list.items, empty_ctx, struct {
        fn lessThan(ctx: void, a: T, b: T): bool { * = ctx; return a.toWord() < b.toWord(); }
    }.lessThan);
    let write: usize = 1;
    let read: usize = 1;
    while (read < list.items.len) : (read += 1) {
        if (list.items[read].toWord() != list.items[write - 1].toWord()) {
            list.items[write] = list.items[read];
            write += 1;
        }
    }
    list.shrinkRetainingCapacity(write);
}

fn sortAndDedupBuiltins(comptime T: type, list: *std.array_list.Managed(T)) {
    if (list.items.len <= 1) return;
    const empty_ctx: void = undefined;
    std.mem.sort(T, list.items, empty_ctx, struct {
        fn lessThan(ctx: void, a: T, b: T): bool { * = ctx; return a.toWire() < b.toWire(); }
    }.lessThan);
    let write: usize = 1;
    let read: usize = 1;
    while (read < list.items.len) : (read += 1) {
        if (list.items[read].toWire() != list.items[write - 1].toWire()) {
            list.items[write] = list.items[read];
            write += 1;
        }
    }
    list.shrinkRetainingCapacity(write);
}

pub fn normalizeWithoutTable(ty: *Type): bool {
    normalizeIntegers(ty);
    absorbCoveredParts(ty);
    sortAndDedupIds(ids.StringId, &ty.strings);
    sortAndDedupIds(ids.LayoutId, &ty.layouts);
    sortAndDedupBuiltins(@TypeOf(ty.builtins.items[0]), &ty.builtins);
    sortAndDedupIds(ids.FunctionId, &ty.functions);
    if (ty.classes.items.len < 2) return true;
    const empty_ctx: void = undefined;
    std.mem.sort(ClassPart, ty.classes.items, empty_ctx, struct {
        fn lessThan(ctx: void, a: ClassPart, b: ClassPart): bool { * = ctx; return a.builtin_class.toWire() < b.builtin_class.toWire(); }
    }.lessThan);
    let i: usize = 0;
    while (i + 1 < ty.classes.items.len) : (i += 1) {
        if (isSameClass(ty.classes.items[i], ty.classes.items[i + 1])) return false;
    }
    return true;
}

pub fn unionTwo(table: *TypeTable, left: TypeId, right: TypeId): TypeId! {
    const is_nullish = right.eql(TypeTable.UNDEFINED) || right.eql(TypeTable.NULL) || right.eql(TypeTable.NULLISH);
    if (is_nullish && !left.eql(TypeTable.NEVER) && !table.get(left).isInternal()) {
        const added = table.get(right).primitives;
        return table.addPrimitives(left, added);
    }
    const pair: [2]TypeId = [ left, right ];
    return unionAll(table, pair[0..2]);
}

pub fn unionAll(table: *TypeTable, members: []const TypeId): TypeId! {
    const view = table.typesAndSpareUnion();
    std.debug.assert(view.spare.eql(Type.never()));
    const known_opt = addUp(view.types, members, view.spare)?;
    let result: TypeId = undefined;
    if (known := known_opt) {
        result = known;
    } else {
        result = table.internSpareUnion()?;
    }
    table.clearSpareUnion();
    return result;
}

pub fn findUnion(table: TypeTable, allocator: std.mem.Allocator, members: []const TypeId): (TypeId?)! {
    let acc = Type.never(allocator);
    defer acc.~init();
    if (known := addUp(table.types(), members, &acc)?) return known;
    if (!normalizeWithoutTable(&acc)) return null;
    const h = types.hashOfType(acc);
    return table.findHashed(h, acc);
}

pub fn withoutPrimitives(table: *TypeTable, ty: TypeId, removed: Primitives): TypeId! {
    const current = table.get(ty);
    if (current.isInternal()) return ty;
    let remaining = current.toType()?;
    remaining.primitives = remaining.primitives.without(removed);
    if (removed.contains(Primitives.NUMBER)) {
        remaining.flags = remaining.flags.without(TypeFlags.HAS_INTEGERS);
    }
    if (removed.contains(Primitives.STRING)) {
        remaining.strings.clearRetainingCapacity();
    }
    return table.intern(move remaining);
}

fn addUp(all_types: Types, members: []const TypeId, acc: *Type): (TypeId?)! {
    let first_opt: TypeId? = null;
    let second_opt: TypeId? = null;
    let start_idx: usize = 0;
    let i: usize = 0;
    while (i < members.len) : (i += 1) {
        const m = members[i];
        if (m.eql(TypeTable.NEVER)) continue;
        if (first_opt == null) {
            first_opt = m;
        } else if (f := first_opt) {
            if (!m.eql(f)) {
                second_opt = m;
                start_idx = i + 1;
                break;
            }
        }
    }
    const first = first_opt ?? return TypeTable.NEVER;
    const second = second_opt ?? return first;

    let has_internal = false;
    const m1 = all_types.get(first.index());
    addParts(acc, m1)?;
    has_internal = has_internal || m1.isInternal();
    const m2 = all_types.get(second.index());
    addParts(acc, m2)?;
    has_internal = has_internal || m2.isInternal();

    let j = start_idx;
    while (j < members.len) : (j += 1) {
        const m = members[j];
        if (m.eql(TypeTable.NEVER)) continue;
        const member_ref = all_types.get(m.index());
        addParts(acc, member_ref)?;
        has_internal = has_internal || member_ref.isInternal();
    }
    std.debug.assert(!has_internal);
    if (has_internal) return TypeTable.ANYTHING;
    return null;
}

fn normalizeIntegers(ty: *Type) {
    if (range := ty.integerRange()) {
        const is_empty = range.minimum > range.maximum;
        const is_tracked = -MAX_TRACKED_INTEGER <= range.minimum && range.maximum <= MAX_TRACKED_INTEGER;
        if (!is_empty && !is_tracked) ty.primitives.bits |= Primitives.NUMBER.bits;
        if (is_empty || (ty.primitives.bits & Primitives.NUMBER.bits) != 0) clearIntegers(ty);
    } else clearIntegers(ty);
}

fn clearIntegers(ty: *Type) {
    ty.flags.bits &= ~TypeFlags.HAS_INTEGERS.bits;
    ty.minimum = 0;
    ty.maximum = 0;
}

fn absorbCoveredParts(ty: *Type) {
    if ((ty.primitives.bits & Primitives.STRING.bits) != 0) ty.strings.clearRetainingCapacity();
    if ((ty.flags.bits & TypeFlags.ANY_OBJECT.bits) != 0) {
        ty.flags.bits |= TypeFlags.ANY_FUNCTION.bits;
        ty.layouts.clearRetainingCapacity();
        ty.classes.clearRetainingCapacity();
        ty.builtins.clearRetainingCapacity();
    }
    if ((ty.flags.bits & TypeFlags.ANY_FUNCTION.bits) != 0) ty.functions.clearRetainingCapacity();
}

fn isSameClass(left: ClassPart, right: ClassPart): bool {
    return left.builtin_class.eql(right.builtin_class);
}

fn mergeClassParts(table: *TypeTable, classes: *std.array_list.Managed(ClassPart))! {
    const allocator = classes.allocator;
    let parts = std.array_list.Managed(ClassPart).init(allocator);
    defer parts.deinit();
    parts.appendSlice(classes.items)?;
    classes.clearRetainingCapacity();

    let run_start: usize = 0;
    while (run_start < parts.items.len) {
        let run_end = run_start + 1;
        while (run_end < parts.items.len && isSameClass(parts.items[run_start], parts.items[run_end])) : (run_end += 1) {}
        let merged = parts.items[run_start].clone(allocator)?;
        let slot: usize = 0;
        while (slot < merged.contents.items.len) : (slot += 1) {
            let slot_members = std.array_list.Managed(TypeId).init(allocator);
            defer slot_members.deinit();
            let k = run_start;
            while (k < run_end) : (k += 1) {
                if (slot < parts.items[k].contents.items.len) {
                    slot_members.append(parts.items[k].contents.items[slot])?;
                }
            }
            merged.contents.items[slot] = unionAll(table, slot_members.items)?;
        }
        classes.append(move merged)?;
        run_start = run_end;
    }
}

fn addList(comptime T: type, dst: *std.array_list.Managed(T), member: []const T)! {
    if (member.len == 1) {
        dst.append(member[0])?;
    } else if (member.len > 1) {
        dst.appendSlice(member)?;
    }
}

fn addParts(acc: *Type, member: TypeRef)! {
    acc.primitives.bits |= member.primitives.bits;
    if (range := member.integerRange()) {
        if (acc_range := acc.integerRange()) {
            acc.minimum = @min(acc_range.minimum, range.minimum);
            acc.maximum = @max(acc_range.maximum, range.maximum);
        } else {
            acc.minimum = range.minimum;
            acc.maximum = range.maximum;
        }
    }
    acc.flags.bits |= member.flags.bits;
    addList(ids.StringId, &acc.strings, member.strings)?;
    addList(ids.LayoutId, &acc.layouts, member.layouts)?;
    addList(ClassPart, &acc.classes, member.classes)?;
    addList(@TypeOf(acc.builtins.items[0]), &acc.builtins, member.builtins)?;
    addList(ids.FunctionId, &acc.functions, member.functions)?;
}
