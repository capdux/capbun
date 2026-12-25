// Source: bun-v1.5.0 src/sema/check/aot/type_relations.rs | Eco: standalone
//! AOT type-relation queries: signature declarations, overload resolution,
//! declared class/interface base types, and object member presence.

pub type FileId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type SymbolId = u32;
pub type SigId = u32;
pub type TypeId = u32;
pub type MemberName = u32;
pub type MapperId = u32;

pub const SYMBOL_NONE: SymbolId = 0xFFFF_FFFF;
pub const PROP_FLAG_OPTIONAL: u32 = 1 << 0;
pub err GaveUp { Unresolved, Cycle, Budget }

pub struct Sym { file: FileId = 0, id: SymbolId = 0, fn eql(other: Sym): bool { return _.file == other.file && _.id == other.id; } }
pub struct FunctionRef { file: FileId = 0, function: FnId = 0, fn eql(other: FunctionRef): bool { return _.file == other.file && _.function == other.function; } }
pub struct ClassRef { file: FileId = 0, cls: ClassId = 0 }
pub struct MemberPresence { name: MemberName = 0, is_optional: bool = false }
pub struct PropInfo { name: MemberName = 0, flags: u32 = 0 }
pub struct FunctionSignatures { declared: []const SigId = [], mapper: MapperId = 0 }
pub enum DeclKind: u8 { Fn, Member, Other }
pub struct DeclEntry { file: FileId = 0, kind: DeclKind = .Other, id: u32 = 0 }

pub struct SmallTypeVec {
    inline_val: TypeId = 0, heap_ptr: ([*]TypeId!)? = null, len_val: usize = 0, cap_val: usize = 0,

    static fn init(): SmallTypeVec { return SmallTypeVec{}; }

    fn slice(): []const TypeId {
        if (p := _.heap_ptr) return unsafe { p[0.._.len_val] };
        if (_.len_val == 1) { const p: *const TypeId! = unsafe { &_.inline_val }; return unsafe { p[0..1] }; }
        return [];
    }

    fn push(*_, ty: TypeId) {
        if (_.cap_val == 0 && _.len_val == 0) { _.inline_val = ty; _.len_val = 1; return; }
        if (_.cap_val == 0) {
            unsafe {
                let mem = std.heap.c_allocator.alloc(TypeId, 4) catch @panic("OOM");
                mem[0] = _.inline_val; _.heap_ptr = mem.ptr; _.cap_val = mem.len;
            }
        } else if (_.len_val == _.cap_val) {
            unsafe {
                const mem = std.heap.c_allocator.realloc(_.heap_ptr.?[0.._.cap_val], _.cap_val * 2) catch @panic("OOM");
                _.heap_ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { _.heap_ptr.?[_.len_val] = ty; }
        _.len_val += 1;
    }

    ~init() { if (p := _.heap_ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } _.heap_ptr = null; _.len_val = 0; _.cap_val = 0; } }
}

pub const SigDeclFn = *const fn (*!?, SigId) FunctionRef?;
pub const SymOfFn = *const fn (*!?, FunctionRef) Sym?;
pub const InstantiateSigFn = *const fn (*!?, SigId, MapperId) SigId;
pub const TypeShapeFnSigsFn = *const fn (*!?, TypeId) FunctionSignatures?;
pub const HasBodyFn = *const fn (*!?, FileId, FnId) bool;
pub const MemberFuncFn = *const fn (*!?, FileId, u32) FnId?;
pub const DeclsOfFn = *const fn (*!?, Sym) []const DeclEntry;
pub const ClassSymbolFn = *const fn (*!?, ClassRef) SymbolId;
pub const DeclaredTypeFn = *const fn (*!?, Sym) TypeId;
pub const BaseTypesFn = *const fn (*!?, Sym) []const TypeId;
pub const ResolveObjFn = *const fn (*!?, TypeId) TypeId;
pub const ResolvedFn = *const fn (*!?, TypeId) TypeId ! GaveUp;
pub const MembersPropsFn = *const fn (*!?, TypeId) ([]const PropInfo)?;
pub const AllocListFn = *const fn (*!?, []const MemberPresence) []const MemberPresence;

pub struct Queries {
    ctx: *!? = null, sig_decl_fn: SigDeclFn? = null, sym_of_fn: SymOfFn? = null,
    instantiate_sig_fn: InstantiateSigFn? = null, type_shape_fn_sigs_fn: TypeShapeFnSigsFn? = null,
    has_body_fn: HasBodyFn? = null, member_func_fn: MemberFuncFn? = null, decls_of_fn: DeclsOfFn? = null,
    class_symbol_fn: ClassSymbolFn? = null, declared_type_fn: DeclaredTypeFn? = null,
    base_types_fn: BaseTypesFn? = null, resolve_obj_fn: ResolveObjFn? = null,
    resolved_fn: ResolvedFn? = null, members_props_fn: MembersPropsFn? = null, alloc_list_fn: AllocListFn? = null,

    fn signatureDeclaration(sig: SigId): FunctionRef? { if (f := _.sig_decl_fn) return f(_.ctx, sig); return null; }
    fn symbolOfFunction(func: FunctionRef): Sym? { if (f := _.sym_of_fn) return f(_.ctx, func); return null; }

    fn firstOverload(signatures: []const SigId): FunctionRef? {
        if (signatures.len == 0) return null;
        const first = _.signatureDeclaration(signatures[0]) ?? return null;
        const symbol = _.symbolOfFunction(first) ?? return null;
        for (other of signatures[1..]) {
            const o_ref = _.signatureDeclaration(other) ?? return null;
            const o_sym = _.symbolOfFunction(o_ref) ?? return null;
            if (!o_sym.eql(symbol)) return null;
        }
        return first;
    }

    fn declarationOfSignatures(signatures: []const SigId): FunctionRef? { return if (signatures.len == 1) _.signatureDeclaration(signatures[0]) else _.firstOverload(signatures); }
    fn onlySignature(*_, signatures: FunctionSignatures): SigId? {
        if (signatures.declared.len != 1) return null;
        if (f := _.instantiate_sig_fn) return f(_.ctx, signatures.declared[0], signatures.mapper);
        return signatures.declared[0];
    }
    fn areFunctionsOfOneDeclaration(*_, one: TypeId, other: TypeId): bool {
        const f = _.type_shape_fn_sigs_fn ?? return false;
        const s1 = f(_.ctx, one) ?? return false;
        const s2 = f(_.ctx, other) ?? return false;
        const d1 = _.declarationOfSignatures(s1.declared) ?? return false;
        const d2 = _.declarationOfSignatures(s2.declared) ?? return false;
        return d1.eql(d2);
    }
    fn functionOfDecl(entry: DeclEntry): FnId? {
        if (entry.kind == .Fn) return entry.id;
        if (entry.kind == .Member) { if (f := _.member_func_fn) return f(_.ctx, entry.file, entry.id); }
        return null;
    }

    fn overloadImplementation(overload: FunctionRef): FunctionRef? {
        const has_body = _.has_body_fn ?? return null;
        if (has_body(_.ctx, overload.file, overload.function)) return null;
        const symbol = _.symbolOfFunction(overload) ?? return null;
        const decls_fn = _.decls_of_fn ?? return null;
        let found: FunctionRef? = null;
        for (entry of decls_fn(_.ctx, symbol)) {
            const func = _.functionOfDecl(entry) ?? continue;
            if (!has_body(_.ctx, entry.file, func)) continue;
            if (found != null) return null;
            found = FunctionRef{ file: entry.file, function: func };
        }
        return found;
    }

    fn declaredClassType(*_, cls_ref: ClassRef): TypeId ! GaveUp {
        const cs_fn = _.class_symbol_fn ?? return error.Unresolved;
        const sym_id = cs_fn(_.ctx, cls_ref);
        if (sym_id == SYMBOL_NONE) return error.Unresolved;
        const dt_fn = _.declared_type_fn ?? return error.Unresolved;
        const res_fn = _.resolved_fn ?? return error.Unresolved;
        return res_fn(_.ctx, dt_fn(_.ctx, Sym{ file: cls_ref.file, id: sym_id }));
    }

    fn baseTypesOfClass(*_, cls_ref: ClassRef): SmallTypeVec ! GaveUp {
        const cs_fn = _.class_symbol_fn ?? return error.Unresolved;
        const sym_id = cs_fn(_.ctx, cls_ref);
        if (sym_id == SYMBOL_NONE) return error.Unresolved;
        return _.declaredBaseTypes(Sym{ file: cls_ref.file, id: sym_id });
    }

    fn declaredBaseTypes(*_, iface: Sym): SmallTypeVec ! GaveUp {
        const bt_fn = _.base_types_fn ?? return error.Unresolved;
        const res_fn = _.resolved_fn ?? return error.Unresolved;
        let out = SmallTypeVec.init();
        for (base of bt_fn(_.ctx, iface)) out.push(res_fn(_.ctx, base)?);
        return move out;
    }

    fn memberPresence(*_, object_type: TypeId): ([]const MemberPresence) ! GaveUp {
        const ro_fn = _.resolve_obj_fn ?? return error.Unresolved;
        const res_fn = _.resolved_fn ?? return error.Unresolved;
        const ty = res_fn(_.ctx, ro_fn(_.ctx, object_type))?;
        const mp_fn = _.members_props_fn ?? return [];
        const props = mp_fn(_.ctx, ty) ?? return [];
        if (props.len == 0) return [];
        const alloc_fn = _.alloc_list_fn ?? return [];
        unsafe {
            let buf = std.heap.c_allocator.alloc(MemberPresence, props.len) catch @panic("OOM");
            defer std.heap.c_allocator.free(buf);
            let i: usize = 0;
            while (i < props.len) : (i += 1) {
                buf[i] = MemberPresence{ name: props[i].name, is_optional: (props[i].flags & PROP_FLAG_OPTIONAL) != 0 };
            }
            return alloc_fn(_.ctx, buf);
        }
    }
}
