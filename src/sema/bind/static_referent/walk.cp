// Source: bun-v1.5.0 src/sema/bind/static_referent/walk.rs | Eco: standalone
//! Static referent walker: resolves expressions, symbols, exports, CJS properties,
//! object literals, IIFE calls, forwarding exports, and declared namespaces.
pub type FileId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type CallId = u32;
pub type ParamId = u32;
pub type PatId = u32;
pub type PropId = u32;
pub type VarId = u32;
pub type CaseId = u32;
pub type ExportSpecId = u32;
pub type ImportEqualsId = u32;
pub type SymbolId = u32;
pub type BuiltinId = u32;
pub type ModuleId = u32;
pub type Atom = u32;
pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const ATOM_NONE: Atom = 0;
pub const ATOM_DEFAULT: Atom = 1;
pub const ATOM_EXPORTS: Atom = 2;
pub const ATOM_EXPORT_EQUALS: Atom = 3;
pub const ATOM_VALUE: Atom = 4;
pub const ATOM_GET: Atom = 5;
pub const ATOM_PROTO: Atom = 6;
pub const LONG_LITERAL: usize = 16;
pub const MAX_BRANCH_DEPTH: u32 = 64;
pub const FLAG_ASYNC: u32 = 1 << 0;
pub const FLAG_GENERATOR: u32 = 1 << 1;
pub const FLAG_REST: u32 = 1 << 2;
pub const FLAG_AMBIENT: u32 = 1 << 3;
pub const FLAG_HAS_DECORATORS: u32 = 1 << 4;
pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) need else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = val; }
        _.len_val += 1;
    }
    fn appendSlice(*_, s: []const T) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe {
            let p = _.ptr.?;
            let i: usize = 0;
            while (i < s.len) : (i += 1) p[_.len_val + i] = s[i];
        }
        _.len_val += s.len;
    }
    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }
    fn last(): T? {
        if (_.len_val == 0) return null;
        return unsafe { _.ptr.?[_.len_val - 1] };
    }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn truncate(*_, n: usize) { if (n < _.len_val) _.len_val = n; }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}
pub struct IdRange {
    start: u32 = 0, len: u32 = 0,
    fn end(): u32 { return _.start + _.len; }
    fn positionOf(idx: u32): usize? {
        if (idx >= _.start && idx < _.start + _.len) return (idx - _.start) as usize;
        return null;
    }
}
pub struct Sym {
    file: FileId = 0, id: SymbolId = ID_NONE,
    fn eql(other: Sym): bool { return _.file == other.file && _.id == other.id; }
}
pub struct FunctionRef {
    file: FileId = 0, function: FnId = ID_NONE,
    fn eql(other: FunctionRef): bool { return _.file == other.file && _.function == other.function; }
}
pub struct ClassRef {
    file: FileId = 0, class_id: ClassId = ID_NONE,
    fn eql(other: ClassRef): bool { return _.file == other.file && _.class_id == other.class_id; }
}
pub struct FileCall {
    file: FileId = 0, call: CallId = ID_NONE,
    fn eql(other: FileCall): bool { return _.file == other.file && _.call == other.call; }
}
pub struct FileExpr {
    file: FileId = 0, expr: ExprId = ID_NONE,
    fn eql(other: FileExpr): bool { return _.file == other.file && _.expr == other.expr; }
}
pub struct ParamPlace { function: FnId = ID_NONE, index: usize = 0, }
pub enum CommonJsVariable: u8 { Module, Exports }
pub enum ReferentCertainty: u8 { Proven, Expected }
pub enum BindingKind: u8 { Parameter, Local, Import, Other }
pub enum InitialState: u8 { Defined, Undefined }
pub enum BindingStability: u8 { Stable, VisibleToEval, Linked, NoBinding, Stored, NotInitializedOnce, MappedArgument, ContainerMember }
pub enum UnknownReferentTag: u8 {
    NotAReference,
    MissingMember,
    MemberOfValue,
    UnstableBinding,
    Cycle,
    UnlinkedImport,
    NotCompiled,
    DynamicScope,
    FreeName,
    DecoratedClass,
    OpaqueInitializer,
}
pub struct UnknownReferent { tag: UnknownReferentTag = .NotAReference, stability: BindingStability = .NoBinding, }
pub enum NamespaceTag: u8 { Module, Declared }
pub struct NamespaceReferent {
    tag: NamespaceTag = .Module, module: ModuleId = ID_NONE,
    declared: Sym = Sym{},
}
pub enum StaticReferentTag: u8 { Function, Class, Namespace, Builtin, Unknown }
pub struct StaticReferent {
    tag: StaticReferentTag = .Unknown,
    func_ref: FunctionRef = FunctionRef{},
    class_ref: ClassRef = ClassRef{},
    ns: NamespaceReferent = NamespaceReferent{},
    builtin: BuiltinId = ID_NONE,
    unknown: UnknownReferent = UnknownReferent{},
}
pub struct ResolvedReferent {
    referent: StaticReferent = StaticReferent{},
    certainty: ReferentCertainty = .Proven,
}
pub enum LinkedBindingTag: u8 { Binding, Namespace, Builtin, ExportOfCommonJs, Unknown }
pub struct LinkedBinding {
    tag: LinkedBindingTag = .Unknown,
    sym: Sym = Sym{},
    module: ModuleId = ID_NONE, builtin: BuiltinId = ID_NONE, cjs_file: FileId = 0, cjs_name: Atom? = null,
}
pub enum LoadedValueTag: u8 { Namespace, DefaultExport, ModuleExports, InnerExports }
pub struct LoadedValue { tag: LoadedValueTag = .ModuleExports, module: ModuleId = ID_NONE, file: FileId = 0, body: FnId = ID_NONE, }
pub enum BinOp: u8 { Comma, Or, And, Other }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread }
pub enum PropKeyTag: u8 { None, Name, Private, Computed }
pub enum MemberKeyTag: u8 { None, Name, PrivateName, Computed }
pub enum PatKind: u8 { Ident, Other }
pub enum StmtKind: u8 { Return, Expr, Var, Try, Other }
pub enum FnBodyTag: u8 { None, Block, Expr }
pub enum ExprTag: u8 { Ident, This, Binary, Cond, Class, Fn, Dot, Index, Assign, Object, Call, Spread, TypeAssert, Other }
pub struct ExprNode {
    tag: ExprTag = .Other, pos: u32 = 0, atom: Atom = ATOM_NONE, fn_id: FnId = ID_NONE, class_id: ClassId = ID_NONE,
    call_id: CallId = ID_NONE, inner_expr: ExprId = ID_NONE, bin_op: BinOp = .Other, left: ExprId = ID_NONE,
    right: ExprId = ID_NONE, cond_yes: ExprId = ID_NONE, cond_no: ExprId = ID_NONE, is_chain: bool = false,
    member_obj: ExprId = ID_NONE, member_key_tag: MemberKeyTag = .None, member_name: Atom = ATOM_NONE,
    assign_has_op: bool = false, assign_target: ExprId = ID_NONE, assign_value: ExprId = ID_NONE,
    props: IdRange = IdRange{},
}
pub struct FnInfo {
    flags: u32 = 0, body_tag: FnBodyTag = .Block, body_expr: ExprId = ID_NONE,
    params: IdRange = IdRange{},
    is_evaluated: bool = false,
}
pub struct ClassInfo { flags: u32 = 0, }
pub struct CallInfo {
    callee: ExprId = ID_NONE,
    args: IdRange = IdRange{},
}
pub struct ParamInfo { pat: PatId = ID_NONE, default_expr: ExprId = ID_NONE, flags: u32 = 0, }
pub struct VarInfo { pat: PatId = ID_NONE, init_expr: ExprId = ID_NONE, }
pub struct PropInfo { kind: PropKind = .Init, key_tag: PropKeyTag = .None, key_name: Atom = ATOM_NONE, value: ExprId = ID_NONE, }
pub struct StmtInfo { kind: StmtKind = .Other, return_val: ExprId = ID_NONE, try_handler: StmtId = ID_NONE, }
pub struct CopiedFactory { sequence: ExprId = ID_NONE, call: CallId = ID_NONE, }
pub struct ImportEqualsInfo {
    is_entity: bool = false,
    texts: IdRange = IdRange{},
}
pub struct MemberKeyInfo { object: ExprId = ID_NONE, tag: MemberKeyTag = .None, name: Atom = ATOM_NONE, }
pub enum BindingTag: u8 { Free, Symbol, Arguments, CommonJs }
pub struct Binding { tag: BindingTag = .Free, symbol: SymbolId = ID_NONE, cjs_var: CommonJsVariable = .Module, }
pub enum DeclTag: u8 { Fn, Class, Var, Param, ModuleExports, ExportsProperty, ExportSpec, Module, Enum, Interface, Alias, Other }
pub struct Decl { tag: DeclTag = .Other, id: u32 = ID_NONE, flags: u32 = 0, }
pub enum FnOwnerTag: u8 { None, Expr, Stmt, Other }
pub struct FnOwner { tag: FnOwnerTag = .None, id: u32 = ID_NONE, }
pub enum ParentTag: u8 { None, Expr, Stmt, VarInit, Case, FnBody, File, Other }
pub struct Parent { tag: ParentTag = .None, id: u32 = ID_NONE, }
pub enum PatParentTag: u8 { None, Param, Var, Other }
pub struct PatParent { tag: PatParentTag = .None, id: u32 = ID_NONE, }
pub enum BindingInitTag: u8 { Opaque, Class, Function, Namespace, Enum, Expression, PatternProperty, EntityName, Import }
pub struct BindingInitializer {
    tag: BindingInitTag = .Opaque, id: u32 = ID_NONE,
    path: IdRange = IdRange{},
}
pub struct StoreRecord { target: ExprId = ID_NONE, }
pub struct ExportEntry { name: Atom = ATOM_NONE, symbol: SymbolId = ID_NONE, }
pub struct SymbolInfo {
    kind: BindingKind = .Other, stability: BindingStability = .Stable, initial_state: InitialState = .Defined,
    has_init_decl: bool = false, exported_value: SymbolId = ID_NONE,
    decls: IdRange = IdRange{},
    stores: IdRange = IdRange{},
    exports: IdRange = IdRange{},
    init_val: BindingInitializer = BindingInitializer{},
}
pub struct BoundFnInfo {
    owner: FnOwner = FnOwner{},
    returns: IdRange = IdRange{},
    finds_itself: bool = false, iife_call: CallId = ID_NONE,
}
pub struct HirFile {
    exprs: []const ExprNode = [], fns: []const FnInfo = [], classes: []const ClassInfo = [],
    calls: []const CallInfo = [], arg_ids: []const ExprId = [], params: []const ParamInfo = [],
    pats: []const PatKind = [], vars: []const VarInfo = [], props: []const PropInfo = [],
    stmts: []const StmtInfo = [], import_equals: []const ImportEqualsInfo = [], text_atoms: []const Atom = [],
    copied_factories: []const CopiedFactory = [],
    fn skipTypeAssertions(expr_id: ExprId): ExprId {
        let cur = expr_id;
        while (cur < _.exprs.len && _.exprs[cur].tag == .TypeAssert) {
            const next = _.exprs[cur].inner_expr;
            if (next == ID_NONE || next == cur) break;
            cur = next;
        }
        return cur;
    }
    fn memberKey(expr_id: ExprId): MemberKeyInfo? {
        if (expr_id >= _.exprs.len) return null;
        const n = _.exprs[expr_id];
        if (n.tag == .Dot || n.tag == .Index) {
            if (n.member_key_tag != .None) {
                return MemberKeyInfo{ object: n.member_obj, tag: n.member_key_tag, name: n.member_name };
            }
        }
        return null;
    }
    fn callArgs(call_id: CallId): []const ExprId {
        if (call_id >= _.calls.len) { let empty: [0]ExprId = undefined; return empty[0..0]; }
        const r = _.calls[call_id].args;
        const end = r.end();
        if (end <= _.arg_ids.len) return _.arg_ids[r.start..end];
        let empty: [0]ExprId = undefined;
        return empty[0..0];
    }
    fn copiedFactoryOf(seq: ExprId): CopiedFactory? {
        for (cf of _.copied_factories) { if (cf.sequence == seq) return cf; }
        return null;
    }
}
pub struct BoundFile {
    runtime_computed: bool = true, file_symbol: SymbolId = 0, expr_parents: []const Parent = [],
    stmt_parents: []const Parent = [], var_stmt: []const StmtId = [], case_stmt: []const StmtId = [],
    pat_parent: []const PatParent = [], pat_symbol: []const SymbolId = [], param_fn: []const FnId = [],
    expr_bindings: []const Binding = [], dynamic_scope_exprs: []const bool = [],
    export_spec_bindings: []const Binding = [], entity_root_bindings: []const Binding = [],
    symbols: []const SymbolInfo = [], decls: []const Decl = [], stores: []const StoreRecord = [],
    export_entries: []const ExportEntry = [], pattern_atoms: []const Atom = [], fns: []const BoundFnInfo = [],
    return_stmts: []const StmtId = [],
    fn parentOfExpr(expr_id: ExprId): Parent {
        if (expr_id < _.expr_parents.len) return _.expr_parents[expr_id];
        return Parent{};
    }
    fn parentOfStmt(stmt_id: StmtId): Parent {
        if (stmt_id < _.stmt_parents.len) return _.stmt_parents[stmt_id];
        return Parent{};
    }
    fn binding(expr_id: ExprId): Binding {
        if (expr_id < _.expr_bindings.len) return _.expr_bindings[expr_id];
        return Binding{};
    }
    fn hasDynamicLookupScope(expr_id: ExprId): bool {
        if (expr_id < _.dynamic_scope_exprs.len) return _.dynamic_scope_exprs[expr_id];
        return false;
    }
    fn symbolDecls(sym: SymbolId): []const Decl {
        if (sym >= _.symbols.len) { let empty: [0]Decl = undefined; return empty[0..0]; }
        const r = _.symbols[sym].decls;
        const end = r.end();
        if (end <= _.decls.len) return _.decls[r.start..end];
        let empty: [0]Decl = undefined;
        return empty[0..0];
    }
    fn symbolStores(sym: SymbolId): []const StoreRecord {
        if (sym >= _.symbols.len) { let empty: [0]StoreRecord = undefined; return empty[0..0]; }
        const r = _.symbols[sym].stores;
        const end = r.end();
        if (end <= _.stores.len) return _.stores[r.start..end];
        let empty: [0]StoreRecord = undefined;
        return empty[0..0];
    }
    fn lookupExport(sym: SymbolId, name: Atom): SymbolId? {
        if (sym >= _.symbols.len) return null;
        const r = _.symbols[sym].exports;
        const end = r.end();
        if (end > _.export_entries.len) return null;
        for (entry of _.export_entries[r.start..end]) { if (entry.name == name) return entry.symbol; }
        return null;
    }
    fn isStableBinding(sym: SymbolId): bool {
        if (sym < _.symbols.len) return _.symbols[sym].stability == .Stable;
        return false;
    }
    fn bindingKind(sym: SymbolId): BindingKind { if (sym < _.symbols.len) return _.symbols[sym].kind; return .Other; }
    fn initialState(sym: SymbolId): InitialState {
        if (sym < _.symbols.len) return _.symbols[sym].initial_state;
        return .Defined;
    }
    fn fnReturns(fn_id: FnId): []const StmtId {
        if (fn_id >= _.fns.len) { let empty: [0]StmtId = undefined; return empty[0..0]; }
        const r = _.fns[fn_id].returns;
        const end = r.end();
        if (end <= _.return_stmts.len) return _.return_stmts[r.start..end];
        let empty: [0]StmtId = undefined;
        return empty[0..0];
    }
}
pub struct MemberAssignment { holder: SymbolId = ID_NONE, name: Atom = ATOM_NONE, target: ExprId = ID_NONE, value: ExprId = ID_NONE, }
pub struct CopyRecord { holder: SymbolId = ID_NONE, call: CallId = ID_NONE, }
pub struct LongLiteralEntry { key: u64 = 0, value: ExprId? = null, }
pub struct MemberStores {
    assignments: List<MemberAssignment> = List<MemberAssignment>{},
    copies: List<CopyRecord> = List<CopyRecord>{},
    has_long_literals: bool = false,
    values_in_long_literals: List<LongLiteralEntry> = List<LongLiteralEntry>{},
    ~init() {
        _.assignments.~init();
        _.copies.~init();
        _.values_in_long_literals.~init();
    }
}
// --- Internal walk structures ---
enum DeclaredValueTag: u8 { None, Function, Class }
struct DeclaredValue { tag: DeclaredValueTag = .None, id: u32 = ID_NONE, }
struct ExportStore { node: ExprId = ID_NONE, target: ExprId = ID_NONE, value: ExprId? = null, }
enum Stars: u8 { Followed, Ignored }
enum StepTag: u8 { Expression, Symbol, Linked, Found }
struct Step {
    tag: StepTag = .Found, file: FileId = 0, expr: ExprId = ID_NONE,
    sym: Sym = Sym{},
    linked: LinkedBinding = LinkedBinding{},
    found: StaticReferent = StaticReferent{},
}
fn unknownStep(reason: UnknownReferentTag, stability: BindingStability): Step {
    return Step{
        tag: .Found,
        found: StaticReferent{
            tag: .Unknown,
            unknown: UnknownReferent{ tag: reason, stability: stability },
        },
    };
}
fn simpleUnknown(reason: UnknownReferentTag): Step { return unknownStep(reason, .NoBinding); }
fn numberOfPair(a: u32, b: u32): u64 { return ((a as u64) << 32) | (b as u64); }
fn isFreeCommonJs(hir: *const HirFile, bound: *const BoundFile, expr_id: ExprId, which: CommonJsVariable): bool {
    const inner = hir.skipTypeAssertions(expr_id);
    if (inner >= hir.exprs.len || hir.exprs[inner].tag != .Ident) return false;
    const b = bound.binding(inner);
    return b.tag == .CommonJs && b.cjs_var == which;
}
// --- Core free helper functions from walk.rs ---
pub fn findOnlyReturnedValue(hir: *const HirFile, bound: *const BoundFile, function: FnId): ExprId? {
    if (function >= hir.fns.len) return null;
    if ((hir.fns[function].flags & (FLAG_ASYNC | FLAG_GENERATOR)) != 0) return null;
    const rets = bound.fnReturns(function);
    if (rets.len != 1) return null;
    const stmt = rets[0];
    if (stmt >= hir.stmts.len || hir.stmts[stmt].kind != .Return) return null;
    const val = hir.stmts[stmt].return_val;
    if (val == ID_NONE) return null;
    const p = bound.parentOfStmt(stmt);
    if (p.tag == .FnBody && p.id == function) return val;
    return null;
}
fn findValueOfCall(hir: *const HirFile, bound: *const BoundFile, function: FnId): ExprId? {
    if (function >= hir.fns.len) return null;
    const f = hir.fns[function];
    if (f.body_tag == .Expr && (f.flags & FLAG_ASYNC) == 0 && f.body_expr != ID_NONE) { return f.body_expr; }
    return findOnlyReturnedValue(hir, bound, function);
}
fn findIndexOfReturnedParameter(hir: *const HirFile, bound: *const BoundFile, function: FnId): usize? {
    const ret_opt = findOnlyReturnedValue(hir, bound, function);
    if (ret_opt == null) return null;
    let returned = hir.skipTypeAssertions(ret_opt.?);
    while (returned < hir.exprs.len && hir.exprs[returned].tag == .Binary && hir.exprs[returned].bin_op == .Comma) {
        returned = hir.skipTypeAssertions(hir.exprs[returned].right);
    }
    if (returned >= hir.exprs.len || hir.exprs[returned].tag != .Ident) return null;
    const b = bound.binding(returned);
    if (b.tag != .Symbol || b.symbol == ID_NONE) return null;
    const sym = b.symbol;
    const decls = bound.symbolDecls(sym);
    if (decls.len != 1 || decls[0].tag != .Param) return null;
    const pat = decls[0].id;
    if (pat >= bound.pat_parent.len || bound.pat_parent[pat].tag != .Param) return null;
    const param_id = bound.pat_parent[pat].id;
    if (param_id >= hir.params.len || pat >= hir.pats.len) return null;
    const written = hir.params[param_id];
    const is_plain = hir.pats[pat] == .Ident && written.default_expr == ID_NONE && (written.flags & FLAG_REST) == 0;
    if (!is_plain) return null;
    if (param_id >= bound.param_fn.len || bound.param_fn[param_id] != function) return null;
    if (!bound.isStableBinding(sym)) return null;
    if (function >= hir.fns.len) return null;
    return hir.fns[function].params.positionOf(param_id);
}
pub fn findPlaceOfPlainParameter(hir: *const HirFile, bound: *const BoundFile, id: SymbolId): ParamPlace? {
    const decls = bound.symbolDecls(id);
    if (decls.len != 1 || decls[0].tag != .Param) return null;
    const pat = decls[0].id;
    if (pat >= bound.pat_parent.len || bound.pat_parent[pat].tag != .Param) return null;
    const param_id = bound.pat_parent[pat].id;
    if (param_id >= hir.params.len || pat >= hir.pats.len) return null;
    const written = hir.params[param_id];
    const is_plain = hir.pats[pat] == .Ident && written.default_expr == ID_NONE && (written.flags & FLAG_REST) == 0;
    if (!is_plain || param_id >= bound.param_fn.len) return null;
    const function = bound.param_fn[param_id];
    if (function == ID_NONE || function >= hir.fns.len) return null;
    if (idx := hir.fns[function].params.positionOf(param_id)) {
        return ParamPlace{ function: function, index: idx };
    }
    return null;
}
fn findValueOfOnlyStore(
    ctx: *const ReferentContext, file: FileId, hir: *const HirFile, bound: *const BoundFile, id: SymbolId,
): ExprId? {
    const decls = bound.symbolDecls(id);
    if (decls.len != 1 || decls[0].tag != .Var) return null;
    const pat = decls[0].id;
    if (pat >= bound.pat_parent.len || bound.pat_parent[pat].tag != .Var) return null;
    const decl_id = bound.pat_parent[pat].id;
    if (decl_id >= hir.vars.len || hir.vars[decl_id].init_expr != ID_NONE) return null;
    const stores = bound.symbolStores(id);
    let only_target: ExprId = ID_NONE;
    let live_count: usize = 0;
    for (st of stores) {
        if (!ctx.isDeadStore(file, st.target)) {
            only_target = st.target;
            live_count += 1;
            if (live_count > 1) return null;
        }
    }
    if (live_count != 1) return null;
    const p = bound.parentOfExpr(only_target);
    if (p.tag != .Expr || p.id == ID_NONE || p.id >= hir.exprs.len) return null;
    const node = hir.exprs[p.id];
    if (node.tag == .Assign && !node.assign_has_op && node.assign_target == only_target) { return node.assign_value; }
    return null;
}
fn findArgumentOfOnlyCall(hir: *const HirFile, bound: *const BoundFile, id: SymbolId): ExprId? {
    const place_opt = findPlaceOfPlainParameter(hir, bound, id);
    if (place_opt == null) return null;
    const place = place_opt.?;
    if (place.function >= bound.fns.len) return null;
    const f_info = bound.fns[place.function];
    if (f_info.iife_call == ID_NONE || f_info.finds_itself) return null;
    return findArgumentAt(hir, f_info.iife_call, place.index);
}
pub fn findArgumentAt(hir: *const HirFile, call: CallId, index: usize): ExprId? {
    const args = hir.callArgs(call);
    if (index >= args.len) return null;
    let i: usize = 0;
    while (i <= index) : (i += 1) { if (args[i] < hir.exprs.len && hir.exprs[args[i]].tag == .Spread) return null; }
    return args[index];
}
fn readsModuleExports(hir: *const HirFile, bound: *const BoundFile, expr_id: ExprId): bool {
    if (mk := hir.memberKey(expr_id)) {
        if (mk.tag == .Name && mk.name == ATOM_EXPORTS) { return isFreeCommonJs(hir, bound, mk.object, .Module); }
    }
    return false;
}
pub fn readsExportsObject(hir: *const HirFile, bound: *const BoundFile, expr_id: ExprId): bool {
    return isFreeCommonJs(hir, bound, expr_id, .Exports) || readsModuleExports(hir, bound, expr_id);
}
fn findAssignment(hir: *const HirFile, node: ExprId): ExportStore? {
    if (node >= hir.exprs.len) return null;
    const e = hir.exprs[node];
    if (e.tag != .Assign || e.assign_has_op) return null;
    return ExportStore{ node: node, target: e.assign_target, value: e.assign_value };
}
fn findStoreOfWhole(hir: *const HirFile, bound: *const BoundFile, d: Decl): ExportStore? {
    if (d.tag != .ModuleExports) return null;
    if (st := findAssignment(hir, d.id)) { if (readsModuleExports(hir, bound, st.target)) return st; }
    return null;
}
fn findStoreOfProperty(hir: *const HirFile, bound: *const BoundFile, d: Decl): ExportStore? {
    if (d.tag != .ExportsProperty || d.id >= hir.exprs.len) return null;
    const e = hir.exprs[d.id];
    if (e.tag == .Call) {
        const args = hir.callArgs(e.call_id);
        if (args.len == 0) return null;
        if (readsExportsObject(hir, bound, args[0])) {
            return ExportStore{ node: d.id, target: d.id, value: null };
        }
        return null;
    }
    if (st := findAssignment(hir, d.id)) {
        if (mk := hir.memberKey(st.target)) { if (readsExportsObject(hir, bound, mk.object)) return st; }
    }
    return null;
}
/// `Object.defineProperty(exports, "Name", { enumerable: true, get: function () { return v; } })`
fn findValueOfDefinition(hir: *const HirFile, bound: *const BoundFile, node: ExprId): ExprId? {
    if (node >= hir.exprs.len || hir.exprs[node].tag != .Call) return null;
    const args = hir.callArgs(hir.exprs[node].call_id);
    if (args.len < 3) return null;
    const descriptor = hir.skipTypeAssertions(args[2]);
    if (descriptor >= hir.exprs.len || hir.exprs[descriptor].tag != .Object) return null;
    const props = hir.exprs[descriptor].props;
    let p: u32 = props.start;
    while (p < props.end() && p < hir.props.len) : (p += 1) {
        const pinfo = hir.props[p];
        if (pinfo.key_tag != .Name) continue;
        const val = hir.skipTypeAssertions(pinfo.value);
        if (pinfo.key_name == ATOM_VALUE && (pinfo.kind == .Init || pinfo.kind == .Shorthand)) { return val; }
        if (pinfo.key_name == ATOM_GET && (pinfo.kind == .Init || pinfo.kind == .Method)) {
            if (val < hir.exprs.len && hir.exprs[val].tag == .Fn) {
                if (ret := findValueOfCall(hir, bound, hir.exprs[val].fn_id)) return ret;
            }
        }
    }
    return null;
}
fn findStatementAround(bound: *const BoundFile, p: Parent): StmtId? {
    if (p.tag == .Stmt && p.id != ID_NONE) return p.id;
    if (p.tag == .VarInit && p.id < bound.var_stmt.len && bound.var_stmt[p.id] != ID_NONE) {
        return bound.var_stmt[p.id];
    }
    if (p.tag == .Case && p.id < bound.case_stmt.len && bound.case_stmt[p.id] != ID_NONE) {
        return bound.case_stmt[p.id];
    }
    return null;
}
fn isEvaluatedByFileBody(hir: *const HirFile, bound: *const BoundFile, init_expr: ExprId): bool {
    let expr_id = init_expr;
    let p = bound.parentOfExpr(expr_id);
    while (p.tag == .Expr && p.id != ID_NONE) {
        if (p.id >= hir.exprs.len) return false;
        const outer = hir.exprs[p.id];
        if (outer.tag != .Assign || outer.assign_has_op || outer.assign_value != expr_id) return false;
        expr_id = p.id;
        p = bound.parentOfExpr(expr_id);
    }
    if (stmt := findStatementAround(bound, p)) {
        if (stmt < hir.stmts.len) {
            const sk = hir.stmts[stmt].kind;
            if ((sk == .Expr || sk == .Var) && bound.parentOfStmt(stmt).tag == .File) return true;
        }
    }
    return false;
}
fn findSymbolNamedBy(hir: *const HirFile, bound: *const BoundFile, expr_id: ExprId): SymbolId? {
    const inner = hir.skipTypeAssertions(expr_id);
    if (inner >= hir.exprs.len || hir.exprs[inner].tag != .Ident) return null;
    const b = bound.binding(inner);
    if (b.tag == .Symbol && b.symbol != ID_NONE) return b.symbol;
    return null;
}
fn isThisOrInnerExports(ctx: *const ReferentContext, file: FileId, hir: *const HirFile, bound: *const BoundFile, it: ExprId): bool {
    const inner = hir.skipTypeAssertions(it);
    if (inner < hir.exprs.len && hir.exprs[inner].tag == .This) return true;
    if (sym := findSymbolNamedBy(hir, bound, it)) { return ctx.beginsWithInnerExports(file, sym); }
    return false;
}
fn findValueUnlessThisHasOne(ctx: *const ReferentContext, file: FileId, expr_id: ExprId): ExprId? {
    const fs = ctx.files.slice();
    if (file >= fs.len) return null;
    const hir = &fs[file].hir;
    const bound = &fs[file].bound;
    if (expr_id >= hir.exprs.len) return null;
    const node = hir.exprs[expr_id];
    if (node.tag != .Binary || node.bin_op != .Or) return null;
    const left_inner = hir.skipTypeAssertions(node.left);
    let read_expr = node.left;
    if (left_inner < hir.exprs.len) {
        const ln = hir.exprs[left_inner];
        if (ln.tag == .Binary && ln.bin_op == .And && isThisOrInnerExports(ctx, file, hir, bound, ln.left)) {
            read_expr = ln.right;
        }
    }
    if (mk := hir.memberKey(hir.skipTypeAssertions(read_expr))) {
        if (mk.tag == .Name && isThisOrInnerExports(ctx, file, hir, bound, mk.object)) { return node.right; }
    }
    return null;
}
fn holdsValue(hir: *const HirFile, prop: PropId): bool {
    if (prop >= hir.props.len) return false;
    const k = hir.props[prop].kind;
    return k == .Init || k == .Shorthand || k == .Method;
}
fn findValueInLongLiteral(values: []const LongLiteralEntry, props: IdRange, name: Atom): ExprId? {
    const key = numberOfPair(props.start, name);
    let lo: usize = 0;
    let hi: usize = values.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (values[mid].key <= key) { lo = mid + 1; } else { hi = mid; }
    }
    if (lo > 0 && values[lo - 1].key == key) return values[lo - 1].value;
    return null;
}
pub fn indexMemberStores(ctx: *const ReferentContext, file: FileId): MemberStores {
    const fs = ctx.files.slice();
    if (file >= fs.len) return MemberStores{};
    const hir = &fs[file].hir;
    const bound = &fs[file].bound;
    if (!bound.runtime_computed) return MemberStores{};
    let stores = MemberStores{};
    let long_vals = List<LongLiteralEntry>{};
    let eid: u32 = 0;
    while (eid < hir.exprs.len) : (eid += 1) {
        const node = hir.exprs[eid];
        if (node.tag == .Object && node.props.len > LONG_LITERAL) {
            const first = long_vals.len();
            let p: u32 = node.props.start;
            while (p < node.props.end() && p < hir.props.len) : (p += 1) {
                const pinfo = hir.props[p];
                if (pinfo.key_tag == .Private) continue;
                if (pinfo.key_tag == .Name) {
                    const v: ExprId? = if (holdsValue(hir, p)) pinfo.value else null;
                    long_vals.push(LongLiteralEntry{ key: numberOfPair(node.props.start, pinfo.key_name), value: v });
                } else { long_vals.truncate(first); }
            }
        } else if (node.tag == .Assign && !node.assign_has_op) {
            if (mk := hir.memberKey(node.assign_target)) {
                if (mk.tag == .Name) {
                    if (holder := findSymbolNamedBy(hir, bound, mk.object)) {
                        if (isEvaluatedByFileBody(hir, bound, eid)) {
                            stores.assignments.push(MemberAssignment{
                                holder: holder,
                                name: mk.name,
                                target: node.assign_target,
                                value: node.assign_value,
                            });
                        }
                    }
                }
            }
        } else if (node.tag == .Call && node.call_id < hir.calls.len) {
            const callee = hir.skipTypeAssertions(hir.calls[node.call_id].callee);
            if (bi := ctx.builtinOfExpression(file, callee)) {
                if (target_idx := ctx.findTargetOfCopiedProperties(bi)) {
                    const args = hir.callArgs(node.call_id);
                    if (target_idx < args.len) {
                        if (holder := findSymbolNamedBy(hir, bound, args[target_idx])) {
                            if (isEvaluatedByFileBody(hir, bound, eid)) {
                                stores.copies.push(CopyRecord{ holder: holder, call: node.call_id });
                            }
                        }
                    }
                }
            }
        }
    }
    // Sort assignments by (holder, name)
    let asgn = stores.assignments.sliceMut();
    let i: usize = 1;
    while (i < asgn.len) : (i += 1) {
        const key = asgn[i];
        const kv = numberOfPair(key.holder, key.name);
        let j: usize = i;
        while (j > 0 && numberOfPair(asgn[j - 1].holder, asgn[j - 1].name) > kv) : (j -= 1) { asgn[j] = asgn[j - 1]; }
        asgn[j] = key;
    }
    // Sort copies by holder
    let cps = stores.copies.sliceMut();
    i = 1;
    while (i < cps.len) : (i += 1) {
        const key = cps[i];
        let j: usize = i;
        while (j > 0 && cps[j - 1].holder > key.holder) : (j -= 1) cps[j] = cps[j - 1];
        cps[j] = key;
    }
    // Sort long_vals by key
    let lvs = long_vals.sliceMut();
    i = 1;
    while (i < lvs.len) : (i += 1) {
        const key = lvs[i];
        let j: usize = i;
        while (j > 0 && lvs[j - 1].key > key.key) : (j -= 1) lvs[j] = lvs[j - 1];
        lvs[j] = key;
    }
    stores.values_in_long_literals = move long_vals;
    stores.has_long_literals = true;
    return move stores;
}
fn isInCatchClause(hir: *const HirFile, bound: *const BoundFile, expr_id: ExprId): bool {
    let p = bound.parentOfExpr(expr_id);
    while (p.tag == .Expr && p.id != ID_NONE) { p = bound.parentOfExpr(p.id); }
    let stmt_opt = findStatementAround(bound, p);
    while (stmt_opt != null) {
        const inner = stmt_opt.?;
        stmt_opt = findStatementAround(bound, bound.parentOfStmt(inner));
        if (outer := stmt_opt) {
            if (outer < hir.stmts.len && hir.stmts[outer].kind == .Try && hir.stmts[outer].try_handler == inner) {
                return true;
            }
        }
    }
    return false;
}
struct DecidingStoreResult {
    ok: bool = false,
    store: ExportStore = ExportStore{},
    unknown_reason: UnknownReferentTag = .MissingMember, stability: BindingStability = .NoBinding,
}
fn findDecidingStore(hir: *const HirFile, bound: *const BoundFile, stores: []const ExportStore): DecidingStoreResult {
    if (stores.len == 0) return DecidingStoreResult{ ok: false, unknown_reason: .MissingMember };
    let last = stores[0];
    let best_pos: u32 = if (last.node < hir.exprs.len) hir.exprs[last.node].pos else 0;
    let i: usize = 1;
    while (i < stores.len) : (i += 1) {
        const st = stores[i];
        const pos: u32 = if (st.node < hir.exprs.len) hir.exprs[st.node].pos else 0;
        if (pos >= best_pos) { best_pos = pos; last = st; }
    }
    if (isEvaluatedByFileBody(hir, bound, last.node)) {
        return DecidingStoreResult{ ok: true, store: last };
    }
    let usual_count: usize = 0;
    let only_usual = ExportStore{};
    for (st of stores) {
        if (!isInCatchClause(hir, bound, st.node)) { only_usual = st; usual_count += 1; }
    }
    if (usual_count == 1) return DecidingStoreResult{ ok: true, store: only_usual };
    if (usual_count == 0 && stores.len == 1) return DecidingStoreResult{ ok: true, store: last };
    return DecidingStoreResult{ ok: false, unknown_reason: .UnstableBinding, stability: .NotInitializedOnce };
}
// --- Trail & memoization structures ---
struct PlaceInTrail { len: usize = 0, first_seen: usize = 0, }
struct SymTrail {
    items: List<Sym> = List<Sym>{},
    first_seen: usize = 0,
    fn seen(): []const Sym {
        const s = _.items.slice();
        if (_.first_seen >= s.len) return s[s.len..s.len];
        return s[_.first_seen..s.len];
    }
    fn lastPlaceOf(item: Sym): usize? {
        const s = _.items.slice();
        let i: usize = s.len;
        while (i > _.first_seen) { i -= 1; if (s[i].eql(item)) return i; }
        return null;
    }
    fn contains(item: Sym): bool { return _.lastPlaceOf(item) != null; }
    fn push(*_, item: Sym) { _.items.push(item); }
    fn forget(*_) { _.first_seen = _.items.len(); }
    fn place(): PlaceInTrail { return PlaceInTrail{ len: _.items.len(), first_seen: _.first_seen }; }
    fn goBackTo(*_, p: PlaceInTrail) { _.items.truncate(p.len); _.first_seen = p.first_seen; }
    ~init() { _.items.~init(); }
}
struct FnRefTrail {
    items: List<FunctionRef> = List<FunctionRef>{},
    first_seen: usize = 0,
    fn lastPlaceOf(item: FunctionRef): usize? {
        const s = _.items.slice();
        let i: usize = s.len;
        while (i > _.first_seen) { i -= 1; if (s[i].eql(item)) return i; }
        return null;
    }
    fn contains(item: FunctionRef): bool { return _.lastPlaceOf(item) != null; }
    fn push(*_, item: FunctionRef) { _.items.push(item); }
    fn place(): PlaceInTrail { return PlaceInTrail{ len: _.items.len(), first_seen: _.first_seen }; }
    fn goBackTo(*_, p: PlaceInTrail) { _.items.truncate(p.len); _.first_seen = p.first_seen; }
    ~init() { _.items.~init(); }
}
struct FileCallTrail {
    items: List<FileCall> = List<FileCall>{},
    first_seen: usize = 0,
    fn contains(item: FileCall): bool {
        const s = _.items.slice();
        let i: usize = s.len;
        while (i > _.first_seen) { i -= 1; if (s[i].eql(item)) return true; }
        return false;
    }
    fn push(*_, item: FileCall) { _.items.push(item); }
    fn place(): PlaceInTrail { return PlaceInTrail{ len: _.items.len(), first_seen: _.first_seen }; }
    fn goBackTo(*_, p: PlaceInTrail) { _.items.truncate(p.len); _.first_seen = p.first_seen; }
    ~init() { _.items.~init(); }
}
struct FileExprTrail {
    items: List<FileExpr> = List<FileExpr>{},
    first_seen: usize = 0,
    fn contains(item: FileExpr): bool {
        const s = _.items.slice();
        let i: usize = s.len;
        while (i > _.first_seen) { i -= 1; if (s[i].eql(item)) return true; }
        return false;
    }
    fn push(*_, item: FileExpr) { _.items.push(item); }
    fn place(): PlaceInTrail { return PlaceInTrail{ len: _.items.len(), first_seen: _.first_seen }; }
    fn goBackTo(*_, p: PlaceInTrail) { _.items.truncate(p.len); _.first_seen = p.first_seen; }
    ~init() { _.items.~init(); }
}
struct PlaceOfWalk {
    name: Sym = Sym{},
    pending_members: List<Atom> = List<Atom>{},
    entered_calls: List<FileCall> = List<FileCall>{},
    certainty: ReferentCertainty = .Proven, follows_stored_members: bool = false,
    fn eql(other: *const PlaceOfWalk): bool {
        if (!_.name.eql(other.name)) return false;
        if (_.certainty != other.certainty || _.follows_stored_members != other.follows_stored_members) return false;
        const pm1 = _.pending_members.slice();
        const pm2 = other.pending_members.slice();
        if (pm1.len != pm2.len) return false;
        let i: usize = 0;
        while (i < pm1.len) : (i += 1) { if (pm1[i] != pm2[i]) return false; }
        const ec1 = _.entered_calls.slice();
        const ec2 = other.entered_calls.slice();
        if (ec1.len != ec2.len) return false;
        i = 0;
        while (i < ec1.len) : (i += 1) { if (!ec1[i].eql(ec2[i])) return false; }
        return true;
    }
    ~init() { _.pending_members.~init(); _.entered_calls.~init(); }
}
struct MemoEntry {
    place: PlaceOfWalk = PlaceOfWalk{},
    resolved: ResolvedReferent = ResolvedReferent{},
    ~init() { _.place.~init(); }
}
struct BranchSave {
    visited: PlaceInTrail = PlaceInTrail{},
    entered_callees: PlaceInTrail = PlaceInTrail{},
    open_calls: PlaceInTrail = PlaceInTrail{},
    followed_stores: PlaceInTrail = PlaceInTrail{},
    pending_members: List<Atom> = List<Atom>{},
    certainty: ReferentCertainty = .Proven, follows_stored_members: bool = false,
    ~init() { _.pending_members.~init(); }
}
// --- Standalone ReferentContext ---
pub struct ExprBuiltinEntry { expr_id: ExprId = ID_NONE, builtin: BuiltinId = ID_NONE }
pub struct ExprLoadedEntry { expr_id: ExprId = ID_NONE, loaded: LoadedValue = LoadedValue{} }
pub struct ExprInteropEntry { expr_id: ExprId = ID_NONE, module_expr: ExprId = ID_NONE }
pub struct InnerExportEntry { body: FnId = ID_NONE, name: Atom? = null, value: ExprId = ID_NONE }
pub struct ForwardedExportEntry { name: Atom = ATOM_NONE, linked: LinkedBinding = LinkedBinding{} }
pub struct LinkedSymEntry { sym: SymbolId = ID_NONE, linked: LinkedBinding = LinkedBinding{} }
pub struct StoredByCallEntry { name: Atom = ATOM_NONE, value: ExprId = ID_NONE }
pub struct BuiltinCopyTarget { builtin: BuiltinId = ID_NONE, target_index: u32 = 0 }
pub struct BuiltinMemberEntry { holder: BuiltinId = ID_NONE, name: Atom = ATOM_NONE, member: BuiltinId = ID_NONE }
pub struct ModuleExportEntry { module: ModuleId = ID_NONE, name: Atom = ATOM_NONE, linked: LinkedBinding = LinkedBinding{} }
pub struct FileEntry {
    hir: HirFile = HirFile{},
    bound: BoundFile = BoundFile{},
    has_member_stores: bool = false,
    member_stores: MemberStores = MemberStores{},
    dead_stores: []const ExprId = [], inner_exports_vars: []const SymbolId = [],
    expr_builtins: []const ExprBuiltinEntry = [], loaded_values: []const ExprLoadedEntry = [],
    interop_args: []const ExprInteropEntry = [], inner_exports: []const InnerExportEntry = [],
    forwarded_exports: []const ForwardedExportEntry = [], star_sources: []const FileId = [],
    linked_bindings: []const LinkedSymEntry = [], stored_by_calls: []const StoredByCallEntry = [],
    ~init() { _.member_stores.~init(); }
}
pub struct ReferentContext {
    files: List<FileEntry> = List<FileEntry>{},
    may_replace_evaluators: bool = false, builtin_copy_targets: []const BuiltinCopyTarget = [],
    builtin_members: []const BuiltinMemberEntry = [], module_exports: []const ModuleExportEntry = [],
    ~init() { for (*f of _.files.sliceMut()) f.~init(); _.files.~init(); }
    fn isDeadStore(file: FileId, target: ExprId): bool {
        const fs = _.files.slice();
        if (file >= fs.len) return false;
        for (d of fs[file].dead_stores) { if (d == target) return true; }
        return false;
    }
    fn beginsWithInnerExports(file: FileId, sym: SymbolId): bool {
        const fs = _.files.slice();
        if (file >= fs.len) return false;
        for (v of fs[file].inner_exports_vars) { if (v == sym) return true; }
        return false;
    }
    fn builtinOfExpression(file: FileId, expr_id: ExprId): BuiltinId? {
        const fs = _.files.slice();
        if (file >= fs.len) return null;
        for (e of fs[file].expr_builtins) { if (e.expr_id == expr_id) return e.builtin; }
        return null;
    }
    fn findTargetOfCopiedProperties(bi: BuiltinId): u32? {
        for (e of _.builtin_copy_targets) { if (e.builtin == bi) return e.target_index; }
        return null;
    }
    fn loadedValue(file: FileId, expr_id: ExprId): LoadedValue? {
        const fs = _.files.slice();
        if (file >= fs.len) return null;
        for (e of fs[file].loaded_values) { if (e.expr_id == expr_id) return e.loaded; }
        return null;
    }
    fn interopArgument(file: FileId, expr_id: ExprId): ExprId? {
        const fs = _.files.slice();
        if (file >= fs.len) return null;
        for (e of fs[file].interop_args) { if (e.expr_id == expr_id) return e.module_expr; }
        return null;
    }
    fn innerExport(file: FileId, body: FnId, name: Atom?): ExprId? {
        const fs = _.files.slice();
        if (file >= fs.len) return null;
        for (e of fs[file].inner_exports) {
            if (e.body != body) continue;
            if (name == null && e.name == null) return e.value;
            if (n := name) {
                if (en := e.name) { if (n == en) return e.value; }
            }
        }
        return null;
    }
    fn forwardedExport(file: FileId, name: Atom): LinkedBinding? {
        const fs = _.files.slice();
        if (file >= fs.len) return null;
        for (e of fs[file].forwarded_exports) { if (e.name == name) return e.linked; }
        return null;
    }
    fn linkedBinding(file: FileId, sym: SymbolId): LinkedBinding {
        const fs = _.files.slice();
        if (file >= fs.len) return LinkedBinding{ tag: .Unknown };
        for (e of fs[file].linked_bindings) { if (e.sym == sym) return e.linked; }
        return LinkedBinding{ tag: .Unknown };
    }
    fn findValueStoredByCall(file: FileId, name: Atom): ExprId? {
        const fs = _.files.slice();
        if (file >= fs.len) return null;
        for (e of fs[file].stored_by_calls) { if (e.name == name) return e.value; }
        return null;
    }
    fn builtinMember(holder: BuiltinId, name: Atom): BuiltinId? {
        for (e of _.builtin_members) { if (e.holder == holder && e.name == name) return e.member; }
        return null;
    }
    fn moduleExport(module: ModuleId, name: Atom): LinkedBinding {
        for (e of _.module_exports) { if (e.module == module && e.name == name) return e.linked; }
        return LinkedBinding{ tag: .Unknown };
    }
}
// --- ReferentWalk ---
pub struct ReferentWalk {
    context: *const ReferentContext,
    visited: SymTrail = SymTrail{},
    pending_members: List<Atom> = List<Atom>{},
    entered_callees: FnRefTrail = FnRefTrail{},
    entered_calls: List<FileCall> = List<FileCall>{},
    open_calls: FileCallTrail = FileCallTrail{},
    followed_stores: FileExprTrail = FileExprTrail{},
    certainty: ReferentCertainty = .Proven, follows_stored_members: bool = false, open_branches: u32 = 0,
    found_from: List<MemoEntry> = List<MemoEntry>{},
    answers_of_trails: u32 = 0,
    static fn create(context: *const ReferentContext): ReferentWalk {
        return ReferentWalk{ context: context };
    }
    ~init() {
        _.visited.~init();
        _.pending_members.~init();
        _.entered_callees.~init();
        _.entered_calls.~init();
        _.open_calls.~init();
        _.followed_stores.~init();
        for (*m of _.found_from.sliceMut()) m.~init();
        _.found_from.~init();
    }
    pub fn resolveExport(*_, file: FileId, name: Atom, member: Atom?): ResolvedReferent {
        _.follows_stored_members = true;
        if (m := member) _.pending_members.push(m);
        const step = _.stepExport(file, name);
        return _.run(step);
    }
    pub fn resolveExpression(*_, file: FileId, expr_id: ExprId): ResolvedReferent {
        return _.run(Step{ tag: .Expression, file: file, expr: expr_id });
    }
    pub fn resolveSymbol(*_, symbol: Sym): ResolvedReferent {
        return _.run(Step{ tag: .Symbol, sym: symbol });
    }
    fn saveBranch(*_): BranchSave {
        let pm = List<Atom>{};
        pm.appendSlice(_.pending_members.slice());
        _.open_branches += 1;
        return BranchSave{
            visited: _.visited.place(),
            entered_callees: _.entered_callees.place(),
            open_calls: _.open_calls.place(),
            followed_stores: _.followed_stores.place(),
            pending_members: move pm,
            certainty: _.certainty,
            follows_stored_members: _.follows_stored_members,
        };
    }
    fn restoreBranch(*_, move saved: BranchSave) {
        _.open_branches -= 1;
        _.visited.goBackTo(saved.visited);
        _.entered_callees.goBackTo(saved.entered_callees);
        _.entered_calls.truncate(saved.entered_callees.len);
        _.open_calls.goBackTo(saved.open_calls);
        _.followed_stores.goBackTo(saved.followed_stores);
        _.pending_members.clear();
        _.pending_members.appendSlice(saved.pending_members.slice());
        _.certainty = saved.certainty;
        _.follows_stored_members = saved.follows_stored_members;
    }
    fn lookupMemo(place: *const PlaceOfWalk): ResolvedReferent? {
        for (entry of _.found_from.slice()) { if (entry.place.eql(place)) return entry.resolved; }
        return null;
    }
    fn run(*_, step: Step): ResolvedReferent {
        const trails_before = _.answers_of_trails;
        let places = List<PlaceOfWalk>{};
        const found = _.runFrom(step, *places);
        if (!places.isEmpty() && _.answers_of_trails == trails_before) {
            let i: usize = 0;
            const ps = places.sliceMut();
            while (i < ps.len) : (i += 1) {
                let pm = List<Atom>{};
                pm.appendSlice(ps[i].pending_members.slice());
                let ec = List<FileCall>{};
                ec.appendSlice(ps[i].entered_calls.slice());
                _.found_from.push(MemoEntry{
                    place: PlaceOfWalk{
                        name: ps[i].name,
                        pending_members: move pm,
                        entered_calls: move ec,
                        certainty: ps[i].certainty,
                        follows_stored_members: ps[i].follows_stored_members,
                    },
                    resolved: found,
                });
            }
        }
        for (*p of places.sliceMut()) p.~init();
        return found;
    }
    fn runFrom(*_, init_step: Step, places: *List<PlaceOfWalk>): ResolvedReferent {
        let step = init_step;
        while (true) {
            if (step.tag == .Expression) {
                step = _.stepExpression(step.file, step.expr);
            } else if (step.tag == .Symbol) {
                if (_.open_branches != 0) {
                    let pm = List<Atom>{};
                    pm.appendSlice(_.pending_members.slice());
                    let ec = List<FileCall>{};
                    ec.appendSlice(_.entered_calls.slice());
                    let place = PlaceOfWalk{
                        name: step.sym,
                        pending_members: move pm,
                        entered_calls: move ec,
                        certainty: _.certainty,
                        follows_stored_members: _.follows_stored_members,
                    };
                    if (memo := _.lookupMemo(&place)) return memo;
                    places.push(move place);
                }
                step = _.stepSymbol(step.sym);
            } else if (step.tag == .Linked) {
                const lb = step.linked;
                if (lb.tag == .Binding) {
                    step = Step{ tag: .Symbol, sym: lb.sym };
                } else if (lb.tag == .Namespace) {
                    step = Step{
                        tag: .Found,
                        found: StaticReferent{
                            tag: .Namespace,
                            ns: NamespaceReferent{ tag: .Module, module: lb.module },
                        },
                    };
                } else if (lb.tag == .Builtin) {
                    step = Step{ tag: .Found, found: StaticReferent{ tag: .Builtin, builtin: lb.builtin } };
                } else if (lb.tag == .ExportOfCommonJs) {
                    step = _.stepExportOfCommonJs(lb.cjs_file, lb.cjs_name);
                } else { step = simpleUnknown(.UnlinkedImport); }
            } else {
                if (name := _.pending_members.pop()) {
                    step = _.stepMember(step.found, name);
                } else {
                    return ResolvedReferent{ referent: step.found, certainty: _.certainty };
                }
            }
        }
    }
    fn resolveFromHere(*_, file: FileId, expr_id: ExprId): ResolvedReferent {
        if (_.open_branches >= MAX_BRANCH_DEPTH) {
            _.answers_of_trails += 1;
            return ResolvedReferent{
                referent: StaticReferent{ tag: .Unknown, unknown: UnknownReferent{ tag: .Cycle } },
                certainty: _.certainty,
            };
        }
        let saved = _.saveBranch();
        const res = _.run(Step{ tag: .Expression, file: file, expr: expr_id });
        _.restoreBranch(move saved);
        return res;
    }
    fn stepExportOfCommonJs(*_, file: FileId, name_opt: Atom?): Step {
        _.certainty = .Expected;
        if (name := name_opt) {
            if (name == ATOM_DEFAULT) {
                let marked_ref: StaticReferent? = null;
                if (_.open_branches < MAX_BRANCH_DEPTH) {
                    let saved = _.saveBranch();
                    _.pending_members.push(ATOM_DEFAULT);
                    const s = _.stepModuleExports(file);
                    marked_ref = _.run(s).referent;
                    _.restoreBranch(move saved);
                } else { _.answers_of_trails += 1; }
                if (m := marked_ref) {
                    if (m.tag != .Unknown) {
                        _.pending_members.clear();
                        return Step{ tag: .Found, found: m };
                    }
                }
                return _.stepModuleExports(file);
            }
            _.pending_members.push(name);
            return _.stepModuleExports(file);
        }
        return _.stepModuleExports(file);
    }
    fn stepIntoCall(*_, callee: FunctionRef, file: FileId, call: CallId): Step {
        if (_.entered_callees.contains(callee)) return _.endWalkThatCameRound();
        const fs = _.context.files.slice();
        if (callee.file >= fs.len) return simpleUnknown(.NotAReference);
        const hir = &fs[callee.file].hir;
        const bound = &fs[callee.file].bound;
        let is_copy = false;
        if (file == callee.file && callee.function < bound.fns.len) {
            const owner = bound.fns[callee.function].owner;
            if (owner.tag == .Expr) {
                const p = bound.parentOfExpr(owner.id);
                if (p.tag == .Expr && p.id != ID_NONE && hir.copiedFactoryOf(p.id) != null) { is_copy = true; }
            }
        }
        const val_opt = if (is_copy) findValueOfCall(hir, bound, callee.function)
            else findOnlyReturnedValue(hir, bound, callee.function);
        if (val := val_opt) {
            _.certainty = .Expected;
            _.entered_callees.push(callee);
            _.entered_calls.push(FileCall{ file: file, call: call });
            return Step{ tag: .Expression, file: callee.file, expr: val };
        }
        return simpleUnknown(.NotAReference);
    }
    fn findArgumentOfEnteredCall(parameter: Sym): FileExpr? {
        const fs = _.context.files.slice();
        if (parameter.file >= fs.len) return null;
        const hir = &fs[parameter.file].hir;
        const bound = &fs[parameter.file].bound;
        const place_opt = findPlaceOfPlainParameter(hir, bound, parameter.id);
        if (place_opt == null) return null;
        const place = place_opt.?;
        const callee = FunctionRef{ file: parameter.file, function: place.function };
        const idx_opt = _.entered_callees.lastPlaceOf(callee);
        if (idx_opt == null) return null;
        const fc = _.entered_calls.slice()[idx_opt.?];
        if (fc.file >= fs.len) return null;
        if (arg := findArgumentAt(&fs[fc.file].hir, fc.call, place.index)) {
            return FileExpr{ file: fc.file, expr: arg };
        }
        return null;
    }
    fn endWalkThatCameRound(*_): Step { _.answers_of_trails += 1; return simpleUnknown(.Cycle); }
    fn visit(*_, symbol: Sym): bool {
        if (_.visited.contains(symbol)) return false;
        _.visited.push(symbol);
        return true;
    }
    fn stepExpression(*_, file: FileId, init_expr: ExprId): Step {
        const fs = _.context.files.slice();
        if (file >= fs.len) return simpleUnknown(.NotAReference);
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        const expr_id = hir.skipTypeAssertions(init_expr);
        if (expr_id >= hir.exprs.len) return simpleUnknown(.NotAReference);
        const node = hir.exprs[expr_id];
        const member = if (node.tag == .Dot || node.tag == .Index) hir.memberKey(expr_id) else null;
        if (mk := member) {
            if (mk.tag == .Name && mk.name == ATOM_EXPORTS && isFreeCommonJs(hir, bound, mk.object, .Module)) {
                return _.stepModuleExports(file);
            }
        }
        if (bi := _.context.builtinOfExpression(file, expr_id)) {
            return Step{ tag: .Found, found: StaticReferent{ tag: .Builtin, builtin: bi } };
        }
        if (node.tag == .Ident) return _.stepIdentifier(file, bound, expr_id);
        if (node.tag == .Binary && node.bin_op == .Comma) {
            if (cf := hir.copiedFactoryOf(expr_id)) {
                if (node.left < hir.exprs.len && hir.exprs[node.left].tag == .Fn) {
                    return _.stepIntoCall(FunctionRef{ file: file, function: hir.exprs[node.left].fn_id }, file, cf.call);
                }
            }
            return Step{ tag: .Expression, file: file, expr: node.right };
        }
        if (node.tag == .Cond) {
            const yes = _.resolveFromHere(file, node.cond_yes).referent;
            if (yes.tag != .Function && yes.tag != .Class) return simpleUnknown(.NotAReference);
            const yes_sym = findSymbolNamedBy(hir, bound, node.cond_yes);
            const no_sym = findSymbolNamedBy(hir, bound, node.cond_no);
            let same_sym = false;
            if (ys := yes_sym) {
                if (ns := no_sym) { if (ys == ns) same_sym = true; }
            }
            const no = if (same_sym) yes else _.resolveFromHere(file, node.cond_no).referent;
            let name_one_thing = false;
            if (yes.tag == .Function && no.tag == .Function) {
                name_one_thing = yes.func_ref.eql(no.func_ref);
            } else if (yes.tag == .Class && no.tag == .Class) { name_one_thing = yes.class_ref.eql(no.class_ref); }
            if (name_one_thing) {
                _.certainty = .Expected;
                _.pending_members.clear();
                return Step{ tag: .Found, found: yes };
            }
            return simpleUnknown(.NotAReference);
        }
        if (node.tag == .Class) return _.classStep(file, node.class_id);
        if (node.tag == .Fn) {
            if (_.context.may_replace_evaluators && node.fn_id < hir.fns.len && hir.fns[node.fn_id].is_evaluated) {
                return simpleUnknown(.NotAReference);
            }
            return Step{
                tag: .Found,
                found: StaticReferent{ tag: .Function, func_ref: FunctionRef{ file: file, function: node.fn_id } },
            };
        }
        if ((node.tag == .Dot || node.tag == .Index) && !node.is_chain) {
            if (mk := member) {
                if (mk.tag == .Name) {
                    _.pending_members.push(mk.name);
                    return Step{ tag: .Expression, file: file, expr: mk.object };
                }
            }
            return simpleUnknown(.NotAReference);
        }
        if (node.tag == .Assign && !node.assign_has_op) {
            return Step{ tag: .Expression, file: file, expr: node.assign_value };
        }
        if (node.tag == .Object) return _.stepObjectLiteral(file, node.props);
        if (node.tag == .Binary && node.bin_op == .Or) {
            if (val := findValueUnlessThisHasOne(_.context, file, expr_id)) {
                _.certainty = .Expected;
                return Step{ tag: .Expression, file: file, expr: val };
            }
            return simpleUnknown(.NotAReference);
        }
        if (node.tag == .Call) {
            if (loaded := _.context.loadedValue(file, expr_id)) {
                if (loaded.tag == .InnerExports) {
                    const fc = FileCall{ file: file, call: node.call_id };
                    if (_.open_calls.contains(fc)) return _.endWalkThatCameRound();
                    _.open_calls.push(fc);
                    return _.stepInnerExports(loaded.file, loaded.body);
                }
                return _.stepLoadedValue(loaded);
            }
            if (node.call_id < hir.calls.len) {
                const callee = hir.skipTypeAssertions(hir.calls[node.call_id].callee);
                if (callee < hir.exprs.len && hir.exprs[callee].tag == .Fn) {
                    if (val := findValueOfCall(hir, bound, hir.exprs[callee].fn_id)) {
                        return Step{ tag: .Expression, file: file, expr: val };
                    }
                    return simpleUnknown(.NotAReference);
                }
                if (!_.pending_members.isEmpty()) {
                    if (mod_expr := _.context.interopArgument(file, expr_id)) {
                        return _.stepMemberOfInterop(file, mod_expr);
                    }
                }
                return _.stepCallThatReturnsItsArgument(file, node.call_id);
            }
        }
        return simpleUnknown(.NotAReference);
    }
    fn stepCallThatReturnsItsArgument(*_, file: FileId, site: CallId): Step {
        const fs = _.context.files.slice();
        if (file >= fs.len) return simpleUnknown(.NotAReference);
        const hir = &fs[file].hir;
        if (site >= hir.calls.len) return simpleUnknown(.NotAReference);
        const fc = FileCall{ file: file, call: site };
        if (_.open_calls.contains(fc)) return _.endWalkThatCameRound();
        _.open_calls.push(fc);
        if (_.open_branches >= MAX_BRANCH_DEPTH) { _.answers_of_trails += 1; return simpleUnknown(.NotAReference); }
        let saved = _.saveBranch();
        _.pending_members.clear();
        _.certainty = .Proven;
        const callee_res = _.run(Step{ tag: .Expression, file: file, expr: hir.calls[site].callee });
        _.restoreBranch(move saved);
        if (callee_res.referent.tag != .Function) return simpleUnknown(.NotAReference);
        const callee = callee_res.referent.func_ref;
        if (callee.file >= fs.len) return simpleUnknown(.NotAReference);
        const idx_opt = findIndexOfReturnedParameter(&fs[callee.file].hir, &fs[callee.file].bound, callee.function);
        if (idx_opt == null) return _.stepIntoCall(callee, file, site);
        if (arg := findArgumentAt(hir, site, idx_opt.?)) {
            _.certainty = .Expected;
            return Step{ tag: .Expression, file: file, expr: arg };
        }
        return simpleUnknown(.NotAReference);
    }
    fn stepIdentifier(file: FileId, bound: *const BoundFile, ident: ExprId): Step {
        if (!bound.runtime_computed) return simpleUnknown(.NotCompiled);
        if (bound.hasDynamicLookupScope(ident)) return simpleUnknown(.DynamicScope);
        return _.bindingStep(file, bound.binding(ident));
    }
    fn bindingStep(file: FileId, b: Binding): Step {
        if (b.tag == .Symbol && b.symbol != ID_NONE) {
            return Step{ tag: .Symbol, sym: Sym{ file: file, id: b.symbol } };
        }
        if (b.tag == .Free) return simpleUnknown(.FreeName);
        return simpleUnknown(.NotAReference);
    }
    fn classStep(file: FileId, class_id: ClassId): Step {
        const fs = _.context.files.slice();
        if (file < fs.len && class_id < fs[file].hir.classes.len) {
            if ((fs[file].hir.classes[class_id].flags & FLAG_HAS_DECORATORS) != 0) {
                return simpleUnknown(.DecoratedClass);
            }
        }
        return Step{
            tag: .Found,
            found: StaticReferent{ tag: .Class, class_ref: ClassRef{ file: file, class_id: class_id } },
        };
    }
    fn stepObjectLiteral(*_, file: FileId, props: IdRange): Step {
        const name_opt = _.pending_members.pop();
        if (name_opt == null) return simpleUnknown(.NotAReference);
        const name = name_opt.?;
        if (name == ATOM_PROTO) return simpleUnknown(.MemberOfValue);
        const fs = _.context.files.slice();
        if (file >= fs.len) return simpleUnknown(.MissingMember);
        const hir = &fs[file].hir;
        let value: ExprId? = null;
        if (props.len > LONG_LITERAL && fs[file].has_member_stores && fs[file].member_stores.has_long_literals) {
            value = findValueInLongLiteral(fs[file].member_stores.values_in_long_literals.slice(), props, name);
        } else {
            let p: u32 = props.start;
            while (p < props.end() && p < hir.props.len) : (p += 1) {
                const pinfo = hir.props[p];
                if (pinfo.key_tag == .Private) continue;
                if (pinfo.key_tag == .Name && pinfo.key_name != name) continue;
                if (pinfo.key_tag == .Name && holdsValue(hir, p)) {
                    value = pinfo.value;
                } else { value = null; }
            }
        }
        _.certainty = .Expected;
        if (v := value) return Step{ tag: .Expression, file: file, expr: v };
        if (_.follows_stored_members || fs[file].has_member_stores) return _.stepStoredMember(name);
        return simpleUnknown(.MissingMember);
    }
    fn stepLoadedValue(*_, loaded: LoadedValue): Step {
        _.certainty = .Expected;
        if (loaded.tag == .Namespace) {
            return Step{ tag: .Linked, linked: LinkedBinding{ tag: .Namespace, module: loaded.module } };
        }
        if (loaded.tag == .DefaultExport) { _.follows_stored_members = true; return _.stepDefaultExport(loaded.file); }
        if (loaded.tag == .ModuleExports) return _.stepModuleExports(loaded.file);
        return _.stepInnerExports(loaded.file, loaded.body);
    }
    fn stepMemberOfInterop(*_, file: FileId, module_expr: ExprId): Step {
        _.certainty = .Expected;
        if (last := _.pending_members.last()) {
            if (last == ATOM_DEFAULT) {
                let own_ref: StaticReferent? = null;
                if (_.open_branches < MAX_BRANCH_DEPTH) {
                    let saved = _.saveBranch();
                    own_ref = _.run(Step{ tag: .Expression, file: file, expr: module_expr }).referent;
                    _.restoreBranch(move saved);
                } else { _.answers_of_trails += 1; }
                if (found := own_ref) {
                    if (found.tag != .Unknown) {
                        _.pending_members.clear();
                        return Step{ tag: .Found, found: found };
                    }
                }
                * = _.pending_members.pop();
            }
        }
        return Step{ tag: .Expression, file: file, expr: module_expr };
    }
    fn stepInnerExports(*_, file: FileId, body: FnId): Step {
        _.certainty = .Expected;
        if (member := _.pending_members.last()) {
            if (val := _.context.innerExport(file, body, member)) {
                * = _.pending_members.pop();
                return Step{ tag: .Expression, file: file, expr: val };
            }
        }
        if (whole := _.context.innerExport(file, body, null)) {
            return Step{ tag: .Expression, file: file, expr: whole };
        }
        return simpleUnknown(.MissingMember);
    }
    fn stepDefaultExport(*_, file: FileId): Step {
        const fs = _.context.files.slice();
        if (file >= fs.len) return simpleUnknown(.NotCompiled);
        const bound = &fs[file].bound;
        if (!bound.runtime_computed || bound.lookupExport(bound.file_symbol, ATOM_DEFAULT) != null) {
            return _.stepExport(file, ATOM_DEFAULT);
        }
        if (name := _.pending_members.last()) {
            if (member := bound.lookupExport(bound.file_symbol, name)) {
                const decls = bound.symbolDecls(member);
                if (decls.len == 1 && decls[0].tag == .ExportSpec) {
                    * = _.pending_members.pop();
                    const spec = decls[0].id;
                    const eb = if (spec < bound.export_spec_bindings.len) bound.export_spec_bindings[spec] else Binding{};
                    return _.bindingStep(file, eb);
                }
            }
        }
        return simpleUnknown(.MissingMember);
    }
    fn stepExport(file: FileId, name: Atom): Step {
        const fs = _.context.files.slice();
        if (file >= fs.len) return simpleUnknown(.NotCompiled);
        const bound = &fs[file].bound;
        if (!bound.runtime_computed) return simpleUnknown(.NotCompiled);
        if (id := bound.lookupExport(bound.file_symbol, name)) {
            return Step{ tag: .Symbol, sym: Sym{ file: file, id: id } };
        }
        return simpleUnknown(.MissingMember);
    }
    fn liveExportStores(exported: Sym, for_whole: bool, out: *List<ExportStore>) {
        const fs = _.context.files.slice();
        if (exported.file >= fs.len) return;
        const hir = &fs[exported.file].hir;
        const bound = &fs[exported.file].bound;
        for (d of bound.symbolDecls(exported.id)) {
            const st_opt = if (for_whole) findStoreOfWhole(hir, bound, d) else findStoreOfProperty(hir, bound, d);
            if (st := st_opt) { if (!_.context.isDeadStore(exported.file, st.target)) out.push(st); }
        }
    }
    fn stepModuleExports(*_, file: FileId): Step { return _.stepExports(file, .Followed); }
    fn stepExports(*_, file: FileId, stars: Stars): Step {
        const fs = _.context.files.slice();
        if (file >= fs.len) return simpleUnknown(.NotCompiled);
        const bound = &fs[file].bound;
        if (!bound.runtime_computed) return simpleUnknown(.NotCompiled);
        const next_member = _.pending_members.last();
        if (name := next_member) {
            if (id := bound.lookupExport(bound.file_symbol, name)) {
                const prop = Sym{ file: file, id: id };
                let stores = List<ExportStore>{};
                _.liveExportStores(prop, false, *stores);
                if (!stores.isEmpty()) { * = _.pending_members.pop(); return _.stepExportStores(prop, stores.slice()); }
            }
            if (step := _.stepForwardedExport(file, name, stars)) return step;
        }
        const whole_id = bound.lookupExport(bound.file_symbol, ATOM_EXPORT_EQUALS);
        if (wid := whole_id) {
            const whole = Sym{ file: file, id: wid };
            let stores = List<ExportStore>{};
            _.liveExportStores(whole, true, *stores);
            if (!stores.isEmpty()) return _.stepExportStores(whole, stores.slice());
        }
        if (name := next_member) {
            if (val := _.context.findValueStoredByCall(file, name)) {
                * = _.pending_members.pop();
                return Step{ tag: .Expression, file: file, expr: val };
            }
        }
        if (wid := whole_id) {
            let empty_stores: [0]ExportStore = undefined;
            return _.stepExportStores(Sym{ file: file, id: wid }, empty_stores[0..0]);
        }
        if (next_member == null) return simpleUnknown(.NotAReference);
        return simpleUnknown(.MissingMember);
    }
    fn stepForwardedExport(*_, file: FileId, name: Atom, stars: Stars): Step? {
        if (linked := _.context.forwardedExport(file, name)) {
            * = _.pending_members.pop();
            _.certainty = .Expected;
            return Step{ tag: .Linked, linked: linked };
        }
        if (stars == .Ignored) return null;
        const fs = _.context.files.slice();
        if (file >= fs.len) return null;
        let sources = List<FileId>{};
        sources.appendSlice(fs[file].star_sources);
        let next: usize = 0;
        while (next < sources.len()) {
            const src = sources.slice()[next];
            next += 1;
            if (src >= fs.len) continue;
            for (further of fs[src].star_sources) {
                if (further == file) continue;
                let exists = false;
                for (s of sources.slice()) {
                    if (s == further) { exists = true; break; }
                }
                if (!exists) sources.push(further);
            }
        }
        for (src of sources.slice()) {
            if (_.open_branches >= MAX_BRANCH_DEPTH) { _.answers_of_trails += 1; continue; }
            let saved = _.saveBranch();
            const s = _.stepExports(src, .Ignored);
            const found = _.run(s).referent;
            _.restoreBranch(move saved);
            if (found.tag != .Unknown) {
                _.pending_members.clear();
                _.certainty = .Expected;
                return Step{ tag: .Found, found: found };
            }
        }
        return null;
    }
    fn stepExportStores(*_, exported: Sym, stores: []const ExportStore): Step {
        if (!_.visit(exported)) return _.endWalkThatCameRound();
        const fs = _.context.files.slice();
        if (exported.file >= fs.len) return simpleUnknown(.MissingMember);
        const hir = &fs[exported.file].hir;
        const bound = &fs[exported.file].bound;
        const deciding = findDecidingStore(hir, bound, stores);
        if (!deciding.ok) return unknownStep(deciding.unknown_reason, deciding.stability);
        const store = deciding.store;
        const p = bound.parentOfExpr(store.node);
        if (p.tag == .VarInit && p.id < hir.vars.len) {
            const pat = hir.vars[p.id].pat;
            if (pat < hir.pats.len && hir.pats[pat] == .Ident && pat < bound.pat_symbol.len) {
                const id = bound.pat_symbol[pat];
                if (bound.isStableBinding(id)) * = _.visit(Sym{ file: exported.file, id: id });
            }
        }
        if (val := store.value) return Step{ tag: .Expression, file: exported.file, expr: val };
        if (val := findValueOfDefinition(hir, bound, store.node)) {
            _.certainty = .Expected;
            return Step{ tag: .Expression, file: exported.file, expr: val };
        }
        return simpleUnknown(.OpaqueInitializer);
    }
    fn stepSymbol(*_, symbol: Sym): Step {
        if (!_.visit(symbol)) return _.endWalkThatCameRound();
        const fs = _.context.files.slice();
        if (symbol.file >= fs.len) return simpleUnknown(.NotCompiled);
        const hir = &fs[symbol.file].hir;
        const bound = &fs[symbol.file].bound;
        if (!bound.runtime_computed) return simpleUnknown(.NotCompiled);
        if (symbol.id >= bound.symbols.len) return simpleUnknown(.UnstableBinding);
        const sinfo = bound.symbols[symbol.id];
        if (sinfo.stability == .Linked) {
            return Step{ tag: .Linked, linked: _.context.linkedBinding(symbol.file, symbol.id) };
        }
        if (sinfo.stability == .VisibleToEval) {
            let all_dead = true;
            for (st of bound.symbolStores(symbol.id)) {
                if (!_.context.isDeadStore(symbol.file, st.target)) { all_dead = false; break; }
            }
            if (sinfo.has_init_decl && all_dead) {
                _.certainty = .Expected;
            } else {
                if (val := findValueOfOnlyStore(_.context, symbol.file, hir, bound, symbol.id)) {
                    _.certainty = .Expected;
                    return Step{ tag: .Expression, file: symbol.file, expr: val };
                }
                return unknownStep(.UnstableBinding, sinfo.stability);
            }
        } else if (sinfo.stability != .Stable) {
            if (val := findValueOfOnlyStore(_.context, symbol.file, hir, bound, symbol.id)) {
                _.certainty = .Expected;
                return Step{ tag: .Expression, file: symbol.file, expr: val };
            }
            return unknownStep(.UnstableBinding, sinfo.stability);
        }
        if (bound.initialState(symbol.id) == .Undefined) _.certainty = .Expected;
        const iv = sinfo.init_val;
        if (iv.tag == .Class) return _.classStep(symbol.file, iv.id);
        if (iv.tag == .Function) {
            return Step{
                tag: .Found,
                found: StaticReferent{ tag: .Function, func_ref: FunctionRef{ file: symbol.file, function: iv.id } },
            };
        }
        if (iv.tag == .Namespace || iv.tag == .Enum) {
            return Step{
                tag: .Found,
                found: StaticReferent{
                    tag: .Namespace,
                    ns: NamespaceReferent{ tag: .Declared, declared: Sym{ file: symbol.file, id: sinfo.exported_value } },
                },
            };
        }
        if (iv.tag == .Expression) return Step{ tag: .Expression, file: symbol.file, expr: iv.id };
        if (iv.tag == .PatternProperty) {
            const end = iv.path.end();
            if (end <= bound.pattern_atoms.len) {
                let idx: u32 = end;
                while (idx > iv.path.start) { idx -= 1; _.pending_members.push(bound.pattern_atoms[idx]); }
            }
            return Step{ tag: .Expression, file: symbol.file, expr: iv.id };
        }
        if (iv.tag == .EntityName) return _.stepEntityName(symbol.file, iv.id);
        if (iv.tag == .Import) {
            return Step{ tag: .Linked, linked: _.context.linkedBinding(symbol.file, symbol.id) };
        }
        if (bound.bindingKind(symbol.id) == .Parameter) {
            if (passed := _.findArgumentOfEnteredCall(symbol)) {
                return Step{ tag: .Expression, file: passed.file, expr: passed.expr };
            }
            if (arg := findArgumentOfOnlyCall(hir, bound, symbol.id)) {
                return Step{ tag: .Expression, file: symbol.file, expr: arg };
            }
        }
        return simpleUnknown(.OpaqueInitializer);
    }
    fn stepEntityName(*_, file: FileId, import_id: ImportEqualsId): Step {
        const fs = _.context.files.slice();
        if (file >= fs.len) return simpleUnknown(.OpaqueInitializer);
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        if (import_id >= hir.import_equals.len || !hir.import_equals[import_id].is_entity) {
            return simpleUnknown(.OpaqueInitializer);
        }
        const texts = hir.import_equals[import_id].texts;
        const end = texts.end();
        if (end <= hir.text_atoms.len && texts.len > 1) {
            let idx: u32 = end;
            while (idx > texts.start + 1) { idx -= 1; _.pending_members.push(hir.text_atoms[idx]); }
        }
        const eb = if (import_id < bound.entity_root_bindings.len) bound.entity_root_bindings[import_id] else Binding{};
        return _.bindingStep(file, eb);
    }
    fn stepMember(*_, referent: StaticReferent, name: Atom): Step {
        if (referent.tag == .Namespace) {
            if (referent.ns.tag == .Module) {
                return Step{ tag: .Linked, linked: _.context.moduleExport(referent.ns.module, name) };
            }
            return _.stepDeclaredMember(referent.ns.declared, name);
        }
        if (referent.tag == .Builtin) {
            if (member := _.context.builtinMember(referent.builtin, name)) {
                _.certainty = .Expected;
                return Step{ tag: .Found, found: StaticReferent{ tag: .Builtin, builtin: member } };
            }
            return simpleUnknown(.MemberOfValue);
        }
        if (referent.tag == .Class || referent.tag == .Function) {
            if (_.follows_stored_members) return _.stepStoredMember(name);
            return simpleUnknown(.MemberOfValue);
        }
        return unknownStep(referent.unknown.tag, referent.unknown.stability);
    }
    fn stepStoredMember(*_, name: Atom): Step {
        _.answers_of_trails += 1;
        let stored: FileExpr? = null;
        for (holder of _.visited.seen()) {
            let vals = List<ExprId>{};
            _.valuesStoredInMember(holder, name, *vals);
            for (v of vals.slice()) {
                if (stored != null) return unknownStep(.UnstableBinding, .NotInitializedOnce);
                stored = FileExpr{ file: holder.file, expr: v };
            }
        }
        _.certainty = .Expected;
        _.visited.forget();
        if (st := stored) {
            if (_.followed_stores.contains(st)) return simpleUnknown(.Cycle);
            _.followed_stores.push(st);
            return Step{ tag: .Expression, file: st.file, expr: st.expr };
        }
        return simpleUnknown(.MissingMember);
    }
    fn namesHolder(hir: *const HirFile, bound: *const BoundFile, holder_id: SymbolId, expr_id: ExprId): bool {
        const inner = hir.skipTypeAssertions(expr_id);
        if (inner >= hir.exprs.len || hir.exprs[inner].tag != .Ident) return false;
        const b = bound.binding(inner);
        return b.tag == .Symbol && b.symbol == holder_id;
    }
    fn valuesStoredInMember(holder: Sym, name: Atom, out: *List<ExprId>) {
        const fs = _.context.files.slice();
        if (holder.file >= fs.len) return;
        const hir = &fs[holder.file].hir;
        const bound = &fs[holder.file].bound;
        if (fs[holder.file].has_member_stores) {
            const stores = &fs[holder.file].member_stores;
            const asgns = stores.assignments.slice();
            const key = numberOfPair(holder.id, name);
            let lo: usize = 0;
            let hi: usize = asgns.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                if (numberOfPair(asgns[mid].holder, asgns[mid].name) < key) { lo = mid + 1; } else { hi = mid; }
            }
            let idx: usize = lo;
            while (idx < asgns.len && numberOfPair(asgns[idx].holder, asgns[idx].name) == key) : (idx += 1) {
                if (!_.context.isDeadStore(holder.file, asgns[idx].target)) out.push(asgns[idx].value);
            }
            const cps = stores.copies.slice();
            lo = 0;
            hi = cps.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                if (cps[mid].holder < holder.id) { lo = mid + 1; } else { hi = mid; }
            }
            idx = lo;
            while (idx < cps.len && cps[idx].holder == holder.id) : (idx += 1) {
                if (v := _.findCopiedProperty(holder.file, cps[idx].call, name, holder.id)) out.push(v);
            }
            return;
        }
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const node = hir.exprs[eid];
            let val: ExprId? = null;
            if (node.tag == .Assign && !node.assign_has_op) {
                if (mk := hir.memberKey(node.assign_target)) {
                    if (mk.tag == .Name && mk.name == name && _.namesHolder(hir, bound, holder.id, mk.object)) {
                        if (!_.context.isDeadStore(holder.file, node.assign_target)) val = node.assign_value;
                    }
                }
            } else if (node.tag == .Call) { val = _.findCopiedProperty(holder.file, node.call_id, name, holder.id); }
            if (v := val) { if (isEvaluatedByFileBody(hir, bound, eid)) out.push(v); }
        }
    }
    fn findCopiedProperty(file: FileId, call: CallId, name: Atom, holder_id: SymbolId): ExprId? {
        const fs = _.context.files.slice();
        if (file >= fs.len) return null;
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        if (call >= hir.calls.len) return null;
        const callee = hir.skipTypeAssertions(hir.calls[call].callee);
        const bi_opt = _.context.builtinOfExpression(file, callee);
        if (bi_opt == null) return null;
        const target_opt = _.context.findTargetOfCopiedProperties(bi_opt.?);
        if (target_opt == null) return null;
        const target = target_opt.? as usize;
        const args = hir.callArgs(call);
        if (target >= args.len) return null;
        if (!_.namesHolder(hir, bound, holder_id, args[target])) return null;
        let value: ExprId? = null;
        let i: usize = target + 1;
        while (i < args.len) : (i += 1) {
            const src = hir.skipTypeAssertions(args[i]);
            if (src >= hir.exprs.len || hir.exprs[src].tag != .Object) continue;
            const props = hir.exprs[src].props;
            let p: u32 = props.start;
            while (p < props.end() && p < hir.props.len) : (p += 1) {
                const pinfo = hir.props[p];
                if (holdsValue(hir, p) && pinfo.key_tag == .Name && pinfo.key_name == name) { value = pinfo.value; }
            }
        }
        return value;
    }
    fn stepDeclaredMember(*_, container: Sym, name: Atom): Step {
        const fs = _.context.files.slice();
        if (container.file >= fs.len) return simpleUnknown(.MissingMember);
        const hir = &fs[container.file].hir;
        const bound = &fs[container.file].bound;
        const member_opt = bound.lookupExport(container.id, name);
        if (member_opt == null) return simpleUnknown(.MissingMember);
        const member = member_opt.?;
        _.certainty = .Expected;
        let value = DeclaredValue{};
        let has_container = false;
        for (d of bound.symbolDecls(member)) {
            if ((d.flags & FLAG_AMBIENT) != 0) continue;
            if (d.tag == .Fn) {
                if (d.id < hir.fns.len && hir.fns[d.id].body_tag != .None && value.tag == .None) {
                    value = DeclaredValue{ tag: .Function, id: d.id };
                }
            } else if (d.tag == .Class) {
                if (value.tag == .None) value = DeclaredValue{ tag: .Class, id: d.id };
            } else if (d.tag == .Module || d.tag == .Enum) {
                has_container = true;
            } else if (d.tag == .Interface || d.tag == .Alias) {
                continue;
            } else { return unknownStep(.UnstableBinding, .ContainerMember); }
        }
        if (value.tag == .Function) {
            return Step{
                tag: .Found,
                found: StaticReferent{ tag: .Function, func_ref: FunctionRef{ file: container.file, function: value.id } },
            };
        }
        if (value.tag == .Class) return _.classStep(container.file, value.id);
        if (has_container) {
            return Step{
                tag: .Found,
                found: StaticReferent{
                    tag: .Namespace,
                    ns: NamespaceReferent{ tag: .Declared, declared: Sym{ file: container.file, id: member } },
                },
            };
        }
        return simpleUnknown(.MissingMember);
    }
}
