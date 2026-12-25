// Source: bun-v1.5.0 src/sema/check/aot/type_shape/intersections.rs | Eco: standalone
//! Intersection type shape classification and Int32 brand detection for AOT type shapes.

pub type TypeId = u32;
pub type FileId = u32;
pub type NodeId = u32;
pub type Atom = u32;
pub type Sym = u64;
pub type FunctionRef = u64;
pub type ClassRef = u64;

pub err GaveUp { Unresolved, ErrorType }
pub enum AnythingReason: u8 { Any, Void, Unknown, EmptyObjectType }
pub enum Denotation: u8 { Exact, Subtype }

pub union(enum) ShapeKind {
    Anything: AnythingReason,
    Undefined,
    Null,
    Never,
    BooleanLiteral: bool,
    NumberLiteral: f64,
    NumericEnumMember: f64,
    BigIntLiteral: u64,
    StringLiteral: Atom,
    TemplateLiteral: u64,
    TypeVariable: TypeId?,
    Union: u64,
    Int32: TypeId,
    Array: u64,
    Tuple: u64,
    Builtin: Denotation,
    AnyObject,
    Function: FunctionRef,
    ClassConstructor: ClassRef,
    Class: ClassRef,
    ConstructorFunctionInstance: FunctionRef,
    Object,
    WidePrimitive,
}

pub struct TypeShape {
    kind: ShapeKind,
    declared: bool = false,

    static fn undeclared(kind: ShapeKind): TypeShape { return TypeShape{ kind: kind }; }

    fn builtinDenotation(): Denotation? {
        return switch (_.kind) { .Builtin d => d, else => null };
    }
}

pub union(enum) WalkStep { Finished: TypeShape, Continue: TypeId }

struct ObjectParts {
    first: TypeShape,
    count: usize = 0,
    has_composite_part: bool = false,
    exact_builtin: TypeShape? = null,
}

struct IntersectionSummary {
    has_generic_part: bool = false,
    has_any_part: bool = false,
    has_never_part: bool = false,
    narrow_primitive: TypeShape? = null,
    wide_primitive: TypeShape? = null,
    objects: ObjectParts? = null,

    fn addObject(*_, shape: TypeShape): *ObjectParts {
        if (_.objects == null) _.objects = ObjectParts{ first: shape };
        _.objects.?.count += 1;
        return &_.objects.?;
    }

    fn add(*_, shape: TypeShape) {
        switch (shape.kind) {
            .Anything reason => switch (reason) {
                .Any => { _.has_any_part = true; },
                .Void => { if (_.wide_primitive == null) _.wide_primitive = TypeShape.undeclared(.Undefined); },
                .Unknown, .EmptyObjectType => {},
            },
            .TypeVariable => { _.has_generic_part = true; },
            .Never => { _.has_never_part = true; },
            .BooleanLiteral, .NumberLiteral, .NumericEnumMember, .BigIntLiteral, .StringLiteral, .TemplateLiteral => {
                if (_.narrow_primitive == null) _.narrow_primitive = shape;
            },
            .Union, .Int32 => {
                let obj = _.addObject(shape);
                obj.has_composite_part = true;
            },
            .Array, .Tuple, .Builtin => {
                let obj = _.addObject(shape);
                if (d := shape.builtinDenotation()) {
                    if (d == .Exact && obj.exact_builtin == null) obj.exact_builtin = shape;
                }
            },
            .AnyObject, .Function, .ClassConstructor, .Class, .ConstructorFunctionInstance, .Object => {
                * = _.addObject(shape);
            },
            else => { if (_.wide_primitive == null) _.wide_primitive = shape; },
        }
    }
}

struct SmallTypeVec {
    inline_buf: [4]TypeId = [0, 0, 0, 0],
    heap_ptr: ([*]TypeId!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn slice(): []const TypeId {
        if (ptr := _.heap_ptr) return unsafe { ptr[0.._.len_val] };
        return _.inline_buf[0.._.len_val];
    }

    fn push(*_, item: TypeId) {
        if (_.cap_val == 0 && _.len_val < 4) {
            _.inline_buf[_.len_val] = item;
            _.len_val += 1;
            return;
        }
        unsafe {
            if (_.cap_val == 0) {
                let mem = std.heap.c_allocator.alloc(TypeId, 8) catch @panic("OOM");
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) mem[i] = _.inline_buf[i];
                _.heap_ptr = mem.ptr;
                _.cap_val = mem.len;
            } else if (_.len_val == _.cap_val) {
                const cur = _.heap_ptr.?;
                const mem = std.heap.c_allocator.realloc(cur[0.._.cap_val], _.cap_val * 2) catch @panic("OOM");
                _.heap_ptr = mem.ptr;
                _.cap_val = mem.len;
            }
            let dst = _.heap_ptr.?;
            dst[_.len_val] = item;
        }
        _.len_val += 1;
    }

    ~init() {
        if (ptr := _.heap_ptr) {
            unsafe { std.heap.c_allocator.free(ptr[0.._.cap_val]); }
            _.heap_ptr = null;
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

pub const ReducedIsNeverFn = *const fn (*!?, TypeId) bool;
pub const MakeIntersectionFn = *const fn (*!?, []const TypeId) TypeId;
pub const IsInt32TagFn = *const fn (*!?, TypeId) bool;
pub const TypeShapeFn = *const fn (*!?, TypeId) TypeShape!GaveUp;
pub const ObjectShapeFn = *const fn (*!?, TypeId) TypeShape;

pub struct IntersectionQueries {
    ctx: *!? = null,
    reduced_is_never_fn: ReducedIsNeverFn,
    make_intersection_fn: MakeIntersectionFn,
    is_int32_tag_fn: IsInt32TagFn,
    type_shape_fn: TypeShapeFn,
    object_shape_fn: ObjectShapeFn,

    pub fn walkIntersection(*_, ty: TypeId, parts: []const TypeId): WalkStep!GaveUp {
        if (_.reduced_is_never_fn(_.ctx, ty)) return WalkStep{ Finished: TypeShape.undeclared(.Never) };
        let rest = SmallTypeVec{};
        for (part of parts) {
            if (!_.isInt32Tag(part)) rest.push(part);
        }
        const rs = rest.slice();
        if (rs.len == 0 || rs.len == parts.len) return WalkStep{ Finished: _.shapeOfIntersection(ty, parts)? };
        const base = if (rs.len == 1) rs[0] else _.make_intersection_fn(_.ctx, rs);
        return WalkStep{ Finished: TypeShape.undeclared(ShapeKind{ Int32: base }) };
    }

    fn isInt32Tag(part: TypeId): bool { return _.is_int32_tag_fn(_.ctx, part); }

    fn shapeOfIntersection(*_, ty: TypeId, parts: []const TypeId): TypeShape!GaveUp {
        let summary = IntersectionSummary{};
        let rest = SmallTypeVec{};
        for (part of parts) {
            const shape = _.type_shape_fn(_.ctx, part)?;
            summary.add(shape);
            const is_tv = switch (shape.kind) { .TypeVariable => true, else => false };
            if (!is_tv) rest.push(part);
        }
        if (summary.has_generic_part) {
            const rs = rest.slice();
            let constraint: TypeId? = null;
            if (rs.len == 1) constraint = rs[0] else if (rs.len > 1) constraint = _.make_intersection_fn(_.ctx, rs);
            return TypeShape.undeclared(ShapeKind{ TypeVariable: constraint });
        }
        if (summary.has_any_part) return TypeShape.undeclared(ShapeKind{ Anything: .Any });
        if (summary.has_never_part) return TypeShape.undeclared(.Never);
        if (prim := summary.narrow_primitive) return prim;
        if (prim := summary.wide_primitive) return prim;
        const objects = summary.objects ?? return TypeShape.undeclared(ShapeKind{ Anything: .EmptyObjectType });
        if (objects.count == 1) return objects.first;
        if (builtin_shape := objects.exact_builtin) return builtin_shape;
        if (objects.has_composite_part) return TypeShape.undeclared(ShapeKind{ TypeVariable: null });
        return _.object_shape_fn(_.ctx, ty);
    }
}
