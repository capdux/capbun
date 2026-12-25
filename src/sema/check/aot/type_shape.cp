// Source: bun-v1.5.0 src/sema/check/aot/type_shape.rs | Eco: standalone

pub type Atom = u32;
pub type MapperId = u32;
pub type SigId = u32;
pub type TypeId = u32;
pub type ClassRef = u32;
pub type FunctionRef = u32;

pub const MAPPER_IDENTITY: MapperId = 0;

pub enum Trust: u8 { Trusted, Untrusted }
pub enum Denotation: u8 { Exact, Inexact }

pub struct BuiltinTypeClass {
    id: u32 = 0,
    denotation: Denotation = .Exact,
}

pub enum AnythingReason: u8 {
    Any,
    Unknown,
    Void,
    EmptyObjectType,
}

pub enum TupleElementKind: u8 {
    Required,
    Optional,
    Rest,
    Variadic,
}

pub struct TupleElement {
    ty: TypeId,
    kind: TupleElementKind,
}

pub struct PrimitiveKinds {
    bits: u8 = 0,

    static const STRING: u8 = 1;
    static const NUMBER: u8 = 2;
    static const BOOLEAN: u8 = 4;
    static const BIGINT: u8 = 8;
    static const SYMBOL: u8 = 16;

    static fn empty(): PrimitiveKinds { return PrimitiveKinds{ bits: 0 }; }
    fn is_empty(): bool { return _.bits == 0; }
    fn contains(mask: u8): bool { return (_.bits & mask) == mask; }
    fn insert(*_, mask: u8) { _.bits |= mask; }
}

/// The signatures of a type before they are instantiated. Most questions about a function type are about
/// the declarations of its signatures, which instantiating them doesn't change, and it creates types.
pub struct FunctionSignatures {
    declared: []const SigId = [],
    mapper: MapperId = MAPPER_IDENTITY,

    static const NONE: FunctionSignatures = FunctionSignatures{
        declared: [],
        mapper: MAPPER_IDENTITY,
    };
}

pub struct BigIntLiteralShape { digits: Atom, is_negative: bool }
pub struct TemplateLiteralShape { texts: []const Atom, types: []const TypeId }
pub struct ArrayShape { element: TypeId, is_readonly: bool }
pub struct TupleShape { elements: []const TupleElement, is_readonly: bool }
pub struct BuiltinArgsShape { builtin_class: BuiltinTypeClass, arguments: []const TypeId }

pub union(enum) ShapeKind {
    Anything: AnythingReason,
    TypeVariable: TypeId?,
    Never: void,
    Undefined: void,
    Null: void,
    Boolean: void,
    BooleanLiteral: bool,
    Number: void,
    NumberLiteral: f64,
    NumericEnumMember: f64,
    BigInt: void,
    BigIntLiteral: BigIntLiteralShape,
    String: void,
    StringLiteral: Atom,
    TemplateLiteral: TemplateLiteralShape,
    Symbol: void,
    AnyObject: void,
    Function: FunctionSignatures,
    ClassConstructor: ClassRef,
    Array: ArrayShape,
    Tuple: TupleShape,
    Builtin: BuiltinArgsShape,
    Class: ClassRef,
    ConstructorFunctionInstance: FunctionRef,
    Object: void,
    Union: []const TypeId,
    Int32: TypeId,
}

pub union(enum) BuiltinShape {
    Array: void,
    Class: BuiltinTypeClass,
}

pub struct TypeShape {
    kind: ShapeKind,
    trust: Trust,

    static fn undeclared(kind: ShapeKind): TypeShape {
        return TypeShape{ kind: kind, trust: .Trusted };
    }

    static fn declared(kind: ShapeKind, trust: Trust): TypeShape {
        return TypeShape{ kind: kind, trust: trust };
    }

    fn has_members(): bool {
        switch (_.kind) {
            .Object, .Class, .ConstructorFunctionInstance => return true,
            else => return false,
        }
    }

    fn builtin_denotation(): Denotation? {
        if (shape := _.builtin_shape()) {
            switch (shape) {
                .Array => return .Exact,
                .Class cls => return cls.denotation,
            }
        }
        return null;
    }

    fn builtin_shape(): BuiltinShape? {
        switch (_.kind) {
            .Array, .Tuple => return .Array,
            .Builtin b => return BuiltinShape{ Class: b.builtin_class },
            else => return null,
        }
    }

    fn can_accept_primitives(): bool {
        switch (_.kind) {
            .Object, .Class, .Builtin => return true,
            else => return false,
        }
    }
}
