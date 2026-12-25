// Source: bun-v1.5.0 src/sema/check/aot/type_arguments.rs | Eco: standalone
//! Computes AOT type argument instantiations for calls and class instances.

pub type ExprId = u32;
pub type TypeId = u32;
pub type SigId = u32;
pub type MapperId = u32;
pub type FileId = u32;
pub type Sym = u32;
pub type ClassRef = u32;
pub type OptClassRef = ClassRef?;

pub const TYPE_UNKNOWN: TypeId = 1;
pub const TYPE_UNRESOLVED: TypeId = 0xFFFF_FFFF;
pub const MAPPER_IDENTITY: MapperId = 0;

pub err GaveUp { Unresolved }
pub struct TypeArgument { parameter: TypeId = 0, argument: TypeId = 0 }
pub struct TypeParameterRef { file: FileId = 0, parameter: u32 = 0 }
pub struct TypePair { parameter: TypeId = 0, argument: TypeId = 0 }
pub struct ClassTypeRef { ty: TypeId = 0, sym: Sym = 0 }
pub struct ResolvedSig { sig: SigId? = null, ret: TypeId = TYPE_UNRESOLVED }
pub enum ExprKind: u8 { Call, New, TaggedTemplate, Other }
pub union(enum) SigData { Decl: MapperId, Construct: MapperId, DefaultConstruct: MapperId, WithReturn: SigId, Synth }
pub union(enum) TypeData { Ref: Sym, Substitution: TypeId, Intersection: []const TypeId, TypeParam: TypeParameterRef, Other }

pub fn promisesNothing(argument: TypeId): bool { return argument == TYPE_UNKNOWN; }

pub const RequireLiveExprFn = *const fn (*!?, ExprId) void!GaveUp;
pub const ExprKindFn = *const fn (*!?, ExprId) ExprKind;
pub const ResolvedSigFn = *const fn (*!?, ExprId) ResolvedSig;
pub const SigDataFn = *const fn (*!?, SigId) SigData;
pub const MappingOrderFn = *const fn (*!?, MapperId) []const TypePair;
pub const ResolvedTypeFn = *const fn (*!?, TypeId) TypeId!GaveUp;
pub const TypeDataFn = *const fn (*!?, TypeId) TypeData;
pub const CompiledClassFn = *const fn (*!?, Sym) OptClassRef;
pub const IsCompiledFileFn = *const fn (*!?, FileId) bool;
pub const TypeParamsFn = *const fn (*!?, Sym) []const TypeId;
pub const TypeArgsFn = *const fn (*!?, TypeId) []const TypeId;
pub const InternListFn = *const fn (*!?, []const TypeArgument) []const TypeArgument;

pub struct QueriesView {
    ctx: *!? = null,
    require_live_expr_fn: RequireLiveExprFn,
    expr_kind_fn: ExprKindFn,
    resolved_sig_fn: ResolvedSigFn,
    sig_data_fn: SigDataFn,
    mapping_order_fn: MappingOrderFn,
    resolved_type_fn: ResolvedTypeFn,
    type_data_fn: TypeDataFn,
    compiled_class_fn: CompiledClassFn,
    is_compiled_file_fn: IsCompiledFileFn,
    local_type_params_fn: TypeParamsFn,
    outer_type_params_fn: TypeParamsFn,
    type_args_fn: TypeArgsFn,
    intern_list_fn: InternListFn,

    fn callTypeArguments(*_, call: ExprId): ([]const TypeArgument)!GaveUp {
        _.require_live_expr_fn(_.ctx, call)?;
        return _.computeCallTypeArguments(call);
    }

    fn classTypeArguments(*_, cls: ClassRef, instance_type: TypeId): ([]const TypeArgument)!GaveUp {
        return _.computeClassTypeArguments(cls, instance_type);
    }

    fn computeCallTypeArguments(*_, call: ExprId): ([]const TypeArgument)!GaveUp {
        const kind = _.expr_kind_fn(_.ctx, call);
        if (kind != .Call && kind != .New && kind != .TaggedTemplate) return [];
        const found = _.resolved_sig_fn(_.ctx, call);
        if (found.sig == null) {
            if (found.ret == TYPE_UNRESOLVED) return error.Unresolved;
            return [];
        }
        const mapper = _.signatureMapper(found.sig.?);
        if (mapper == MAPPER_IDENTITY) return [];
        return _.listTypeArguments(_.mapping_order_fn(_.ctx, mapper));
    }

    fn signatureMapper(signature: SigId): MapperId {
        return switch (_.sig_data_fn(_.ctx, signature)) {
            .Decl m => m,
            .Construct m => m,
            .DefaultConstruct m => m,
            .WithReturn inner => _.signatureMapper(inner),
            .Synth => MAPPER_IDENTITY,
        };
    }

    fn computeClassTypeArguments(*_, cls: ClassRef, instance_type: TypeId): ([]const TypeArgument)!GaveUp {
        const inst = _.resolved_type_fn(_.ctx, instance_type)?;
        const found = _.findReferenceToClass(inst, cls) ?? return [];
        const params = _.local_type_params_fn(_.ctx, found.sym);
        if (params.len == 0) return [];
        const outer = _.outer_type_params_fn(_.ctx, found.sym).len;
        const args = _.type_args_fn(_.ctx, found.ty);
        if (outer + params.len > args.len) return error.Unresolved;
        return _.listTypeArgumentsZipped(params, args[outer .. outer + params.len]);
    }

    fn findReferenceToClass(ty: TypeId, cls: ClassRef): ClassTypeRef? {
        return switch (_.type_data_fn(_.ctx, ty)) {
            .Ref target => {
                if (c := _.compiled_class_fn(_.ctx, target)) {
                    if (c == cls) return ClassTypeRef{ ty: ty, sym: target };
                }
                return null;
            },
            .Substitution base => _.findReferenceToClass(base, cls),
            .Intersection parts => {
                for (part of parts) {
                    if (found := _.findReferenceToClass(part, cls)) return found;
                }
                return null;
            },
            else => null,
        };
    }

    fn findCompiledTypeParameter(ty: TypeId): TypeParameterRef? {
        return switch (_.type_data_fn(_.ctx, ty)) {
            .TypeParam tp => if (_.is_compiled_file_fn(_.ctx, tp.file)) tp else null,
            else => null,
        };
    }

    fn appendFiltered(buf: *[*]TypeArgument!, len: *usize, cap: *usize, parameter: TypeId, argument: TypeId): void!GaveUp {
        const decl = _.findCompiledTypeParameter(parameter) ?? return;
        if (ad := _.findCompiledTypeParameter(argument)) {
            if (ad.file == decl.file && ad.parameter == decl.parameter) return;
        }
        if (promisesNothing(argument)) return;
        const resolved_arg = _.resolved_type_fn(_.ctx, argument)?;
        if (len.* == cap.*) {
            const nc: usize = if (cap.* == 0) 4 else cap.* * 2;
            unsafe {
                const mem = if (cap.* == 0) std.heap.c_allocator.alloc(TypeArgument, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(buf.*[0..cap.*], nc) catch @panic("OOM");
                buf.* = mem.ptr;
                cap.* = mem.len;
            }
        }
        unsafe { buf.*[len.*] = TypeArgument{ parameter: parameter, argument: resolved_arg }; }
        len.* += 1;
    }

    fn listTypeArguments(pairs: []const TypePair): ([]const TypeArgument)!GaveUp {
        let buf: [*]TypeArgument! = undefined;
        let len: usize = 0;
        let cap: usize = 0;
        defer { if (cap > 0) unsafe { std.heap.c_allocator.free(buf[0..cap]); } }
        for (pair of pairs) { _.appendFiltered(*buf, *len, *cap, pair.parameter, pair.argument)?; }
        return if (len == 0) [] else _.intern_list_fn(_.ctx, unsafe { buf[0..len] });
    }

    fn listTypeArgumentsZipped(params: []const TypeId, args: []const TypeId): ([]const TypeArgument)!GaveUp {
        let buf: [*]TypeArgument! = undefined;
        let len: usize = 0;
        let cap: usize = 0;
        defer { if (cap > 0) unsafe { std.heap.c_allocator.free(buf[0..cap]); } }
        let i: usize = 0;
        while (i < params.len) : (i += 1) { _.appendFiltered(*buf, *len, *cap, params[i], args[i])?; }
        return if (len == 0) [] else _.intern_list_fn(_.ctx, unsafe { buf[0..len] });
    }
}
