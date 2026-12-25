// Source: bun-v1.5.0 src/aot/ir/type_union/tests.rs | Eco: decouple

pub const MAX_TRACKED_INTEGER: i64 = 2_147_483_647;

pub enum BuiltinClass: u8 { Array = 0, Map = 1, Set = 2 }
pub enum BuiltinId: u8 { ArrayPrototype = 0, GlobalThis = 1 }

pub struct TypeId {
    raw: u32,
    fn eql(other: TypeId): bool { return _.raw == other.raw; }
}

pub struct Primitives {
    bits: u16,
    static fn empty(): Primitives { return Primitives{ bits: 0 }; }
    static fn absent(): Primitives { return Primitives{ bits: 1 }; }
    static fn falseBit(): Primitives { return Primitives{ bits: 2 }; }
    static fn trueBit(): Primitives { return Primitives{ bits: 4 }; }
    static fn booleanBits(): Primitives { return Primitives{ bits: 6 }; }
    static fn numberBit(): Primitives { return Primitives{ bits: 8 }; }
    static fn stringBit(): Primitives { return Primitives{ bits: 16 }; }
    static fn allBits(): Primitives { return Primitives{ bits: 31 }; }
    fn bitor(other: Primitives): Primitives { return Primitives{ bits: _.bits | other.bits }; }
    fn without(removed: Primitives): Primitives { return Primitives{ bits: _.bits & ~removed.bits }; }
    fn eql(other: Primitives): bool { return _.bits == other.bits; }
}

pub struct TypeFlags {
    bits: u8,
    static fn empty(): TypeFlags { return TypeFlags{ bits: 0 }; }
    static fn hasIntegers(): TypeFlags { return TypeFlags{ bits: 1 }; }
    static fn anyObject(): TypeFlags { return TypeFlags{ bits: 2 }; }
    static fn anyFunction(): TypeFlags { return TypeFlags{ bits: 4 }; }
    static fn anyArray(): TypeFlags { return TypeFlags{ bits: 8 }; }
    static fn isEnv(): TypeFlags { return TypeFlags{ bits: 16 }; }
    fn has(flag: TypeFlags): bool { return (_.bits & flag.bits) != 0; }
    fn bitor(other: TypeFlags): TypeFlags { return TypeFlags{ bits: _.bits | other.bits }; }
    fn eql(other: TypeFlags): bool { return _.bits == other.bits; }
}

pub struct ClassPart {
    builtin_class: BuiltinClass,
    contents: [2]TypeId,
    content_len: usize,

    static fn arrayPart(item: TypeId): ClassPart {
        return ClassPart{ builtin_class: .Array, contents: [ item, TypeId{ raw: 0 } ], content_len: 1 };
    }
    static fn mapPart(key: TypeId, val: TypeId): ClassPart {
        return ClassPart{ builtin_class: .Map, contents: [ key, val ], content_len: 2 };
    }
    static fn setPart(item: TypeId): ClassPart {
        return ClassPart{ builtin_class: .Set, contents: [ item, TypeId{ raw: 0 } ], content_len: 1 };
    }
    fn eql(other: ClassPart): bool {
        if (_.builtin_class != other.builtin_class || _.content_len != other.content_len) return false;
        let i: usize = 0;
        while (i < _.content_len) : (i += 1) {
            if (!_.contents[i].eql(other.contents[i])) return false;
        }
        return true;
    }
}

pub struct UnionType {
    primitives: Primitives,
    flags: TypeFlags,
    minimum: i64,
    maximum: i64,
    strings: [4]u32,
    string_len: usize,
    layouts: [4]u32,
    layout_len: usize,
    builtins: [4]BuiltinId,
    builtin_len: usize,
    classes: [6]ClassPart,
    class_len: usize,

    static fn empty(): UnionType {
        return UnionType{
            primitives: Primitives.empty(),
            flags: TypeFlags.empty(),
            minimum: 0,
            maximum: 0,
            strings: [ 0, 0, 0, 0 ],
            string_len: 0,
            layouts: [ 0, 0, 0, 0 ],
            layout_len: 0,
            builtins: [ .ArrayPrototype, .ArrayPrototype, .ArrayPrototype, .ArrayPrototype ],
            builtin_len: 0,
            classes: undefined,
            class_len: 0,
        };
    }

    static fn primitivesOnly(p: Primitives): UnionType {
        let t = UnionType.empty();
        t.primitives = p;
        return t;
    }

    static fn integers(min_val: i64, max_val: i64): UnionType {
        let t = UnionType.empty();
        t.flags = TypeFlags.hasIntegers();
        t.minimum = min_val;
        t.maximum = max_val;
        return t;
    }

    static fn layoutType(lid: u32): UnionType {
        let t = UnionType.empty();
        t.layouts[0] = lid;
        t.layout_len = 1;
        return t;
    }

    static fn arrayOf(item: TypeId): UnionType {
        let t = UnionType.empty();
        t.classes[0] = ClassPart.arrayPart(item);
        t.class_len = 1;
        return t;
    }

    static fn mapOf(key: TypeId, val: TypeId): UnionType {
        let t = UnionType.empty();
        t.classes[0] = ClassPart.mapPart(key, val);
        t.class_len = 1;
        return t;
    }

    static fn envType(lid: u32): UnionType {
        let t = UnionType.empty();
        t.flags = TypeFlags.isEnv();
        t.layouts[0] = lid;
        t.layout_len = 1;
        return t;
    }

    fn eql(other: UnionType): bool {
        if (!_.primitives.eql(other.primitives) || !_.flags.eql(other.flags)) return false;
        if (_.minimum != other.minimum || _.maximum != other.maximum) return false;
        if (_.string_len != other.string_len || _.layout_len != other.layout_len) return false;
        if (_.builtin_len != other.builtin_len || _.class_len != other.class_len) return false;
        let i: usize = 0;
        while (i < _.string_len) : (i += 1) { if (_.strings[i] != other.strings[i]) return false; }
        i = 0;
        while (i < _.layout_len) : (i += 1) { if (_.layouts[i] != other.layouts[i]) return false; }
        i = 0;
        while (i < _.builtin_len) : (i += 1) { if (_.builtins[i] != other.builtins[i]) return false; }
        i = 0;
        while (i < _.class_len) : (i += 1) { if (!_.classes[i].eql(other.classes[i])) return false; }
        return true;
    }
}

pub const WELL_KNOWN_COUNT: usize = 11;
pub const TY_NEVER: TypeId = TypeId{ raw: 0 };
pub const TY_ANYTHING: TypeId = TypeId{ raw: 1 };
pub const TY_UNDEFINED: TypeId = TypeId{ raw: 2 };
pub const TY_NULL: TypeId = TypeId{ raw: 3 };
pub const TY_BOOLEAN: TypeId = TypeId{ raw: 4 };
pub const TY_NUMBER: TypeId = TypeId{ raw: 5 };
pub const TY_INT32: TypeId = TypeId{ raw: 6 };
pub const TY_STRING: TypeId = TypeId{ raw: 7 };
pub const TY_OBJECT: TypeId = TypeId{ raw: 8 };
pub const TY_FUNCTION: TypeId = TypeId{ raw: 9 };
pub const TY_ARRAY: TypeId = TypeId{ raw: 10 };

pub struct TypeTable {
    entries: [128]UnionType,
    count: usize,

    static fn init(): TypeTable {
        let tbl = TypeTable{ entries: undefined, count: 11 };
        tbl.entries[0] = UnionType.empty();
        let any_ty = UnionType.primitivesOnly(Primitives.allBits());
        any_ty.flags = TypeFlags.anyObject();
        tbl.entries[1] = any_ty;
        tbl.entries[2] = UnionType.primitivesOnly(Primitives.absent());
        tbl.entries[3] = UnionType.primitivesOnly(Primitives.absent());
        tbl.entries[4] = UnionType.primitivesOnly(Primitives.booleanBits());
        tbl.entries[5] = UnionType.primitivesOnly(Primitives.numberBit());
        tbl.entries[6] = UnionType.integers(-2_147_483_648, MAX_TRACKED_INTEGER);
        tbl.entries[7] = UnionType.primitivesOnly(Primitives.stringBit());
        let obj = UnionType.empty();
        obj.flags = TypeFlags.anyObject();
        tbl.entries[8] = obj;
        let fun = UnionType.empty();
        fun.flags = TypeFlags.anyFunction();
        tbl.entries[9] = fun;
        let arr = UnionType.empty();
        arr.flags = TypeFlags.anyArray();
        tbl.entries[10] = arr;
        return tbl;
    }

    fn get(id: TypeId): UnionType { return _.entries[@as(usize, id.raw)]; }

    fn findExisting(ty: UnionType): TypeId? {
        let i: usize = 0;
        while (i < _.count) : (i += 1) { if (_.entries[i].eql(ty)) return TypeId{ raw: @as(u32, @intCast(i)) }; }
        return null;
    }

    fn intern(*_, ty: UnionType): TypeId {
        if (found := _.findExisting(ty)) return found;
        const id = TypeId{ raw: @as(u32, @intCast(_.count)) };
        _.entries[_.count] = ty;
        _.count += 1;
        return id;
    }

    fn normalizeType(*_, raw_ty: UnionType): UnionType {
        let ty = raw_ty;
        if (ty.flags.has(TypeFlags.hasIntegers())) {
            const has_num = (ty.primitives.bits & Primitives.numberBit().bits) != 0;
            if (ty.minimum > ty.maximum) {
                ty.flags.bits = ty.flags.bits & ~TypeFlags.hasIntegers().bits;
                ty.minimum = 0; ty.maximum = 0;
            } else if (ty.maximum > MAX_TRACKED_INTEGER || has_num) {
                ty.flags.bits = ty.flags.bits & ~TypeFlags.hasIntegers().bits;
                ty.minimum = 0; ty.maximum = 0;
                ty.primitives = ty.primitives.bitor(Primitives.numberBit());
            }
        }
        if ((ty.primitives.bits & Primitives.stringBit().bits) != 0) ty.string_len = 0;
        if (ty.flags.has(TypeFlags.anyObject())) {
            ty.layout_len = 0; ty.builtin_len = 0; ty.class_len = 0;
            ty.flags.bits = ty.flags.bits & ~(TypeFlags.anyFunction().bits | TypeFlags.anyArray().bits);
        }
        if (ty.flags.has(TypeFlags.anyArray())) {
            let kept: usize = 0;
            let ci: usize = 0;
            while (ci < ty.class_len) : (ci += 1) {
                if (ty.classes[ci].builtin_class != .Array) { ty.classes[kept] = ty.classes[ci]; kept += 1; }
            }
            ty.class_len = kept;
        }
        sortAndDedupU32(ty.strings[0..ty.string_len], *ty.string_len);
        sortAndDedupU32(ty.layouts[0..ty.layout_len], *ty.layout_len);
        if (ty.class_len > 1) {
            let out: [6]ClassPart = undefined;
            let out_len: usize = 0;
            const order: [3]BuiltinClass = [ .Array, .Map, .Set ];
            for (kind of order) {
                let merged_opt: ClassPart? = null;
                let ci: usize = 0;
                while (ci < ty.class_len) : (ci += 1) {
                    if (ty.classes[ci].builtin_class == kind) {
                        if (prev := merged_opt) {
                            let next_part = prev;
                            let s: usize = 0;
                            while (s < prev.content_len) : (s += 1) {
                                next_part.contents[s] = _.unionTwo(prev.contents[s], ty.classes[ci].contents[s]);
                            }
                            merged_opt = next_part;
                        } else { merged_opt = ty.classes[ci]; }
                    }
                }
                if (part := merged_opt) { out[out_len] = part; out_len += 1; }
            }
            ty.classes = out; ty.class_len = out_len;
        }
        return ty;
    }

    fn unionTwo(*_, left: TypeId, right: TypeId): TypeId {
        if (left.eql(right)) return left;
        if (left.eql(TY_NEVER)) return right;
        if (right.eql(TY_NEVER)) return left;
        const a = _.get(left);
        const b = _.get(right);
        if (a.flags.has(TypeFlags.isEnv()) || b.flags.has(TypeFlags.isEnv())) return TY_ANYTHING;
        let merged = a;
        merged.primitives = a.primitives.bitor(b.primitives);
        const a_int = a.flags.has(TypeFlags.hasIntegers());
        const b_int = b.flags.has(TypeFlags.hasIntegers());
        merged.flags = a.flags.bitor(b.flags);
        if (a_int && b_int) {
            merged.minimum = if (a.minimum < b.minimum) a.minimum else b.minimum;
            merged.maximum = if (a.maximum > b.maximum) a.maximum else b.maximum;
        } else if (b_int) {
            merged.minimum = b.minimum;
            merged.maximum = b.maximum;
        }
        let i: usize = 0;
        while (i < b.string_len && merged.string_len < 4) : (i += 1) { merged.strings[merged.string_len] = b.strings[i]; merged.string_len += 1; }
        i = 0;
        while (i < b.layout_len && merged.layout_len < 4) : (i += 1) { merged.layouts[merged.layout_len] = b.layouts[i]; merged.layout_len += 1; }
        i = 0;
        while (i < b.class_len && merged.class_len < 6) : (i += 1) { merged.classes[merged.class_len] = b.classes[i]; merged.class_len += 1; }
        return _.intern(_.normalizeType(merged));
    }

    fn unionAll(*_, members: []const TypeId): TypeId {
        let acc = TY_NEVER;
        for (m of members) { acc = _.unionTwo(acc, m); }
        return acc;
    }

    fn withoutPrimitives(*_, id: TypeId, removed: Primitives): TypeId {
        let ty = _.get(id);
        ty.primitives = ty.primitives.without(removed);
        if ((removed.bits & Primitives.stringBit().bits) != 0) ty.string_len = 0;
        if ((removed.bits & Primitives.numberBit().bits) != 0) {
            ty.flags.bits = ty.flags.bits & ~TypeFlags.hasIntegers().bits;
            ty.minimum = 0;
            ty.maximum = 0;
        }
        return _.intern(ty);
    }
}

fn sortAndDedupU32(buf: []u32, len_out: *usize) {
    if (len_out.* <= 1) return;
    let i: usize = 0;
    while (i < len_out.*) : (i += 1) {
        let j: usize = i + 1;
        while (j < len_out.*) : (j += 1) {
            if (buf[j] < buf[i]) { const tmp = buf[i]; buf[i] = buf[j]; buf[j] = tmp; }
        }
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < len_out.*) : (read += 1) {
        if (buf[read] != buf[write - 1]) { buf[write] = buf[read]; write += 1; }
    }
    len_out.* = write;
}

pub fn testNormalizingTwiceAndRepeatedClasses()! {
    let tbl = TypeTable.init();
    let t1 = UnionType.empty();
    t1.strings = [ 2, 1, 2, 0 ];
    t1.string_len = 3;
    t1.layouts = [ 3, 0, 3, 0 ];
    t1.layout_len = 3;
    const once = tbl.normalizeType(t1);
    std.testing.expect(!once.eql(t1))?;
    std.testing.expect(tbl.normalizeType(once).eql(once))?;

    let distinct = UnionType.empty();
    distinct.classes[0] = ClassPart.mapPart(TY_STRING, TY_NUMBER);
    distinct.classes[1] = ClassPart.arrayPart(TY_NUMBER);
    distinct.class_len = 2;
    * = tbl.normalizeType(distinct);
    std.testing.expectEqual(WELL_KNOWN_COUNT, tbl.count)?;

    let repeated = UnionType.empty();
    repeated.classes[0] = ClassPart.arrayPart(TY_NUMBER);
    repeated.classes[1] = ClassPart.arrayPart(TY_STRING);
    repeated.class_len = 2;
    const merged = tbl.normalizeType(repeated);
    std.testing.expectEqual(WELL_KNOWN_COUNT + 1, tbl.count)?;
    std.testing.expectEqual(@as(usize, 1), merged.class_len)?;
    const num_or_str = UnionType.primitivesOnly(Primitives.numberBit().bitor(Primitives.stringBit()));
    std.testing.expect(tbl.get(merged.classes[0].contents[0]).eql(num_or_str))?;
}

pub fn testClassMergingNestedAndRanges()! {
    let tbl = TypeTable.init();
    const first = tbl.intern(UnionType.mapOf(TY_STRING, TY_NUMBER));
    const second = tbl.intern(UnionType.mapOf(TY_BOOLEAN, TY_NULL));
    const merged = tbl.unionTwo(first, second);
    const key = tbl.unionTwo(TY_STRING, TY_BOOLEAN);
    const val = tbl.unionTwo(TY_NUMBER, TY_NULL);
    std.testing.expect(!key.eql(val))?;
    std.testing.expect(tbl.get(merged).eql(UnionType.mapOf(key, val)))?;

    const numbers = tbl.intern(UnionType.arrayOf(TY_NUMBER));
    const strings = tbl.intern(UnionType.arrayOf(TY_STRING));
    const num_lists = tbl.intern(UnionType.arrayOf(numbers));
    const str_lists = tbl.intern(UnionType.arrayOf(strings));
    const inner = tbl.unionTwo(numbers, strings);
    std.testing.expect(tbl.get(tbl.unionTwo(num_lists, str_lists)).eql(UnionType.arrayOf(inner)))?;
    std.testing.expect(tbl.unionTwo(numbers, TY_ARRAY).eql(TY_ARRAY))?;

    const low = tbl.intern(UnionType.integers(5, 6));
    const high = tbl.intern(UnionType.integers(8, 9));
    std.testing.expect(tbl.get(tbl.unionTwo(low, high)).eql(UnionType.integers(5, 9)))?;
    std.testing.expect(tbl.unionTwo(TY_INT32, low).eql(TY_INT32))?;

    let empty_rng = UnionType.integers(1, 0);
    empty_rng.layouts[0] = 1; empty_rng.layout_len = 1;
    std.testing.expect(tbl.normalizeType(empty_rng).eql(UnionType.layoutType(1)))?;
}

pub fn testAbsorptionWithoutPrimitivesAndInternalEnv()! {
    let tbl = TypeTable.init();
    const obj: TypeId = tbl.intern(UnionType.layoutType(1));
    const members: [4]TypeId = [ TY_FUNCTION, obj, TY_ARRAY, TY_OBJECT ];
    std.testing.expect(tbl.unionAll(members[0..]).eql(TY_OBJECT))?;

    const count_before = tbl.count;
    const one_distinct: [4]TypeId = [ TY_NEVER, obj, obj, TY_NEVER ];
    std.testing.expect(tbl.unionAll(one_distinct[0..]).eql(obj))?;
    std.testing.expectEqual(count_before, tbl.count)?;

    let ty_val = UnionType.integers(0, 5);
    ty_val.primitives = Primitives.booleanBits().bitor(Primitives.absent());
    ty_val.strings[0] = 1; ty_val.string_len = 1;
    ty_val.layouts[0] = 1; ty_val.layout_len = 1;
    const id = tbl.intern(ty_val);
    const stripped = tbl.withoutPrimitives(id, Primitives.allBits());
    std.testing.expect(tbl.get(stripped).eql(UnionType.layoutType(1)))?;

    const env = tbl.intern(UnionType.envType(0));
    std.testing.expect(tbl.unionTwo(env, TY_NUMBER).eql(TY_ANYTHING))?;
    std.testing.expect(tbl.unionTwo(TY_NUMBER, env).eql(TY_ANYTHING))?;
}
