// Source: bun-v1.5.0 src/sema/fold/feature_flags.rs | Eco: standalone

pub type Atom = u32;
pub type SymbolId = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type ImportSpecId = u32;
pub type VarDeclId = u32;
pub type ParamId = u32;
pub type PatId = u32;
pub type PropId = u32;
pub type MemberId = u32;
pub type FnId = u32;
pub type EnumId = u32;
pub type CaseId = u32;
pub type ClassId = u32;
pub type InterfaceId = u32;
pub type ModuleId = u32;
pub type CallId = u32;
pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const KNOWN_FEATURE: Atom = 1;
pub const KNOWN_BUN_BUNDLE: Atom = 2;

pub union(enum) FoldErrorKind {
    FeatureImportedTwice: void, UnknownBundleExport: Atom,
    FeatureArgumentCount: void, FeatureArgumentNotString: void,
    FeatureFlagNotAscii: void, FeatureOutsideCondition: void,
}
pub union(enum) NodeData { ImportSpec: ImportSpecId, Expr: ExprId }
pub struct FoldError { kind: FoldErrorKind, node: NodeData }
pub union(enum) FeatureFlagResult { Ok: Atom, Fail: FoldError }
pub union(enum) Decl { ImportSpec: ImportSpecId }

pub union(enum) Parent {
    None: void, File: void, Expr: ExprId, Stmt: StmtId,
    VarInit: VarDeclId, ParamDefault: ParamId,
    PatPropDefault: PropId, PatKey: PropId, PatElemDefault: PropId,
    Prop: PropId, PropKey: PropId, MethodKey: PropId,
    MemberKey: MemberId, MemberInit: MemberId,
    FnBody: FnId, EnumInit: MemberId, Case: CaseId,
    ClassExtends: ClassId, ClassDecorator: u32, MemberDecorator: u32, ParamDecorator: u32,
    Module: ModuleId,
}
pub union(enum) PatParent { Prop: PatId, Elem: PatId, Var: VarDeclId, Param: ParamId, None: void }
pub union(enum) FnOwner { Expr: ExprId, Stmt: StmtId, Member: MemberId, Type: u32, None: void }
pub union(enum) MemberOwner { Class: ClassId, Interface: InterfaceId, TypeLiteral: u32, None: void }
pub union(enum) ClassOwner { Expr: ExprId, Stmt: StmtId }
pub union(enum) ExprKind { Call: CallId, String: Atom, CondTest: ExprId, Other: void }
pub union(enum) StmtKind { IfTest: ExprId, Other: void }

pub struct ImportItem { spec: Atom = 0, type_only: bool = false, stmt: StmtId = ID_NONE, named: []const ImportSpecId = [] }
pub struct ImportSpec { imported: Atom = 0, type_only: bool = false }

pub const ExprKindFn = *const fn (*!?, ExprId) ExprKind;
pub const StmtKindFn = *const fn (*!?, StmtId) StmtKind;
pub const CallArgsLenFn = *const fn (*!?, CallId) usize;
pub const CallArgAtFn = *const fn (*!?, CallId, usize) ExprId;
pub const U32MapFn = *const fn (*!?, u32) u32;
pub const ParentOfFn = *const fn (*!?, u32) Parent;
pub const DeclSymFn = *const fn (*!?, Decl) SymbolId;
pub const ClassOfDecFn = *const fn (*!?, Parent) ClassId;
pub const AtomBytesFn = *const fn (*!?, Atom) []const u8;
pub const PushErrorFn = *const fn (*!?, FoldError) void;

pub struct HirView {
    ctx: *!? = null,
    imports: []const ImportItem = [], specs: []const ImportSpec = [],
    expr_kind: ExprKindFn, stmt_kind: StmtKindFn,
    call_args_len: CallArgsLenFn, call_arg_at: CallArgAtFn,
    skip_type_assertions: U32MapFn, pat_prop_value: U32MapFn, pat_elem_pat: U32MapFn,
    enum_stmt: U32MapFn, interface_stmt: U32MapFn, module_stmt: U32MapFn,
}

pub struct BoundView {
    ctx: *!? = null,
    parent_of_expr: ParentOfFn, parent_of_stmt: ParentOfFn,
    declared_symbol: DeclSymFn, class_of_decorator: ClassOfDecFn,
    var_stmt: []const StmtId = [], param_fn: []const FnId = [], prop_owner: []const ExprId = [],
    enum_member_owner: []const EnumId = [], case_stmt: []const StmtId = [],
    pat_parent: []const PatParent = [], fn_owner: []const FnOwner = [],
    member_owner: []const MemberOwner = [], class_owner: []const ClassOwner = [],
}

pub struct AtomsView { ctx: *!? = null, bytes: AtomBytesFn }
pub struct ErrorSink { ctx: *!? = null, push: PushErrorFn }

pub union(enum) Ancestor {
    Expr: ExprId, Stmt: StmtId,
    static fn from_expr(e: ExprId): Ancestor? { return if (e == ID_NONE) null else Ancestor{ Expr: e }; }
    static fn from_stmt(s: StmtId): Ancestor? { return if (s == ID_NONE) null else Ancestor{ Stmt: s }; }
}

pub fn find_feature_import(hir: HirView, bound: BoundView, errors: *ErrorSink): SymbolId {
    let feature_specifier: ImportSpecId? = null;
    for (imp of hir.imports) {
        if (imp.spec != KNOWN_BUN_BUNDLE || imp.type_only) continue;
        switch (bound.parent_of_stmt(bound.ctx, imp.stmt)) { .File => {}, else => continue }
        for (spec_id of imp.named) {
            const spec = hir.specs[spec_id];
            if (spec.type_only) continue;
            let err_kind: FoldErrorKind? = null;
            if (spec.imported == KNOWN_FEATURE) {
                if (first := feature_specifier) {
                    if (first != spec_id) err_kind = .FeatureImportedTwice;
                } else feature_specifier = spec_id;
            } else err_kind = FoldErrorKind{ UnknownBundleExport: spec.imported };
            if (kind := err_kind) errors.push(errors.ctx, FoldError{ kind: kind, node: NodeData{ ImportSpec: spec_id } });
        }
    }
    if (spec_id := feature_specifier) return bound.declared_symbol(bound.ctx, Decl{ ImportSpec: spec_id });
    return ID_NONE;
}

fn is_ascii(bytes: []const u8): bool {
    for (b of bytes) { if (b >= 0x80) return false; }
    return true;
}

fn fail_expr(kind: FoldErrorKind, e: ExprId): FeatureFlagResult {
    return FeatureFlagResult{ Fail: FoldError{ kind: kind, node: NodeData{ Expr: e } } };
}

pub fn find_feature_flag(hir: HirView, bound: BoundView, atoms: AtomsView, call: ExprId): FeatureFlagResult {
    let call_id: CallId = ID_NONE;
    switch (hir.expr_kind(hir.ctx, call)) { .Call id => call_id = id, else => return fail_expr(.FeatureArgumentCount, call) }
    if (hir.call_args_len(hir.ctx, call_id) != 1) return fail_expr(.FeatureArgumentCount, call);
    const argument = hir.call_arg_at(hir.ctx, call_id, 0);
    const unwrapped = hir.skip_type_assertions(hir.ctx, argument);
    let flag: Atom = 0;
    switch (hir.expr_kind(hir.ctx, unwrapped)) { .String s => flag = s, else => return fail_expr(.FeatureArgumentNotString, argument) }
    if (!is_ascii(atoms.bytes(atoms.ctx, flag))) return fail_expr(.FeatureFlagNotAscii, argument);
    if (!is_in_branch_condition(hir, bound, call)) return fail_expr(.FeatureOutsideCondition, call);
    return FeatureFlagResult{ Ok: flag };
}

fn is_in_branch_condition(hir: HirView, bound: BoundView, call: ExprId): bool {
    let current = Ancestor{ Expr: call };
    while (true) {
        let parent: Parent = .None;
        switch (current) {
            .Expr e => parent = bound.parent_of_expr(bound.ctx, e),
            .Stmt s => parent = bound.parent_of_stmt(bound.ctx, s),
        }
        const opt_anc = find_ancestor(hir, bound, parent);
        if (anc := opt_anc) {
            switch (current) {
                .Expr cur_expr => {
                    switch (anc) {
                        .Expr e => { switch (hir.expr_kind(hir.ctx, e)) { .CondTest t => { if (t == cur_expr) return true; }, else => {} } },
                        .Stmt s => { switch (hir.stmt_kind(hir.ctx, s)) { .IfTest t => { if (t == cur_expr) return true; }, else => {} } },
                    }
                },
                .Stmt => {},
            }
            current = anc;
        } else return false;
    }
}

fn find_ancestor(hir: HirView, bound: BoundView, parent: Parent): Ancestor? {
    switch (parent) {
        .None, .File => return null,
        .Expr e => return Ancestor.from_expr(e),
        .Stmt s => return Ancestor.from_stmt(s),
        .VarInit d => return Ancestor.from_stmt(bound.var_stmt[d]),
        .ParamDefault p => return find_function_owner(hir, bound, bound.param_fn[p]),
        .PatPropDefault prop => return find_pattern_owner(hir, bound, hir.pat_prop_value(hir.ctx, prop)),
        .PatKey prop => return find_pattern_owner(hir, bound, hir.pat_prop_value(hir.ctx, prop)),
        .PatElemDefault elem => return find_pattern_owner(hir, bound, hir.pat_elem_pat(hir.ctx, elem)),
        .Prop prop => return Ancestor.from_expr(bound.prop_owner[prop]),
        .PropKey prop => return Ancestor.from_expr(bound.prop_owner[prop]),
        .MethodKey prop => return Ancestor.from_expr(bound.prop_owner[prop]),
        .MemberKey m => return find_member_owner(hir, bound, m),
        .MemberInit m => return find_member_owner(hir, bound, m),
        .FnBody f => return find_function_owner(hir, bound, f),
        .EnumInit m => {
            const en = bound.enum_member_owner[m];
            return if (en == ID_NONE) null else Ancestor.from_stmt(hir.enum_stmt(hir.ctx, en));
        },
        .Case c => return Ancestor.from_stmt(bound.case_stmt[c]),
        .ClassExtends c => return find_class_owner(bound, c),
        .ClassDecorator, .MemberDecorator, .ParamDecorator => return find_class_owner(bound, bound.class_of_decorator(bound.ctx, parent)),
        .Module m => return Ancestor.from_stmt(hir.module_stmt(hir.ctx, m)),
    }
}

fn find_pattern_owner(hir: HirView, bound: BoundView, start_pat: PatId): Ancestor? {
    if (start_pat == ID_NONE) return null;
    let pat = start_pat;
    while (true) {
        switch (bound.pat_parent[pat]) {
            .Prop outer => pat = outer,
            .Elem outer => pat = outer,
            .Var d => return Ancestor.from_stmt(bound.var_stmt[d]),
            .Param p => return find_function_owner(hir, bound, bound.param_fn[p]),
            .None => return null,
        }
    }
}

fn find_function_owner(hir: HirView, bound: BoundView, func: FnId): Ancestor? {
    if (func == ID_NONE) return null;
    switch (bound.fn_owner[func]) {
        .Expr e => return Ancestor.from_expr(e),
        .Stmt s => return Ancestor.from_stmt(s),
        .Member m => return find_member_owner(hir, bound, m),
        .None, .Type => return null,
    }
}

fn find_member_owner(hir: HirView, bound: BoundView, member: MemberId): Ancestor? {
    switch (bound.member_owner[member]) {
        .Class c => return find_class_owner(bound, c),
        .Interface iface => return Ancestor.from_stmt(hir.interface_stmt(hir.ctx, iface)),
        .None, .TypeLiteral => return null,
    }
}

fn find_class_owner(bound: BoundView, cls: ClassId): Ancestor? {
    if (cls >= bound.class_owner.len) return null;
    switch (bound.class_owner[cls]) {
        .Expr e => return Ancestor.from_expr(e),
        .Stmt s => return Ancestor.from_stmt(s),
    }
}
