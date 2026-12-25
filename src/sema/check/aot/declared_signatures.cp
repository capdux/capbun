// Source: bun-v1.5.0 src/sema/check/aot/declared_signatures.rs | Eco: standalone
//! Pairs written functions/methods with signatures from their own `.d.ts` declaration file.

pub type FnId = u32; pub type PatId = u32; pub type ParamId = u32;
pub type FileId = u32; pub type Sym = u32; pub type SigId = u32;
pub type TypeId = u32; pub type Atom = u32; pub type MapperId = u32;

pub const FN_NONE: FnId = 0xFFFF_FFFF;
pub const TYPE_ANY: TypeId = 1; pub const TYPE_UNKNOWN: TypeId = 2; pub const TYPE_UNDEFINED: TypeId = 3;
pub const SYM_FLAG_VALUE: u32 = 1 << 0; pub const PROP_FLAG_METHOD: u32 = 1 << 0;
pub const KNOWN_OWN_DECLARATION: Atom = 1;

pub enum ResolutionMode: u8 { None, Import, Require }
pub enum SignatureKind: u8 { Call, Construct }
pub enum QueryLimit: u8 { DeclaredSignatureDepth }
pub union(enum) PatParent { Param: ParamId, Other }

pub struct SigParam { ty: TypeId, optional: bool, is_rest: bool }
pub struct ExportEntry { name: Atom, sym: Sym }
pub struct PropInfo { name: Atom, flags: u32, prop_id: u32 }
pub struct CounterpartProp { prop: PropInfo, mapper: MapperId }
pub struct MembersInfo { props: []const PropInfo, mapper: MapperId }
pub struct SigDecl { file: FileId, function: FnId }
pub struct SigEntry { function: FnId, sigs: []const SigId }

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    ~init() { if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len = 0; _.cap = 0; }
}

pub struct DeclaredSignatures {
    entries: VecBuf<SigEntry> = VecBuf<SigEntry>{},
    fn get(function: FnId): ([]const SigId)? {
        for (entry of _.entries.slice()) { if (entry.function == function) return entry.sigs; }
        return null;
    }
    fn insertIfAbsent(*_, function: FnId, sigs: []const SigId) {
        if (_.get(function) == null) _.entries.push(SigEntry{ function: function, sigs: sigs });
    }
}

pub struct DeclaredSigQueries {
    ctx: *!? = null, file: FileId = 0, memo_ready: bool = false,
    memo_sigs: DeclaredSignatures = DeclaredSignatures{},
    pat_parent_fn: *const fn (*!?, PatId) PatParent,
    param_fn_fn: *const fn (*!?, ParamId) FnId,
    param_position_fn: *const fn (*!?, FnId, ParamId) usize?,
    erased_sig_fn: *const fn (*!?, SigId) SigId,
    sig_params_fn: *const fn (*!?, SigId) []const SigParam,
    has_type_variables_fn: *const fn (*!?, TypeId) bool,
    union_types_fn: *const fn (*!?, []const TypeId) TypeId,
    find_import_fn: *const fn (*!?, FileId, Atom, ResolutionMode) FileId?,
    file_symbol_fn: *const fn (*!?, FileId) Sym,
    exports_of_module_fn: *const fn (*!?, Sym) []const ExportEntry,
    resolve_alias_fn: *const fn (*!?, Sym) Sym?,
    sym_flags_fn: *const fn (*!?, Sym) u32,
    type_of_symbol_fn: *const fn (*!?, Sym) TypeId,
    limit_fn: *const fn (*!?, QueryLimit) u64,
    note_walk_ended_fn: *const fn (*!?, QueryLimit) void,
    is_stack_low_fn: *const fn (*!?) bool,
    is_any_fn: *const fn (*!?, TypeId) bool,
    signatures_fn: *const fn (*!?, TypeId, SignatureKind) []const SigId,
    sig_decl_fn: *const fn (*!?, SigId) SigDecl?,
    sig_return_fn: *const fn (*!?, SigId) TypeId,
    members_fn: *const fn (*!?, TypeId) MembersInfo?,
    get_property_fn: *const fn (*!?, TypeId, Atom) CounterpartProp?,
    type_of_prop_fn: *const fn (*!?, PropInfo, MapperId) TypeId,

    fn find_declared_parameter_type(*_, name: PatId): TypeId {
        const parameter = switch (_.pat_parent_fn(_.ctx, name)) {
            .Param p => p,
            .Other => return TYPE_ANY,
        };
        const function = _.param_fn_fn(_.ctx, parameter);
        if (function == FN_NONE) return TYPE_ANY;
        const idx_opt = _.param_position_fn(_.ctx, function, parameter);
        if (idx_opt == null) return TYPE_ANY;
        const index = idx_opt.?;
        _.ensure_declared_signatures();
        const sigs_opt = _.memo_sigs.get(function);
        if (sigs_opt == null) return TYPE_ANY;
        let parts = VecBuf<TypeId>{};
        for (raw_sig of sigs_opt.?) {
            const sig = _.erased_sig_fn(_.ctx, raw_sig);
            const params = _.sig_params_fn(_.ctx, sig);
            if (index >= params.len || params[index].is_rest) return TYPE_ANY;
            const param = params[index];
            if (_.has_type_variables_fn(_.ctx, param.ty)) return TYPE_ANY;
            parts.push(param.ty);
            if (param.optional) parts.push(TYPE_UNDEFINED);
        }
        const merged = _.union_types_fn(_.ctx, parts.slice());
        return if (merged == TYPE_UNKNOWN) TYPE_ANY else merged;
    }

    fn ensure_declared_signatures(*_) {
        if (_.memo_ready) return;
        let sigs = DeclaredSignatures{};
        if (declaration := _.find_own_declaration()) _.pair_exports(declaration, *sigs);
        _.memo_sigs = move sigs;
        _.memo_ready = true;
    }

    fn find_own_declaration(): FileId? {
        return _.find_import_fn(_.ctx, _.file, KNOWN_OWN_DECLARATION, .None);
    }

    fn pair_exports(*_, declaration: FileId, signatures: *DeclaredSignatures) {
        const written_mod = _.file_symbol_fn(_.ctx, _.file);
        const declared_mod = _.file_symbol_fn(_.ctx, declaration);
        const declared_exports = _.exports_of_module_fn(_.ctx, declared_mod);
        for (entry of _.exports_of_module_fn(_.ctx, written_mod)) {
            let found_decl: Sym? = null;
            for (d_entry of declared_exports) { if (d_entry.name == entry.name) { found_decl = d_entry.sym; break; } }
            if (found_decl == null) continue;
            const written_val = _.find_exported_value(entry.sym);
            const declared_val = _.find_exported_value(found_decl.?);
            if (written_val == null || declared_val == null) continue;
            const written_ty = _.type_of_symbol_fn(_.ctx, written_val.?);
            const declared_ty = _.type_of_symbol_fn(_.ctx, declared_val.?);
            _.pair_types(written_ty, declared_ty, 0, signatures);
        }
    }

    fn find_exported_value(export_sym: Sym): Sym? {
        const value_opt = _.resolve_alias_fn(_.ctx, export_sym);
        if (value_opt == null) return null;
        const value = value_opt.?;
        return if ((_.sym_flags_fn(_.ctx, value) & SYM_FLAG_VALUE) != 0) value else null;
    }

    fn pair_types(*_, written: TypeId, declared: TypeId, depth: u32, signatures: *DeclaredSignatures) {
        if ((depth as u64) >= _.limit_fn(_.ctx, .DeclaredSignatureDepth)) {
            _.note_walk_ended_fn(_.ctx, .DeclaredSignatureDepth);
            return;
        }
        if (_.is_stack_low_fn(_.ctx) || _.is_any_fn(_.ctx, written) || _.is_any_fn(_.ctx, declared)) return;
        const kinds: [2]SignatureKind = [.Call, .Construct];
        for (kind of kinds) {
            const w_sigs = _.signatures_fn(_.ctx, written, kind);
            if (w_sigs.len != 1) continue;
            const w_sig = w_sigs[0];
            const d_sigs = _.signatures_fn(_.ctx, declared, kind);
            if (d_sigs.len == 0) continue;
            if (decl := _.sig_decl_fn(_.ctx, w_sig)) {
                if (decl.file == _.file) signatures.insertIfAbsent(decl.function, d_sigs);
            }
            if (kind == .Construct) {
                _.pair_types(_.sig_return_fn(_.ctx, w_sig), _.sig_return_fn(_.ctx, d_sigs[0]), depth + 1, signatures);
            }
        }
        const members_opt = _.members_fn(_.ctx, written);
        if (members_opt == null) return;
        const members = members_opt.?;
        for (method of members.props) {
            if ((method.flags & PROP_FLAG_METHOD) == 0) continue;
            const cp_opt = _.get_property_fn(_.ctx, declared, method.name);
            if (cp_opt == null) continue;
            const counterpart = cp_opt.?;
            const w_ty = _.type_of_prop_fn(_.ctx, method, members.mapper);
            const d_ty = _.type_of_prop_fn(_.ctx, counterpart.prop, counterpart.mapper);
            _.pair_types(w_ty, d_ty, depth + 1, signatures);
        }
    }
}
