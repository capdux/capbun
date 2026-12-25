// Source: bun-v1.5.0 src/aot/ir/type_constants.rs | Eco: standalone

import gen from "./generated.cp";

pub const Primitives = gen.Primitives;
pub const TypeFlags = gen.TypeFlags;

pub const PRIMITIVES_BOOLEAN: Primitives = Primitives{ bits: Primitives.FALSE.bits | Primitives.TRUE.bits };
pub const PRIMITIVES_NULLISH: Primitives = Primitives{ bits: Primitives.UNDEFINED.bits | Primitives.NULL.bits };
pub const PRIMITIVES_OBSERVABLE: Primitives = Primitives{ bits: Primitives.ALL.bits & ~Primitives.ABSENT.bits };

pub const TYPE_FLAGS_ANY_OBJECT_OR_FUNCTION: TypeFlags = TypeFlags{
    bits: TypeFlags.ANY_OBJECT.bits | TypeFlags.ANY_FUNCTION.bits,
};
