// Source: bun-v1.5.0 src/aot/ir/types.rs | Eco: standalone

import gen from "./generated.cp";
import ids from "./ids.cp";
import references from "./references.cp";
import type_union from "./type_union.cp";
import builtins_id from "../builtins/id.cp";
import builtins_table from "../builtins/table.cp";

pub const ClassPart = gen.ClassPart;
pub const OpaqueKind = gen.OpaqueKind;
pub const Primitives = gen.Primitives;
pub const Type = gen.Type;
pub const TypeFlags = gen.TypeFlags;

pub const FunctionId = ids.FunctionId;
pub const LayoutId = ids.LayoutId;
pub const StringId = ids.StringId;
pub const TypeId = ids.TypeId;
pub const Reference = references.Reference;

pub const BuiltinClass = builtins_id.BuiltinClass;
pub const BuiltinId = builtins_id.BuiltinId;
pub const BuiltinKind = builtins_table.BuiltinKind;

const EMPTY_STRING_IDS: [0]StringId = undefined;
const EMPTY_LAYOUT_IDS: [0]LayoutId = undefined;
const EMPTY_CLASS_PARTS: [0]ClassPart = undefined;
const EMPTY_BUILTIN_IDS: [0]BuiltinId = undefined;
const EMPTY_FUNCTION_IDS: [0]FunctionId = undefined;

fn copyOfList(comptime T: type, allocator: std.mem.Allocator, list: []const T): (std.array_list.Managed(T))! {
    let out = std.array_list.Managed(T).init(allocator);
    if (list.len == 0) return out;
    errdefer out.deinit();
    out.appendSlice(list)?;
    return out;
}

fn refillList(comptime T: type, list: *std.array_list.Managed(T), with_items: []const T)! {
    list.clearRetainingCapacity();
    if (with_items.len > 0) list.appendSlice(with_items)?;
}

fn slicesEqual(comptime T: type, a: []const T, b: []const T): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (!a[i].eql(b[i])) return false;
    }
    return true;
}

fn classSlicesEqual(a: []const ClassPart, b: []const ClassPart): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i].builtin_class != b[i].builtin_class) return false;
        if (!slicesEqual(TypeId, a[i].contents.items, b[i].contents.items)) return false;
    }
    return true;
}

fn cloneClassPart(allocator: std.mem.Allocator, part: ClassPart): ClassPart! {
    let contents = copyOfList(TypeId, allocator, part.contents.items)?;
    return ClassPart{ builtin_class: part.builtin_class, contents: move contents };
}

fn cloneClassSlice(allocator: std.mem.Allocator, list: []const ClassPart): (std.array_list.Managed(ClassPart))! {
    let out = std.array_list.Managed(ClassPart).init(allocator);
    if (list.len == 0) return out;
    errdefer deinitClassList(&out);
    out.ensureTotalCapacity(list.len)?;
    for (part of list) out.appendAssumeCapacity(cloneClassPart(allocator, part)?);
    return out;
}

fn deinitClassList(list: *std.array_list.Managed(ClassPart)) {
    for (*part of list.items) part.contents.deinit();
    list.deinit();
}

pub struct IntRange {
    minimum: i64,
    maximum: i64,

    fn eql(other: IntRange): bool { return _.minimum == other.minimum && _.maximum == other.maximum; }
}

pub struct TypeRef {
    primitives: Primitives,
    flags: TypeFlags,
    opaque_kind: OpaqueKind?,
    environment: LayoutId?,
    minimum: i64,
    maximum: i64,
    strings: []const StringId,
    layouts: []const LayoutId,
    classes: []const ClassPart,
    builtins: []const BuiltinId,
    functions: []const FunctionId,

    static const NEVER: TypeRef = TypeRef{
        primitives: Primitives{ bits: 0 },
        flags: TypeFlags{ bits: 0 },
        opaque_kind: null,
        environment: null,
        minimum: 0,
        maximum: 0,
        strings: EMPTY_STRING_IDS[0..0],
        layouts: EMPTY_LAYOUT_IDS[0..0],
        classes: EMPTY_CLASS_PARTS[0..0],
        builtins: EMPTY_BUILTIN_IDS[0..0],
        functions: EMPTY_FUNCTION_IDS[0..0],
    };

    static fn of(ty: *const Type): TypeRef {
        return TypeRef{
            primitives: ty.primitives,
            flags: ty.flags,
            opaque_kind: ty.opaque_kind,
            environment: ty.environment,
            minimum: ty.minimum,
            maximum: ty.maximum,
            strings: ty.strings.items,
            layouts: ty.layouts.items,
            classes: ty.classes.items,
            builtins: ty.builtins.items,
            functions: ty.functions.items,
        };
    }

    fn toType(allocator: std.mem.Allocator): Type! {
        let strings = copyOfList(StringId, allocator, _.strings)?;
        errdefer strings.deinit();
        let layouts = copyOfList(LayoutId, allocator, _.layouts)?;
        errdefer layouts.deinit();
        let classes = cloneClassSlice(allocator, _.classes)?;
        errdefer deinitClassList(&classes);
        let builtins = copyOfList(BuiltinId, allocator, _.builtins)?;
        errdefer builtins.deinit();
        let functions = copyOfList(FunctionId, allocator, _.functions)?;
        return Type{
            primitives: _.primitives,
            flags: _.flags,
            opaque_kind: _.opaque_kind,
            environment: _.environment,
            minimum: _.minimum,
            maximum: _.maximum,
            strings: move strings,
            layouts: move layouts,
            classes: move classes,
            builtins: move builtins,
            functions: move functions,
        };
    }

    fn copyTo(allocator: std.mem.Allocator, ty: *Type)! {
        ty.primitives = _.primitives;
        ty.flags = _.flags;
        ty.opaque_kind = _.opaque_kind;
        ty.environment = _.environment;
        ty.minimum = _.minimum;
        ty.maximum = _.maximum;
        refillList(StringId, &ty.strings, _.strings)?;
        refillList(LayoutId, &ty.layouts, _.layouts)?;
        for (*part of ty.classes.items) {
            part.contents.deinit();
        }
        ty.classes.clearRetainingCapacity();
        if (_.classes.len > 0) {
            ty.classes.ensureTotalCapacity(_.classes.len)?;
            for (part of _.classes) {
                ty.classes.appendAssumeCapacity(cloneClassPart(allocator, part)?);
            }
        }
        refillList(BuiltinId, &ty.builtins, _.builtins)?;
        refillList(FunctionId, &ty.functions, _.functions)?;
    }

    fn integerRange(): IntRange? {
        const has_integers = (_.flags.bits & TypeFlags.HAS_INTEGERS.bits) != 0;
        if (!has_integers) return null;
        return IntRange{ minimum: _.minimum, maximum: _.maximum };
    }

    fn isNever(): bool {
        return _.eql(TypeRef.NEVER);
    }

    fn isAnything(): bool {
        const has_every_primitive = _.primitives.contains(Primitives.OBSERVABLE);
        return has_every_primitive && _.flags.contains(TypeFlags.ANY_OBJECT);
    }

    fn isInternal(): bool {
        return _.opaque_kind != null || _.environment != null;
    }

    fn eql(other: TypeRef): bool {
        if (_.primitives.bits != other.primitives.bits || _.flags.bits != other.flags.bits) return false;
        if (_.opaque_kind != other.opaque_kind) return false;
        const env_same = if (_.environment != null && other.environment != null)
            _.environment.?.eql(other.environment.?)
        else
            (_.environment == null && other.environment == null);
        if (!env_same || _.minimum != other.minimum || _.maximum != other.maximum) return false;
        return slicesEqual(StringId, _.strings, other.strings)
            && slicesEqual(LayoutId, _.layouts, other.layouts)
            && classSlicesEqual(_.classes, other.classes)
            && slicesEqual(BuiltinId, _.builtins, other.builtins)
            && slicesEqual(FunctionId, _.functions, other.functions);
    }

    fn eqlType(other: *const Type): bool { return _.eql(TypeRef.of(other)); }

    fn referencesOnlyTypesBelow(count: usize): bool {
        for (part of _.classes) {
            for (tid of part.contents.items) {
                if (tid.index() >= count) return false;
            }
        }
        return true;
    }
}

struct PartsBesidePrimitives {
    flags: TypeFlags,
    opaque_kind: OpaqueKind?,
    environment: LayoutId?,
    minimum: i64,
    maximum: i64,
    strings: []const StringId,
    layouts: []const LayoutId,
    classes: []const ClassPart,
    builtins: []const BuiltinId,
    functions: []const FunctionId,

    fn eql(other: PartsBesidePrimitives): bool {
        if (_.flags.bits != other.flags.bits || _.opaque_kind != other.opaque_kind) return false;
        const env_same = if (_.environment != null && other.environment != null)
            _.environment.?.eql(other.environment.?)
        else
            (_.environment == null && other.environment == null);
        if (!env_same || _.minimum != other.minimum || _.maximum != other.maximum) return false;
        return slicesEqual(StringId, _.strings, other.strings)
            && slicesEqual(LayoutId, _.layouts, other.layouts)
            && classSlicesEqual(_.classes, other.classes)
            && slicesEqual(BuiltinId, _.builtins, other.builtins)
            && slicesEqual(FunctionId, _.functions, other.functions);
    }
}

fn partsBesidePrimitives(ty: TypeRef): PartsBesidePrimitives {
    return PartsBesidePrimitives{
        flags: ty.flags,
        opaque_kind: ty.opaque_kind,
        environment: ty.environment,
        minimum: ty.minimum,
        maximum: ty.maximum,
        strings: ty.strings,
        layouts: ty.layouts,
        classes: ty.classes,
        builtins: ty.builtins,
        functions: ty.functions,
    };
}

const FX_K: u64 = ((@as(u64, 0x517c_c1b7) << 32) | @as(u64, 0x2722_0a95));
const GOLDEN_RATIO: u64 = ((@as(u64, 0x9E37_79B9) << 32) | @as(u64, 0x7F4A_7C15));

fn fxMix(acc: u64, word: u64): u64 {
    return (std.math.rotl(u64, acc, 5) ^ word) *% FX_K;
}

fn spreadPrimitives(primitives: Primitives): u64 {
    return @as(u64, primitives.bits) *% GOLDEN_RATIO;
}

fn hashPartsBesidePrimitives(parts: PartsBesidePrimitives): u64 {
    let h: u64 = 0;
    h = fxMix(h, @as(u64, parts.flags.bits));
    h = fxMix(h, if (parts.opaque_kind != null) @as(u64, @intFromEnum(parts.opaque_kind.?)) +% 1 else 0);
    h = fxMix(h, if (parts.environment != null) @as(u64, parts.environment.?.toWord()) +% 1 else 0);
    h = fxMix(h, @bitCast(parts.minimum));
    h = fxMix(h, @bitCast(parts.maximum));
    h = fxMix(h, @as(u64, parts.strings.len));
    for (s of parts.strings) h = fxMix(h, @as(u64, s.toWord()));
    h = fxMix(h, @as(u64, parts.layouts.len));
    for (l of parts.layouts) h = fxMix(h, @as(u64, l.toWord()));
    h = fxMix(h, @as(u64, parts.classes.len));
    for (c of parts.classes) {
        h = fxMix(h, @as(u64, c.builtin_class.toWire()));
        h = fxMix(h, @as(u64, c.contents.items.len));
        for (cid of c.contents.items) h = fxMix(h, @as(u64, cid.toWord()));
    }
    h = fxMix(h, @as(u64, parts.builtins.len));
    for (b of parts.builtins) h = fxMix(h, @as(u64, b.toWire()));
    h = fxMix(h, @as(u64, parts.functions.len));
    for (f of parts.functions) h = fxMix(h, @as(u64, f.toWord()));
    return h;
}

pub fn hashOfParts(ty: TypeRef): u64 { return hashPartsBesidePrimitives(partsBesidePrimitives(ty)) +% spreadPrimitives(ty.primitives); }
pub fn hashOfType(ty: *const Type): u64 { return hashOfParts(TypeRef.of(ty)); }

pub fn typeNever(allocator: std.mem.Allocator): Type {
    return Type{
        primitives: Primitives{ bits: 0 }, flags: TypeFlags{ bits: 0 },
        opaque_kind: null, environment: null, minimum: 0, maximum: 0,
        strings: std.array_list.Managed(StringId).init(allocator),
        layouts: std.array_list.Managed(LayoutId).init(allocator),
        classes: std.array_list.Managed(ClassPart).init(allocator),
        builtins: std.array_list.Managed(BuiltinId).init(allocator),
        functions: std.array_list.Managed(FunctionId).init(allocator),
    };
}
pub fn typeAnything(allocator: std.mem.Allocator): Type {
    let t = typeNever(allocator);
    t.primitives = Primitives.OBSERVABLE;
    t.flags = TypeFlags.ANY_OBJECT_OR_FUNCTION;
    return t;
}
pub fn typePrimitives(allocator: std.mem.Allocator, primitives: Primitives): Type {
    let t = typeNever(allocator);
    t.primitives = primitives;
    return t;
}
pub fn typeIntegers(allocator: std.mem.Allocator, minimum: i64, maximum: i64): Type {
    std.debug.assert(minimum <= maximum);
    let t = typeNever(allocator);
    t.flags = TypeFlags.HAS_INTEGERS;
    t.minimum = minimum;
    t.maximum = maximum;
    return t;
}
pub fn typeStringLiteral(allocator: std.mem.Allocator, str_id: StringId): Type! {
    let t = typeNever(allocator);
    errdefer deinitType(&t);
    t.strings.append(str_id)?;
    return t;
}
pub fn typeLayout(allocator: std.mem.Allocator, layout: LayoutId): Type! {
    let t = typeNever(allocator);
    errdefer deinitType(&t);
    t.layouts.append(layout)?;
    return t;
}
pub fn typeClass(allocator: std.mem.Allocator, builtin_class: BuiltinClass, contents: []const TypeId): Type! {
    std.debug.assert(contents.len == builtins_table.classData(builtin_class).contents.len);
    let t = typeNever(allocator);
    errdefer deinitType(&t);
    let copied = copyOfList(TypeId, allocator, contents)?;
    errdefer copied.deinit();
    t.classes.append(ClassPart{ builtin_class: builtin_class, contents: move copied })?;
    return t;
}
pub fn typeBuiltin(allocator: std.mem.Allocator, builtin_id: BuiltinId): Type! {
    std.debug.assert(builtins_table.entry(builtin_id).kind != BuiltinKind.Constant);
    let t = typeNever(allocator);
    errdefer deinitType(&t);
    t.builtins.append(builtins_table.canonicalId(builtin_id))?;
    return t;
}
pub fn typeValueOfBuiltin(allocator: std.mem.Allocator, builtin_id: BuiltinId): (Type?)! {
    if (builtins_table.entry(builtin_id).kind != BuiltinKind.Constant) return typeBuiltin(allocator, builtin_id)?;
    if (builtins_table.wellKnownSymbol(builtin_id) != null) return typePrimitives(allocator, Primitives.SYMBOL);
    return null;
}
pub fn typeFunction(allocator: std.mem.Allocator, function_id: FunctionId): Type! {
    let t = typeNever(allocator);
    errdefer deinitType(&t);
    t.functions.append(function_id)?;
    return t;
}
pub fn typeAnyObject(allocator: std.mem.Allocator): Type {
    let t = typeNever(allocator);
    t.flags = TypeFlags.ANY_OBJECT_OR_FUNCTION;
    return t;
}
pub fn typeAnyFunction(allocator: std.mem.Allocator): Type {
    let t = typeNever(allocator);
    t.flags = TypeFlags.ANY_FUNCTION;
    return t;
}
pub fn typeEnvironment(allocator: std.mem.Allocator, layout: LayoutId): Type {
    let t = typeNever(allocator);
    t.environment = layout;
    return t;
}
pub fn typeOpaque(allocator: std.mem.Allocator, kind: OpaqueKind): Type {
    let t = typeNever(allocator);
    t.opaque_kind = kind;
    return t;
}
pub fn deinitType(ty: *Type) {
    ty.strings.deinit();
    ty.layouts.deinit();
    deinitClassList(&ty.classes);
    ty.builtins.deinit();
    ty.functions.deinit();
}
pub fn isTypeNormalized(allocator: std.mem.Allocator, ty: *const Type): bool! {
    let normalized = TypeRef.of(ty).toType(allocator)?;
    defer deinitType(&normalized);
    if (!type_union.normalizeWithoutTable(&normalized)) return false;
    return TypeRef.of(&normalized).eqlType(ty);
}

fn Held(comptime T: type): type {
    return union(enum) {
        const Self = @This();
        const EMPTY: [0]T = undefined;
        Nothing,
        One: T,
        Many: u32,

        fn asSlice(longer_lists: []const std.array_list.Managed(T)): []const T {
            return switch (_) {
                .Nothing => EMPTY[0..0],
                .One => |*only| only[0..1],
                .Many => |at| if (@as(usize, at) < longer_lists.len)
                    longer_lists[@as(usize, at)].items
                else
                    EMPTY[0..0],
            };
        }

        static fn keep(
            move list: std.array_list.Managed(T),
            longer_lists: *std.array_list.Managed(std.array_list.Managed(T)),
        ): Self! {
            let owned = move list;
            if (owned.items.len == 0) {
                owned.deinit();
                return Self.Nothing;
            }
            if (owned.items.len == 1) {
                const only = owned.items[0];
                owned.deinit();
                return Self{ One: only };
            }
            errdefer owned.deinit();
            longer_lists.append(move owned)?;
            return Self{ Many: placeOfLast(std.array_list.Managed(T), longer_lists.items) };
        }

        static fn keepCopy(
            allocator: std.mem.Allocator,
            list: []const T,
            longer_lists: *std.array_list.Managed(std.array_list.Managed(T)),
        ): Self! {
            if (list.len == 0) return Self.Nothing;
            if (list.len == 1) return Self{ One: list[0] };
            let copied = copyOfList(T, allocator, list)?;
            errdefer copied.deinit();
            longer_lists.append(move copied)?;
            return Self{ Many: placeOfLast(std.array_list.Managed(T), longer_lists.items) };
        }

        static fn keepAgain(
            allocator: std.mem.Allocator,
            held: Self,
            longer_lists: *std.array_list.Managed(std.array_list.Managed(T)),
        ): Self! {
            return switch (held) {
                .Nothing => held,
                .One => held,
                .Many => |at| {
                    let copied = copyOfList(T, allocator, longer_lists.items[@as(usize, at)].items)?;
                    errdefer copied.deinit();
                    longer_lists.append(move copied)?;
                    return Self{ Many: placeOfLast(std.array_list.Managed(T), longer_lists.items) };
                },
            };
        }

        static fn moveBy(held: Self, lists_in_front: u32): Self {
            return switch (held) {
                .Many => |at| Self{ Many: at + lists_in_front },
                .Nothing => held,
                .One => held,
            };
        }

        fn forget(longer_lists: *std.array_list.Managed(std.array_list.Managed(T))) {
            switch (_) {
                .Many => |at| {
                    const target_len = @as(usize, at);
                    let idx = target_len;
                    while (idx < longer_lists.items.len) : (idx += 1) {
                        longer_lists.items[idx].deinit();
                    }
                    longer_lists.shrinkRetainingCapacity(target_len);
                },
                .Nothing => {},
                .One => {},
            }
        }
    };
}

fn countOf(comptime T: type, list: []const T): u32 {
    if (list.len > @as(usize, std.math.maxInt(u32))) {
        @panic("a list of a table of types holds fewer than 2^32 entries");
    }
    return @intCast(list.len);
}

fn placeOfLast(comptime T: type, list: []const T): u32 {
    return countOf(T, list) - 1;
}

const HeldString = Held(StringId);
const HeldLayout = Held(LayoutId);
const HeldBuiltin = Held(BuiltinId);
const HeldFunction = Held(FunctionId);

struct Row {
    primitives: Primitives,
    flags: TypeFlags,
    opaque_kind: OpaqueKind?,
    environment: LayoutId?,
    strings: HeldString,
    layouts: HeldLayout,
    builtins: HeldBuiltin,
    functions: HeldFunction,
    first_class: u32,
    class_count: u32,
    range_count: u32,
}

struct StoredTypes {
    allocator: std.mem.Allocator,
    rows: std.array_list.Managed(Row),
    strings: std.array_list.Managed(std.array_list.Managed(StringId)),
    layouts: std.array_list.Managed(std.array_list.Managed(LayoutId)),
    builtins: std.array_list.Managed(std.array_list.Managed(BuiltinId)),
    functions: std.array_list.Managed(std.array_list.Managed(FunctionId)),
    classes: std.array_list.Managed(ClassPart),
    ranges: std.array_list.Managed(IntRange),

    static fn withCapacity(allocator: std.mem.Allocator, capacity: usize): StoredTypes! {
        let rows = std.array_list.Managed(Row).init(allocator);
        errdefer rows.deinit();
        if (capacity > 0) {
            rows.ensureTotalCapacity(capacity)?;
        }
        return StoredTypes{
            allocator: allocator,
            rows: move rows,
            strings: std.array_list.Managed(std.array_list.Managed(StringId)).init(allocator),
            layouts: std.array_list.Managed(std.array_list.Managed(LayoutId)).init(allocator),
            builtins: std.array_list.Managed(std.array_list.Managed(BuiltinId)).init(allocator),
            functions: std.array_list.Managed(std.array_list.Managed(FunctionId)).init(allocator),
            classes: std.array_list.Managed(ClassPart).init(allocator),
            ranges: std.array_list.Managed(IntRange).init(allocator),
        };
    }

    ~init() {
        _.rows.deinit();
        for (*list of _.strings.items) list.deinit();
        _.strings.deinit();
        for (*list of _.layouts.items) list.deinit();
        _.layouts.deinit();
        for (*list of _.builtins.items) list.deinit();
        _.builtins.deinit();
        for (*list of _.functions.items) list.deinit();
        _.functions.deinit();
        deinitClassList(&_.classes);
        _.ranges.deinit();
    }

    fn len(): usize {
        return _.rows.items.len;
    }

    fn get(index: usize): TypeRef {
        const row = &_.rows.items[index];
        let minimum: i64 = 0;
        let maximum: i64 = 0;
        if (row.range_count != 0) {
            const r_idx = @as(usize, row.range_count - 1);
            if (r_idx < _.ranges.items.len) {
                minimum = _.ranges.items[r_idx].minimum;
                maximum = _.ranges.items[r_idx].maximum;
            }
        }
        let classes_slice: []const ClassPart = EMPTY_CLASS_PARTS[0..0];
        if (row.class_count != 0) {
            const first = @as(usize, row.first_class);
            const end_idx = first + @as(usize, row.class_count);
            if (end_idx <= _.classes.items.len) {
                classes_slice = _.classes.items[first..end_idx];
            }
        }
        return TypeRef{
            primitives: row.primitives,
            flags: row.flags,
            opaque_kind: row.opaque_kind,
            environment: row.environment,
            minimum: minimum,
            maximum: maximum,
            strings: row.strings.asSlice(_.strings.items),
            layouts: row.layouts.asSlice(_.layouts.items),
            classes: classes_slice,
            builtins: row.builtins.asSlice(_.builtins.items),
            functions: row.functions.asSlice(_.functions.items),
        };
    }

    fn keepRange(*_, minimum: i64, maximum: i64): u32! {
        if (minimum == 0 && maximum == 0) {
            return 0;
        }
        _.ranges.append(IntRange{ minimum: minimum, maximum: maximum })?;
        return countOf(IntRange, _.ranges.items);
    }

    fn push(*_, move ty: Type)! {
        let owned = move ty;
        const first_class = countOf(ClassPart, _.classes.items);
        _.classes.appendSlice(owned.classes.items)?;
        owned.classes.deinit();
        const held_strings = HeldString.keep(move owned.strings, &_.strings)?;
        const held_layouts = HeldLayout.keep(move owned.layouts, &_.layouts)?;
        const held_builtins = HeldBuiltin.keep(move owned.builtins, &_.builtins)?;
        const held_functions = HeldFunction.keep(move owned.functions, &_.functions)?;
        const range_count = _.keepRange(owned.minimum, owned.maximum)?;
        _.rows.append(Row{
            primitives: owned.primitives, flags: owned.flags, opaque_kind: owned.opaque_kind, environment: owned.environment,
            strings: held_strings, layouts: held_layouts, builtins: held_builtins, functions: held_functions,
            first_class: first_class, class_count: countOf(ClassPart, _.classes.items) - first_class, range_count: range_count,
        })?;
    }

    fn pushCopy(*_, ty: TypeRef)! {
        const first_class = countOf(ClassPart, _.classes.items);
        if (ty.classes.len > 0) {
            _.classes.ensureUnusedCapacity(ty.classes.len)?;
            for (part of ty.classes) _.classes.appendAssumeCapacity(cloneClassPart(_.allocator, part)?);
        }
        const held_strings = HeldString.keepCopy(_.allocator, ty.strings, &_.strings)?;
        const held_layouts = HeldLayout.keepCopy(_.allocator, ty.layouts, &_.layouts)?;
        const held_builtins = HeldBuiltin.keepCopy(_.allocator, ty.builtins, &_.builtins)?;
        const held_functions = HeldFunction.keepCopy(_.allocator, ty.functions, &_.functions)?;
        const range_count = _.keepRange(ty.minimum, ty.maximum)?;
        _.rows.append(Row{
            primitives: ty.primitives, flags: ty.flags, opaque_kind: ty.opaque_kind, environment: ty.environment,
            strings: held_strings, layouts: held_layouts, builtins: held_builtins, functions: held_functions,
            first_class: first_class, class_count: countOf(ClassPart, _.classes.items) - first_class, range_count: range_count,
        })?;
    }

    fn pushAgain(*_, index: usize, primitives: Primitives)! {
        const row = _.rows.items[index];
        const tref = _.get(index);
        const first_class = countOf(ClassPart, _.classes.items);
        const c_start = @as(usize, row.first_class);
        const c_count = @as(usize, row.class_count);
        if (c_count > 0) {
            _.classes.ensureUnusedCapacity(c_count)?;
            let i: usize = 0;
            while (i < c_count) : (i += 1) _.classes.appendAssumeCapacity(cloneClassPart(_.allocator, _.classes.items[c_start + i])?);
        }
        const range_count = _.keepRange(tref.minimum, tref.maximum)?;
        const held_strings = HeldString.keepAgain(_.allocator, row.strings, &_.strings)?;
        const held_layouts = HeldLayout.keepAgain(_.allocator, row.layouts, &_.layouts)?;
        const held_builtins = HeldBuiltin.keepAgain(_.allocator, row.builtins, &_.builtins)?;
        const held_functions = HeldFunction.keepAgain(_.allocator, row.functions, &_.functions)?;
        _.rows.append(Row{
            primitives: primitives, flags: row.flags, opaque_kind: row.opaque_kind, environment: row.environment,
            strings: held_strings, layouts: held_layouts, builtins: held_builtins, functions: held_functions,
            first_class: first_class, class_count: row.class_count, range_count: range_count,
        })?;
    }

    fn append(*_, move added: StoredTypes)! {
        let src = move added;
        const strings_base = countOf(std.array_list.Managed(StringId), _.strings.items);
        const layouts_base = countOf(std.array_list.Managed(LayoutId), _.layouts.items);
        const builtins_base = countOf(std.array_list.Managed(BuiltinId), _.builtins.items);
        const functions_base = countOf(std.array_list.Managed(FunctionId), _.functions.items);
        const classes_base = countOf(ClassPart, _.classes.items);
        const ranges_base = countOf(IntRange, _.ranges.items);
        _.rows.ensureUnusedCapacity(src.rows.items.len)?;
        for (row of src.rows.items) {
            const new_range = if (row.range_count == 0) @as(u32, 0) else row.range_count + ranges_base;
            _.rows.appendAssumeCapacity(Row{
                primitives: row.primitives,
                flags: row.flags,
                opaque_kind: row.opaque_kind,
                environment: row.environment,
                strings: HeldString.moveBy(row.strings, strings_base),
                layouts: HeldLayout.moveBy(row.layouts, layouts_base),
                builtins: HeldBuiltin.moveBy(row.builtins, builtins_base),
                functions: HeldFunction.moveBy(row.functions, functions_base),
                first_class: row.first_class + classes_base,
                class_count: row.class_count,
                range_count: new_range,
            });
        }
        _.strings.appendSlice(src.strings.items)?;
        src.strings.clearRetainingCapacity();
        _.layouts.appendSlice(src.layouts.items)?;
        src.layouts.clearRetainingCapacity();
        _.builtins.appendSlice(src.builtins.items)?;
        src.builtins.clearRetainingCapacity();
        _.functions.appendSlice(src.functions.items)?;
        src.functions.clearRetainingCapacity();
        _.classes.appendSlice(src.classes.items)?;
        src.classes.clearRetainingCapacity();
        _.ranges.appendSlice(src.ranges.items)?;
        src.ranges.clearRetainingCapacity();
        src.~init();
    }

    fn truncate(*_, length: usize) {
        if (length >= _.rows.items.len) return;
        let idx = _.rows.items.len;
        while (idx > length) {
            idx -= 1;
            const row = _.rows.items[idx];
            row.strings.forget(&_.strings);
            row.layouts.forget(&_.layouts);
            row.builtins.forget(&_.builtins);
            row.functions.forget(&_.functions);
            const first_class = @as(usize, row.first_class);
            let ci = first_class;
            while (ci < _.classes.items.len) : (ci += 1) {
                _.classes.items[ci].contents.deinit();
            }
            _.classes.shrinkRetainingCapacity(first_class);
            if (row.range_count > 0) {
                _.ranges.shrinkRetainingCapacity(@as(usize, row.range_count - 1));
            }
        }
        _.rows.shrinkRetainingCapacity(length);
    }
}

pub struct DistinctTypes {
    stored: StoredTypes,
    hashes: std.array_list.Managed(u64),

    static fn withCapacity(allocator: std.mem.Allocator, capacity: usize): DistinctTypes! {
        let stored = StoredTypes.withCapacity(allocator, capacity)?;
        errdefer stored.~init();
        let hashes = std.array_list.Managed(u64).init(allocator);
        errdefer hashes.deinit();
        if (capacity > 0) hashes.ensureTotalCapacity(capacity)?;
        return DistinctTypes{ stored: move stored, hashes: move hashes };
    }

    ~init() {
        _.stored.~init();
        _.hashes.deinit();
    }

    fn push(*_, ty: *const Type)! {
        _.hashes.append(hashOfType(ty))?;
        _.stored.pushCopy(TypeRef.of(ty))?;
    }
}

pub struct Types {
    stored: *const StoredTypes,
    start: usize,
    end: usize,

    fn len(): usize { return _.end - _.start; }

    fn get(index: usize): TypeRef {
        std.debug.assert(index < _.len());
        return _.stored.get(_.start + index);
    }

    fn iter(): TypesIter { return TypesIter{ left: _ }; }

    fn first(count: usize): Types {
        return Types{ stored: _.stored, start: _.start, end: @min(_.end, _.start + count) };
    }

    fn skip(count: usize): Types {
        return Types{ stored: _.stored, start: @min(_.end, _.start + count), end: _.end };
    }

    fn chunks(size: usize): TypesChunksIter {
        return TypesChunksIter{ stored: _.stored, next_start: _.start, end: _.end, size: size };
    }

    fn toRecords(allocator: std.mem.Allocator): (std.array_list.Managed(Type))! {
        let out = std.array_list.Managed(Type).init(allocator);
        errdefer {
            for (*t of out.items) deinitType(t);
            out.deinit();
        }
        out.ensureTotalCapacity(_.len())?;
        let it = _.iter();
        while (tref := it.next()) {
            out.appendAssumeCapacity(tref.toType(allocator)?);
        }
        return out;
    }
}

pub struct TypesIter {
    left: Types,

    fn next(*_): TypeRef? {
        if (_.left.start == _.left.end) return null;
        const ty = _.left.stored.get(_.left.start);
        _.left.start += 1;
        return ty;
    }

    fn remaining(): usize { return _.left.len(); }
}

pub struct TypesChunksIter {
    stored: *const StoredTypes,
    next_start: usize,
    end: usize,
    size: usize,

    fn next(*_): Types? {
        if (_.next_start >= _.end) return null;
        const start = _.next_start;
        const chunk_end = @min(_.end, start + _.size);
        _.next_start = chunk_end;
        return Types{ stored: _.stored, start: start, end: chunk_end };
    }
}

const EMPTY_SLOT: u8 = 0;
const OCCUPIED_SLOT: u8 = 1;
const TOMBSTONE_SLOT: u8 = 2;

struct HashSlot { state: u8, hash: u64, id: TypeId }

struct TypeIdHashTable {
    slots: std.array_list.Managed(HashSlot),
    count: usize,

    fn withCapacitySlots(allocator: std.mem.Allocator, cap: usize): (std.array_list.Managed(HashSlot))! {
        let s = std.array_list.Managed(HashSlot).init(allocator);
        errdefer s.deinit();
        s.appendNTimes(HashSlot{ state: EMPTY_SLOT, hash: 0, id: TypeId.default() }, cap)?;
        return s;
    }

    static fn withCapacity(allocator: std.mem.Allocator, initial_cap: usize): TypeIdHashTable! {
        let slots = std.array_list.Managed(HashSlot).init(allocator);
        errdefer slots.deinit();
        slots.appendNTimes(HashSlot{ state: EMPTY_SLOT, hash: 0, id: TypeId.default() }, nextTableCapacity(initial_cap))?;
        return TypeIdHashTable{ slots: move slots, count: 0 };
    }

    ~init() { _.slots.deinit(); }
    fn capacity(): usize { return _.slots.items.len; }

    fn growIfNeeded(*_)! {
        if ((_.count + 1) * 8 <= _.slots.items.len * 7) return;
        const new_cap = @max(_.slots.items.len * 2, @as(usize, 16));
        let new_slots = _.withCapacitySlots(_.slots.allocator, new_cap)?;
        const mask = new_cap - 1;
        for (slot of _.slots.items) {
            if (slot.state == OCCUPIED_SLOT) {
                let idx = @as(usize, @truncate(slot.hash)) & mask;
                while (new_slots.items[idx].state == OCCUPIED_SLOT) idx = (idx + 1) & mask;
                new_slots.items[idx] = slot;
            }
        }
        _.slots.deinit();
        _.slots = move new_slots;
    }

    fn insertUnique(*_, hash: u64, id: TypeId)! {
        _.growIfNeeded()?;
        const mask = _.slots.items.len - 1;
        let idx = @as(usize, @truncate(hash)) & mask;
        while (_.slots.items[idx].state == OCCUPIED_SLOT) idx = (idx + 1) & mask;
        _.slots.items[idx] = HashSlot{ state: OCCUPIED_SLOT, hash: hash, id: id };
        _.count += 1;
    }

    fn removeEntry(*_, hash: u64, id: TypeId): bool {
        if (_.slots.items.len == 0) return false;
        const mask = _.slots.items.len - 1;
        let idx = @as(usize, @truncate(hash)) & mask;
        let probed: usize = 0;
        while (probed < _.slots.items.len) : (probed += 1) {
            const slot = &_.slots.items[idx];
            if (slot.state == EMPTY_SLOT) return false;
            if (slot.state == OCCUPIED_SLOT && slot.hash == hash && slot.id.eql(id)) {
                slot.state = TOMBSTONE_SLOT;
                _.count -= 1;
                return true;
            }
            idx = (idx + 1) & mask;
        }
        return false;
    }

    fn findMatchingType(hash: u64, stored: *const StoredTypes, target: TypeRef): TypeId? {
        if (_.slots.items.len == 0) return null;
        const mask = _.slots.items.len - 1;
        let idx = @as(usize, @truncate(hash)) & mask;
        let probed: usize = 0;
        while (probed < _.slots.items.len) : (probed += 1) {
            const slot = _.slots.items[idx];
            if (slot.state == EMPTY_SLOT) return null;
            if (slot.state == OCCUPIED_SLOT && slot.hash == hash && stored.get(slot.id.index()).eql(target)) return slot.id;
            idx = (idx + 1) & mask;
        }
        return null;
    }

    fn findMatchingWidened(hash: u64, stored: *const StoredTypes, primitives: Primitives, parts: PartsBesidePrimitives): TypeId? {
        if (_.slots.items.len == 0) return null;
        const mask = _.slots.items.len - 1;
        let idx = @as(usize, @truncate(hash)) & mask;
        let probed: usize = 0;
        while (probed < _.slots.items.len) : (probed += 1) {
            const slot = _.slots.items[idx];
            if (slot.state == EMPTY_SLOT) return null;
            if (slot.state == OCCUPIED_SLOT && slot.hash == hash) {
                const other = stored.get(slot.id.index());
                if (other.primitives.bits == primitives.bits && partsBesidePrimitives(other).eql(parts)) return slot.id;
            }
            idx = (idx + 1) & mask;
        }
        return null;
    }
}

fn nextTableCapacity(capacity: usize): usize {
    const needed = if (capacity == 0) @as(usize, 16) else (capacity * 8 / 7) + 1;
    return std.math.ceilPowerOfTwoAssert(usize, @max(needed, @as(usize, 16)));
}

struct HashAndIndex { hash: u64, index: u32 }

fn orderByPlaceInTable(
    allocator: std.mem.Allocator,
    hashes: []const u64,
    capacity: usize,
): (std.array_list.Managed(HashAndIndex))! {
    const PART_BITS: u32 = 8;
    const BUCKETS: usize = 256;
    const raw_places = @max((capacity / 7) * 8, @as(usize, 1));
    const place_count = std.math.ceilPowerOfTwoAssert(usize, raw_places);
    const tz: u32 = @intCast(@ctz(place_count));
    const shift: u6 = @intCast(if (tz > PART_BITS) tz - PART_BITS else 0);
    let next_places: [257]usize = undefined;
    @memset(next_places[0..], 0);
    for (h of hashes) {
        const part = (@as(usize, @truncate(h)) & (place_count - 1)) >> shift;
        next_places[part + 1] += 1;
    }
    let part_idx: usize = 0;
    while (part_idx < BUCKETS) : (part_idx += 1) {
        next_places[part_idx + 1] += next_places[part_idx];
    }
    let ordered = std.array_list.Managed(HashAndIndex).init(allocator);
    errdefer ordered.deinit();
    ordered.appendNTimes(HashAndIndex{ hash: 0, index: 0 }, hashes.len)?;
    let index: u32 = 0;
    for (h of hashes) {
        const part = (@as(usize, @truncate(h)) & (place_count - 1)) >> shift;
        const place = next_places[part];
        ordered.items[place] = HashAndIndex{ hash: h, index: index };
        next_places[part] = place + 1;
        index += 1;
    }
    return ordered;
}

pub struct TypesAndSpareUnion { types: Types, spare: *Type }

pub struct TypeTable {
    allocator: std.mem.Allocator,
    stored: StoredTypes,
    hashes: std.array_list.Managed(u64),
    type_ids: TypeIdHashTable,
    spare_union: Type,

    static const NEVER: TypeId = TypeId.fromWord(0);
    static const UNDEFINED: TypeId = TypeId.fromWord(1);
    static const NULL: TypeId = TypeId.fromWord(2);
    static const NULLISH: TypeId = TypeId.fromWord(3);
    static const BOOLEAN: TypeId = TypeId.fromWord(4);
    static const NUMBER: TypeId = TypeId.fromWord(5);
    static const INT32: TypeId = TypeId.fromWord(6);
    static const UINT32: TypeId = TypeId.fromWord(7);
    static const STRING: TypeId = TypeId.fromWord(8);
    static const SYMBOL: TypeId = TypeId.fromWord(9);
    static const BIGINT: TypeId = TypeId.fromWord(10);
    static const OBJECT: TypeId = TypeId.fromWord(11);
    static const FUNCTION: TypeId = TypeId.fromWord(12);
    static const ANYTHING: TypeId = TypeId.fromWord(13);
    static const ABSENT: TypeId = TypeId.fromWord(14);
    static const ARRAY: TypeId = TypeId.fromWord(15);
    static const ANYTHING_OR_ABSENT: TypeId = TypeId.fromWord(16);
    static const WELL_KNOWN_COUNT: usize = 17;

    static fn init(allocator: std.mem.Allocator): TypeTable! {
        let stored = StoredTypes.withCapacity(allocator, TypeTable.WELL_KNOWN_COUNT)?;
        errdefer stored.~init();
        let hashes = std.array_list.Managed(u64).init(allocator);
        errdefer hashes.deinit();
        hashes.ensureTotalCapacity(TypeTable.WELL_KNOWN_COUNT)?;
        let type_ids = TypeIdHashTable.withCapacity(allocator, TypeTable.WELL_KNOWN_COUNT)?;
        errdefer type_ids.~init();
        let table = TypeTable{
            allocator: allocator,
            stored: move stored,
            hashes: move hashes,
            type_ids: move type_ids,
            spare_union: typeNever(allocator),
        };
        errdefer table.~init();

        const array_contents: [1]TypeId = [ TypeTable.ANYTHING ];
        let anything_or_absent = typeAnything(allocator);
        anything_or_absent.primitives = Primitives.ALL;

        std.debug.assert((table.intern(typeNever(allocator))?).eql(TypeTable.NEVER));
        std.debug.assert((table.intern(typePrimitives(allocator, Primitives.UNDEFINED))?).eql(TypeTable.UNDEFINED));
        std.debug.assert((table.intern(typePrimitives(allocator, Primitives.NULL))?).eql(TypeTable.NULL));
        std.debug.assert((table.intern(typePrimitives(allocator, Primitives.NULLISH))?).eql(TypeTable.NULLISH));
        std.debug.assert((table.intern(typePrimitives(allocator, Primitives.BOOLEAN))?).eql(TypeTable.BOOLEAN));
        std.debug.assert((table.intern(typePrimitives(allocator, Primitives.NUMBER))?).eql(TypeTable.NUMBER));
        std.debug.assert((table.intern(typeIntegers(allocator, @as(i64, std.math.minInt(i32)), @as(i64, std.math.maxInt(i32))))?).eql(TypeTable.INT32));
        std.debug.assert((table.intern(typeIntegers(allocator, 0, @as(i64, std.math.maxInt(u32))))?).eql(TypeTable.UINT32));
        std.debug.assert((table.intern(typePrimitives(allocator, Primitives.STRING))?).eql(TypeTable.STRING));
        std.debug.assert((table.intern(typePrimitives(allocator, Primitives.SYMBOL))?).eql(TypeTable.SYMBOL));
        std.debug.assert((table.intern(typePrimitives(allocator, Primitives.BIG_INT))?).eql(TypeTable.BIGINT));
        std.debug.assert((table.intern(typeAnyObject(allocator))?).eql(TypeTable.OBJECT));
        std.debug.assert((table.intern(typeAnyFunction(allocator))?).eql(TypeTable.FUNCTION));
        std.debug.assert((table.intern(typeAnything(allocator))?).eql(TypeTable.ANYTHING));
        std.debug.assert((table.intern(typePrimitives(allocator, Primitives.ABSENT))?).eql(TypeTable.ABSENT));
        std.debug.assert((table.intern(typeClass(allocator, BuiltinClass.Array, array_contents[0..1])?)?).eql(TypeTable.ARRAY));
        const id16 = table.intern(move anything_or_absent)?;
        std.debug.assert(id16.eql(TypeTable.ANYTHING_OR_ABSENT));
        return table;
    }

    ~init() {
        _.stored.~init();
        _.hashes.deinit();
        _.type_ids.~init();
        deinitType(&_.spare_union);
    }

    static fn ofDistinctTypes(
        allocator: std.mem.Allocator,
        move parts: std.array_list.Managed(DistinctTypes),
    ): TypeTable! {
        let owned_parts = move parts;
        defer owned_parts.deinit();
        let count: usize = 0;
        for (part of owned_parts.items) {
            count += part.hashes.items.len;
        }
        const capacity = count + count / 8;
        let stored = StoredTypes.withCapacity(allocator, capacity)?;
        errdefer stored.~init();
        let hashes = std.array_list.Managed(u64).init(allocator);
        errdefer hashes.deinit();
        if (capacity > 0) {
            hashes.ensureTotalCapacity(capacity)?;
        }
        for (*part of owned_parts.items) {
            stored.append(move part.stored)?;
            hashes.appendSlice(part.hashes.items)?;
            part.hashes.deinit();
        }
        let type_ids = TypeIdHashTable.withCapacity(allocator, capacity)?;
        errdefer type_ids.~init();
        let ordered = orderByPlaceInTable(allocator, hashes.items, type_ids.capacity())?;
        defer ordered.deinit();
        for (item of ordered.items) {
            const idx = @as(usize, item.index);
            const ty = stored.get(idx);
            std.debug.assert(ty.referencesOnlyTypesBelow(idx));
            std.debug.assert(type_ids.findMatchingType(item.hash, &stored, ty) == null);
            type_ids.insertUnique(item.hash, TypeId.new(idx))?;
        }
        return TypeTable{
            allocator: allocator,
            stored: move stored,
            hashes: move hashes,
            type_ids: move type_ids,
            spare_union: typeNever(allocator),
        };
    }

    fn intern(*_, move ty: Type): TypeId! {
        let owned = move ty;
        type_union.normalizeType(_, &owned)?;
        const hash = hashOfType(&owned);
        if (id := _.findHashed(hash, &owned)) {
            deinitType(&owned);
            return id;
        }
        std.debug.assert(TypeRef.of(&owned).referencesOnlyTypesBelow(_.len()));
        _.stored.push(move owned)?;
        return _.addHash(hash);
    }

    fn internNormalized(*_, ty: TypeRef): TypeId! {
        const hash = hashOfParts(ty);
        if (id := _.type_ids.findMatchingType(hash, &_.stored, ty)) {
            return id;
        }
        _.stored.pushCopy(ty)?;
        return _.addHash(hash);
    }

    fn internLayout(*_, layout: LayoutId): TypeId! {
        const layouts: [1]LayoutId = [ layout ];
        let tref = TypeRef.NEVER;
        tref.layouts = layouts[0..1];
        return _.internNormalized(tref);
    }

    fn internFunction(*_, function_id: FunctionId): TypeId! {
        const functions: [1]FunctionId = [ function_id ];
        let tref = TypeRef.NEVER;
        tref.functions = functions[0..1];
        return _.internNormalized(tref);
    }

    fn typesAndSpareUnion(*_): TypesAndSpareUnion {
        const end_len = _.stored.len();
        return TypesAndSpareUnion{
            types: Types{
                stored: &_.stored,
                start: 0,
                end: end_len,
            },
            spare: &_.spare_union,
        };
    }

    fn internSpareUnion(*_): TypeId! {
        if (!type_union.normalizeWithoutTable(&_.spare_union)) {
            let union_ty = _.spare_union;
            _.spare_union = typeNever(_.allocator);
            return _.intern(move union_ty);
        }
        const hash = hashOfType(&_.spare_union);
        if (id := _.findHashed(hash, &_.spare_union)) {
            return id;
        }
        std.debug.assert(TypeRef.of(&_.spare_union).referencesOnlyTypesBelow(_.len()));
        _.stored.pushCopy(TypeRef.of(&_.spare_union))?;
        return _.addHash(hash);
    }

    fn addPrimitives(*_, ty: TypeId, added: Primitives): TypeId! {
        const current = _.get(ty);
        const primitives = Primitives{ bits: current.primitives.bits | added.bits };
        if (primitives.bits == current.primitives.bits) {
            return ty;
        }
        let hash = _.hashes.items[ty.index()];
        hash = hash -% spreadPrimitives(current.primitives);
        hash = hash +% spreadPrimitives(primitives);
        const parts = partsBesidePrimitives(current);
        if (id := _.type_ids.findMatchingWidened(hash, &_.stored, primitives, parts)) {
            return id;
        }
        _.stored.pushAgain(ty.index(), primitives)?;
        return _.addHash(hash);
    }

    fn clearSpareUnion(*_) {
        _.spare_union.primitives = Primitives{ bits: 0 };
        _.spare_union.flags = TypeFlags{ bits: 0 };
        _.spare_union.opaque_kind = null;
        _.spare_union.environment = null;
        _.spare_union.minimum = 0;
        _.spare_union.maximum = 0;
        _.spare_union.strings.clearRetainingCapacity();
        _.spare_union.layouts.clearRetainingCapacity();
        for (*part of _.spare_union.classes.items) part.contents.deinit();
        _.spare_union.classes.clearRetainingCapacity();
        _.spare_union.builtins.clearRetainingCapacity();
        _.spare_union.functions.clearRetainingCapacity();
    }

    fn addHash(*_, hash: u64): TypeId! {
        const id = TypeId.new(_.hashes.items.len);
        _.hashes.append(hash)?;
        _.type_ids.insertUnique(hash, id)?;
        return id;
    }

    fn truncate(*_, raw_length: usize) {
        const length = @max(raw_length, TypeTable.WELL_KNOWN_COUNT);
        if (_.len() <= length) return;
        let idx = length;
        while (idx < _.hashes.items.len) : (idx += 1) {
            const hash = _.hashes.items[idx];
            const id = TypeId.new(idx);
            * = _.type_ids.removeEntry(hash, id);
        }
        _.stored.truncate(length);
        _.hashes.shrinkRetainingCapacity(length);
    }

    fn withNullish(*_, ty: TypeId): TypeId! {
        const nullish = Primitives.NULLISH.bits;
        if ((_.get(ty).primitives.bits & nullish) == nullish) {
            return ty;
        }
        return type_union.unionTwo(_, ty, TypeTable.NULLISH);
    }

    fn get(id: TypeId): TypeRef { return _.stored.get(id.index()); }
    fn len(): usize { return _.stored.len(); }
    fn types(*_): Types { return Types{ stored: &_.stored, start: 0, end: _.stored.len() }; }
    fn findHashed(*_, hash: u64, ty: *const Type): TypeId? {
        return _.type_ids.findMatchingType(hash, &_.stored, TypeRef.of(ty));
    }
}
