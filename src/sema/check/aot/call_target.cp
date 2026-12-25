// Source: bun-v1.5.0 src/sema/check/aot/call_target.rs | Eco: standalone
//! Resolves AOT call targets, function declarations, and instantiated signature shapes.

pub type FileId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type ExprId = u32;
pub type CallId = u32;
pub type ParamId = u32;
pub type TypeParamId = u32;
pub type TypeNodeId = u32;
pub type TypeId = u32;
pub type MapperId = u32;
pub type SigId = u32;
pub type Sym = u32;
pub type Atom = u32;

pub const TYPE_ANY: TypeId = 1;
pub const TYPE_UNKNOWN: TypeId = 2;
pub const TYPE_UNRESOLVED: TypeId = 0xFFFF_FFFF;
pub const MAPPER_IDENTITY: MapperId = 0;
pub const PARAM_NONE: ParamId = 0xFFFF_FFFF;
pub const FLAG_OPTIONAL: u32 = 1 << 0;
pub const FLAG_REST: u32 = 1 << 1;

pub enum FnKind: u8 { Function, Arrow, Method, Getter, Setter, Constructor, ConstructSignature, ConstructorType, CallSignature, Other }
pub enum FnBodyKind: u8 { None, Block, Expr }
pub enum ClassSide: u8 { Instance, Static }
pub enum FileTrust: u8 { Untrusted, Trusted }
pub enum GaveUp: u8 { Unresolved, ErrorType, FlowAnalysisDisabled, UnreachedNode, OutOfStack }

pub union(enum) CheckedType { Ok: TypeId, Err: GaveUp }

pub union(enum) WrittenType {
    Written: TypeId,
    Unwritten: void,
    GaveUp: GaveUp,

    fn written(): TypeId? {
        return switch (_) { .Written ty => ty, .Unwritten => null, .GaveUp _ => null };
    }
    static fn fromResult(res: CheckedType): WrittenType {
        return switch (res) { .Ok ty => WrittenType{ Written: ty }, .Err reason => WrittenType{ GaveUp: reason } };
    }
    fn isUnwritten(): bool { return switch (_) { .Unwritten => true, else => false }; }
}

pub struct PositionTypes {
    written: WrittenType = WrittenType{ Unwritten: {} },
    checked: CheckedType = CheckedType{ Ok: TYPE_ANY },

    static fn unwritten(checked: CheckedType): PositionTypes {
        return PositionTypes{ written: WrittenType{ Unwritten: {} }, checked: checked };
    }
}

pub const UNTYPED: PositionTypes = PositionTypes{ written: WrittenType{ Unwritten: {} }, checked: CheckedType{ Ok: TYPE_ANY } };

pub struct FunctionRef { file: FileId, function: FnId }
pub struct ClassRef { file: FileId, cls: ClassId }
pub struct CallTarget { signature: SigId, declaration: FunctionRef?, result: PositionTypes }
pub struct WrittenParameter { written: WrittenType, is_rest: bool }
pub struct SignatureParameter { types: PositionTypes, is_optional: bool, is_rest: bool }
pub struct TypePair { param: TypeId, arg: TypeId }
pub struct SignatureShape { declaration: FunctionRef?, this_type: PositionTypes, parameters: []const SignatureParameter, result: PositionTypes, has_type_parameters: bool }
pub union(enum) CallTargetResult { Some: CallTarget, None: void, Err: GaveUp }
pub union(enum) ExprKind { Call: CallId, New: CallId, TaggedTemplate: CallId, Ident: Atom, Other: void }
pub struct ParamInfo { ty: TypeNodeId, flags: u32, has_default: bool }
pub struct FnInfo { kind: FnKind, body: FnBodyKind, ret: TypeNodeId, this_param: ParamId, params: []const ParamId, type_params: []const TypeParamId, has_jsdoc_type: bool }
pub struct SynthParam { ty: TypeId, optional: bool, rest: bool }
pub struct SynthSig { type_params: []const TypeId, params: []const SynthParam, this_ty: TypeId? }
pub struct SigDeclData { file: FileId, func: FnId, mapper: MapperId }
pub struct DefaultConstructData { cls_sym: Sym, base: SigId? }
pub struct WithReturnData { sig: SigId, ret: TypeId }
pub union(enum) SigData { Decl: SigDeclData, Construct: SigDeclData, DefaultConstruct: DefaultConstructData, Synth: SynthSig, WithReturn: WithReturnData }
pub struct ResolvedSig { sig: SigId?, ret: TypeId }
pub union(enum) DeclKind { Fn: FnId, TypeOnly: void, Other: void }
pub struct FileDecl { file: FileId, decl: DeclKind }
pub struct MemberOwner { cls: ClassId, side: ClassSide }
pub union(enum) BaseSigResult { Ok: SigId?, Err: GaveUp }

pub struct List<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn push(*_, item: T) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr)
                    std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else
                    std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub fn isConstructSignature(kind: FnKind): bool {
    return switch (kind) { .Constructor, .ConstructSignature, .ConstructorType => true, else => false };
}

pub fn promisesNothing(written_form: TypeId): bool { return written_form == TYPE_UNKNOWN; }

pub type OptFnRef = FunctionRef?;
pub type OptSigId = SigId?;
pub type OptSym = Sym?;
pub type OptClassId = ClassId?;
pub type OptClassRef = ClassRef?;
pub type OptMemberOwner = MemberOwner?;

pub struct QueriesVTable {
    expr_kind_fn: *const fn (*!?, FileId, ExprId) ExprKind,
    call_callee_fn: *const fn (*!?, FileId, CallId) ExprId,
    call_type_args_fn: *const fn (*!?, FileId, CallId) []const TypeNodeId,
    fn_info_fn: *const fn (*!?, FileId, FnId) FnInfo,
    param_info_fn: *const fn (*!?, FileId, ParamId) ParamInfo,
    class_has_type_params_fn: *const fn (*!?, FileId, ClassId) bool,
    resolved_signature_fn: *const fn (*!?, FileId, ExprId) ResolvedSig,
    sig_decl_fn: *const fn (*!?, SigId) OptFnRef,
    sig_data_fn: *const fn (*!?, SigId) SigData,
    sig_return_fn: *const fn (*!?, SigId) TypeId,
    only_candidate_fn: *const fn (*!?, FileId, CallId) OptSigId,
    resolve_ident_sym_fn: *const fn (*!?, FileId, ExprId, Atom) OptSym,
    decls_of_fn: *const fn (*!?, Sym) []const FileDecl,
    resolved_type_fn: *const fn (*!?, TypeId) CheckedType,
    return_type_of_fn: *const fn (*!?, FileId, FnId) TypeId,
    infer_result_type_fn: *const fn (*!?, FileId, FnId, TypeId) TypeId,
    type_of_param_fn: *const fn (*!?, FileId, ParamId) TypeId,
    infer_param_type_fn: *const fn (*!?, FileId, ParamId, TypeId) TypeId,
    type_of_this_param_fn: *const fn (*!?, FileId, FnId) TypeId,
    infer_this_type_fn: *const fn (*!?, FileId, FnId) CheckedType,
    is_optional_call_sig_fn: *const fn (*!?, SigId) bool,
    function_class_fn: *const fn (*!?, FileId, FnId) OptClassId,
    class_sym_fn: *const fn (*!?, FileId, ClassId) Sym,
    local_type_params_fn: *const fn (*!?, Sym) []const TypeId,
    mapping_fn: *const fn (*!?, MapperId) []const TypePair,
    is_declared_among_fn: *const fn (*!?, TypeId, FileId, []const TypeParamId) bool,
    mapper_of_fn: *const fn (*!?, []const TypePair) MapperId,
    type_from_node_fn: *const fn (*!?, FileId, TypeNodeId) TypeId,
    type_param_fn: *const fn (*!?, FileId, TypeParamId) TypeId,
    instantiate_fn: *const fn (*!?, TypeId, MapperId) TypeId,
    compute_written_type_fn: *const fn (*!?, FileId, TypeNodeId) WrittenType,
    declared_type_fn: *const fn (*!?, Sym) TypeId,
    compiled_class_fn: *const fn (*!?, Sym) OptClassRef,
    file_trust_fn: *const fn (*!?, FileId) FileTrust,
    default_construct_base_fn: *const fn (*!?, SigId) BaseSigResult,
    class_and_side_fn: *const fn (*!?, FileId, FnId) OptMemberOwner,
    intern_written_params_fn: *const fn (*!?, []const WrittenParameter) []const WrittenParameter,
    intern_sig_params_fn: *const fn (*!?, []const SignatureParameter) []const SignatureParameter,
}

pub struct Queries {
    ctx: *!? = null,
    file: FileId = 0,
    vt: QueriesVTable,

    pub fn computeResolvedCall(*_, call: ExprId): CallTargetResult {
        const kind = _.vt.expr_kind_fn(_.ctx, _.file, call);
        const site: CallId = switch (kind) {
            .Call s => s,
            .New s => s,
            .TaggedTemplate s => s,
            else => return CallTargetResult{ None: {} },
        };
        const found = _.vt.resolved_signature_fn(_.ctx, _.file, call);
        if (found.sig == null) {
            if (found.ret == TYPE_UNRESOLVED) return CallTargetResult{ Err: .Unresolved };
            return CallTargetResult{ None: {} };
        }
        const signature = found.sig.?;
        const declaration = _.vt.sig_decl_fn(_.ctx, signature);
        const checked = _.vt.resolved_type_fn(_.ctx, found.ret);
        const is_construction = switch (kind) { .New _ => true, else => false };
        const called = _.skipOptionalCallClone(signature);
        let result = PositionTypes.unwritten(checked);
        switch (_.vt.sig_data_fn(_.ctx, called)) {
            .Decl d => {
                const declared = _.vt.fn_info_fn(_.ctx, d.file, d.func);
                if (!is_construction || isConstructSignature(declared.kind)) {
                    const written_mapper = _.explicitArgumentsMapper(d.file, d.func, site);
                    result = _.annotatedPosition(d.file, declared.ret, written_mapper, checked);
                }
            },
            .Construct d => {
                const cid = _.findConstructorClass(d.file, d.func) ?? 0;
                const cr = _.classResult(_.vt.class_sym_fn(_.ctx, d.file, cid));
                result = PositionTypes{ written: cr.written, checked: checked };
            },
            .DefaultConstruct d => {
                const cr = _.classResult(d.cls_sym);
                result = PositionTypes{ written: cr.written, checked: checked };
            },
            .Synth _, .WithReturn _ => {},
        }
        return CallTargetResult{ Some: CallTarget{ signature: signature, declaration: declaration, result: result } };
    }

    pub fn computeOnlyDeclarationCalled(*_, call: ExprId): FunctionRef? {
        const site: CallId = switch (_.vt.expr_kind_fn(_.ctx, _.file, call)) {
            .Call s => s,
            else => return null,
        };
        const callee = _.vt.call_callee_fn(_.ctx, _.file, site);
        if (func_ref := _.findFunctionNamedBy(callee)) return func_ref;
        const only_opt = _.vt.only_candidate_fn(_.ctx, _.file, site);
        if (only_opt == null) return null;
        return _.vt.sig_decl_fn(_.ctx, only_opt.?);
    }

    fn findFunctionNamedBy(*_, callee: ExprId): FunctionRef? {
        const name: Atom = switch (_.vt.expr_kind_fn(_.ctx, _.file, callee)) {
            .Ident n => n,
            else => return null,
        };
        const sym_opt = _.vt.resolve_ident_sym_fn(_.ctx, _.file, callee, name);
        if (sym_opt == null) return null;
        let only: FunctionRef? = null;
        for (entry of _.vt.decls_of_fn(_.ctx, sym_opt.?)) {
            switch (entry.decl) {
                .Fn func_id => {
                    if (only == null) {
                        only = FunctionRef{ file: entry.file, function: func_id };
                    } else {
                        return null;
                    }
                },
                .TypeOnly => {},
                .Other => return null,
            }
        }
        if (only == null) return null;
        const found = only.?;
        const info = _.vt.fn_info_fn(_.ctx, found.file, found.function);
        if (info.body != .None && !info.has_jsdoc_type) return found;
        return null;
    }

    pub fn computeWrittenParameters(*_, function: FunctionRef): []const WrittenParameter {
        const info = _.vt.fn_info_fn(_.ctx, function.file, function.function);
        let parameters = List<WrittenParameter>{};
        for (id of info.params) {
            const p = _.vt.param_info_fn(_.ctx, function.file, id);
            parameters.push(WrittenParameter{
                written: _.vt.compute_written_type_fn(_.ctx, function.file, p.ty),
                is_rest: (p.flags & FLAG_REST) != 0,
            });
        }
        return _.vt.intern_written_params_fn(_.ctx, parameters.slice());
    }

    pub fn computeSignature(*_, signature: SigId): SignatureShape {
        switch (_.vt.sig_data_fn(_.ctx, signature)) {
            .Decl d => {
                const outer = _.outerMapper(d.file, d.func, d.mapper);
                return _.declarationShape(d.file, d.func, outer, d.mapper, true);
            },
            .Construct d => {
                const outer = _.outerMapper(d.file, d.func, d.mapper);
                return _.declarationShape(d.file, d.func, outer, d.mapper, true);
            },
            .DefaultConstruct d => return _.defaultConstructorShape(signature, d.cls_sym),
            .Synth s => {
                let parameters = List<SignatureParameter>{};
                for (p of s.params) {
                    parameters.push(SignatureParameter{
                        types: PositionTypes.unwritten(_.vt.resolved_type_fn(_.ctx, p.ty)),
                        is_optional: p.optional,
                        is_rest: p.rest,
                    });
                }
                const ret_ty = _.vt.sig_return_fn(_.ctx, signature);
                const res = _.vt.resolved_type_fn(_.ctx, ret_ty);
                let this_type = UNTYPED;
                if (tty := s.this_ty) this_type = PositionTypes.unwritten(_.vt.resolved_type_fn(_.ctx, tty));
                return SignatureShape{
                    declaration: null,
                    this_type: this_type,
                    parameters: _.vt.intern_sig_params_fn(_.ctx, parameters.slice()),
                    result: PositionTypes.unwritten(res),
                    has_type_parameters: s.type_params.len > 0,
                };
            },
            .WithReturn w => {
                const shape = _.computeSignature(w.sig);
                if (_.skipOptionalCallClone(signature) == w.sig) return shape;
                return SignatureShape{
                    declaration: shape.declaration,
                    this_type: shape.this_type,
                    parameters: shape.parameters,
                    result: PositionTypes.unwritten(_.vt.resolved_type_fn(_.ctx, w.ret)),
                    has_type_parameters: shape.has_type_parameters,
                };
            },
        }
    }

    pub fn computeSignatureResult(*_, signature: SigId): CheckedType {
        switch (_.vt.sig_data_fn(_.ctx, signature)) {
            .Decl d => return _.declOrConstructResult(d.file, d.func, d.mapper),
            .Construct d => return _.declOrConstructResult(d.file, d.func, d.mapper),
            .DefaultConstruct d => return _.classInstanceType(d.cls_sym),
            .Synth _ => return _.vt.resolved_type_fn(_.ctx, _.vt.sig_return_fn(_.ctx, signature)),
            .WithReturn w => {
                if (_.skipOptionalCallClone(signature) == w.sig) return _.computeSignatureResult(w.sig);
                return _.vt.resolved_type_fn(_.ctx, w.ret);
            },
        }
    }

    fn declOrConstructResult(*_, file_id: FileId, func: FnId, mapper: MapperId): CheckedType {
        if (cls := _.findConstructorClass(file_id, func)) {
            return _.classInstanceType(_.vt.class_sym_fn(_.ctx, file_id, cls));
        }
        return _.checkedResult(file_id, func, mapper);
    }

    pub fn findFileOfSignature(signature: SigId): FileId? {
        switch (_.vt.sig_data_fn(_.ctx, signature)) {
            .Decl d => return d.file,
            .Construct d => return d.file,
            .DefaultConstruct d => {
                if (b := d.base) return _.findFileOfSignature(b);
                return null;
            },
            .Synth _ => return null,
            .WithReturn w => return _.findFileOfSignature(w.sig),
        }
    }

    fn checkedResult(*_, file_id: FileId, func: FnId, checked_mapper: MapperId): CheckedType {
        const raw = _.vt.return_type_of_fn(_.ctx, file_id, func);
        const declared = switch (_.vt.resolved_type_fn(_.ctx, raw)) {
            .Ok ty => ty,
            .Err reason => return CheckedType{ Err: reason },
        };
        const inferred = _.vt.infer_result_type_fn(_.ctx, file_id, func, declared);
        return _.instantiateSignatureType(inferred, checked_mapper);
    }

    pub fn computeFunctionSignature(*_, function: FunctionRef): SignatureShape {
        return _.declarationShape(function.file, function.function, MAPPER_IDENTITY, MAPPER_IDENTITY, false);
    }

    pub fn computeFunctionResult(*_, function: FunctionRef): CheckedType {
        return _.checkedResult(function.file, function.function, MAPPER_IDENTITY);
    }

    fn skipOptionalCallClone(signature: SigId): SigId {
        switch (_.vt.sig_data_fn(_.ctx, signature)) {
            .WithReturn w => {
                if (w.ret == TYPE_UNRESOLVED && _.vt.is_optional_call_sig_fn(_.ctx, w.sig)) return w.sig;
                return signature;
            },
            else => return signature,
        }
    }

    fn findConstructorClass(file_id: FileId, func: FnId): ClassId? {
        if (_.vt.fn_info_fn(_.ctx, file_id, func).kind != .Constructor) return null;
        return _.vt.function_class_fn(_.ctx, file_id, func);
    }

    fn outerMapper(file_id: FileId, func: FnId, mapper: MapperId): MapperId {
        if (mapper == MAPPER_IDENTITY) return mapper;
        const own_params = _.vt.fn_info_fn(_.ctx, file_id, func).type_params;
        let empty_tp: [0]TypeId = undefined;
        let class_params: []const TypeId = empty_tp[0..0];
        if (cls := _.findConstructorClass(file_id, func)) {
            class_params = _.vt.local_type_params_fn(_.ctx, _.vt.class_sym_fn(_.ctx, file_id, cls));
        }
        let pairs = List<TypePair>{};
        for (pair of _.vt.mapping_fn(_.ctx, mapper)) {
            if (_.vt.is_declared_among_fn(_.ctx, pair.param, file_id, own_params)) continue;
            if (containsTypeId(class_params, pair.param)) continue;
            if (promisesNothing(pair.arg)) continue;
            pairs.push(pair);
        }
        return _.vt.mapper_of_fn(_.ctx, pairs.slice());
    }

    fn explicitArgumentsMapper(*_, file_id: FileId, func: FnId, site: CallId): MapperId {
        const arguments = _.vt.call_type_args_fn(_.ctx, _.file, site);
        if (arguments.len == 0) return MAPPER_IDENTITY;
        const parameters = _.vt.fn_info_fn(_.ctx, file_id, func).type_params;
        let pairs = List<TypePair>{};
        const count = if (parameters.len < arguments.len) parameters.len else arguments.len;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const wt = _.vt.compute_written_type_fn(_.ctx, _.file, arguments[i]);
            if (form := wt.written()) {
                if (form == _.vt.type_from_node_fn(_.ctx, _.file, arguments[i])) {
                    pairs.push(TypePair{ param: _.vt.type_param_fn(_.ctx, file_id, parameters[i]), arg: form });
                }
            }
        }
        return _.vt.mapper_of_fn(_.ctx, pairs.slice());
    }

    fn instantiateSignatureType(*_, declared: TypeId, mapper: MapperId): CheckedType {
        const resolved = switch (_.vt.resolved_type_fn(_.ctx, declared)) {
            .Ok ty => ty,
            .Err reason => return CheckedType{ Err: reason },
        };
        const ty = _.vt.instantiate_fn(_.ctx, resolved, mapper);
        if (ty == resolved) return CheckedType{ Ok: ty };
        return _.vt.resolved_type_fn(_.ctx, ty);
    }

    fn annotatedPosition(*_, file_id: FileId, node: TypeNodeId, written_mapper: MapperId, checked: CheckedType): PositionTypes {
        const raw_written = _.vt.compute_written_type_fn(_.ctx, file_id, node);
        const written = switch (raw_written) {
            .Written ty => WrittenType.fromResult(_.instantiateSignatureType(ty, written_mapper)),
            .Unwritten => WrittenType{ Unwritten: {} },
            .GaveUp reason => WrittenType{ GaveUp: reason },
        };
        return PositionTypes{ written: written, checked: checked };
    }

    fn classInstanceType(*_, sym: Sym): CheckedType {
        return _.vt.resolved_type_fn(_.ctx, _.vt.declared_type_fn(_.ctx, sym));
    }

    fn classResult(*_, sym: Sym): PositionTypes {
        const checked = _.classInstanceType(sym);
        let is_trusted = false;
        if (found := _.vt.compiled_class_fn(_.ctx, sym)) {
            is_trusted = _.vt.file_trust_fn(_.ctx, found.file) == .Trusted;
        }
        const written = if (is_trusted) WrittenType.fromResult(checked) else WrittenType{ Unwritten: {} };
        return PositionTypes{ written: written, checked: checked };
    }

    fn defaultConstructorShape(*_, signature: SigId, sym: Sym): SignatureShape {
        const result = _.classResult(sym);
        const base = _.vt.default_construct_base_fn(_.ctx, signature);
        let empty_params: [0]SignatureParameter = undefined;
        let single_err: [1]SignatureParameter = undefined;
        let parameters: []const SignatureParameter = empty_params[0..0];
        switch (base) {
            .Ok opt_base => {
                if (b := opt_base) {
                    parameters = _.computeSignature(b).parameters;
                } else {
                    parameters = _.vt.intern_sig_params_fn(_.ctx, empty_params[0..0]);
                }
            },
            .Err reason => {
                single_err[0] = SignatureParameter{
                    types: PositionTypes.unwritten(CheckedType{ Err: reason }),
                    is_optional: false,
                    is_rest: true,
                };
                parameters = _.vt.intern_sig_params_fn(_.ctx, single_err[0..1]);
            },
        }
        return SignatureShape{
            declaration: null,
            this_type: PositionTypes.unwritten(result.checked),
            parameters: parameters,
            result: result,
            has_type_parameters: _.vt.local_type_params_fn(_.ctx, sym).len > 0,
        };
    }

    fn declarationShape(*_, file_id: FileId, func: FnId, written_mapper: MapperId, checked_mapper: MapperId, infers_result: bool): SignatureShape {
        const info = _.vt.fn_info_fn(_.ctx, file_id, func);
        const ctor_cls = _.findConstructorClass(file_id, func);
        const parameters = _.signatureParameters(file_id, func, written_mapper, checked_mapper);
        const this_type = _.signatureThisType(file_id, func, written_mapper, checked_mapper);
        let result = UNTYPED;
        let has_class_tp = false;
        if (cls := ctor_cls) {
            result = _.classResult(_.vt.class_sym_fn(_.ctx, file_id, cls));
            has_class_tp = _.vt.class_has_type_params_fn(_.ctx, file_id, cls);
        } else {
            const unasked = CheckedType{ Err: .Unresolved };
            const pos = _.annotatedPosition(file_id, info.ret, written_mapper, unasked);
            if (infers_result || !pos.written.isUnwritten()) {
                result = PositionTypes{ written: pos.written, checked: _.checkedResult(file_id, func, checked_mapper) };
            } else {
                result = pos;
            }
        }
        return SignatureShape{
            declaration: FunctionRef{ file: file_id, function: func },
            this_type: this_type,
            parameters: parameters,
            result: result,
            has_type_parameters: info.type_params.len > 0 || has_class_tp,
        };
    }

    fn signatureParameters(*_, file_id: FileId, func: FnId, written_mapper: MapperId, checked_mapper: MapperId): []const SignatureParameter {
        const info = _.vt.fn_info_fn(_.ctx, file_id, func);
        let parameters = List<SignatureParameter>{};
        for (id of info.params) {
            const p = _.vt.param_info_fn(_.ctx, file_id, id);
            const raw = _.vt.type_of_param_fn(_.ctx, file_id, id);
            const checked: CheckedType = switch (_.vt.resolved_type_fn(_.ctx, raw)) {
                .Ok decl_ty => _.instantiateSignatureType(_.vt.infer_param_type_fn(_.ctx, file_id, id, decl_ty), checked_mapper),
                .Err reason => CheckedType{ Err: reason },
            };
            parameters.push(SignatureParameter{
                types: _.annotatedPosition(file_id, p.ty, written_mapper, checked),
                is_optional: (p.flags & FLAG_OPTIONAL) != 0 || p.has_default,
                is_rest: (p.flags & FLAG_REST) != 0,
            });
        }
        return _.vt.intern_sig_params_fn(_.ctx, parameters.slice());
    }

    fn signatureThisType(*_, file_id: FileId, func: FnId, written_mapper: MapperId, checked_mapper: MapperId): PositionTypes {
        const info = _.vt.fn_info_fn(_.ctx, file_id, func);
        if (info.this_param != PARAM_NONE) {
            const declared = _.vt.type_of_this_param_fn(_.ctx, file_id, func);
            const checked = _.instantiateSignatureType(declared, checked_mapper);
            const tp_info = _.vt.param_info_fn(_.ctx, file_id, info.this_param);
            return _.annotatedPosition(file_id, tp_info.ty, written_mapper, checked);
        }
        const owner_opt = _.vt.class_and_side_fn(_.ctx, file_id, func);
        if (owner_opt == null) {
            return PositionTypes.unwritten(_.vt.infer_this_type_fn(_.ctx, file_id, func));
        }
        const owner = owner_opt.?;
        if (owner.side == .Static) return UNTYPED;
        return switch (info.kind) {
            .Method, .Getter, .Setter, .Constructor => PositionTypes.unwritten(_.classInstanceType(_.vt.class_sym_fn(_.ctx, file_id, owner.cls))),
            else => UNTYPED,
        };
    }
}

fn containsTypeId(slice: []const TypeId, target: TypeId): bool {
    for (item of slice) {
        if (item == target) return true;
    }
    return false;
}
