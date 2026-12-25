// Source: bun-v1.5.0 src/sema/check/aot/type_shape/unions.rs | Eco: standalone

pub type TypeId = u32;
pub const TYPE_BOOLEAN: TypeId = 3;
pub err GaveUp { Unresolved }

pub union(enum) ShapeKind { Never, Boolean, BooleanLiteral: bool, Union: []const TypeId, Other }
pub struct TypeShape {
    kind: ShapeKind,
    declared: bool = false,
    static fn undeclared(kind: ShapeKind): TypeShape { return TypeShape{ kind: kind, declared: false }; }
}
pub struct BoolLitSlot { value: bool, index: usize }
pub union(enum) BooleanMembers { Absent, Literal: BoolLitSlot, Both }

struct TypeIdBuf {
    ptr: ([*]TypeId!)? = null,
    len: usize = 0,
    cap: usize = 0,
    fn slice(): []const TypeId {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]TypeId = undefined;
        return empty[0..0];
    }
    fn contains(id: TypeId): bool {
        for (v of _.slice()) { if (v == id) return true; }
        return false;
    }
    fn push(*_, id: TypeId) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap], new_cap) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(TypeId, new_cap) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = id; }
        _.len += 1;
    }
    fn set(*_, index: usize, id: TypeId) { unsafe { _.ptr.?[index] = id; } }
    ~init() {
        if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }
}

struct FlattenedUnion {
    members: TypeIdBuf = TypeIdBuf{},
    seen: TypeIdBuf = TypeIdBuf{},
    booleans: BooleanMembers = .Absent,
    fn add_boolean_literal(*_, member: TypeId, value: bool) {
        switch (_.booleans) {
            .Absent => {
                _.booleans = BooleanMembers{ Literal: BoolLitSlot{ value: value, index: _.members.len } };
                _.members.push(member);
            }
            .Literal slot => {
                if (slot.value != value) { _.members.set(slot.index, TYPE_BOOLEAN); _.booleans = .Both; }
            }
            .Both => {}
        }
    }
    fn add_boolean(*_) {
        switch (_.booleans) {
            .Absent => _.members.push(TYPE_BOOLEAN),
            .Literal slot => _.members.set(slot.index, TYPE_BOOLEAN),
            .Both => {}
        }
        _.booleans = .Both;
    }
}

pub type TypeShapeRes = TypeShape!GaveUp;

pub struct UnionQueries {
    ctx: *!? = null,
    plain_type: *const fn (TypeId) TypeId,
    type_shape: *const fn (*!?, TypeId) TypeShapeRes,
    intern_list: *const fn (*!?, []const TypeId) []const TypeId,
    fn shape_of_union(*_, members: []const TypeId): TypeShape!GaveUp {
        let flattened = FlattenedUnion{};
        for (member of members) _.add_union_member(*flattened, member)?;
        const flat = flattened.members.slice();
        if (flat.len == 0) return TypeShape.undeclared(.Never);
        if (flat.len == 1) {
            if (flat[0] == TYPE_BOOLEAN) return TypeShape.undeclared(.Boolean);
            return _.type_shape(_.ctx, flat[0]);
        }
        return TypeShape.undeclared(ShapeKind{ Union: _.intern_list(_.ctx, flat) });
    }
    fn add_union_member(*_, flattened: *FlattenedUnion, raw_member: TypeId)!GaveUp {
        const member = _.plain_type(raw_member);
        if (flattened.seen.contains(member)) return;
        flattened.seen.push(member);
        const shape = _.type_shape(_.ctx, member)?;
        switch (shape.kind) {
            .Never => {}
            .Union nested => { for (inner of nested) _.add_union_member(flattened, inner)?; }
            .BooleanLiteral value => flattened.add_boolean_literal(member, value),
            .Boolean => flattened.add_boolean(),
            .Other => flattened.members.push(member),
        }
    }
}
