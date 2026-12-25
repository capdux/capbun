// Source: bun-v1.5.0 src/sema/check/aot/type_shape/objects.rs | Eco: standalone
//! Classifies reference, anonymous, and object types into AOT `TypeShape` values.

pub type TypeId = u32; pub type Sym = u32; pub type FileId = u32;
pub type ClassId = u32; pub type SigId = u32; pub type MapperId = u32;
pub type Atom = u32; pub type BuiltinClass = u32; pub type Trust = u8;

pub const TYPE_EMPTY_OBJECT: TypeId = 10;
pub const TYPE_UNKNOWN_EMPTY_OBJECT: TypeId = 11;
pub const TYPE_EMPTY_TYPE_LITERAL: TypeId = 12;
pub const KNOWN_READONLY_ARRAY: Atom = 1;
pub const KNOWN_OBJECT: Atom = 2;
pub const KNOWN_FUNCTION: Atom = 3;

pub err GaveUp { Unresolved }

pub enum Denotation: u8 { Exact, Inexact }
pub enum SignatureKind: u8 { Call, Construct }
pub enum AnythingReason: u8 { EmptyObjectType, Any }

pub struct ClassRef { file: FileId, cls: ClassId }
pub struct ArrayShape { element: TypeId, is_readonly: bool }
pub struct BuiltinShape { cls: BuiltinClass, arguments: []const TypeId }
pub struct UninstantiatedSigs { declared: []const SigId, mapper: MapperId }

pub struct FunctionSignatures {
    declared: []const SigId = [], mapper: MapperId = 0,
    static fn none(): FunctionSignatures { return FunctionSignatures{ declared: [], mapper: 0 }; }
}

pub union(enum) ShapeKind {
    Array: ArrayShape, Anything: AnythingReason, Function: FunctionSignatures,
    Builtin: BuiltinShape, Class: ClassRef, ClassConstructor: ClassRef,
    Object, TypeVariable: TypeId?, AnyObject,
}

pub struct TypeShape {
    kind: ShapeKind, trust: Trust? = null, denotation: Denotation? = null,
    static fn undeclared(kind: ShapeKind): TypeShape { return TypeShape{ kind: kind, trust: null }; }
    static fn declared(kind: ShapeKind, trust: Trust): TypeShape { return TypeShape{ kind: kind, trust: trust }; }
    fn builtin_denotation(): Denotation? { return _.denotation; }
}

pub union(enum) Origin {
    TypeLiteral, ObjectLiteral, WidenedLiteral, Mapped,
    ClassStatic: Sym, Function: Sym, EnumObject: Sym, Module: Sym, Namespace: Sym, GlobalThis,
}

pub union(enum) TypeData { Ref, Synth, Anon: Origin, Other }
pub type OptTypeShapeRes = (TypeShape?)!GaveUp;

pub struct ObjectShapeQueries {
    ctx: *!? = null,
    is_array_fn: *const fn (*!?, TypeId) bool,
    type_arguments_fn: *const fn (*!?, TypeId) []const TypeId,
    is_ref_to_global_fn: *const fn (*!?, TypeId, Atom, usize) bool,
    builtin_class_of_fn: *const fn (*!?, Sym) BuiltinClass?,
    compiled_class_fn: *const fn (*!?, Sym) ClassRef?,
    file_trust_fn: *const fn (*!?, FileId) Trust,
    symbol_trust_fn: *const fn (*!?, Sym) Trust,
    object_type_trust_fn: *const fn (*!?, TypeId) Trust,
    builtin_base_fn: *const fn (*!?, TypeId) OptTypeShapeRes,
    is_js_file_fn: *const fn (*!?, FileId) bool,
    class_in_copied_factory_fn: *const fn (*!?, ClassRef) bool,
    outer_type_params_len_fn: *const fn (*!?, Sym) usize,
    local_type_params_len_fn: *const fn (*!?, Sym) usize,
    intern_type_list_fn: *const fn (*!?, []const TypeId) []const TypeId,
    is_generic_mapped_fn: *const fn (*!?, TypeId) bool,
    type_data_fn: *const fn (*!?, TypeId) TypeData,
    members_has_signatures_fn: *const fn (*!?, TypeId) bool?,
    is_empty_object_fn: *const fn (*!?, TypeId) bool,
    uninstantiated_sigs_fn: *const fn (*!?, TypeId, SignatureKind) UninstantiatedSigs,
    intern_sig_list_fn: *const fn (*!?, []const SigId) []const SigId,

    fn shape_of_reference(*_, ty: TypeId, target: Sym): TypeShape!GaveUp {
        if (_.is_array_fn(_.ctx, ty)) {
            const arguments = _.type_arguments_fn(_.ctx, ty);
            if (arguments.len == 0) return error.Unresolved;
            const is_readonly = _.is_ref_to_global_fn(_.ctx, ty, KNOWN_READONLY_ARRAY, 1);
            return TypeShape.undeclared(ShapeKind{ Array: ArrayShape{ element: arguments[0], is_readonly: is_readonly } });
        }
        if (_.is_ref_to_global_fn(_.ctx, ty, KNOWN_OBJECT, 0)) {
            return TypeShape.undeclared(ShapeKind{ Anything: .EmptyObjectType });
        }
        if (_.is_ref_to_global_fn(_.ctx, ty, KNOWN_FUNCTION, 0)) {
            return TypeShape.undeclared(ShapeKind{ Function: FunctionSignatures.none() });
        }
        if (cls := _.builtin_class_of_fn(_.ctx, target)) {
            const arguments = _.own_type_arguments(ty, target)?;
            return TypeShape.undeclared(ShapeKind{ Builtin: BuiltinShape{ cls: cls, arguments: arguments } });
        }
        if (cls_ref := _.compiled_class_fn(_.ctx, target)) {
            if (_.is_class_of_copied_factory(cls_ref)) return TypeShape.undeclared(ShapeKind{ Anything: .Any });
            return TypeShape.declared(ShapeKind{ Class: cls_ref }, _.file_trust_fn(_.ctx, cls_ref.file));
        }
        const own = _.shape_of_object_type(ty);
        if (own.kind != .Object) return own;
        const base_opt = _.builtin_base_fn(_.ctx, ty)?;
        if (base := base_opt) {
            if (den := base.builtin_denotation()) { if (den == .Exact) return base; }
        }
        return own;
    }

    fn is_class_of_copied_factory(cls_ref: ClassRef): bool {
        return !_.is_js_file_fn(_.ctx, cls_ref.file) && _.class_in_copied_factory_fn(_.ctx, cls_ref);
    }

    fn own_type_arguments(*_, ty: TypeId, target: Sym): ([]const TypeId)!GaveUp {
        const outer = _.outer_type_params_len_fn(_.ctx, target);
        const own = _.local_type_params_len_fn(_.ctx, target);
        const arguments = _.type_arguments_fn(_.ctx, ty);
        if (outer + own > arguments.len) return error.Unresolved;
        return _.intern_type_list_fn(_.ctx, arguments[outer..outer + own]);
    }

    fn shape_of_anonymous_type(*_, ty: TypeId, origin: Origin): TypeShape {
        return switch (origin) {
            .TypeLiteral, .ObjectLiteral, .WidenedLiteral => _.shape_of_object_type(ty),
            .Mapped => if (_.is_generic_mapped_fn(_.ctx, ty))
                TypeShape.undeclared(ShapeKind{ TypeVariable: null }) else _.shape_of_object_type(ty),
            .ClassStatic symbol => {
                if (cls_ref := _.compiled_class_fn(_.ctx, symbol)) {
                    if (_.is_class_of_copied_factory(cls_ref)) return TypeShape.undeclared(ShapeKind{ Anything: .Any });
                    return TypeShape.declared(ShapeKind{ ClassConstructor: cls_ref }, _.file_trust_fn(_.ctx, cls_ref.file));
                }
                const constructs = _.function_signatures(ty, .Construct);
                return TypeShape.declared(ShapeKind{ Function: constructs }, _.symbol_trust_fn(_.ctx, symbol));
            }
            .Function symbol => TypeShape.declared(
                ShapeKind{ Function: _.function_signatures(ty, .Call) },
                _.symbol_trust_fn(_.ctx, symbol),
            ),
            .EnumObject symbol, .Module symbol, .Namespace symbol =>
                TypeShape.declared(.AnyObject, _.symbol_trust_fn(_.ctx, symbol)),
            .GlobalThis => TypeShape.undeclared(.AnyObject),
        };
    }

    fn has_no_signature(*_, ty: TypeId): bool {
        const is_own_apparent = switch (_.type_data_fn(_.ctx, ty)) {
            .Ref, .Synth => true,
            .Anon origin => switch (origin) {
                .TypeLiteral, .ObjectLiteral, .WidenedLiteral => true,
                .Mapped, .ClassStatic, .Function, .EnumObject, .Module, .Namespace, .GlobalThis => false,
            },
            .Other => false,
        };
        if (!is_own_apparent) return false;
        if (has_sigs := _.members_has_signatures_fn(_.ctx, ty)) return !has_sigs;
        return false;
    }

    fn shape_of_object_type(*_, ty: TypeId): TypeShape {
        if (ty == TYPE_EMPTY_OBJECT || ty == TYPE_UNKNOWN_EMPTY_OBJECT
            || ty == TYPE_EMPTY_TYPE_LITERAL || _.is_empty_object_fn(_.ctx, ty)) {
            return TypeShape.undeclared(ShapeKind{ Anything: .EmptyObjectType });
        }
        const trust = _.object_type_trust_fn(_.ctx, ty);
        if (_.has_no_signature(ty)) return TypeShape.declared(.Object, trust);
        const kinds: [2]SignatureKind = [.Call, .Construct];
        for (kind of kinds) {
            const sigs = _.function_signatures(ty, kind);
            if (sigs.declared.len > 0) return TypeShape.declared(ShapeKind{ Function: sigs }, trust);
        }
        return TypeShape.declared(.Object, trust);
    }

    fn function_signatures(*_, ty: TypeId, kind: SignatureKind): FunctionSignatures {
        const raw = _.uninstantiated_sigs_fn(_.ctx, ty, kind);
        return FunctionSignatures{ declared: _.intern_sig_list_fn(_.ctx, raw.declared), mapper: raw.mapper };
    }
}
