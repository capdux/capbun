// Source: bun-v1.5.0 src/sema/check/errors_implicit.rs | Eco: standalone

pub type FileId = u32;
pub type FnId = u32;
pub type MemberId = u32;
pub type ClassId = u32;
pub type ExprId = u32;
pub type PropId = u32;
pub type ParamId = u32;
pub type NodeId = u32;
pub type Atom = u32;
pub type ScopeId = u32;
pub type TypeId = u32;
pub type SymId = u64;

pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const TYPE_ID_ANY: TypeId = 1;
pub const FLAG_AMBIENT: u32 = 1 << 0;
pub const FLAG_PRIVATE: u32 = 1 << 1;
pub const FLAG_REPARSED: u32 = 1 << 2;
pub const SYM_FLAG_TYPE: u32 = 1 << 3;

pub enum FileKind: u8 { Source = 0, Declaration = 1 }
pub enum FnKind: u8 { Decl = 0, Method = 1, Getter = 2, Setter = 3, ConstructSignature = 4, CallSignature = 5, IndexSignature = 6, FunctionType = 7 }
pub enum FnBody: u8 { None = 0, Block = 1, Expr = 2 }
pub enum PropKeyKind: u8 { Named = 0, Private = 1, Computed = 2 }
pub union(enum) PatKind { Ident: Atom, Other: void }
pub union(enum) FnOwner { Member: MemberId, Expr: ExprId, Stmt: u32, None: void }
pub union(enum) MemberOwner { Class: ClassId, Interface: u32, None: void }
pub union(enum) Parent { Prop: PropId, Other: void }
pub union(enum) Arg { Sym: SymId, Bytes: []const u8, Type: TypeId, Atom: Atom }

pub struct SpanLoc { file: FileId, start: u32, end: u32 }
pub struct Range { start: u32, end: u32 }
pub struct SiblingAccessor { file: FileId, func: FnId }
pub type SiblingAccessorOpt = SiblingAccessor?;
pub struct FnDecl { kind: FnKind = .Decl, body: FnBody = .None, has_ret: bool = false, flags: u32 = 0, name: Atom = ID_NONE, has_setter_type_ann: bool = false }
pub struct MemberDecl { flags: u32 = 0, key_kind: PropKeyKind = .Named, loc_end: u32 = 0, name_pos: u32 = 0 }

pub const BoolFileFn = *const fn (*!?, FileId) bool;
pub const FileKindFn = *const fn (*!?, FileId) FileKind;
pub const U32BytesFn = *const fn (*!?, u32) []const u8;
pub const FnDeclFn = *const fn (*!?, FileId, FnId) FnDecl;
pub const FnOwnerFn = *const fn (*!?, FileId, FnId) FnOwner;
pub const MemberDeclFn = *const fn (*!?, FileId, MemberId) MemberDecl;
pub const MemberOwnerFn = *const fn (*!?, FileId, MemberId) MemberOwner;
pub const FileU32Fn = *const fn (*!?, FileId) u32;
pub const FileU32ToU32Fn = *const fn (*!?, FileId, u32) u32;
pub const ParentExprFn = *const fn (*!?, FileId, ExprId) Parent;
pub const SiblingFn = *const fn (*!?, FileId, FnId, FnKind) SiblingAccessorOpt;
pub const RangeFn = *const fn (*!?, FileId, FnId) Range;
pub const SymMemberFn = *const fn (*!?, FileId, MemberId) SymId;
pub const BoolFileU32Fn = *const fn (*!?, FileId, u32) bool;
pub const DeclNameStrFn = *const fn (*!?, FileId, NodeId) []const u8;
pub const ParamPatKindFn = *const fn (*!?, FileId, ParamId) PatKind;
pub const ResolveTypeFn = *const fn (*!?, FileId, ScopeId, Atom, u32) bool;
pub const ErrorAtFn = *const fn (*!?, SpanLoc, u32, []const Arg) void;

pub const TYPE_NODE_KEYWORDS: [12][]const u8 = [
    "any", "unknown", "number", "bigint", "object", "boolean",
    "string", "symbol", "void", "undefined", "never", "intrinsic",
];

pub struct ImplicitAnyChecker {
    ctx: *!? = null,
    no_implicit_any: BoolFileFn, file_kind: FileKindFn, file_text: U32BytesFn,
    fn_decl: FnDeclFn, fn_owner: FnOwnerFn, fn_scope: FileU32ToU32Fn,
    member_decl: MemberDeclFn, member_owner: MemberOwnerFn, member_count: FileU32Fn,
    class_flags: FileU32ToU32Fn, parent_of_expr: ParentExprFn, prop_pos: FileU32ToU32Fn,
    sibling_accessor: SiblingFn, end_of_name_at: FileU32ToU32Fn, end_of_member_name: FileU32ToU32Fn,
    end_of_fn: FileU32ToU32Fn, error_range_of_fn: RangeFn, symbol_of_member: SymMemberFn,
    fn_name_node: FileU32ToU32Fn, member_name_node: FileU32ToU32Fn, is_missing_node: BoolFileU32Fn,
    declaration_name_to_string: DeclNameStrFn, param_fn: FileU32ToU32Fn, param_pat_kind: ParamPatKindFn,
    atom_bytes: U32BytesFn, resolve_name: ResolveTypeFn, error_at: ErrorAtFn,

    fn check_signature_implicitly_any(*_, file: FileId, func: FnId) {
        if (!_.no_implicit_any(_.ctx, file)) return;
        const decl = _.fn_decl(_.ctx, file, func);
        const owner = _.fn_owner(_.ctx, file, func);
        const is_priv_amb = _.is_private_within_ambient(file, func);
        if (decl.kind == .Getter || decl.kind == .Setter) {
            if (is_priv_amb || !_.accessor_has_no_type_source(file, func)) return;
            const opt_start = _.start_of_accessor_name(file, func);
            let start: u32 = 0;
            if (s := opt_start) start = s else return;
            let code: u32 = 7033;
            let tell = true;
            if (decl.kind == .Setter) {
                code = 7032;
                if (sib := _.sibling_accessor(_.ctx, file, func, .Getter)) tell = _.accessor_has_no_type_source(sib.file, sib.func);
            } else {
                if (sib := _.sibling_accessor(_.ctx, file, func, .Setter)) {
                    tell = _.accessor_has_no_type_source(sib.file, sib.func) && _.is_private_within_ambient(sib.file, sib.func);
                }
            }
            if (tell) {
                const end = _.end_of_name_at(_.ctx, file, start);
                let arg = Arg{ Bytes: _.file_text(_.ctx, file)[start..end] };
                switch (owner) { .Member m => arg = Arg{ Sym: _.symbol_of_member(_.ctx, file, m) }, else => {} }
                const args: [1]Arg = [arg];
                _.error_at(_.ctx, SpanLoc{ file: file, start: start, end: end }, code, args[0..1]);
            }
            return;
        }
        if (decl.has_ret || decl.body != .None) return;
        const fn_range = _.error_range_of_fn(_.ctx, file, func);
        const start = fn_range.start;
        const empty_args: [0]Arg = undefined;
        switch (decl.kind) {
            .ConstructSignature => _.error_at(_.ctx, SpanLoc{ file: file, start: start, end: _.end_of_fn(_.ctx, file, func) }, 7013, empty_args[0..0]),
            .CallSignature => _.error_at(_.ctx, SpanLoc{ file: file, start: start, end: _.end_of_fn(_.ctx, file, func) }, 7020, empty_args[0..0]),
            .IndexSignature => _.error_at(_.ctx, SpanLoc{ file: file, start: start, end: _.end_of_fn(_.ctx, file, func) }, 7062, empty_args[0..0]),
            .Method => {
                switch (owner) { .Expr => { return; }, else => {} }
                if (!is_priv_amb) _.report_decl_or_method(file, func, decl, owner, fn_range);
            },
            .Decl => { if (!is_priv_amb) _.report_decl_or_method(file, func, decl, owner, fn_range); },
            else => {},
        }
    }

    fn report_decl_or_method(*_, file: FileId, func: FnId, decl: FnDecl, owner: FnOwner, fn_range: Range) {
        const start = fn_range.start;
        const name_node = _.fn_name_node(_.ctx, file, func);
        let is_non_class_member = false;
        let member_id: MemberId = ID_NONE;
        switch (owner) {
            .Member m => {
                member_id = m;
                switch (_.member_owner(_.ctx, file, m)) { .Class => {}, else => is_non_class_member = true }
            },
            else => {},
        }
        let end = start;
        if (is_non_class_member) {
            end = _.member_decl(_.ctx, file, member_id).loc_end;
        } else if (_.is_missing_node(_.ctx, file, name_node)) {
            end = start;
        } else if ((decl.flags & FLAG_REPARSED) != 0) {
            end = fn_range.end;
        } else if (member_id != ID_NONE) {
            end = _.end_of_member_name(_.ctx, file, member_id);
        } else {
            end = _.end_of_name_at(_.ctx, file, start);
        }
        const loc = SpanLoc{ file: file, start: start, end: end };
        const any_arg = Arg{ Type: TYPE_ID_ANY };
        if (decl.kind == .Decl && decl.name == ID_NONE) {
            const args1: [1]Arg = [any_arg];
            _.error_at(_.ctx, loc, 7011, args1[0..1]);
        } else if ((decl.flags & FLAG_REPARSED) == 0) {
            const args2: [2]Arg = [Arg{ Bytes: _.declaration_name_to_string(_.ctx, file, name_node) }, any_arg];
            _.error_at(_.ctx, loc, 7010, args2[0..2]);
        } else if (member_id != ID_NONE) {
            const total = _.member_count(_.ctx, file);
            let chosen = name_node;
            let it: u32 = member_id + 1;
            while (it < total) : (it += 1) {
                if ((_.member_decl(_.ctx, file, it).flags & FLAG_REPARSED) == 0) {
                    chosen = _.member_name_node(_.ctx, file, it);
                    break;
                }
            }
            const args2: [2]Arg = [Arg{ Bytes: _.declaration_name_to_string(_.ctx, file, chosen) }, any_arg];
            _.error_at(_.ctx, loc, 7010, args2[0..2]);
        } else {
            const args2: [2]Arg = [Arg{ Atom: decl.name }, any_arg];
            _.error_at(_.ctx, loc, 7010, args2[0..2]);
        }
    }

    fn is_private_within_ambient(file: FileId, func: FnId): bool {
        let m: MemberId = ID_NONE;
        switch (_.fn_owner(_.ctx, file, func)) { .Member mid => m = mid, else => return false }
        let c: ClassId = ID_NONE;
        switch (_.member_owner(_.ctx, file, m)) { .Class cid => c = cid, else => return false }
        const m_decl = _.member_decl(_.ctx, file, m);
        const ambient = (_.class_flags(_.ctx, file, c) & FLAG_AMBIENT) != 0 ||
            (m_decl.flags & FLAG_AMBIENT) != 0 || _.file_kind(_.ctx, file) == .Declaration;
        const is_priv = (m_decl.flags & FLAG_PRIVATE) != 0 || m_decl.key_kind == .Private;
        return ambient && is_priv;
    }

    fn accessor_has_no_type_source(file: FileId, func: FnId): bool {
        const f = _.fn_decl(_.ctx, file, func);
        if (f.kind == .Getter) return !f.has_ret && f.body == .None;
        return !f.has_setter_type_ann;
    }

    fn start_of_accessor_name(file: FileId, func: FnId): u32? {
        switch (_.fn_owner(_.ctx, file, func)) {
            .Member m => return _.member_decl(_.ctx, file, m).name_pos,
            .Expr e => {
                switch (_.parent_of_expr(_.ctx, file, e)) {
                    .Prop p => return _.prop_pos(_.ctx, file, p),
                    .Other => return null,
                }
            },
            else => return null,
        }
    }

    fn identifier_of_signature_parameter(file: FileId, p: ParamId): Atom? {
        const func = _.param_fn(_.ctx, file, p);
        let name: Atom = ID_NONE;
        switch (_.param_pat_kind(_.ctx, file, p)) { .Ident n => name = n, .Other => return null }
        if (func == ID_NONE) return null;
        let is_sig = false;
        switch (_.fn_decl(_.ctx, file, func).kind) {
            .CallSignature, .FunctionType => is_sig = true,
            .Method => {
                switch (_.fn_owner(_.ctx, file, func)) {
                    .Member m => { switch (_.member_owner(_.ctx, file, m)) { .Class => is_sig = false, else => is_sig = true } },
                    else => is_sig = false,
                }
            },
            else => is_sig = false,
        }
        return if (is_sig) name else null;
    }

    fn is_type_node_keyword(name: Atom): bool {
        const bytes = _.atom_bytes(_.ctx, name);
        for (kw of TYPE_NODE_KEYWORDS) { if (std.mem.eql(u8, bytes, kw)) return true; }
        return false;
    }

    fn is_name_of_a_type(file: FileId, func: FnId, name: Atom): bool {
        if (_.is_type_node_keyword(name)) return true;
        const scope = _.fn_scope(_.ctx, file, func);
        return scope != ID_NONE && _.resolve_name(_.ctx, file, scope, name, SYM_FLAG_TYPE);
    }
}
