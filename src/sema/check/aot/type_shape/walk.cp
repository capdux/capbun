// Source: bun-v1.5.0 src/sema/check/aot/type_shape/walk.rs | Eco: standalone
//! Iterative type-shape walker handling intrinsics, literals, enums, tuples, and recursive aliases.

pub type TypeId = u32; pub type OptTypeId = TypeId?; pub type FileId = u32;
pub type Atom = u32; pub type Sym = u64; pub type Origin = u64; pub type FnId = u32;

pub err GaveUp { Unresolved, ErrorType }
pub enum Trust: u8 { Untrusted, Trusted }
pub enum AnythingReason: u8 { Any, Void, Unknown, EmptyObjectType }

pub enum Intrinsic: u8 {
    Unresolved, Error, Any, Auto, IntrinsicMarker, Wildcard, NonInferrableAny,
    Unknown, Void, Undefined, Missing, UndefinedWidening, Null, NullWidening,
    String, Number, BigInt, Symbol, Object, Other,
}

pub const ELEM_FLAG_OPTIONAL: u8 = 1 << 0; pub const ELEM_FLAG_REST: u8 = 1 << 1; pub const ELEM_FLAG_VARIADIC: u8 = 1 << 2;

pub enum TupleElementKind: u8 { Required, Optional, Rest, Variadic }
pub struct TupleElement { ty: TypeId, kind: TupleElementKind }
pub struct FunctionRef { file: FileId, function: FnId }
pub struct BigIntLitData { digits: Atom, is_negative: bool }
pub struct TemplateLitData { texts: []const Atom, types: []const TypeId }
pub struct TupleShapeData { elements: []const TupleElement, is_readonly: bool }
pub struct EnumLitInfo { member: Sym, value: EnumValue }
pub struct TupleDataInfo { flags: []const u8, readonly: bool }

pub union(enum) ShapeKind {
    Anything: AnythingReason, Undefined, Null, Never, String, Number, BigInt, Symbol, AnyObject, Object,
    BooleanLiteral: bool, NumberLiteral: f64, NumericEnumMember: f64, BigIntLiteral: BigIntLitData,
    StringLiteral: Atom, TypeVariable: TypeId?, ConstructorFunctionInstance: FunctionRef,
    TemplateLiteral: TemplateLitData, Tuple: TupleShapeData,
}

pub struct TypeShape {
    kind: ShapeKind,
    trust: Trust? = null,
    static fn undeclared(kind: ShapeKind): TypeShape { return TypeShape{ kind: kind }; }
    static fn declared(kind: ShapeKind, trust: Trust): TypeShape { return TypeShape{ kind: kind, trust: trust }; }
}

pub union(enum) WalkStep { Finished: TypeShape, Continue: TypeId }
pub union(enum) EnumValue { String: Atom, Number: u64 }
pub union(enum) UniqueSymbolDeclaration { Variable: Sym, Member: FileId, SymbolConstructor }

pub union(enum) TypeData {
    Intrinsic: Intrinsic, UnresolvedName, EvolvingArray, Marker, Cond, IndexedAccess, Keyof, Fns,
    ReverseMapped, StringMapping, StringLit: Atom, NumberLit: u64, BigIntLit: BigIntLitData,
    BoolLit: bool, EnumLit: EnumLitInfo, Enum: Sym, UniqueSymbol: UniqueSymbolDeclaration,
    TypeParam: FileId, ThisParam: Sym, Substitution: TypeId, Union: []const TypeId,
    Intersection: []const TypeId, Ref: TypeId, Tuple: TupleDataInfo, Anon: Origin,
    Synth: FunctionRef?, Template: TemplateLitData,
}

pub fn shapeOfIntrinsic(intrinsic: Intrinsic): ShapeKind!GaveUp {
    return switch (intrinsic) {
        .Unresolved => error.Unresolved,
        .Error => error.ErrorType,
        .Any, .Auto, .IntrinsicMarker, .Wildcard, .NonInferrableAny => ShapeKind{ Anything: .Any },
        .Unknown => ShapeKind{ Anything: .Unknown },
        .Void => ShapeKind{ Anything: .Void },
        .Undefined, .Missing, .UndefinedWidening => .Undefined,
        .Null, .NullWidening => .Null,
        .String => .String,
        .Number => .Number,
        .BigInt => .BigInt,
        .Symbol => .Symbol,
        .Object => .AnyObject,
        .Other => .Never,
    };
}

pub fn tupleElementKind(flags: u8): TupleElementKind {
    if ((flags & ELEM_FLAG_VARIADIC) != 0) return .Variadic;
    if ((flags & ELEM_FLAG_REST) != 0) return .Rest;
    if ((flags & ELEM_FLAG_OPTIONAL) != 0) return .Optional;
    return .Required;
}

pub const IsStackLowFn = *const fn (*!?) bool;
pub const DataFn = *const fn (*!?, TypeId) TypeData;
pub const ConstraintFn = *const fn (*!?, TypeId) OptTypeId;
pub const CostlyConstraintFn = *const fn (*!?, TypeId) bool;
pub const DeclaredTypeFn = *const fn (*!?, Sym) TypeId;
pub const SymbolTrustFn = *const fn (*!?, Sym) Trust;
pub const FileTrustFn = *const fn (*!?, FileId) Trust;
pub const InexactPowerFn = *const fn (*!?, Sym) bool;
pub const TypeArgsFn = *const fn (*!?, TypeId) []const TypeId;
pub const ShapeUnionFn = *const fn (*!?, []const TypeId) TypeShape!GaveUp;
pub const WalkIntersectionFn = *const fn (*!?, TypeId, []const TypeId) WalkStep!GaveUp;
pub const ShapeRefFn = *const fn (*!?, TypeId, TypeId) TypeShape!GaveUp;
pub const ShapeAnonFn = *const fn (*!?, TypeId, Origin) TypeShape;
pub const ShapeObjFn = *const fn (*!?, TypeId) TypeShape;
pub const AllocAtomsFn = *const fn (*!?, []const Atom) []const Atom;
pub const AllocTypesFn = *const fn (*!?, []const TypeId) []const TypeId;
pub const AllocTupleElemsFn = *const fn (*!?, []const TupleElement) []const TupleElement;

pub struct WalkQueries {
    ctx: *!? = null,
    is_stack_low_fn: IsStackLowFn,
    data_fn: DataFn,
    constraint_of_type_param_fn: ConstraintFn,
    has_costly_base_constraint_fn: CostlyConstraintFn,
    base_constraint_of_fn: ConstraintFn,
    declared_type_fn: DeclaredTypeFn,
    symbol_trust_fn: SymbolTrustFn,
    file_trust_fn: FileTrustFn,
    rests_on_inexact_power_fn: InexactPowerFn,
    type_arguments_fn: TypeArgsFn,
    shape_of_union_fn: ShapeUnionFn,
    walk_intersection_fn: WalkIntersectionFn,
    shape_of_reference_fn: ShapeRefFn,
    shape_of_anonymous_fn: ShapeAnonFn,
    shape_of_object_fn: ShapeObjFn,
    alloc_atoms_fn: AllocAtomsFn,
    alloc_types_fn: AllocTypesFn,
    alloc_tuple_elems_fn: AllocTupleElemsFn,

    pub fn computeTypeShape(*_, ty: TypeId): TypeShape!GaveUp {
        if (_.is_stack_low_fn(_.ctx)) return error.Unresolved;
        let current = ty;
        let visited: [64]TypeId = undefined;
        let visited_len: usize = 0;
        while (true) {
            let i: usize = 0;
            while (i < visited_len) : (i += 1) { if (visited[i] == current) return error.Unresolved; }
            if (visited_len >= 64) return error.Unresolved;
            visited[visited_len] = current;
            visited_len += 1;
            switch (_.computeWalkStep(current)?) {
                .Finished shape => return shape,
                .Continue next => { current = next; },
            }
        }
    }

    fn computeWalkStep(*_, ty: TypeId): WalkStep!GaveUp {
        const shape: TypeShape = switch (_.data_fn(_.ctx, ty)) {
            .Intrinsic intr => TypeShape.undeclared(shapeOfIntrinsic(intr)?),
            .UnresolvedName => return error.ErrorType,
            .StringLit val => TypeShape.undeclared(ShapeKind{ StringLiteral: val }),
            .NumberLit bits => TypeShape.undeclared(ShapeKind{ NumberLiteral: @as(f64, @bitCast(bits)) }),
            .BigIntLit info => TypeShape.undeclared(ShapeKind{ BigIntLiteral: info }),
            .BoolLit val => TypeShape.undeclared(ShapeKind{ BooleanLiteral: val }),
            .EnumLit info => _.shapeOfEnumMember(info.member, info.value),
            .Enum sym => TypeShape.declared(.Number, _.symbol_trust_fn(_.ctx, sym)),
            .EvolvingArray => TypeShape.undeclared(ShapeKind{ Anything: .Any }),
            .UniqueSymbol decl => _.shapeOfUniqueSymbol(decl),
            .TypeParam file => TypeShape.declared(
                ShapeKind{ TypeVariable: _.constraint_of_type_param_fn(_.ctx, ty) },
                _.file_trust_fn(_.ctx, file),
            ),
            .Marker => TypeShape.undeclared(ShapeKind{ TypeVariable: null }),
            .Cond, .IndexedAccess, .Keyof => blk: {
                let c: TypeId? = if (_.has_costly_base_constraint_fn(_.ctx, ty)) null else _.base_constraint_of_fn(_.ctx, ty);
                if (v := c) { if (v == ty) c = null; }
                break :blk TypeShape.undeclared(ShapeKind{ TypeVariable: c });
            },
            .ThisParam sym => return WalkStep{ Continue: _.declared_type_fn(_.ctx, sym) },
            .Substitution base => return WalkStep{ Continue: base },
            .Union members => _.shape_of_union_fn(_.ctx, members)?,
            .Intersection parts => return _.walk_intersection_fn(_.ctx, ty, parts),
            .Ref target => _.shape_of_reference_fn(_.ctx, ty, target)?,
            .Tuple info => _.shapeOfTuple(ty, info.flags, info.readonly),
            .Anon origin => _.shape_of_anonymous_fn(_.ctx, ty, origin),
            .Synth func_opt => if (f := func_opt)
                TypeShape.declared(ShapeKind{ ConstructorFunctionInstance: f }, .Untrusted)
            else _.shape_of_object_fn(_.ctx, ty),
            .Fns, .ReverseMapped => _.shape_of_object_fn(_.ctx, ty),
            .Template tmpl => TypeShape.undeclared(ShapeKind{ TemplateLiteral: TemplateLitData{
                texts: _.alloc_atoms_fn(_.ctx, tmpl.texts),
                types: _.alloc_types_fn(_.ctx, tmpl.types),
            } }),
            .StringMapping => TypeShape.undeclared(.String),
        };
        return WalkStep{ Finished: shape };
    }

    fn shapeOfEnumMember(*_, member: Sym, value: EnumValue): TypeShape {
        const inexact = _.rests_on_inexact_power_fn(_.ctx, member);
        const kind: ShapeKind = switch (value) {
            .String text => if (inexact) .String else ShapeKind{ StringLiteral: text },
            .Number bits => if (inexact) .Number else ShapeKind{ NumericEnumMember: @as(f64, @bitCast(bits)) },
        };
        return TypeShape.declared(kind, _.symbol_trust_fn(_.ctx, member));
    }

    fn shapeOfUniqueSymbol(declaration: UniqueSymbolDeclaration): TypeShape {
        const trust: Trust = switch (declaration) {
            .Variable sym => _.symbol_trust_fn(_.ctx, sym),
            .Member file => _.file_trust_fn(_.ctx, file),
            .SymbolConstructor => .Trusted,
        };
        return TypeShape.declared(.Symbol, trust);
    }

    fn shapeOfTuple(*_, ty: TypeId, flags: []const u8, readonly: bool): TypeShape {
        const args = _.type_arguments_fn(_.ctx, ty);
        const n = if (args.len < flags.len) args.len else flags.len;
        let stack_buf: [16]TupleElement = undefined;
        let elems_slice: []const TupleElement = [];
        if (n <= 16) {
            let i: usize = 0;
            while (i < n) : (i += 1) stack_buf[i] = TupleElement{ ty: args[i], kind: tupleElementKind(flags[i]) };
            elems_slice = _.alloc_tuple_elems_fn(_.ctx, stack_buf[0..n]);
        } else {
            unsafe {
                let tmp = std.heap.c_allocator.alloc(TupleElement, n) catch @panic("OOM");
                defer std.heap.c_allocator.free(tmp);
                let i: usize = 0;
                while (i < n) : (i += 1) tmp[i] = TupleElement{ ty: args[i], kind: tupleElementKind(flags[i]) };
                elems_slice = _.alloc_tuple_elems_fn(_.ctx, tmp);
            }
        }
        return TypeShape.undeclared(ShapeKind{ Tuple: TupleShapeData{ elements: elems_slice, is_readonly: readonly } });
    }
}
