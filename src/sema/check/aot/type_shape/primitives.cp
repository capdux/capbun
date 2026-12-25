// Source: bun-v1.5.0 src/sema/check/aot/type_shape/primitives.rs | Eco: standalone

pub type Atom = u32;
pub type TypeId = u32;
pub type PropFlags = u32;

pub const PROP_FLAG_OPTIONAL: PropFlags = 1 << 0;
pub const TYPE_STRING: TypeId = 1;
pub const TYPE_NUMBER: TypeId = 2;
pub const TYPE_BOOLEAN: TypeId = 3;
pub const TYPE_BIGINT: TypeId = 4;
pub const TYPE_SYMBOL: TypeId = 5;

pub err GaveUp { Unresolved }
pub enum Relation: u8 { Comparable, Assignable }

pub struct PrimitiveKinds {
    bits: u8 = 0,
    static fn empty(): PrimitiveKinds { return PrimitiveKinds{ bits: 0 }; }
    static fn all(): PrimitiveKinds { return PrimitiveKinds{ bits: 0x1F }; }
    fn is_empty(): bool { return _.bits == 0; }
    fn contains(other: PrimitiveKinds): bool { return (_.bits & other.bits) == other.bits; }
    fn add(*_, other: PrimitiveKinds) { _.bits |= other.bits; }
    fn intersect(*_, other: PrimitiveKinds) { _.bits &= other.bits; }
}

pub struct PrimitiveSource { kind: PrimitiveKinds, source: TypeId }

const PRIMITIVE_SOURCES: [5]PrimitiveSource = [
    PrimitiveSource{ kind: PrimitiveKinds{ bits: 1 << 0 }, source: TYPE_STRING },
    PrimitiveSource{ kind: PrimitiveKinds{ bits: 1 << 1 }, source: TYPE_NUMBER },
    PrimitiveSource{ kind: PrimitiveKinds{ bits: 1 << 2 }, source: TYPE_BOOLEAN },
    PrimitiveSource{ kind: PrimitiveKinds{ bits: 1 << 3 }, source: TYPE_BIGINT },
    PrimitiveSource{ kind: PrimitiveKinds{ bits: 1 << 4 }, source: TYPE_SYMBOL },
];

pub struct PropInfo { name: Atom = 0, flags: PropFlags = 0 }
pub struct PropCacheEntry { name: Atom, kinds: PrimitiveKinds }

pub type BoolOpt = bool?;
pub type PropSliceOpt = ([]const PropInfo)?;
pub type BoolRes = bool!GaveUp;
pub type TypeIdRes = TypeId!GaveUp;

pub struct PropCache {
    ptr: ([*]PropCacheEntry!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn get(name: Atom): PrimitiveKinds? {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const entry = unsafe { p[i] };
                if (entry.name == name) return entry.kinds;
            }
        }
        return null;
    }

    fn insert(*_, name: Atom, kinds: PrimitiveKinds) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            unsafe {
                if (p := _.ptr) {
                    const mem = std.heap.c_allocator.realloc(p[0.._.cap], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap = mem.len;
                } else {
                    const mem = std.heap.c_allocator.alloc(PropCacheEntry, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap = mem.len;
                }
            }
        }
        unsafe {
            if (_.ptr != null) {
                let p = _.ptr.?;
                p[_.len] = PropCacheEntry{ name: name, kinds: kinds };
            }
        }
        _.len += 1;
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

pub struct PrimitiveQueries {
    ctx: *!? = null,
    cache: PropCache = PropCache{},
    resolve_object_type: *const fn (*!?, TypeId) TypeId,
    can_accept_primitives: *const fn (*!?, TypeId) BoolRes,
    has_required_unlisted_class: *const fn (*!?, TypeId, TypeId) BoolOpt,
    members_props: *const fn (*!?, TypeId) PropSliceOpt,
    permissive_instantiation: *const fn (*!?, TypeId) TypeId,
    is_weak_type: *const fn (*!?, TypeId) bool,
    has_property_of_type: *const fn (*!?, TypeId, Atom) bool,
    is_own_atom: *const fn (*!?, Atom) bool,
    resolve_type: *const fn (*!?, TypeId) TypeIdRes,
    try_is_related: *const fn (*!?, TypeId, TypeId, Relation, bool) BoolRes,

    fn compute_accepted_primitives(*_, ty: TypeId): PrimitiveKinds!GaveUp {
        let accepted = PrimitiveKinds.empty();
        const obj_ty = _.resolve_object_type(_.ctx, ty);
        if (!(_.can_accept_primitives(_.ctx, obj_ty)?)) return accepted;

        let none_has_required = true;
        for (ps of PRIMITIVE_SOURCES) {
            if (_.has_required_unlisted_class(_.ctx, ps.source, obj_ty) != false) {
                none_has_required = false;
                break;
            }
        }
        if (none_has_required) return accepted;

        let possible = PrimitiveKinds.all();
        if (props := _.members_props(_.ctx, obj_ty)) {
            for (prop of props) {
                if ((prop.flags & PROP_FLAG_OPTIONAL) != 0) continue;
                possible.intersect(_.primitives_with_property(prop.name));
                if (possible.is_empty()) return accepted;
            }
        }
        const for_some = _.permissive_instantiation(_.ctx, obj_ty);
        const rel: Relation = if (_.is_weak_type(_.ctx, for_some)) .Comparable else .Assignable;
        for (ps of PRIMITIVE_SOURCES) {
            if (possible.contains(ps.kind) && _.is_related(ps.source, for_some, rel)?) {
                accepted.add(ps.kind);
            }
        }
        return accepted;
    }

    fn primitives_with_property(*_, name: Atom): PrimitiveKinds {
        if (known := _.cache.get(name)) return known;
        let found = PrimitiveKinds.empty();
        for (ps of PRIMITIVE_SOURCES) {
            if (_.has_property_of_type(_.ctx, ps.source, name)) {
                found.add(ps.kind);
            }
        }
        if (!_.is_own_atom(_.ctx, name)) {
            _.cache.insert(name, found);
        }
        return found;
    }

    fn is_related(*_, source: TypeId, target: TypeId, relation: Relation): bool!GaveUp {
        const src = _.resolve_type(_.ctx, source)?;
        const dst = _.resolve_type(_.ctx, target)?;
        return _.try_is_related(_.ctx, src, dst, relation, false);
    }

    fn has_required_properties(source: TypeId, props: []const PropInfo): bool {
        for (prop of props) {
            if ((prop.flags & PROP_FLAG_OPTIONAL) != 0) continue;
            if (!_.has_property_of_type(_.ctx, source, prop.name)) return false;
        }
        return true;
    }
}
