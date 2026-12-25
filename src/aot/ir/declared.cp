// Source: bun-v1.5.0 src/aot/ir/declared.rs | Eco: standalone

import gen from "./generated.cp";
import ids from "./ids.cp";
import types from "./types.cp";

pub const DeclaredCapture = gen.DeclaredCapture;
pub const DeclaredType = gen.DeclaredType;
pub const PositionFlags = gen.PositionFlags;
pub const StringId = ids.StringId;
pub const TypeId = ids.TypeId;
pub const TypeSiteId = ids.TypeSiteId;
pub const TypeTable = types.TypeTable;

pub struct Mapped {
    ty: TypeId,
    is_checked: bool,

    const UNKNOWN: Mapped = Mapped{
        ty: TypeTable.ANYTHING,
        is_checked: true,
    };

    static fn checked(ty: TypeId): Mapped {
        return Mapped{
            ty: ty,
            is_checked: true,
        };
    }

    static fn expected(ty: TypeId): Mapped {
        return Mapped{
            ty: ty,
            is_checked: ty.eql(TypeTable.ANYTHING),
        };
    }

    fn eql(other: Mapped): bool {
        return _.ty.eql(other.ty) && _.is_checked == other.is_checked;
    }
}

pub fn declaredCaptureNew(declared: DeclaredType, variable_name: StringId?): DeclaredCapture {
    return DeclaredCapture{
        ty: declared.ty,
        site: declared.site,
        flags: declared.flags,
        variable_name: variable_name,
    };
}

pub fn declaredCaptureDeclared(capture: DeclaredCapture): DeclaredType {
    return DeclaredType{
        ty: capture.ty,
        site: capture.site,
        flags: capture.flags,
    };
}

pub fn declaredCaptureFrom(declared: DeclaredType): DeclaredCapture {
    return declaredCaptureNew(declared, null);
}

pub fn declaredTypeNew(mapped: Mapped, site: TypeSiteId?, flags: PositionFlags): DeclaredType {
    const says_something = !mapped.ty.eql(TypeTable.ANYTHING);
    const is_expected = says_something && !mapped.is_checked;
    std.debug.assert(!is_expected || !flags.contains(PositionFlags.IS_INT32_PROMISE));
    const final_site: TypeSiteId? = if (says_something) site else null;
    const final_flags = if (is_expected) PositionFlags{ bits: flags.bits | PositionFlags.IS_EXPECTED.bits } else flags;
    return DeclaredType{
        ty: mapped.ty,
        site: final_site,
        flags: final_flags,
    };
}

pub fn declaredTypeUntyped(): DeclaredType {
    return declaredTypeNew(Mapped.UNKNOWN, null, PositionFlags.default());
}

pub fn declaredTypeUnsaid(): DeclaredType {
    return DeclaredType{
        ty: TypeTable.NEVER,
        site: null,
        flags: PositionFlags.default(),
    };
}

/// What the checker infers for a position that nobody has declared.
pub fn declaredTypeInferred(declared: DeclaredType): DeclaredType {
    const omitted_mask = PositionFlags.OMITS_NULL.bits | PositionFlags.OMITS_UNDEFINED.bits;
    const omitted = declared.flags.bits & omitted_mask;
    return DeclaredType{
        ty: declared.ty,
        site: null,
        flags: PositionFlags{
            bits: omitted | PositionFlags.IS_FROM_COMPILER.bits | PositionFlags.IS_EXPECTED.bits,
        },
    };
}

pub fn declaredTypeIsInferred(declared: DeclaredType): bool {
    const mask = PositionFlags{
        bits: PositionFlags.IS_FROM_COMPILER.bits | PositionFlags.IS_EXPECTED.bits,
    };
    return declared.flags.contains(mask);
}

pub fn declaredTypeIsSaid(declared: DeclaredType): bool {
    return !declared.ty.eql(TypeTable.NEVER);
}

pub fn declaredTypeFromCompiler(ty: TypeId): DeclaredType {
    return declaredTypeNew(Mapped.checked(ty), null, PositionFlags.IS_FROM_COMPILER);
}

pub fn declaredTypeClaimed(ty: TypeId): DeclaredType {
    const flags = PositionFlags{
        bits: PositionFlags.IS_FROM_COMPILER.bits | PositionFlags.IS_CLAIM.bits,
    };
    return declaredTypeNew(Mapped.checked(ty), null, flags);
}

pub fn declaredTypeIsExpected(declared: DeclaredType): bool {
    return declared.flags.contains(PositionFlags.IS_EXPECTED);
}
