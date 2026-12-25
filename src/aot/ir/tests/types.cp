// Source: bun-v1.5.0 src/aot/ir/tests/types.rs | Eco: decouple

pub const MAX_TRACKED_INTEGER: i64 = 4_294_967_295;
pub const WELL_KNOWN_COUNT: usize = 17;

pub const PRIM_UNDEFINED: u16 = 1 << 0;
pub const PRIM_NULL: u16 = 1 << 1;
pub const PRIM_FALSE: u16 = 1 << 2;
pub const PRIM_TRUE: u16 = 1 << 3;
pub const PRIM_NUMBER: u16 = 1 << 4;
pub const PRIM_STRING: u16 = 1 << 5;
pub const PRIM_SYMBOL: u16 = 1 << 6;
pub const PRIM_BIG_INT: u16 = 1 << 7;
pub const PRIM_ABSENT: u16 = 1 << 8;
pub const PRIM_NULLISH: u16 = PRIM_UNDEFINED | PRIM_NULL;
pub const PRIM_BOOLEAN: u16 = PRIM_FALSE | PRIM_TRUE;
pub const PRIM_OBSERVABLE: u16 =
    PRIM_UNDEFINED | PRIM_NULL | PRIM_FALSE | PRIM_TRUE | PRIM_NUMBER | PRIM_STRING | PRIM_SYMBOL | PRIM_BIG_INT;
pub const PRIM_ALL: u16 = PRIM_OBSERVABLE | PRIM_ABSENT;

pub const FLAG_HAS_INTEGERS: u8 = 1 << 0;
pub const FLAG_ANY_FUNCTION: u8 = 1 << 1;
pub const FLAG_ANY_OBJECT: u8 = 1 << 2;
pub const FLAG_ANY_OBJECT_OR_FUNCTION: u8 = FLAG_ANY_OBJECT | FLAG_ANY_FUNCTION;

pub const TYPE_NEVER: usize = 0;
pub const TYPE_UNDEFINED: usize = 1;
pub const TYPE_NULL: usize = 2;
pub const TYPE_NULLISH: usize = 3;
pub const TYPE_BOOLEAN: usize = 4;
pub const TYPE_NUMBER: usize = 5;
pub const TYPE_INT32: usize = 6;
pub const TYPE_UINT32: usize = 7;
pub const TYPE_STRING: usize = 8;
pub const TYPE_SYMBOL: usize = 9;
pub const TYPE_BIGINT: usize = 10;
pub const TYPE_OBJECT: usize = 11;
pub const TYPE_FUNCTION: usize = 12;
pub const TYPE_ANYTHING: usize = 13;
pub const TYPE_ABSENT: usize = 14;
pub const TYPE_ARRAY: usize = 15;
pub const TYPE_ANYTHING_OR_ABSENT: usize = 16;

pub enum OpaqueKind: u8 {
    IteratorState = 0,
    Enumerator = 1,
    ClassToken = 2,
}

pub const ALL_OPAQUE_KINDS: [3]OpaqueKind = [.IteratorState, .Enumerator, .ClassToken];

pub enum BuiltinClass: u8 {
    Array = 0,
    Map = 1,
    Set = 2,
}

pub struct IntRange {
    min: i64,
    max: i64,

    fn eql(other: IntRange): bool {
        return _.min == other.min && _.max == other.max;
    }
}

pub struct ClassPart {
    builtin_class: BuiltinClass,
    c0: usize,
    c1: usize,
    content_len: u8,

    static fn ofOne(bc: BuiltinClass, a: usize): ClassPart {
        return ClassPart{ builtin_class: bc, c0: a, c1: 0, content_len: 1 };
    }

    static fn ofTwo(bc: BuiltinClass, a: usize, b: usize): ClassPart {
        return ClassPart{ builtin_class: bc, c0: a, c1: b, content_len: 2 };
    }

    fn eql(other: ClassPart): bool {
        if (_.builtin_class != other.builtin_class || _.content_len != other.content_len) return false;
        if (_.content_len >= 1 && _.c0 != other.c0) return false;
        if (_.content_len >= 2 && _.c1 != other.c1) return false;
        return true;
    }
}

pub struct IrType {
    primitives: u16,
    flags: u8,
    minimum: i64,
    maximum: i64,
    environment: u32?,
    opaque: OpaqueKind?,
    strings: std.array_list.Managed(u32),
    layouts: std.array_list.Managed(u32),
    classes: std.array_list.Managed(ClassPart),
    builtins: std.array_list.Managed(u32),

    static fn initEmpty(allocator: std.mem.Allocator): IrType {
        return IrType{
            primitives: 0,
            flags: 0,
            minimum: 0,
            maximum: 0,
            environment: null,
            opaque: null,
            strings: std.array_list.Managed(u32).init(allocator),
            layouts: std.array_list.Managed(u32).init(allocator),
            classes: std.array_list.Managed(ClassPart).init(allocator),
            builtins: std.array_list.Managed(u32).init(allocator),
        };
    }

    static fn primitivesOf(allocator: std.mem.Allocator, prims: u16): IrType {
        let t = IrType.initEmpty(allocator);
        t.primitives = prims;
        return t;
    }

    static fn integers(allocator: std.mem.Allocator, min: i64, max: i64): IrType {
        let t = IrType.initEmpty(allocator);
        t.flags = FLAG_HAS_INTEGERS;
        t.minimum = min;
        t.maximum = max;
        return t;
    }

    static fn stringLiteral(allocator: std.mem.Allocator, s: u32): IrType! {
        let t = IrType.initEmpty(allocator);
        errdefer t.~init();
        t.strings.append(s)?;
        return t;
    }

    static fn layoutOf(allocator: std.mem.Allocator, l: u32): IrType! {
        let t = IrType.initEmpty(allocator);
        errdefer t.~init();
        t.layouts.append(l)?;
        return t;
    }

    static fn builtinOf(allocator: std.mem.Allocator, b: u32): IrType! {
        let t = IrType.initEmpty(allocator);
        errdefer t.~init();
        t.builtins.append(b)?;
        return t;
    }

    static fn anyFunction(allocator: std.mem.Allocator): IrType {
        let t = IrType.initEmpty(allocator);
        t.flags = FLAG_ANY_FUNCTION;
        return t;
    }

    static fn anyObject(allocator: std.mem.Allocator): IrType {
        let t = IrType.initEmpty(allocator);
        t.flags = FLAG_ANY_OBJECT_OR_FUNCTION;
        return t;
    }

    static fn anything(allocator: std.mem.Allocator): IrType {
        let t = IrType.initEmpty(allocator);
        t.primitives = PRIM_OBSERVABLE;
        t.flags = FLAG_ANY_OBJECT_OR_FUNCTION;
        return t;
    }

    static fn environmentOf(allocator: std.mem.Allocator, l: u32): IrType {
        let t = IrType.initEmpty(allocator);
        t.environment = l;
        return t;
    }

    static fn opaqueOf(allocator: std.mem.Allocator, k: OpaqueKind): IrType {
        let t = IrType.initEmpty(allocator);
        t.opaque = k;
        return t;
    }

    static fn arrayOf(allocator: std.mem.Allocator, elem: usize): IrType! {
        let t = IrType.initEmpty(allocator);
        errdefer t.~init();
        t.classes.append(ClassPart.ofOne(.Array, elem))?;
        return t;
    }

    ~init() {
        _.strings.deinit();
        _.layouts.deinit();
        _.classes.deinit();
        _.builtins.deinit();
    }

    fn clone(allocator: std.mem.Allocator): IrType! {
        let copy = IrType.initEmpty(allocator);
        errdefer copy.~init();
        copy.primitives = _.primitives;
        copy.flags = _.flags;
        copy.minimum = _.minimum;
        copy.maximum = _.maximum;
        copy.environment = _.environment;
        copy.opaque = _.opaque;
        copy.strings.appendSlice(_.strings.items)?;
        copy.layouts.appendSlice(_.layouts.items)?;
        copy.classes.appendSlice(_.classes.items)?;
        copy.builtins.appendSlice(_.builtins.items)?;
        return copy;
    }

    fn isAnything(): bool {
        return (_.primitives & PRIM_OBSERVABLE) == PRIM_OBSERVABLE &&
            (_.flags & FLAG_ANY_OBJECT_OR_FUNCTION) == FLAG_ANY_OBJECT_OR_FUNCTION;
    }

    fn isNever(): bool {
        return _.primitives == 0 &&
            _.flags == 0 &&
            _.environment == null &&
            _.opaque == null &&
            _.strings.items.len == 0 &&
            _.layouts.items.len == 0 &&
            _.classes.items.len == 0 &&
            _.builtins.items.len == 0;
    }

    fn isInternal(): bool {
        return _.environment != null || _.opaque != null;
    }

    fn integerRange(): IntRange? {
        if ((_.flags & FLAG_HAS_INTEGERS) == 0) return null;
        return IntRange{ min: _.minimum, max: _.maximum };
    }

    fn normalize(*_) {
        if ((_.flags & FLAG_ANY_OBJECT) != 0) {
            _.flags |= FLAG_ANY_FUNCTION;
            _.layouts.clearRetainingCapacity();
            _.classes.clearRetainingCapacity();
            _.builtins.clearRetainingCapacity();
        }
        if ((_.primitives & PRIM_STRING) != 0) {
            _.strings.clearRetainingCapacity();
        }
        if ((_.flags & FLAG_HAS_INTEGERS) == 0) {
            _.minimum = 0;
            _.maximum = 0;
        } else if (_.minimum > _.maximum) {
            _.flags &= ~FLAG_HAS_INTEGERS;
            _.minimum = 0;
            _.maximum = 0;
        } else if (_.minimum < -MAX_TRACKED_INTEGER || _.maximum > MAX_TRACKED_INTEGER) {
            _.flags &= ~FLAG_HAS_INTEGERS;
            _.minimum = 0;
            _.maximum = 0;
            _.primitives |= PRIM_NUMBER;
        }
        if ((_.primitives & PRIM_NUMBER) != 0) {
            _.flags &= ~FLAG_HAS_INTEGERS;
            _.minimum = 0;
            _.maximum = 0;
        }
        sortAndDedupU32(&_.strings);
        sortAndDedupU32(&_.layouts);
        sortAndDedupU32(&_.builtins);
        sortAndDedupClasses(&_.classes);
    }

    fn eql(other: IrType): bool {
        if (_.primitives != other.primitives ||
            _.flags != other.flags ||
            _.minimum != other.minimum ||
            _.maximum != other.maximum ||
            _.environment != other.environment ||
            _.opaque != other.opaque)
        {
            return false;
        }
        if (!std.mem.eql(u32, _.strings.items, other.strings.items)) return false;
        if (!std.mem.eql(u32, _.layouts.items, other.layouts.items)) return false;
        if (!std.mem.eql(u32, _.builtins.items, other.builtins.items)) return false;
        if (_.classes.items.len != other.classes.items.len) return false;
        for (i of 0.._.classes.items.len) {
            if (!_.classes.items[i].eql(other.classes.items[i])) return false;
        }
        return true;
    }
}

fn sortAndDedupU32(list: *std.array_list.Managed(u32)) {
    let items = list.items;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        let j: usize = i + 1;
        while (j < items.len) : (j += 1) {
            if (items[j] < items[i]) {
                const tmp = items[i];
                items[i] = items[j];
                items[j] = tmp;
            }
        }
    }
    if (items.len <= 1) return;
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < items.len) : (read_idx += 1) {
        if (items[read_idx] != items[write_idx - 1]) {
            items[write_idx] = items[read_idx];
            write_idx += 1;
        }
    }
    list.shrinkRetainingCapacity(write_idx);
}

fn sortAndDedupClasses(list: *std.array_list.Managed(ClassPart)) {
    let items = list.items;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        let j: usize = i + 1;
        while (j < items.len) : (j += 1) {
            if (@intFromEnum(items[j].builtin_class) < @intFromEnum(items[i].builtin_class)) {
                const tmp = items[i];
                items[i] = items[j];
                items[j] = tmp;
            }
        }
    }
    if (items.len <= 1) return;
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < items.len) : (read_idx += 1) {
        if (!items[read_idx].eql(items[write_idx - 1])) {
            items[write_idx] = items[read_idx];
            write_idx += 1;
        }
    }
    list.shrinkRetainingCapacity(write_idx);
}

pub struct TypeTable {
    allocator: std.mem.Allocator,
    entries: std.array_list.Managed(IrType),

    static fn init(allocator: std.mem.Allocator): TypeTable! {
        let t = TypeTable{
            allocator: allocator,
            entries: std.array_list.Managed(IrType).init(allocator),
        };
        errdefer t.~init();
        * = t.intern(IrType.initEmpty(allocator))?;
        * = t.intern(IrType.primitivesOf(allocator, PRIM_UNDEFINED))?;
        * = t.intern(IrType.primitivesOf(allocator, PRIM_NULL))?;
        * = t.intern(IrType.primitivesOf(allocator, PRIM_NULLISH))?;
        * = t.intern(IrType.primitivesOf(allocator, PRIM_BOOLEAN))?;
        * = t.intern(IrType.primitivesOf(allocator, PRIM_NUMBER))?;
        * = t.intern(IrType.integers(allocator, -2_147_483_648, 2_147_483_647))?;
        * = t.intern(IrType.integers(allocator, 0, 4_294_967_295))?;
        * = t.intern(IrType.primitivesOf(allocator, PRIM_STRING))?;
        * = t.intern(IrType.primitivesOf(allocator, PRIM_SYMBOL))?;
        * = t.intern(IrType.primitivesOf(allocator, PRIM_BIG_INT))?;
        * = t.intern(IrType.anyObject(allocator))?;
        * = t.intern(IrType.anyFunction(allocator))?;
        * = t.intern(IrType.anything(allocator))?;
        * = t.intern(IrType.primitivesOf(allocator, PRIM_ABSENT))?;
        * = t.intern(IrType.arrayOf(allocator, TYPE_ANYTHING)?)?;
        let any_or_abs = IrType.anything(allocator);
        any_or_abs.primitives |= PRIM_ABSENT;
        * = t.intern(move any_or_abs)?;
        return t;
    }

    ~init() {
        for (*e of _.entries.items) {
            e.~init();
        }
        _.entries.deinit();
    }

    fn len(): usize {
        return _.entries.items.len;
    }

    fn intern(*_, move raw: IrType): usize! {
        let ty = move raw;
        ty.normalize();
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].eql(ty)) {
                ty.~init();
                return i;
            }
        }
        const id = _.entries.items.len;
        _.entries.append(move ty)?;
        return id;
    }

    fn unionTwo(*_, left_id: usize, right_id: usize): usize! {
        if (left_id == right_id) return left_id;
        if (left_id == TYPE_NEVER) return right_id;
        if (right_id == TYPE_NEVER) return left_id;
        const left = _.entries.items[left_id];
        const right = _.entries.items[right_id];
        let out = IrType.initEmpty(_.allocator);
        errdefer out.~init();
        out.primitives = left.primitives | right.primitives;
        out.flags = left.flags | right.flags;

        const has_l = (left.flags & FLAG_HAS_INTEGERS) != 0;
        const has_r = (right.flags & FLAG_HAS_INTEGERS) != 0;
        if (has_l && has_r) {
            out.minimum = if (left.minimum < right.minimum) left.minimum else right.minimum;
            out.maximum = if (left.maximum > right.maximum) left.maximum else right.maximum;
        } else if (has_l) {
            out.minimum = left.minimum;
            out.maximum = left.maximum;
        } else if (has_r) {
            out.minimum = right.minimum;
            out.maximum = right.maximum;
        }

        out.strings.appendSlice(left.strings.items)?;
        out.strings.appendSlice(right.strings.items)?;
        out.layouts.appendSlice(left.layouts.items)?;
        out.layouts.appendSlice(right.layouts.items)?;
        out.builtins.appendSlice(left.builtins.items)?;
        out.builtins.appendSlice(right.builtins.items)?;

        for (lc of left.classes.items) {
            out.classes.append(lc)?;
        }
        for (rc of right.classes.items) {
            let merged = false;
            for (*ec of out.classes.items) {
                if (ec.builtin_class == rc.builtin_class && ec.content_len == rc.content_len) {
                    if (ec.content_len >= 1) {
                        ec.c0 = _.unionTwo(ec.c0, rc.c0)?;
                    }
                    if (ec.content_len >= 2) {
                        ec.c1 = _.unionTwo(ec.c1, rc.c1)?;
                    }
                    merged = true;
                    break;
                }
            }
            if (!merged) out.classes.append(rc)?;
        }
        return _.intern(move out);
    }

    fn unionAll(*_, ids: []const usize): usize! {
        let acc: usize = TYPE_NEVER;
        for (id of ids) {
            acc = _.unionTwo(acc, id)?;
        }
        return acc;
    }

    fn withNullish(*_, id: usize): usize! {
        return _.unionTwo(id, TYPE_NULLISH);
    }

    fn withoutPrimitives(*_, id: usize, removed: u16): usize! {
        let copy = _.entries.items[id].clone(_.allocator)?;
        copy.primitives &= ~removed;
        if ((removed & PRIM_NUMBER) != 0) {
            copy.flags &= ~FLAG_HAS_INTEGERS;
            copy.minimum = 0;
            copy.maximum = 0;
        }
        if ((removed & PRIM_STRING) != 0) {
            copy.strings.clearRetainingCapacity();
        }
        return _.intern(move copy);
    }

    fn truncate(*_, new_len: usize) {
        let i = new_len;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].~init();
        }
        _.entries.shrinkRetainingCapacity(new_len);
    }
}

pub fn testWellKnownTypesHaveTheirIds(allocator: std.mem.Allocator)! {
    let table = TypeTable.init(allocator)?;
    std.testing.expectEqual(WELL_KNOWN_COUNT, table.len())?;
    std.testing.expect(table.entries.items[TYPE_NEVER].isNever())?;
    std.testing.expect(table.entries.items[TYPE_ANYTHING].isAnything())?;
    std.testing.expectEqual(WELL_KNOWN_COUNT, table.len())?;
}

pub fn testEqualAndDifferentTypes(allocator: std.mem.Allocator)! {
    let table = TypeTable.init(allocator)?;
    let asc = IrType.initEmpty(allocator);
    const s1: [2]u32 = [1, 2];
    const l1: [2]u32 = [3, 4];
    const b1: [2]u32 = [5, 6];
    asc.strings.appendSlice(s1[0..])?;
    asc.layouts.appendSlice(l1[0..])?;
    asc.classes.append(ClassPart.ofOne(.Array, TYPE_NUMBER))?;
    asc.classes.append(ClassPart.ofTwo(.Map, TYPE_STRING, TYPE_NUMBER))?;
    asc.builtins.appendSlice(b1[0..])?;

    let desc = IrType.initEmpty(allocator);
    const s2: [3]u32 = [2, 1, 2];
    const l2: [3]u32 = [4, 4, 3];
    const b2: [3]u32 = [6, 5, 5];
    desc.strings.appendSlice(s2[0..])?;
    desc.layouts.appendSlice(l2[0..])?;
    desc.classes.append(ClassPart.ofTwo(.Map, TYPE_STRING, TYPE_NUMBER))?;
    desc.classes.append(ClassPart.ofOne(.Array, TYPE_NUMBER))?;
    desc.classes.append(ClassPart.ofOne(.Array, TYPE_NUMBER))?;
    desc.builtins.appendSlice(b2[0..])?;

    const id1 = table.intern(move asc)?;
    const id2 = table.intern(move desc)?;
    std.testing.expectEqual(id1, id2)?;
    std.testing.expectEqual(WELL_KNOWN_COUNT + 1, table.len())?;
}

pub fn testConstructorsAnythingNeverInternalAndRanges(allocator: std.mem.Allocator)! {
    const any_ty = IrType.anything(allocator);
    std.testing.expect((any_ty.primitives & PRIM_ABSENT) == 0)?;
    std.testing.expectEqual(PRIM_ALL, any_ty.primitives | PRIM_ABSENT)?;
    std.testing.expect(any_ty.isAnything())?;
    std.testing.expect(!IrType.anyObject(allocator).isAnything())?;
    std.testing.expect(!IrType.primitivesOf(allocator, PRIM_OBSERVABLE).isAnything())?;

    const r1 = IrType.integers(allocator, -3, 4).integerRange().?;
    std.testing.expect(r1.eql(IntRange{ min: -3, max: 4 }))?;
    const r2 = IrType.integers(allocator, 0, 0).integerRange().?;
    std.testing.expect(r2.eql(IntRange{ min: 0, max: 0 }))?;
    std.testing.expect(IrType.primitivesOf(allocator, PRIM_NUMBER).integerRange() == null)?;
    std.testing.expect(IrType.initEmpty(allocator).integerRange() == null)?;

    std.testing.expect(IrType.environmentOf(allocator, 0).isInternal())?;
    for (k of ALL_OPAQUE_KINDS) {
        std.testing.expect(IrType.opaqueOf(allocator, k).isInternal())?;
    }
    const l0 = IrType.layoutOf(allocator, 0)?;
    std.testing.expect(!l0.isInternal())?;
}

pub fn testUnionCommutativeIdempotentAndHull(allocator: std.mem.Allocator)! {
    let table = TypeTable.init(allocator)?;
    let empty_ids: [0]usize = undefined;
    std.testing.expectEqual(TYPE_NEVER, table.unionAll(empty_ids[0..0])?)?;
    const two_never: [2]usize = [TYPE_NEVER, TYPE_NEVER];
    std.testing.expectEqual(TYPE_NEVER, table.unionAll(two_never[0..])?)?;

    const sample: [8]usize = [
        TYPE_UNDEFINED,
        TYPE_BOOLEAN,
        TYPE_NUMBER,
        TYPE_INT32,
        TYPE_UINT32,
        TYPE_STRING,
        TYPE_OBJECT,
        TYPE_FUNCTION,
    ];
    for (l of sample) {
        for (r of sample) {
            const u = table.unionTwo(l, r)?;
            std.testing.expectEqual(u, table.unionTwo(r, l)?)?;
            std.testing.expectEqual(u, table.unionTwo(l, u)?)?;
            std.testing.expectEqual(u, table.unionTwo(u, r)?)?;
        }
    }

    const low = table.intern(IrType.integers(allocator, 0, 1))?;
    const high = table.intern(IrType.integers(allocator, 5, 6))?;
    const hull = table.unionTwo(low, high)?;
    std.testing.expect(table.entries.items[hull].integerRange().?.eql(IntRange{ min: 0, max: 6 }))?;

    const empty_range = IrType.integers(allocator, 1, 0);
    std.testing.expectEqual(TYPE_NEVER, table.intern(move empty_range)?)?;

    const overflow = IrType.integers(allocator, 0, MAX_TRACKED_INTEGER + 1);
    std.testing.expectEqual(TYPE_NUMBER, table.intern(move overflow)?)?;
}

pub fn testOneClassMergesContentsAndWithNullishAndWithoutPrimitives(allocator: std.mem.Allocator)! {
    let table = TypeTable.init(allocator)?;
    const nums = table.intern(IrType.arrayOf(allocator, TYPE_NUMBER)?)?;
    const strs = table.intern(IrType.arrayOf(allocator, TYPE_STRING)?)?;
    const arrs = table.unionTwo(nums, strs)?;
    const num_or_str = table.unionTwo(TYPE_NUMBER, TYPE_STRING)?;
    std.testing.expectEqual(@as(usize, 1), table.entries.items[arrs].classes.items.len)?;
    std.testing.expectEqual(num_or_str, table.entries.items[arrs].classes.items[0].c0)?;

    const nullable = table.withNullish(TYPE_NUMBER)?;
    std.testing.expectEqual(nullable, table.withNullish(nullable)?)?;
    std.testing.expectEqual(TYPE_NULLISH, table.withNullish(TYPE_NEVER)?)?;
    std.testing.expectEqual(TYPE_ANYTHING, table.withNullish(TYPE_ANYTHING)?)?;

    const range_or_str = table.unionTwo(TYPE_INT32, TYPE_STRING)?;
    std.testing.expectEqual(TYPE_STRING, table.withoutPrimitives(range_or_str, PRIM_NUMBER)?)?;
    std.testing.expectEqual(TYPE_UNDEFINED, table.withoutPrimitives(TYPE_NULLISH, PRIM_NULL)?)?;
    std.testing.expectEqual(TYPE_NEVER, table.withoutPrimitives(TYPE_BOOLEAN, PRIM_BOOLEAN)?)?;
    std.testing.expectEqual(TYPE_OBJECT, table.withoutPrimitives(TYPE_ANYTHING, PRIM_ALL)?)?;
}

pub fn testTruncatingKeepsEarlierIdsAndFreesLaterOnes(allocator: std.mem.Allocator)! {
    let table = TypeTable.init(allocator)?;
    const kept = table.intern(IrType.layoutOf(allocator, 1)?)?;
    const saved_len = table.len();
    const cut = table.intern(IrType.layoutOf(allocator, 2)?)?;
    const cut_union = table.unionTwo(kept, cut)?;
    std.testing.expectEqual(saved_len, cut)?;
    std.testing.expectEqual(saved_len + 1, cut_union)?;

    table.truncate(saved_len);
    std.testing.expectEqual(saved_len, table.len())?;
    std.testing.expectEqual(kept, table.intern(IrType.layoutOf(allocator, 1)?)?)?;
    std.testing.expectEqual(TYPE_ANYTHING, table.intern(IrType.anything(allocator))?)?;
    std.testing.expectEqual(saved_len, table.len())?;
}
