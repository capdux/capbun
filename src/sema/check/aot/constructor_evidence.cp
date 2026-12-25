// Source: bun-v1.5.0 src/sema/check/aot/constructor_evidence.rs | Eco: standalone
//! Constructor evidence analysis: standing checks, property-path constructors,
//! parameter constructor propagation, initializers at paths, and method heuristics.
pub type FileId = u32; pub type FnId = u32;
pub type ExprId = u32; pub type StmtId = u32;
pub type CallId = u32; pub type ParamId = u32;
pub type PatId = u32; pub type PropId = u32;
pub type VarId = u32; pub type ExportSpecId = u32;
pub type SymbolId = u32; pub type TypeNodeId = u32;
pub type Atom = u32;
pub const ID_NONE: u32 = 0xFFFF_FFFF; pub const ATOM_NONE: Atom = 0;
pub const ATOM_PROTOTYPE: Atom = 1; pub const ATOM_PROTO: Atom = 2;
pub const ATOM_GET: Atom = 3; pub const ATOM_SET: Atom = 4;
pub const ATOM_CALL: Atom = 5; pub const ATOM_APPLY: Atom = 6;
pub const ATOM_BIND: Atom = 7; pub const ATOM_EXPORTS: Atom = 8;
pub const ATOM_DEFAULT: Atom = 9; pub const FLAG_EXPORT: u32 = 1 << 0;
pub const FLAG_DEFAULT: u32 = 1 << 1; pub const FLAG_REST: u32 = 1 << 2;
pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) need else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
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
        unsafe { let p = _.ptr.?; let i: usize = 0; while (i < s.len) : (i += 1) p[_.len_val + i] = s[i]; }
        _.len_val += s.len;
    }
    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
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
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null; _.len_val = 0;
        _.cap_val = 0;
    }
}
pub struct IdRange {
    start: u32 = 0, len: u32 = 0,
    fn end(): u32 { return _.start + _.len; }
    fn isEmpty(): bool { return _.len == 0; }
    fn positionOf(idx: u32): usize? { if (idx >= _.start && idx < _.start + _.len) return (idx - _.start) as usize; return null; }
}
pub struct FunctionRef {
    file: FileId = 0, function: FnId = 0,
    fn eql(other: FunctionRef): bool { return _.file == other.file && _.function == other.function; }
}
pub enum BinOp: u8 { EqEq, NotEq, EqEqEq, NotEqEq, Instanceof, Other }
pub enum ExprTag: u8 { Ident, This, New, Call, Assign, Dot, Index, Object, Cond, Spread, Fn, TaggedTemplate, TypeAssert, Other }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method }
pub enum VarKind: u8 { Const, Let, Var }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread }
pub enum PatKind: u8 { Ident, Array, Object, Other }
pub enum TypeNodeKind: u8 { Keyword, Named, Other }
pub enum StmtKind: u8 { Return, Expr, Other }
pub enum BindingKind: u8 { Parameter, Local, Import, Other }
pub struct AssignInfo { has_op: bool = false, target: ExprId = ID_NONE, value: ExprId = ID_NONE, }
pub struct BinaryInfo { op: BinOp = .Other, left: ExprId = ID_NONE, right: ExprId = ID_NONE, }
pub struct CondInfo { test_expr: ExprId = ID_NONE, cons: ExprId = ID_NONE, alt: ExprId = ID_NONE, }
pub struct MemberInfo { object: ExprId = ID_NONE, name: Atom = ATOM_NONE, is_named: bool = false, }
pub struct CallInfo {
    callee: ExprId = ID_NONE,
    args: IdRange = IdRange{},
}
pub struct ExprNode {
    tag: ExprTag = .Other, call_id: CallId = ID_NONE, fn_id: FnId = ID_NONE, atom: Atom = ATOM_NONE,
    inner_expr: ExprId = ID_NONE,
    assign: AssignInfo = AssignInfo{},
    binary: BinaryInfo = BinaryInfo{},
    cond: CondInfo = CondInfo{},
    member: MemberInfo = MemberInfo{},
    props: IdRange = IdRange{},
}
pub struct FnInfo {
    kind: FnKind = .Decl, flags: u32 = 0, this_ty: TypeNodeId = ID_NONE,
    params: IdRange = IdRange{},
}
pub struct VarInfo { kind: VarKind = .Const, pat: PatId = ID_NONE, flags: u32 = 0, }
pub struct ParamInfo { pat: PatId = ID_NONE, default_expr: ExprId = ID_NONE, flags: u32 = 0, }
pub struct PropInfo { kind: PropKind = .Init, key_name: Atom = ATOM_NONE, has_name_key: bool = false, value: ExprId = ID_NONE, }
pub struct StmtInfo { kind: StmtKind = .Other, expr: ExprId = ID_NONE, }
pub struct CopiedFactory { sequence: ExprId = ID_NONE, function: ExprId = ID_NONE, call: CallId = ID_NONE, }
pub struct MemberKeyResult { object: ExprId = ID_NONE, name: Atom = ATOM_NONE, is_named: bool = false, }
pub struct MemberKeyNamed { object: ExprId = ID_NONE, name: Atom = ATOM_NONE, }
pub enum BindingTag: u8 { Free, Symbol, Other }
pub struct Binding { tag: BindingTag = .Other, symbol: SymbolId = ID_NONE, }
pub enum BindingInitTag: u8 { None, Function, Expression }
pub struct BindingInitializer {
    tag: BindingInitTag = .None, fn_id: FnId = ID_NONE, expr_id: ExprId = ID_NONE,
    fn asFunction(hir: *const HirFile): FnId? {
        if (_.tag == .Function) return _.fn_id;
        if (_.tag == .Expression) {
            const inner = hir.skipTypeAssertions(_.expr_id);
            if (inner < hir.exprs.len && hir.exprs[inner].tag == .Fn) { return hir.exprs[inner].fn_id; }
        }
        return null;
    }
}
pub enum DeclTag: u8 { Fn, Var, Param }
pub struct Decl { tag: DeclTag = .Var, id: u32 = ID_NONE, }
pub enum FnOwnerTag: u8 { None, Expr, Stmt, Member, Type }
pub struct FnOwner { tag: FnOwnerTag = .None, id: u32 = ID_NONE, }
pub enum ParentTag: u8 { None, Expr, Prop, VarInit, Stmt, FnBody, Other }
pub struct Parent { tag: ParentTag = .None, id: u32 = ID_NONE, }
pub enum PatParentTag: u8 { None, Param, Var, Other }
pub struct PatParent { tag: PatParentTag = .None, id: u32 = ID_NONE, }
pub struct SymbolInfo {
    name: Atom = ATOM_NONE, kind: BindingKind = .Other, stable: bool = false, stable_beside_evals: bool = false,
    single_param_pat: PatId = ID_NONE,
    init_val: BindingInitializer = BindingInitializer{},
}
pub struct ThisStore { owner_fn: FnId = ID_NONE, name: Atom = ATOM_NONE, }
pub enum ThisOwnerTag: u8 { Function, Class }
pub struct ThisOwner { tag: ThisOwnerTag = .Function, id: u32 = ID_NONE, }
pub enum StandingTag: u8 { AsConstructor, AsSomethingElse, AsArgument }
pub struct Standing {
    tag: StandingTag = .AsSomethingElse, call: ExprId = ID_NONE, argument: ExprId = ID_NONE,
    static fn fromBool(stands: bool): Standing {
        return Standing{ tag: if (stands) .AsConstructor else .AsSomethingElse };
    }
}
pub enum InitializerHolderTag: u8 { Object, Constructor, Above }
pub struct InitializerHolder {
    tag: InitializerHolderTag = .Object, fn_id: FnId = ID_NONE, atom: Atom = ATOM_NONE,
    fn eql(other: InitializerHolder): bool { return _.tag == other.tag && _.fn_id == other.fn_id && _.atom == other.atom; }
}
pub struct PropertyPath {
    root: SymbolId = ID_NONE,
    names: List<Atom> = List<Atom>{},
    fn clone(): PropertyPath {
        let out = PropertyPath{ root: _.root };
        out.names.appendSlice(_.names.slice());
        return move out;
    }
    fn eql(other: *const PropertyPath): bool {
        if (_.root != other.root) return false;
        const a = _.names.slice(); const b = other.names.slice(); if (a.len != b.len) return false;
        let i: usize = 0;
        while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
        return true;
    }
    ~init() { _.names.~init(); }
}
pub struct FunctionAtPath {
    root: SymbolId = ID_NONE,
    names: List<Atom> = List<Atom>{},
    function: FnId = ID_NONE,
    fn cmpPath(root: SymbolId, other_names: []const Atom): i8 {
        if (_.root < root) return -1; if (_.root > root) return 1;
        const a = _.names.slice(); const min_len = if (a.len < other_names.len) a.len else other_names.len;
        let i: usize = 0;
        while (i < min_len) : (i += 1) { if (a[i] < other_names[i]) return -1; if (a[i] > other_names[i]) return 1; }
        if (a.len < other_names.len) return -1; if (a.len > other_names.len) return 1;
        return 0;
    }
    fn clone(): FunctionAtPath {
        let out = FunctionAtPath{ root: _.root, function: _.function };
        out.names.appendSlice(_.names.slice());
        return move out;
    }
    ~init() { _.names.~init(); }
}
pub struct OperandsPair { construction: CallId = ID_NONE, source: ExprId = ID_NONE, }
pub struct ConstHolding { symbol: SymbolId = ID_NONE, is_exported: bool = false, }
pub struct FnParamPair {
    function: FnId = ID_NONE, index: u32 = 0,
    fn eql(other: FnParamPair): bool { return _.function == other.function && _.index == other.index; }
    fn lessThan(other: FnParamPair): bool { if (_.function != other.function) return _.function < other.function; return _.index < other.index; }
}
pub struct FnFnPair {
    first: FnId = ID_NONE, second: FnId = ID_NONE,
    fn eql(other: FnFnPair): bool { return _.first == other.first && _.second == other.second; }
    fn lessThan(other: FnFnPair): bool { if (_.first != other.first) return _.first < other.first; return _.second < other.second; }
}
pub struct HandedOnEntry {
    param: FnParamPair = FnParamPair{},
    callee: FunctionRef = FunctionRef{},
    position: u32 = 0,
    fn eql(other: HandedOnEntry): bool { return _.param.eql(other.param) && _.callee.eql(other.callee) && _.position == other.position; }
    fn lessThan(other: HandedOnEntry): bool {
        if (!_.param.eql(other.param)) return _.param.lessThan(other.param);
        if (_.position != other.position) return _.position < other.position;
        if (_.callee.file != other.callee.file) return _.callee.file < other.callee.file;
        return _.callee.function < other.callee.function;
    }
}
pub struct CallPassingParam {
    call: CallId = ID_NONE,
    callee: FunctionRef = FunctionRef{},
}
pub enum NamedValueTag: u8 { None, Function, CallFunctionOp, Other }
pub struct NamedValue {
    tag: NamedValueTag = .None,
    func_ref: FunctionRef = FunctionRef{},
}
pub struct HirFile {
    exprs: []const ExprNode = [], calls: []const CallInfo = [], arg_ids: []const ExprId = [],
    fns: []const FnInfo = [], vars: []const VarInfo = [], params: []const ParamInfo = [], pats: []const PatKind = [],
    props: []const PropInfo = [], stmts: []const StmtInfo = [], type_nodes: []const TypeNodeKind = [],
    export_spec_count: u32 = 0, copied_factories: []const CopiedFactory = [],
    fn skipTypeAssertions(expr_id: ExprId): ExprId {
        let cur = expr_id;
        while (cur < _.exprs.len && _.exprs[cur].tag == .TypeAssert) {
            const next = _.exprs[cur].inner_expr; if (next == ID_NONE || next == cur) break;
            cur = next;
        }
        return cur;
    }
    fn typeAssertionOperand(expr_id: ExprId): ExprId? {
        if (expr_id < _.exprs.len && _.exprs[expr_id].tag == .TypeAssert) { const op = _.exprs[expr_id].inner_expr; if (op != ID_NONE) return op; }
        return null;
    }
    fn memberKey(expr_id: ExprId): MemberKeyResult? {
        if (expr_id >= _.exprs.len) return null;
        const node = _.exprs[expr_id];
        if (node.tag == .Dot || node.tag == .Index) {
            return MemberKeyResult{ object: node.member.object, name: node.member.name, is_named: node.member.is_named, };
        }
        return null;
    }
    fn memberKeyNamed(expr_id: ExprId): MemberKeyNamed? {
        if (mk := _.memberKey(expr_id)) {
            if (mk.is_named) return MemberKeyNamed{ object: mk.object, name: mk.name };
        }
        return null;
    }
    fn runtimePropertyKeyName(prop: PropId): Atom? {
        if (prop >= _.props.len) return null; if (_.props[prop].has_name_key) return _.props[prop].key_name;
        return null;
    }
    fn callArgs(call_id: CallId): []const ExprId {
        if (call_id >= _.calls.len) { let empty: [0]ExprId = undefined; return empty[0..0]; }
        const r = _.calls[call_id].args; const end = r.end(); if (end <= _.arg_ids.len) return _.arg_ids[r.start..end];
        let empty: [0]ExprId = undefined;
        return empty[0..0];
    }
    fn copiedFactoryOf(sequence: ExprId): CopiedFactory? {
        for (cf of _.copied_factories) { if (cf.sequence == sequence) return cf; }
        return null;
    }
}
pub struct BoundFile {
    expr_parents: []const Parent = [], stmt_parents: []const Parent = [], prop_owner: []const ExprId = [],
    fn_owners: []const FnOwner = [], pat_parent: []const PatParent = [], param_fn: []const FnId = [],
    expr_bindings: []const Binding = [], in_type_query: []const bool = [], symbols: []const SymbolInfo = [],
    fn_decl_symbols: []const SymbolId = [], var_decl_symbols: []const SymbolId = [],
    export_spec_bindings: []const Binding = [], called_only_where_written: []const bool = [],
    iife_calls: []const CallId = [], runtime_computed: bool = true,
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
    fn isInTypeQuery(expr_id: ExprId): bool { if (expr_id < _.in_type_query.len) return _.in_type_query[expr_id]; return false; }
    fn declaredFnSymbol(fn_id: FnId): SymbolId { if (fn_id < _.fn_decl_symbols.len) return _.fn_decl_symbols[fn_id]; return ID_NONE; }
    fn declaredVarSymbol(pat_id: PatId): SymbolId { if (pat_id < _.var_decl_symbols.len) return _.var_decl_symbols[pat_id]; return ID_NONE; }
    fn exportedBinding(spec: ExportSpecId): Binding {
        if (spec < _.export_spec_bindings.len) return _.export_spec_bindings[spec];
        return Binding{};
    }
    fn bindingKind(sym: SymbolId): BindingKind { if (sym < _.symbols.len) return _.symbols[sym].kind; return .Other; }
    fn isStableBinding(sym: SymbolId): bool { if (sym < _.symbols.len) return _.symbols[sym].stable; return false; }
    fn isStableBesideEvals(sym: SymbolId): bool { if (sym < _.symbols.len) return _.symbols[sym].stable_beside_evals; return false; }
    fn bindingInitializer(sym: SymbolId): BindingInitializer {
        if (sym < _.symbols.len) return _.symbols[sym].init_val;
        return BindingInitializer{};
    }
    fn isCalledOnlyWhereWritten(fn_id: FnId): bool {
        if (fn_id < _.called_only_where_written.len) return _.called_only_where_written[fn_id];
        return false;
    }
    fn getIifeCall(fn_id: FnId): CallId? { if (fn_id < _.iife_calls.len && _.iife_calls[fn_id] != ID_NONE) return _.iife_calls[fn_id]; return null; }
}
pub struct WrittenStores {
    named_prototype_literals: []const ExprId = [],
    fn isNamedPrototypeLiteral(literal: ExprId): bool {
        for (id of _.named_prototype_literals) { if (id == literal) return true; }
        return false;
    }
}
// --- Helper functions ported from sibling modules ---
pub fn boundSymbol(hir: *const HirFile, bound: *const BoundFile, expr_id: ExprId): SymbolId? {
    const inner = hir.skipTypeAssertions(expr_id); if (inner >= hir.exprs.len || hir.exprs[inner].tag != .Ident) return null;
    const b = bound.binding(inner); if (b.tag == .Symbol && b.symbol != ID_NONE) return b.symbol;
    return null;
}
pub fn findStableInitializer(hir: *const HirFile, bound: *const BoundFile, expr_id: ExprId): ExprId? {
    const sym = boundSymbol(hir, bound, expr_id); if (sym == null) return null;
    const s = sym.?; if (!bound.isStableBinding(s)) return null;
    const init_val = bound.bindingInitializer(s);
    if (init_val.tag == .Expression && init_val.expr_id != ID_NONE) return init_val.expr_id;
    return null;
}
pub fn findStoredFunction(hir: *const HirFile, bound: *const BoundFile, expr_id: ExprId): FnId? {
    let cur = hir.skipTypeAssertions(expr_id); let followed: [8]SymbolId = undefined; let followed_len: usize = 0;
    while (cur < hir.exprs.len) {
        const node = hir.exprs[cur]; if (node.tag == .Fn && node.fn_id != ID_NONE) return node.fn_id;
        if (node.tag != .Ident) return null;
        const sym = boundSymbol(hir, bound, cur); if (sym == null) return null;
        const s = sym.?;
        let seen = false; let i: usize = 0;
        while (i < followed_len) : (i += 1) {
            if (followed[i] == s) { seen = true; break; }
        }
        if (seen || followed_len >= 8) return null;
        followed[followed_len] = s;
        followed_len += 1;
        if (!bound.isStableBinding(s)) return null;
        const init_val = bound.bindingInitializer(s);
        if (init_val.tag == .Function && init_val.fn_id != ID_NONE) return init_val.fn_id;
        if (init_val.tag == .Expression && init_val.expr_id != ID_NONE) { cur = hir.skipTypeAssertions(init_val.expr_id); continue; }
        return null;
    }
    return null;
}
pub fn findPrototypeObjectHeldBy(hir: *const HirFile, bound: *const BoundFile, named: ExprId): ExprId? {
    let cur = hir.skipTypeAssertions(named); let followed: [8]SymbolId = undefined; let followed_len: usize = 0;
    while (cur < hir.exprs.len && hir.exprs[cur].tag == .Ident) {
        const sym = boundSymbol(hir, bound, cur); if (sym == null) return null;
        const s = sym.?;
        let seen = false; let i: usize = 0;
        while (i < followed_len) : (i += 1) {
            if (followed[i] == s) { seen = true; break; }
        }
        if (seen || followed_len >= 8) return null;
        followed[followed_len] = s;
        followed_len += 1;
        const held = findStableInitializer(hir, bound, cur); if (held == null) return null;
        cur = hir.skipTypeAssertions(held.?);
        if (mk := hir.memberKeyNamed(cur)) { if (mk.name == ATOM_PROTOTYPE) return cur; }
    }
    return null;
}
pub fn isPrototypeObject(hir: *const HirFile, bound: *const BoundFile, expr_id: ExprId): bool {
    const inner = hir.skipTypeAssertions(expr_id);
    if (mk := hir.memberKeyNamed(inner)) { if (mk.name == ATOM_PROTOTYPE) return true; }
    return findPrototypeObjectHeldBy(hir, bound, inner) != null;
}
// --- Core free functions from constructor_evidence.rs ---
fn isMemberOfReceiverOrPrototypeObject(hir: *const HirFile, bound: *const BoundFile, place: ExprId): bool {
    const mk = hir.memberKey(place); if (mk == null) return false;
    const obj = hir.skipTypeAssertions(mk.?.object); if (obj < hir.exprs.len && hir.exprs[obj].tag == .This) return true;
    return isPrototypeObject(hir, bound, obj);
}
fn isLaidAsPrototypeObject(
    hir: *const HirFile, bound: *const BoundFile, written: *const WrittenStores, literal: ExprId,
): bool {
    if (written.isNamedPrototypeLiteral(literal)) return true;
    const parent = bound.parentOfExpr(literal);
    if (parent.tag != .Expr || parent.id == ID_NONE || parent.id >= hir.exprs.len) return false;
    const node = hir.exprs[parent.id];
    if (node.tag == .Assign && !node.assign.has_op && node.assign.value == literal) { return isPrototypeObject(hir, bound, node.assign.target); }
    return false;
}
fn findStanding(
    hir: *const HirFile, bound: *const BoundFile, written: *const WrittenStores, init_value: ExprId,
    declares_this_flag: bool,
): Standing {
    let value = init_value;
    while (true) {
        const p = bound.parentOfExpr(value);
        if (p.tag == .None) return Standing{ tag: .AsSomethingElse };
        if (p.tag == .Prop) {
            let is_accessor_key = false;
            if (k := hir.runtimePropertyKeyName(p.id)) { if (k == ATOM_GET || k == ATOM_SET) is_accessor_key = true; }
            const prop_owner = if (p.id < bound.prop_owner.len) bound.prop_owner[p.id] else ID_NONE;
            const laid_proto = isLaidAsPrototypeObject(hir, bound, written, prop_owner);
            return Standing.fromBool(!declares_this_flag && !is_accessor_key && !laid_proto);
        }
        if (p.tag != .Expr) return Standing{ tag: .AsConstructor };
        if (p.id == ID_NONE || p.id >= hir.exprs.len) return Standing{ tag: .AsSomethingElse };
        if (op := hir.typeAssertionOperand(p.id)) {
            if (op == value) { value = p.id; continue; }
        }
        const node = hir.exprs[p.id];
        if (node.tag == .New) {
            const callee = if (node.call_id < hir.calls.len) hir.calls[node.call_id].callee else ID_NONE;
            return Standing.fromBool(callee == value);
        }
        if (node.tag == .Call) {
            const callee = if (node.call_id < hir.calls.len) hir.calls[node.call_id].callee else ID_NONE;
            if (callee != value) {
                return Standing{ tag: .AsArgument, call: p.id, argument: value };
            }
            return Standing{ tag: .AsSomethingElse };
        }
        if (node.tag == .TaggedTemplate) return Standing{ tag: .AsSomethingElse };
        if (node.tag == .Other && (node.binary.op == .EqEq || node.binary.op == .NotEq || node.binary.op == .EqEqEq || node.binary.op == .NotEqEq)) {
            return Standing{ tag: .AsSomethingElse };
        }
        if (node.tag == .Dot || node.tag == .Index) {
            if (mk := hir.memberKeyNamed(p.id)) { return Standing.fromBool(mk.object == value && mk.name == ATOM_PROTOTYPE); }
            return Standing{ tag: .AsSomethingElse };
        }
        if (node.tag == .Assign && !node.assign.has_op && node.assign.value == value) {
            const becomes_member = declares_this_flag && hir.memberKey(node.assign.target) != null;
            const is_recv_or_proto = isMemberOfReceiverOrPrototypeObject(hir, bound, node.assign.target);
            return Standing.fromBool(!becomes_member && !is_recv_or_proto);
        }
        return Standing{ tag: .AsConstructor };
    }
}
fn isSeenToBeConstructor(hir: *const HirFile, bound: *const BoundFile, init_value: ExprId): bool {
    let value = init_value;
    while (true) {
        const p = bound.parentOfExpr(value); if (p.tag != .Expr || p.id == ID_NONE || p.id >= hir.exprs.len) return false;
        if (op := hir.typeAssertionOperand(p.id)) {
            if (op == value) { value = p.id; continue; }
        }
        const node = hir.exprs[p.id];
        if (node.tag == .New) {
            const callee = if (node.call_id < hir.calls.len) hir.calls[node.call_id].callee else ID_NONE;
            return callee == value;
        }
        if (node.binary.op == .Instanceof) return node.binary.right == value;
        if (node.tag == .Dot || node.tag == .Index) {
            if (mk := hir.memberKeyNamed(p.id)) { return mk.object == value && mk.name == ATOM_PROTOTYPE; }
            return false;
        }
        return false;
    }
}
fn isGlobalIdent(hir: *const HirFile, bound: *const BoundFile, name_expr: ExprId): bool {
    if (name_expr >= hir.exprs.len || hir.exprs[name_expr].tag != .Ident) return false;
    return bound.binding(name_expr).tag == .Free;
}
fn isHandedOn(
    hir: *const HirFile, bound: *const BoundFile, init_value: ExprId, file: FileId, queries: *const Queries,
): bool {
    let value = init_value; let is_one_of_several = false;
    while (true) {
        const p = bound.parentOfExpr(value); if (p.tag == .VarInit) return is_one_of_several;
        if (p.tag != .Expr || p.id == ID_NONE || p.id >= hir.exprs.len) return false;
        if (op := hir.typeAssertionOperand(p.id)) {
            if (op == value) { value = p.id; continue; }
        }
        const node = hir.exprs[p.id];
        if (node.tag == .Call || node.tag == .New) {
            const callee = if (node.call_id < hir.calls.len) hir.calls[node.call_id].callee else ID_NONE;
            let passes_receiver = false;
            if (mk := hir.memberKeyNamed(callee)) {
                if (mk.name == ATOM_CALL || mk.name == ATOM_APPLY || mk.name == ATOM_BIND) { passes_receiver = true; }
            }
            let belongs_to_host = false;
            if (mk := hir.memberKey(callee)) {
                belongs_to_host = isGlobalIdent(hir, bound, mk.object);
            } else { belongs_to_host = isGlobalIdent(hir, bound, callee); }
            const calls_with_recv = queries.callsFunctionWithReceiver(file, callee);
            return callee != value && !passes_receiver && !belongs_to_host && !calls_with_recv;
        }
        if (node.tag == .Cond && node.cond.test_expr != value) { is_one_of_several = true; value = p.id; continue; }
        return false;
    }
}
fn isStoredIntoMember(hir: *const HirFile, bound: *const BoundFile, value: ExprId): bool {
    const p = bound.parentOfExpr(value); if (p.tag != .Expr || p.id == ID_NONE || p.id >= hir.exprs.len) return false;
    const node = hir.exprs[p.id];
    if (node.tag == .Assign && !node.assign.has_op && node.assign.value == value) { return hir.memberKey(node.assign.target) != null; }
    return false;
}
fn declaresThis(hir: *const HirFile, function: FnId): bool {
    if (function >= hir.fns.len) return false;
    const written = hir.fns[function].this_ty; if (written == ID_NONE || written >= hir.type_nodes.len) return false;
    return hir.type_nodes[written] != .Keyword;
}
fn findConstantHolding(hir: *const HirFile, bound: *const BoundFile, function: FnId): ConstHolding? {
    if (function >= bound.fn_owners.len) return null;
    const owner = bound.fn_owners[function]; if (owner.tag != .Expr) return null;
    const p = bound.parentOfExpr(owner.id); if (p.tag != .VarInit || p.id >= hir.vars.len) return null;
    const v = hir.vars[p.id]; if (v.kind != .Const || v.pat >= hir.pats.len || hir.pats[v.pat] != .Ident) return null;
    return ConstHolding{ symbol: bound.declaredVarSymbol(v.pat), is_exported: (v.flags & FLAG_EXPORT) != 0, };
}
fn containsSymbol(list: []const SymbolId, sym: SymbolId): bool {
    for (s of list) { if (s == sym) return true; }
    return false;
}
/// Follow `ns.math.Vector` and aliases (`const math = ns.math`) to the root symbol and path.
pub fn findPropertyPath(hir: *const HirFile, bound: *const BoundFile, init_expr: ExprId): PropertyPath? {
    let names = List<Atom>{};
    let followed = List<SymbolId>{};
    let expr_id = init_expr;
    while (true) {
        expr_id = hir.skipTypeAssertions(expr_id);
        if (mk := hir.memberKeyNamed(expr_id)) {
            if (mk.name == ATOM_PROTOTYPE || mk.name == ATOM_PROTO) return null;
            names.push(mk.name);
            expr_id = mk.object;
            continue;
        }
        const root_opt = boundSymbol(hir, bound, expr_id); if (root_opt == null) return null;
        const root = root_opt.?;
        if (!containsSymbol(followed.slice(), root)) {
            if (init_e := findStableInitializer(hir, bound, expr_id)) {
                if (hir.memberKey(hir.skipTypeAssertions(init_e)) != null) { followed.push(root); expr_id = init_e; continue; }
            }
            if (arg := findArgumentInPlace(hir, bound, root)) { followed.push(root); expr_id = arg; continue; }
        }
        return PropertyPath{ root: root, names: move names };
    }
}
fn findArgumentInPlace(hir: *const HirFile, bound: *const BoundFile, root: SymbolId): ExprId? {
    const arg_opt = findArgumentOfOnlyCall(hir, bound, root); if (arg_opt == null) return null;
    const arg = arg_opt.?; if (arg < hir.exprs.len && hir.exprs[arg].tag == .Ident) return arg;
    if (hir.memberKey(arg) != null) return arg;
    return null;
}
/// `extend(new Parent(), { .. })`: the construction call and the object literal.
pub fn findOperandsOfCopyingCall(hir: *const HirFile, value: ExprId): OperandsPair? {
    const inner = hir.skipTypeAssertions(value); if (inner >= hir.exprs.len || hir.exprs[inner].tag != .Call) return null;
    const args = hir.callArgs(hir.exprs[inner].call_id); if (args.len != 2) return null;
    const target = hir.skipTypeAssertions(args[0]); const source = hir.skipTypeAssertions(args[1]);
    if (target >= hir.exprs.len || source >= hir.exprs.len) return null;
    if (hir.exprs[target].tag == .New && hir.exprs[source].tag == .Object) {
        return OperandsPair{ construction: hir.exprs[target].call_id, source: source };
    }
    return null;
}
/// The object literal that a name holds, or whose properties a call copies into a new object.
pub fn findNamedLiteral(hir: *const HirFile, bound: *const BoundFile, name: ExprId): ExprId? {
    if (pair := findOperandsOfCopyingCall(hir, name)) return pair.source;
    let value = hir.skipTypeAssertions(name);
    let followed = List<SymbolId>{};
    while (value < hir.exprs.len && hir.exprs[value].tag == .Ident) {
        const sym_opt = boundSymbol(hir, bound, value); if (sym_opt == null) return null;
        const sym = sym_opt.?; if (containsSymbol(followed.slice(), sym)) return null;
        followed.push(sym);
        let held = findStableInitializer(hir, bound, value);
        if (held == null) held = findArgumentOfOnlyCall(hir, bound, sym); if (held == null) return null;
        value = hir.skipTypeAssertions(held.?);
    }
    const is_literal = value < hir.exprs.len && hir.exprs[value].tag == .Object; if (is_literal && !followed.isEmpty()) return value;
    return null;
}
/// The one call of a function that is called where it is written, or of the copy of a factory.
pub fn findOnlyCall(hir: *const HirFile, bound: *const BoundFile, function: FnId): CallId? {
    if (function < bound.fn_owners.len) {
        const owner = bound.fn_owners[function];
        if (owner.tag == .Expr) {
            const p = bound.parentOfExpr(owner.id);
            if (p.tag == .Expr && p.id != ID_NONE) {
                if (copied := hir.copiedFactoryOf(p.id)) { if (copied.function == owner.id) return copied.call; }
            }
        }
    }
    if (!bound.isCalledOnlyWhereWritten(function)) return null;
    return bound.getIifeCall(function);
}
fn findArgumentOfOnlyCall(hir: *const HirFile, bound: *const BoundFile, root: SymbolId): ExprId? {
    if (bound.bindingKind(root) != .Parameter || !bound.isStableBinding(root)) return null; if (root >= bound.symbols.len) return null;
    const pat = bound.symbols[root].single_param_pat; if (pat == ID_NONE || pat >= bound.pat_parent.len) return null;
    const pp = bound.pat_parent[pat]; if (pp.tag != .Param || pp.id >= bound.param_fn.len) return null;
    const param_id = pp.id; const function = bound.param_fn[param_id]; if (function == ID_NONE || function >= hir.fns.len) return null;
    if (pat >= hir.pats.len || hir.pats[pat] != .Ident) return null; if (param_id >= hir.params.len) return null;
    const pinfo = hir.params[param_id]; if (pinfo.default_expr != ID_NONE || (pinfo.flags & FLAG_REST) != 0) return null;
    const call_opt = findOnlyCall(hir, bound, function); if (call_opt == null) return null;
    const idx_opt = hir.fns[function].params.positionOf(param_id); if (idx_opt == null) return null;
    const idx = idx_opt.?; const args = hir.callArgs(call_opt.?); if (idx >= args.len) return null;
    let i: usize = 0;
    while (i <= idx) : (i += 1) { if (args[i] < hir.exprs.len && hir.exprs[args[i]].tag == .Spread) return null; }
    return hir.skipTypeAssertions(args[idx]);
}
/// The one function that is stored under the path that the expression names.
pub fn findFunctionAtPath(
    functions: []const FunctionAtPath, hir: *const HirFile, bound: *const BoundFile, named: ExprId,
): FnId? {
    if (functions.len == 0) return null;
    const path_opt = findPropertyPath(hir, bound, hir.skipTypeAssertions(named)); if (path_opt == null) return null;
    const path = path_opt.?; const path_names = path.names.slice(); if (path_names.len == 0) return null;
    let lo: usize = 0; let hi: usize = functions.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (functions[mid].cmpPath(path.root, path_names) < 0) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    if (lo >= functions.len || functions[lo].cmpPath(path.root, path_names) != 0) return null;
    if (lo + 1 < functions.len && functions[lo + 1].cmpPath(path.root, path_names) == 0) return null;
    return functions[lo].function;
}
/// `F` of `F.prototype = ..` and `F.prototype.name = ..`.
fn findStoredPrototypeOwner(hir: *const HirFile, target: ExprId): ExprId? {
    const mk1 = hir.memberKeyNamed(target); if (mk1 == null) return null;
    const obj = hir.skipTypeAssertions(mk1.?.object); if (mk1.?.name == ATOM_PROTOTYPE) return obj;
    const mk2 = hir.memberKeyNamed(obj); if (mk2 == null) return null;
    if (mk2.?.name == ATOM_PROTOTYPE) return hir.skipTypeAssertions(mk2.?.object);
    return null;
}
fn findFunctionInLiteral(hir: *const HirFile, bound: *const BoundFile, path: *const PropertyPath): FnId? {
    const init_val = bound.bindingInitializer(path.root); if (init_val.tag != .Expression || init_val.expr_id == ID_NONE) return null;
    let value = init_val.expr_id;
    const names = path.names.slice();
    let idx: usize = names.len;
    while (idx > 0) {
        idx -= 1;
        const name = names[idx]; const inner = hir.skipTypeAssertions(value);
        if (inner >= hir.exprs.len || hir.exprs[inner].tag != .Object) return null;
        const props = hir.exprs[inner].props;
        let found: ExprId? = null; let p: u32 = props.start;
        while (p < props.end() && p < hir.props.len) : (p += 1) {
            const pinfo = hir.props[p];
            if ((pinfo.kind == .Init || pinfo.kind == .Shorthand) && pinfo.has_name_key && pinfo.key_name == name) { found = pinfo.value; break; }
        }
        if (found == null) return null;
        value = found.?;
    }
    return findStoredFunction(hir, bound, value);
}
fn findAssignedFunction(hir: *const HirFile, bound: *const BoundFile, init_value: ExprId): FnId? {
    let value = init_value;
    while (true) {
        value = hir.skipTypeAssertions(value);
        if (value < hir.exprs.len) {
            const node = hir.exprs[value];
            if (node.tag == .Assign && !node.assign.has_op) { value = node.assign.value; continue; }
        }
        return findStoredFunction(hir, bound, value);
    }
}
// --- Sorting / dedup / binary search utilities ---
fn sortU32(items: []u32) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1] > key) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
fn dedupU32(list: *List<u32>) {
    let s = list.sliceMut();
    if (s.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < s.len) : (r += 1) {
        if (s[r] != s[w - 1]) { s[w] = s[r]; w += 1; }
    }
    list.len_val = w;
}
fn binarySearchU32(items: []const u32, target: u32): bool {
    let lo: usize = 0; let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2; if (items[mid] == target) return true;
        if (items[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}
fn containsU32(items: []const u32, target: u32): bool {
    for (v of items) { if (v == target) return true; }
    return false;
}
fn sortFnParamPairs(items: []FnParamPair) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && key.lessThan(items[j - 1])) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
fn dedupFnParamPairs(list: *List<FnParamPair>) {
    let s = list.sliceMut();
    if (s.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < s.len) : (r += 1) {
        if (!s[r].eql(s[w - 1])) { s[w] = s[r]; w += 1; }
    }
    list.len_val = w;
}
fn binarySearchFnParamPair(items: []const FnParamPair, target: FnParamPair): bool {
    let lo: usize = 0; let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2; if (items[mid].eql(target)) return true;
        if (items[mid].lessThan(target)) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}
fn containsFnParamPair(items: []const FnParamPair, target: FnParamPair): bool {
    for (p of items) { if (p.eql(target)) return true; }
    return false;
}
fn sortFnFnPairs(items: []FnFnPair) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && key.lessThan(items[j - 1])) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
fn dedupFnFnPairs(list: *List<FnFnPair>) {
    let s = list.sliceMut();
    if (s.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < s.len) : (r += 1) {
        if (!s[r].eql(s[w - 1])) { s[w] = s[r]; w += 1; }
    }
    list.len_val = w;
}
fn sortHandedOn(items: []HandedOnEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && key.lessThan(items[j - 1])) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
fn dedupHandedOn(list: *List<HandedOnEntry>) {
    let s = list.sliceMut();
    if (s.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < s.len) : (r += 1) {
        if (!s[r].eql(s[w - 1])) { s[w] = s[r]; w += 1; }
    }
    list.len_val = w;
}
fn compareFunctionAtPath(a: *const FunctionAtPath, b: *const FunctionAtPath): i8 {
    const ord = a.cmpPath(b.root, b.names.slice()); if (ord != 0) return ord;
    if (a.function < b.function) return -1; if (a.function > b.function) return 1;
    return 0;
}
// --- Auxiliary map records for Queries computations ---
struct PathFnGroup {
    path: PropertyPath = PropertyPath{},
    fns: List<FnId> = List<FnId>{},
    ~init() { _.path.~init(); _.fns.~init(); }
}
struct HandedToBucket {
    receiving: FnParamPair = FnParamPair{},
    params: List<FnParamPair> = List<FnParamPair>{},
    ~init() { _.params.~init(); }
}
struct InitCallEntry {
    holder: InitializerHolder = InitializerHolder{},
    name: Atom = ATOM_NONE,
}
struct FnInitCalls {
    function: FnId = ID_NONE,
    calls: List<InitCallEntry> = List<InitCallEntry>{},
    ~init() { _.calls.~init(); }
}
struct MethodEntry {
    constructor: FnId = ID_NONE, is_static: bool = false, name: Atom = ATOM_NONE,
    methods: List<FnId> = List<FnId>{},
    ~init() { _.methods.~init(); }
}
struct AboveEntry {
    constructor: FnId = ID_NONE, name: Atom = ATOM_NONE,
    owners: List<FnId> = List<FnId>{},
    ~init() { _.owners.~init(); }
}
pub struct NamedValueBinding {
    expr_id: ExprId = ID_NONE,
    value: NamedValue = NamedValue{},
}
pub struct ThisContainerEntry { expr_id: ExprId = ID_NONE, function: FnId = ID_NONE, }
pub struct ParamRefEntry {
    expr_id: ExprId = ID_NONE,
    param: FnParamPair = FnParamPair{},
}
pub struct CallCalleeEntry {
    call_expr: ExprId = ID_NONE,
    callee: FunctionRef = FunctionRef{},
}
pub struct PrototypeLinksCache {
    functions_at_paths_ready: bool = false,
    functions_at_paths: List<FunctionAtPath> = List<FunctionAtPath>{},
    params_seen_ready: bool = false,
    params_seen: List<FnParamPair> = List<FnParamPair>{},
    params_used_ready: bool = false,
    params_used: List<FnParamPair> = List<FnParamPair>{},
    decls_used_ready: bool = false,
    decls_used: List<SymbolId> = List<SymbolId>{},
    handing_this_ready: bool = false,
    handing_this: List<FnId> = List<FnId>{},
    decls_named_new_ready: bool = false,
    decls_named_new: List<SymbolId> = List<SymbolId>{},
    methods_off_new_ready: bool = false,
    methods_off_new: List<Atom> = List<Atom>{},
    fns_named_vars_ready: bool = false,
    fns_named_vars: List<FnId> = List<FnId>{},
    constructed_at_paths_ready: bool = false,
    constructed_at_paths: List<FnId> = List<FnId>{},
    initializers_at_paths_ready: bool = false,
    initializers_at_paths: List<FnFnPair> = List<FnFnPair>{},
    ctor_symbols_ready: bool = false,
    ctor_symbols: List<SymbolId> = List<SymbolId>{},
    ctor_member_names_ready: bool = false,
    ctor_member_names: List<Atom> = List<Atom>{},
    ~init() {
        for (*item of _.functions_at_paths.sliceMut()) item.~init();
        _.functions_at_paths.~init(); _.params_seen.~init();
        _.params_used.~init(); _.decls_used.~init();
        _.handing_this.~init(); _.decls_named_new.~init();
        _.methods_off_new.~init(); _.fns_named_vars.~init();
        _.constructed_at_paths.~init(); _.initializers_at_paths.~init();
        _.ctor_symbols.~init(); _.ctor_member_names.~init();
    }
}
pub struct FileContext {
    hir: HirFile = HirFile{},
    bound: BoundFile = BoundFile{},
    written: WrittenStores = WrittenStores{},
    dead_exprs: []const ExprId = [], this_containers: []const ThisContainerEntry = [],
    this_stores: []const ThisStore = [], named_values: []const NamedValueBinding = [],
    calls_passing_params: []const CallPassingParam = [], param_refs: []const ParamRefEntry = [],
    call_callees: []const CallCalleeEntry = [],
    cache: PrototypeLinksCache = PrototypeLinksCache{},
    ~init() { _.cache.~init(); }
}
pub struct Queries {
    files: List<FileContext> = List<FileContext>{},
    atom_strings: []const []const u8 = [],
    ~init() { for (*f of _.files.sliceMut()) f.~init(); _.files.~init(); }
    fn atomBytes(atom: Atom): []const u8 { if (atom < _.atom_strings.len) return _.atom_strings[atom]; return ""; }
    fn isDeadExpr(file: FileId, expr_id: ExprId): bool {
        const fs = _.files.slice(); if (file >= fs.len) return false;
        return containsU32(fs[file].dead_exprs, expr_id);
    }
    fn thisContainer(file: FileId, expr_id: ExprId): FnId? {
        const fs = _.files.slice(); if (file >= fs.len) return null;
        for (e of fs[file].this_containers) { if (e.expr_id == expr_id && e.function != ID_NONE) return e.function; }
        return null;
    }
    fn findNamedValue(file: FileId, expr_id: ExprId): NamedValue? {
        const fs = _.files.slice(); if (file >= fs.len) return null;
        for (nv of fs[file].named_values) { if (nv.expr_id == expr_id) return nv.value; }
        return null;
    }
    fn callsFunctionWithReceiver(file: FileId, callee: ExprId): bool {
        if (nv := _.findNamedValue(file, callee)) { return nv.tag == .CallFunctionOp; }
        return false;
    }
    fn findParamRef(file: FileId, expr_id: ExprId): FnParamPair? {
        const fs = _.files.slice(); if (file >= fs.len) return null;
        for (pr of fs[file].param_refs) { if (pr.expr_id == expr_id) return pr.param; }
        return null;
    }
    fn findCallee(file: FileId, call_expr: ExprId): FunctionRef? {
        const fs = _.files.slice(); if (file >= fs.len) return null;
        for (cc of fs[file].call_callees) { if (cc.call_expr == call_expr) return cc.callee; }
        return null;
    }
    fn findPositionOfArgument(file: FileId, call_expr: ExprId, argument: ExprId): u32? {
        const fs = _.files.slice(); if (file >= fs.len) return null;
        const hir = &fs[file].hir; if (call_expr >= hir.exprs.len || hir.exprs[call_expr].tag != .Call) return null;
        const args = hir.callArgs(hir.exprs[call_expr].call_id);
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            if (args[i] < hir.exprs.len && hir.exprs[args[i]].tag == .Spread) return null; if (args[i] == argument) return i as u32;
        }
        return null;
    }
    pub fn functionsAtPaths(*_, file: FileId): []const FunctionAtPath {
        const fs = _.files.sliceMut();
        if (file >= fs.len) { let empty: [0]FunctionAtPath = undefined; return empty[0..0]; }
        if (!fs[file].cache.functions_at_paths_ready) { _.computeFunctionsAtPaths(file); }
        return _.files.slice()[file].cache.functions_at_paths.slice();
    }
    fn findPathsNamedByNew(file: FileId, out: *List<PropertyPath>) {
        const fs = _.files.slice(); if (file >= fs.len) return;
        const hir = &fs[file].hir; const bound = &fs[file].bound;
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            if (hir.exprs[eid].tag != .New) continue;
            const call_id = hir.exprs[eid].call_id; if (call_id >= hir.calls.len) continue;
            const callee = hir.skipTypeAssertions(hir.calls[call_id].callee); if (hir.memberKey(callee) == null) continue;
            if (path := findPropertyPath(hir, bound, callee)) {
                let exists = false;
                for (p of out.slice()) {
                    if (p.eql(&path)) { exists = true; break; }
                }
                if (!exists) out.push(move path);
            }
        }
    }
    fn computeFunctionsAtPaths(*_, file: FileId) {
        const fs = _.files.slice(); if (file >= fs.len) return;
        const hir = &fs[file].hir; const bound = &fs[file].bound;
        let paths_named_by_new = List<PropertyPath>{};
        let computed_new_paths = false;
        let collected = List<FunctionAtPath>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const node = hir.exprs[eid]; if (node.tag != .Assign || node.assign.has_op) continue;
            const target = node.assign.target; const value = node.assign.value; if (hir.memberKey(target) == null) continue;
            let fn_opt = findAssignedFunction(hir, bound, value);
            if (fn_opt == null) {
                const val_inner = hir.skipTypeAssertions(value);
                if (val_inner < hir.exprs.len && hir.exprs[val_inner].tag == .Call) {
                    if (!computed_new_paths) { _.findPathsNamedByNew(file, *paths_named_by_new); computed_new_paths = true; }
                    if (!paths_named_by_new.isEmpty()) {
                        if (tp := findPropertyPath(hir, bound, target)) {
                            let is_named = false;
                            for (np of paths_named_by_new.slice()) {
                                if (np.eql(&tp)) { is_named = true; break; }
                            }
                            if (is_named) {
                                if (nv := _.findNamedValue(file, val_inner)) {
                                    if (nv.tag == .Function && nv.func_ref.file == file) { fn_opt = nv.func_ref.function; }
                                }
                            }
                        }
                    }
                }
            }
            if (fn_opt == null || _.isDeadExpr(file, eid)) continue;
            if (path := findPropertyPath(hir, bound, target)) {
                collected.push(FunctionAtPath{ root: path.root, names: move path.names, function: fn_opt.?, });
            }
        }
        // Insertion sort collected by (cmpPath, function)
        let s = collected.sliceMut(); let i: usize = 1;
        while (i < s.len) : (i += 1) {
            let j: usize = i;
            while (j > 0 && compareFunctionAtPath(&s[j], &s[j - 1]) < 0) : (j -= 1) { const tmp = s[j]; s[j] = s[j - 1]; s[j - 1] = tmp; }
        }
        // Dedup into cache
        const fs_mut = _.files.sliceMut();
        fs_mut[file].cache.functions_at_paths.clear();
        let idx: usize = 0;
        while (idx < s.len) : (idx += 1) {
            if (idx > 0 && compareFunctionAtPath(&s[idx], &s[idx - 1]) == 0) continue;
            fs_mut[file].cache.functions_at_paths.push(s[idx].clone());
        }
        fs_mut[file].cache.functions_at_paths_ready = true;
        for (*p of paths_named_by_new.sliceMut()) p.~init();
        for (*c of collected.sliceMut()) c.~init();
    }
    fn computeParametersSeenToBeConstructors(*_, file: FileId) {
        const fs = _.files.slice(); if (file >= fs.len) return;
        const hir = &fs[file].hir; const bound = &fs[file].bound;
        let seen = List<FnParamPair>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            if (hir.exprs[eid].tag != .Ident) continue;
            if (!isSeenToBeConstructor(hir, bound, eid) || bound.isInTypeQuery(eid)) continue;
            if (pr := _.findParamRef(file, eid)) seen.push(pr);
        }
        sortFnParamPairs(seen.sliceMut()); dedupFnParamPairs(*seen);
        const fs_mut = _.files.sliceMut();
        fs_mut[file].cache.params_seen.clear(); fs_mut[file].cache.params_seen.appendSlice(seen.slice());
        fs_mut[file].cache.params_seen_ready = true;
    }
    fn parametersSeenToBeConstructors(*_, file: FileId): []const FnParamPair {
        const fs = _.files.slice();
        if (file >= fs.len) { let empty: [0]FnParamPair = undefined; return empty[0..0]; }
        if (!fs[file].cache.params_seen_ready) { _.computeParametersSeenToBeConstructors(file); }
        return _.files.slice()[file].cache.params_seen.slice();
    }
    fn computeParametersUsedLikeConstructors(*_, file: FileId) {
        let used = List<FnParamPair>{};
        used.appendSlice(_.parametersSeenToBeConstructors(file));
        let handed_on = List<HandedOnEntry>{};
        {
            const fs = _.files.slice();
            if (file < fs.len) {
                const hir = &fs[file].hir;
                for (passing of fs[file].calls_passing_params) {
                    const args = hir.callArgs(passing.call);
                    let pos: usize = 0;
                    while (pos < args.len) : (pos += 1) {
                        const arg = args[pos]; if (arg < hir.exprs.len && hir.exprs[arg].tag == .Spread) break;
                        if (pr := _.findParamRef(file, arg)) {
                            handed_on.push(HandedOnEntry{ param: pr, callee: passing.callee, position: pos as u32, });
                        }
                    }
                }
            }
        }
        sortHandedOn(handed_on.sliceMut()); dedupHandedOn(*handed_on);
        let buckets = List<HandedToBucket>{};
        for (entry of handed_on.slice()) {
            const receiving = FnParamPair{ function: entry.callee.function, index: entry.position };
            if (entry.callee.file == file) {
                let found = false;
                for (*b of buckets.sliceMut()) {
                    if (b.receiving.eql(receiving)) { b.params.push(entry.param); found = true; break; }
                }
                if (!found) {
                    let nb = HandedToBucket{ receiving: receiving };
                    nb.params.push(entry.param);
                    buckets.push(move nb);
                }
                continue;
            }
            const seen_there = _.parametersSeenToBeConstructors(entry.callee.file);
            if (binarySearchFnParamPair(seen_there, receiving) && !containsFnParamPair(used.slice(), entry.param)) { used.push(entry.param); }
        }
        let followed: usize = 0;
        while (followed < used.len()) {
            const receiving = used.slice()[followed];
            followed += 1;
            for (b of buckets.slice()) {
                if (!b.receiving.eql(receiving)) continue;
                for (p of b.params.slice()) { if (!containsFnParamPair(used.slice(), p)) used.push(p); }
            }
        }
        sortFnParamPairs(used.sliceMut()); dedupFnParamPairs(*used);
        const fs_mut = _.files.sliceMut();
        fs_mut[file].cache.params_used.clear(); fs_mut[file].cache.params_used.appendSlice(used.slice());
        fs_mut[file].cache.params_used_ready = true;
        for (*b of buckets.sliceMut()) b.~init();
    }
    fn standsWhereAConstructorStands(*_, file: FileId, value: ExprId, declares_this_flag: bool): bool {
        const fs = _.files.slice(); if (file >= fs.len) return false;
        const standing = findStanding(&fs[file].hir, &fs[file].bound, &fs[file].written, value, declares_this_flag);
        if (standing.tag == .AsConstructor) return true; if (standing.tag == .AsSomethingElse) return false;
        const callee_opt = _.findCallee(file, standing.call); if (callee_opt == null) return false;
        const callee = callee_opt.?; const pos_opt = _.findPositionOfArgument(file, standing.call, standing.argument);
        if (pos_opt == null) return false; if (callee.file >= _.files.len()) return false;
        if (!_.files.slice()[callee.file].cache.params_used_ready) { _.computeParametersUsedLikeConstructors(callee.file); }
        const used = _.files.slice()[callee.file].cache.params_used.slice();
        return binarySearchFnParamPair(used, FnParamPair{ function: callee.function, index: pos_opt.? });
    }
    fn computeDeclarationsUsedLikeConstructors(*_, file: FileId) {
        const fs = _.files.slice(); if (file >= fs.len) return;
        const hir = &fs[file].hir; const bound = &fs[file].bound;
        let unused = List<SymbolId>{};
        let declaring_this = List<SymbolId>{};
        let used = List<SymbolId>{};
        let fid: u32 = 0;
        while (fid < hir.fns.len) : (fid += 1) {
            const finfo = hir.fns[fid];
            let sym: SymbolId = ID_NONE; let is_exported = false;
            if (finfo.kind == .Decl) {
                sym = bound.declaredFnSymbol(fid);
                is_exported = (finfo.flags & (FLAG_EXPORT | FLAG_DEFAULT)) != 0;
            } else if (finfo.kind == .Expr) {
                if (ch := findConstantHolding(hir, bound, fid)) {
                    sym = ch.symbol;
                    is_exported = ch.is_exported;
                } else { continue; }
            } else { continue; }
            if (sym == ID_NONE) continue;
            if (declaresThis(hir, fid) && !containsU32(declaring_this.slice(), sym)) { declaring_this.push(sym); }
            if (is_exported) {
                used.push(sym);
            } else if (!containsU32(unused.slice(), sym)) { unused.push(sym); }
        }
        let spec: u32 = 0;
        while (spec < hir.export_spec_count) : (spec += 1) {
            const b = bound.exportedBinding(spec);
            if (b.tag == .Symbol && b.symbol != ID_NONE) {
                let us = unused.sliceMut(); let idx: usize = 0;
                while (idx < us.len) : (idx += 1) {
                    if (us[idx] == b.symbol) { us[idx] = ID_NONE; used.push(b.symbol); break; }
                }
            }
        }
        let has_unused = false;
        for (u of unused.slice()) {
            if (u != ID_NONE) { has_unused = true; break; }
        }
        if (has_unused) {
            let eid: u32 = 0;
            while (eid < hir.exprs.len) : (eid += 1) {
                if (hir.exprs[eid].tag != .Ident) continue;
                const b = bound.binding(eid); if (b.tag != .Symbol || b.symbol == ID_NONE) continue;
                const sym = b.symbol; if (!containsU32(unused.slice(), sym)) continue;
                if (bound.isInTypeQuery(eid)) continue; if (_.isStoredAsMethod(hir, bound, eid, sym)) continue;
                const decl_this = containsU32(declaring_this.slice(), sym);
                if (_.standsWhereAConstructorStands(file, eid, decl_this)) {
                    let us = unused.sliceMut(); let k: usize = 0;
                    while (k < us.len) : (k += 1) { if (us[k] == sym) us[k] = ID_NONE; }
                    used.push(sym);
                }
            }
        }
        sortU32(used.sliceMut()); dedupU32(*used);
        const fs_mut = _.files.sliceMut();
        fs_mut[file].cache.decls_used.clear(); fs_mut[file].cache.decls_used.appendSlice(used.slice());
        fs_mut[file].cache.decls_used_ready = true;
    }
    /// `setScope`, `_call`. A name of one or two letters may come from a minifier.
    fn isNameOfMethod(name: Atom): bool {
        const bytes = _.atomBytes(name); if (bytes.len <= 2) return false;
        let start: usize = 0;
        while (start < bytes.len && bytes[start] == '_') : (start += 1) {}
        if (start >= bytes.len) return false;
        return bytes[start] >= 'a' && bytes[start] <= 'z';
    }
    /// `exports.setScope = setScope`, `{ setScope: setScope }`, `{ get setScope() { return setScope; } }`
    fn isStoredAsMethod(hir: *const HirFile, bound: *const BoundFile, reference: ExprId, function_sym: SymbolId): bool {
        let p = bound.parentOfExpr(reference);
        if (p.tag == .Stmt && p.id < hir.stmts.len && hir.stmts[p.id].kind == .Return) { p = bound.parentOfStmt(p.id); }
        if (p.tag == .FnBody) {
            if (p.id >= bound.fn_owners.len) return false;
            const owner = bound.fn_owners[p.id]; if (owner.tag != .Expr) return false;
            p = bound.parentOfExpr(owner.id);
            if (p.tag != .Prop) return false;
        }
        let name: Atom = ATOM_NONE;
        if (p.tag == .Prop) {
            if (k := hir.runtimePropertyKeyName(p.id)) {
                name = k;
            } else { return false; }
        } else if (p.tag == .Expr) {
            if (p.id == ID_NONE || p.id >= hir.exprs.len) return false;
            const node = hir.exprs[p.id];
            if (node.tag != .Assign || node.assign.has_op || node.assign.value != reference) return false;
            if (mk := hir.memberKeyNamed(node.assign.target)) {
                name = mk.name;
            } else { return false; }
        } else { return false; }
        if (name == ATOM_EXPORTS || name == ATOM_DEFAULT) return false; if (function_sym >= bound.symbols.len) return false;
        return _.isNameOfMethod(name) && _.isNameOfMethod(bound.symbols[function_sym].name);
    }
    fn computeFunctionsHandingThisOn(*_, file: FileId) {
        const fs = _.files.slice(); if (file >= fs.len) return;
        const hir = &fs[file].hir; const bound = &fs[file].bound;
        let functions = List<FnId>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            if (hir.exprs[eid].tag != .This) continue; if (!isHandedOn(hir, bound, eid, file, _) || _.isDeadExpr(file, eid)) continue;
            if (fid := _.thisContainer(file, eid)) {
                if (fid < hir.fns.len && (hir.fns[fid].kind == .Decl || hir.fns[fid].kind == .Expr) && !declaresThis(hir, fid)) {
                    functions.push(fid);
                }
            }
        }
        sortU32(functions.sliceMut()); dedupU32(*functions);
        const fs_mut = _.files.sliceMut();
        fs_mut[file].cache.handing_this.clear(); fs_mut[file].cache.handing_this.appendSlice(functions.slice());
        fs_mut[file].cache.handing_this_ready = true;
    }
    pub fn handsThisOn(*_, func_ref: FunctionRef): bool {
        if (func_ref.file >= _.files.len()) return false;
        if (!_.files.slice()[func_ref.file].cache.handing_this_ready) { _.computeFunctionsHandingThisOn(func_ref.file); }
        return binarySearchU32(_.files.slice()[func_ref.file].cache.handing_this.slice(), func_ref.function);
    }
    fn computeDeclarationsNamedByNew(*_, file: FileId) {
        const fs = _.files.slice(); if (file >= fs.len) return;
        const hir = &fs[file].hir; const bound = &fs[file].bound;
        let named = List<SymbolId>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            if (hir.exprs[eid].tag != .New) continue;
            const call_id = hir.exprs[eid].call_id; if (call_id >= hir.calls.len) continue;
            const callee = hir.skipTypeAssertions(hir.calls[call_id].callee);
            if (callee < hir.exprs.len && hir.exprs[callee].tag == .Ident) {
                const b = bound.binding(callee); if (b.tag == .Symbol && b.symbol != ID_NONE) named.push(b.symbol);
            }
        }
        sortU32(named.sliceMut()); dedupU32(*named);
        const fs_mut = _.files.sliceMut();
        fs_mut[file].cache.decls_named_new.clear(); fs_mut[file].cache.decls_named_new.appendSlice(named.slice());
        fs_mut[file].cache.decls_named_new_ready = true;
    }
    /// `new State().init(..)`, `this.state = new State(); this.state.init(..)`
    fn computeMethodsCalledOffNewObjects(*_, file: FileId) {
        const fs = _.files.slice(); if (file >= fs.len) return;
        const hir = &fs[file].hir; const bound = &fs[file].bound;
        let holders = List<Atom>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const node = hir.exprs[eid]; if (node.tag != .Assign || node.assign.has_op) continue;
            if (mk := hir.memberKeyNamed(node.assign.target)) {
                const val = hir.skipTypeAssertions(node.assign.value);
                if (val < hir.exprs.len && hir.exprs[val].tag == .New) { if (!containsU32(holders.slice(), mk.name)) holders.push(mk.name); }
            }
        }
        let names = List<Atom>{};
        eid = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const node = hir.exprs[eid]; if (node.tag != .Call || node.call_id >= hir.calls.len) continue;
            const callee = hir.skipTypeAssertions(hir.calls[node.call_id].callee); const mk_opt = hir.memberKeyNamed(callee);
            if (mk_opt == null) continue;
            const mk = mk_opt.?; const obj = hir.skipTypeAssertions(mk.object);
            let is_constructed = false;
            if (obj < hir.exprs.len) {
                const otag = hir.exprs[obj].tag;
                if (otag == .New) {
                    is_constructed = true;
                } else if (otag == .Ident) {
                    const b = bound.binding(obj);
                    if (b.tag == .Symbol && b.symbol != ID_NONE) {
                        const iv = bound.bindingInitializer(b.symbol);
                        if (iv.tag == .Expression) {
                            const iv_e = hir.skipTypeAssertions(iv.expr_id);
                            is_constructed = iv_e < hir.exprs.len && hir.exprs[iv_e].tag == .New;
                        }
                    }
                } else if (omk := hir.memberKeyNamed(obj)) { is_constructed = containsU32(holders.slice(), omk.name); }
            }
            if (is_constructed && !containsU32(names.slice(), mk.name)) names.push(mk.name);
        }
        const fs_mut = _.files.sliceMut();
        fs_mut[file].cache.methods_off_new.clear(); fs_mut[file].cache.methods_off_new.appendSlice(names.slice());
        fs_mut[file].cache.methods_off_new_ready = true;
    }
    pub fn methodsCalledOffNewObjects(*_, file: FileId): []const Atom {
        if (file >= _.files.len()) { let empty: [0]Atom = undefined; return empty[0..0]; }
        if (!_.files.slice()[file].cache.methods_off_new_ready) { _.computeMethodsCalledOffNewObjects(file); }
        return _.files.slice()[file].cache.methods_off_new.slice();
    }
    fn computeFunctionsNamedThroughVariables(*_, file: FileId) {
        const fs = _.files.slice(); if (file >= fs.len) return;
        const hir = &fs[file].hir;
        let named = List<FnId>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            if (hir.exprs[eid].tag != .New) continue;
            const call_id = hir.exprs[eid].call_id; if (call_id >= hir.calls.len) continue;
            const callee = hir.skipTypeAssertions(hir.calls[call_id].callee);
            if (callee < hir.exprs.len && hir.exprs[callee].tag == .Ident) {
                if (nv := _.findNamedValue(file, callee)) {
                    if (nv.tag == .Function && nv.func_ref.file == file) { named.push(nv.func_ref.function); }
                }
            }
        }
        sortU32(named.sliceMut()); dedupU32(*named);
        const fs_mut = _.files.sliceMut();
        fs_mut[file].cache.fns_named_vars.clear(); fs_mut[file].cache.fns_named_vars.appendSlice(named.slice());
        fs_mut[file].cache.fns_named_vars_ready = true;
    }
    fn functionsNamedThroughVariables(*_, file: FileId): []const FnId {
        if (file >= _.files.len()) { let empty: [0]FnId = undefined; return empty[0..0]; }
        if (!_.files.slice()[file].cache.fns_named_vars_ready) { _.computeFunctionsNamedThroughVariables(file); }
        return _.files.slice()[file].cache.fns_named_vars.slice();
    }
    fn isNamedThroughVariables(*_, func_ref: FunctionRef): bool {
        return binarySearchU32(_.functionsNamedThroughVariables(func_ref.file), func_ref.function);
    }
    fn insertPathGroup(held: *List<PathFnGroup>, hir: *const HirFile, bound: *const BoundFile, move path: PropertyPath) {
        for (g of held.slice()) { if (g.path.eql(&path)) return; }
        let group = PathFnGroup{ path: move path };
        if (f := findFunctionInLiteral(hir, bound, &group.path)) group.fns.push(f);
        held.push(move group);
    }
    /// Functions that `new ns.math.Vector(..)` names: one function stored under that path.
    fn computeConstructedAtPaths(*_, file: FileId) {
        const fs = _.files.slice(); if (file >= fs.len) return;
        const hir = &fs[file].hir; const bound = &fs[file].bound;
        let held = List<PathFnGroup>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            if (hir.exprs[eid].tag != .New) continue;
            const call_id = hir.exprs[eid].call_id; if (call_id >= hir.calls.len) continue;
            const callee = hir.skipTypeAssertions(hir.calls[call_id].callee);
            if (path := findPropertyPath(hir, bound, callee)) { if (!path.names.isEmpty()) _.insertPathGroup(*held, hir, bound, move path); }
        }
        eid = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const node = hir.exprs[eid]; if (node.tag != .Assign || node.assign.has_op) continue;
            if (ctor := findStoredPrototypeOwner(hir, node.assign.target)) {
                if (path := findPropertyPath(hir, bound, ctor)) { if (!path.names.isEmpty()) _.insertPathGroup(*held, hir, bound, move path); }
            }
        }
        if (held.isEmpty()) {
            const fs_mut = _.files.sliceMut();
            fs_mut[file].cache.constructed_at_paths.clear(); fs_mut[file].cache.constructed_at_paths_ready = true;
            return;
        }
        eid = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const node = hir.exprs[eid]; if (node.tag != .Assign || node.assign.has_op) continue;
            if (hir.memberKey(node.assign.target) == null || _.isDeadExpr(file, eid)) continue;
            if (path := findPropertyPath(hir, bound, node.assign.target)) {
                if (fn_id := findAssignedFunction(hir, bound, node.assign.value)) {
                    for (*g of held.sliceMut()) {
                        if (g.path.eql(&path)) { if (!containsU32(g.fns.slice(), fn_id)) g.fns.push(fn_id); break; }
                    }
                }
            }
        }
        let constructed = List<FnId>{};
        for (g of held.slice()) { if (g.fns.len() == 1) constructed.push(g.fns.slice()[0]); }
        sortU32(constructed.sliceMut()); dedupU32(*constructed);
        const fs_mut = _.files.sliceMut();
        fs_mut[file].cache.constructed_at_paths.clear(); fs_mut[file].cache.constructed_at_paths.appendSlice(constructed.slice());
        fs_mut[file].cache.constructed_at_paths_ready = true;
        for (*g of held.sliceMut()) g.~init();
    }
    fn isConstructedAtPath(*_, func_ref: FunctionRef): bool {
        if (func_ref.file >= _.files.len()) return false;
        if (!_.files.slice()[func_ref.file].cache.constructed_at_paths_ready) { _.computeConstructedAtPaths(func_ref.file); }
        return binarySearchU32(_.files.slice()[func_ref.file].cache.constructed_at_paths.slice(), func_ref.function);
    }
    fn functionsNamedByNew(*_, file: FileId, out: *List<FnId>) {
        if (file >= _.files.len()) return; if (!_.files.slice()[file].bound.runtime_computed) return;
        if (!_.files.slice()[file].cache.decls_named_new_ready) { _.computeDeclarationsNamedByNew(file); }
        const fs = _.files.slice(); const hir = &fs[file].hir; const bound = &fs[file].bound;
        for (sym of fs[file].cache.decls_named_new.slice()) {
            if (!bound.isStableBesideEvals(sym)) continue;
            if (fid := bound.bindingInitializer(sym).asFunction(hir)) { if (fid < hir.fns.len && hir.fns[fid].kind != .Arrow) out.push(fid); }
        }
    }
    fn resolveConstructorExpr(
        paths: []const FunctionAtPath,
        hir: *const HirFile,
        bound: *const BoundFile,
        named: ExprId,
    ): FnId? {
        const inner = hir.skipTypeAssertions(named); if (f := findStoredFunction(hir, bound, inner)) return f;
        if (f := findFunctionAtPath(paths, hir, bound, inner)) return f;
        if (path := findPropertyPath(hir, bound, inner)) { return findFunctionInLiteral(hir, bound, &path); }
        return null;
    }
    fn resolvePrototypeOwnerExpr(
        paths: []const FunctionAtPath,
        hir: *const HirFile,
        bound: *const BoundFile,
        named: ExprId,
    ): FnId? {
        const inner = hir.skipTypeAssertions(named); const held = findPrototypeObjectHeldBy(hir, bound, inner);
        const obj = held ?? inner; const mk = hir.memberKeyNamed(obj); if (mk == null || mk.?.name != ATOM_PROTOTYPE) return null;
        return _.resolveConstructorExpr(paths, hir, bound, mk.?.object);
    }
    /// Functions that fill the object of a constructor named by `new`.
    fn computeInitializersAtPaths(*_, file: FileId) {
        if (file >= _.files.len()) return;
        if (!_.files.slice()[file].cache.constructed_at_paths_ready) { _.computeConstructedAtPaths(file); }
        let constructed = List<FnId>{};
        _.functionsNamedByNew(file, *constructed);
        constructed.appendSlice(_.files.slice()[file].cache.constructed_at_paths.slice());
        constructed.appendSlice(_.functionsNamedThroughVariables(file));
        sortU32(constructed.sliceMut()); dedupU32(*constructed);
        if (constructed.isEmpty()) {
            const fs_mut = _.files.sliceMut();
            fs_mut[file].cache.initializers_at_paths.clear(); fs_mut[file].cache.initializers_at_paths_ready = true;
            return;
        }
        const paths = _.functionsAtPaths(file); const fs = _.files.slice();
        const hir = &fs[file].hir; const bound = &fs[file].bound;
        let calls = List<FnInitCalls>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const node = hir.exprs[eid]; if (node.tag != .Call || node.call_id >= hir.calls.len) continue;
            const callee = hir.skipTypeAssertions(hir.calls[node.call_id].callee); const mk_opt = hir.memberKeyNamed(callee);
            if (mk_opt == null) continue;
            const mk = mk_opt.?; const obj = hir.skipTypeAssertions(mk.object);
            let recv_expr: ExprId = ID_NONE; let has_method = false;
            let holder = InitializerHolder{};
            let method_name: Atom = ATOM_NONE;
            if (obj < hir.exprs.len && hir.exprs[obj].tag == .This) {
                recv_expr = obj;
                holder = InitializerHolder{ tag: .Object };
                method_name = mk.name;
                has_method = true;
            } else if (mk.name == ATOM_APPLY || mk.name == ATOM_CALL) {
                const args = hir.callArgs(node.call_id); if (args.len == 0) continue;
                const first_arg = hir.skipTypeAssertions(args[0]);
                if (first_arg >= hir.exprs.len || hir.exprs[first_arg].tag != .This) continue;
                const hmk_opt = hir.memberKeyNamed(obj); if (hmk_opt == null) continue;
                const hmk = hmk_opt.?; const hobj = hir.skipTypeAssertions(hmk.object);
                recv_expr = first_arg;
                method_name = hmk.name;
                if (hobj < hir.exprs.len && hir.exprs[hobj].tag == .This) {
                    holder = InitializerHolder{ tag: .Object };
                    has_method = true;
                } else if (amk := hir.memberKeyNamed(hobj)) {
                    const aobj = hir.skipTypeAssertions(amk.object);
                    if (aobj < hir.exprs.len && hir.exprs[aobj].tag == .This) {
                        holder = InitializerHolder{ tag: .Above, atom: amk.name };
                        has_method = true;
                    } else if (ctor_fn := _.resolveConstructorExpr(paths, hir, bound, hobj)) {
                        holder = InitializerHolder{ tag: .Constructor, fn_id: ctor_fn };
                        has_method = true;
                    }
                } else if (ctor_fn := _.resolveConstructorExpr(paths, hir, bound, hobj)) {
                    holder = InitializerHolder{ tag: .Constructor, fn_id: ctor_fn };
                    has_method = true;
                }
            }
            if (!has_method) continue;
            if (container_fn := _.thisContainer(file, recv_expr)) {
                let found = false;
                for (*fc of calls.sliceMut()) {
                    if (fc.function == container_fn) {
                        fc.calls.push(InitCallEntry{ holder: holder, name: method_name });
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    let nfc = FnInitCalls{ function: container_fn };
                    nfc.calls.push(InitCallEntry{ holder: holder, name: method_name });
                    calls.push(move nfc);
                }
            }
        }
        let any_called = false;
        for (c of constructed.slice()) {
            for (fc of calls.slice()) {
                if (fc.function == c) { any_called = true; break; }
            }
            if (any_called) break;
        }
        if (!any_called) {
            const fs_mut = _.files.sliceMut();
            fs_mut[file].cache.initializers_at_paths.clear(); fs_mut[file].cache.initializers_at_paths_ready = true;
            for (*fc of calls.sliceMut()) fc.~init();
            return;
        }
        let methods = List<MethodEntry>{};
        let above = List<AboveEntry>{};
        eid = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const node = hir.exprs[eid]; if (node.tag != .Assign || node.assign.has_op) continue;
            const mk_opt = hir.memberKeyNamed(node.assign.target); if (mk_opt == null) continue;
            const mk = mk_opt.?; const on_proto = _.resolvePrototypeOwnerExpr(paths, hir, bound, mk.object);
            let ctor_opt = on_proto;
            if (ctor_opt == null) ctor_opt = _.resolveConstructorExpr(paths, hir, bound, mk.object);
            if (ctor_opt == null || _.isDeadExpr(file, eid)) continue;
            const ctor = ctor_opt.?;
            let lit_opt: ExprId? = null;
            if (mk.name == ATOM_PROTOTYPE) lit_opt = findNamedLiteral(hir, bound, node.assign.value);
            const literal = lit_opt ?? hir.skipTypeAssertions(node.assign.value);
            if (on_proto == null && mk.name == ATOM_PROTOTYPE && literal < hir.exprs.len && hir.exprs[literal].tag == .Object) {
                const props = hir.exprs[literal].props;
                let p: u32 = props.start;
                while (p < props.end() && p < hir.props.len) : (p += 1) {
                    const pinfo = hir.props[p]; if (pinfo.kind != .Init && pinfo.kind != .Shorthand && pinfo.kind != .Method) continue;
                    if (!pinfo.has_name_key) continue;
                    if (m := findStoredFunction(hir, bound, pinfo.value)) { _.recordMethod(*methods, ctor, false, pinfo.key_name, m); }
                }
            } else if (m := findAssignedFunction(hir, bound, node.assign.value)) {
                _.recordMethod(*methods, ctor, on_proto == null, mk.name, m);
            } else if (on_proto != null) {
                if (owner := _.resolvePrototypeOwnerExpr(paths, hir, bound, node.assign.value)) { _.recordAbove(*above, ctor, mk.name, owner); }
            }
        }
        let initializers = List<FnFnPair>{};
        for (ctor of constructed.slice()) {
            let found = List<FnId>{};
            let next: usize = 0; let container = ctor;
            while (true) {
                for (fc of calls.slice()) {
                    if (fc.function != container) continue;
                    for (entry of fc.calls.slice()) {
                        let key_ctor: FnId = ID_NONE; let key_static = false;
                        if (entry.holder.tag == .Object) {
                            key_ctor = ctor;
                            key_static = false;
                        } else if (entry.holder.tag == .Constructor) {
                            key_ctor = entry.holder.fn_id;
                            key_static = true;
                        } else {
                            if (owner := _.lookupSingleAbove(above.slice(), ctor, entry.holder.atom)) { key_ctor = owner; key_static = false; }
                        }
                        if (key_ctor == ID_NONE) continue;
                        if (m := _.lookupSingleMethod(methods.slice(), key_ctor, key_static, entry.name)) {
                            if (!containsU32(found.slice(), m)) found.push(m);
                        }
                    }
                }
                if (next >= found.len()) break;
                container = found.slice()[next];
                next += 1;
            }
            for (m of found.slice()) {
                initializers.push(FnFnPair{ first: ctor, second: m });
            }
        }
        sortFnFnPairs(initializers.sliceMut()); dedupFnFnPairs(*initializers);
        const fs_mut = _.files.sliceMut();
        fs_mut[file].cache.initializers_at_paths.clear();
        fs_mut[file].cache.initializers_at_paths.appendSlice(initializers.slice());
        fs_mut[file].cache.initializers_at_paths_ready = true;
        for (*fc of calls.sliceMut()) fc.~init();
        for (*me of methods.sliceMut()) me.~init();
        for (*ae of above.sliceMut()) ae.~init();
    }
    fn recordMethod(methods: *List<MethodEntry>, ctor: FnId, is_static: bool, name: Atom, m: FnId) {
        for (*me of methods.sliceMut()) {
            if (me.constructor == ctor && me.is_static == is_static && me.name == name) { me.methods.push(m); return; }
        }
        let nme = MethodEntry{ constructor: ctor, is_static: is_static, name: name };
        nme.methods.push(m);
        methods.push(move nme);
    }
    fn recordAbove(above: *List<AboveEntry>, ctor: FnId, name: Atom, owner: FnId) {
        for (*ae of above.sliceMut()) {
            if (ae.constructor == ctor && ae.name == name) { ae.owners.push(owner); return; }
        }
        let nae = AboveEntry{ constructor: ctor, name: name };
        nae.owners.push(owner);
        above.push(move nae);
    }
    fn lookupSingleMethod(methods: []const MethodEntry, ctor: FnId, is_static: bool, name: Atom): FnId? {
        for (me of methods) {
            if (me.constructor == ctor && me.is_static == is_static && me.name == name) {
                if (me.methods.len() == 1) return me.methods.slice()[0];
                return null;
            }
        }
        return null;
    }
    fn lookupSingleAbove(above: []const AboveEntry, ctor: FnId, name: Atom): FnId? {
        for (ae of above) {
            if (ae.constructor == ctor && ae.name == name) { if (ae.owners.len() == 1) return ae.owners.slice()[0]; return null; }
        }
        return null;
    }
    fn isInitializerAtPath(*_, func_ref: FunctionRef): bool {
        if (func_ref.file >= _.files.len()) return false;
        if (!_.files.slice()[func_ref.file].cache.initializers_at_paths_ready) { _.computeInitializersAtPaths(func_ref.file); }
        for (pair of _.files.slice()[func_ref.file].cache.initializers_at_paths.slice()) { if (pair.second == func_ref.function) return true; }
        return false;
    }
    pub fn initializersAtPath(*_, func_ref: FunctionRef, out: *List<FnId>) {
        if (func_ref.file >= _.files.len()) return;
        if (!_.files.slice()[func_ref.file].cache.initializers_at_paths_ready) { _.computeInitializersAtPaths(func_ref.file); }
        for (pair of _.files.slice()[func_ref.file].cache.initializers_at_paths.slice()) {
            if (pair.first == func_ref.function) out.push(pair.second);
        }
    }
    pub fn isNamedByNew(*_, func_ref: FunctionRef): bool {
        if (_.isConstructedAtPath(func_ref)) return true; if (func_ref.file >= _.files.len()) return false;
        const fs = _.files.slice(); const hir = &fs[func_ref.file].hir; const bound = &fs[func_ref.file].bound;
        let sym_opt: SymbolId? = null;
        if (func_ref.function < bound.fn_owners.len) {
            const owner = bound.fn_owners[func_ref.function];
            if (owner.tag == .Expr) {
                if (ch := findConstantHolding(hir, bound, func_ref.function)) sym_opt = ch.symbol;
            } else if (owner.tag == .Stmt) { sym_opt = bound.declaredFnSymbol(func_ref.function); }
        }
        if (sym := sym_opt) {
            if (sym != ID_NONE) {
                if (!_.files.slice()[func_ref.file].cache.decls_named_new_ready) { _.computeDeclarationsNamedByNew(func_ref.file); }
                if (binarySearchU32(_.files.slice()[func_ref.file].cache.decls_named_new.slice(), sym)) return true;
            }
        }
        return _.isNamedThroughVariables(func_ref);
    }
    pub fn isHeldByNameOrReturned(*_, func_ref: FunctionRef): bool {
        if (_.isConstructedAtPath(func_ref)) return true; if (func_ref.file >= _.files.len()) return false;
        const fs = _.files.slice(); const hir = &fs[func_ref.file].hir; const bound = &fs[func_ref.file].bound;
        if (func_ref.function >= bound.fn_owners.len) return false;
        const owner = bound.fn_owners[func_ref.function]; if (owner.tag == .Stmt) return true;
        if (owner.tag == .Expr) {
            if (findConstantHolding(hir, bound, func_ref.function) != null) return true;
            const p = bound.parentOfExpr(owner.id); if (p.tag == .Stmt || p.tag == .FnBody) return true;
            return _.isNamedThroughVariables(func_ref);
        }
        return false;
    }
    fn computeConstructorSymbols(*_, file: FileId) {
        const fs = _.files.slice(); if (file >= fs.len) return;
        const hir = &fs[file].hir; const bound = &fs[file].bound;
        let symbols = List<SymbolId>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            if (hir.exprs[eid].tag != .Ident) continue;
            if (!isSeenToBeConstructor(hir, bound, eid) || bound.isInTypeQuery(eid)) continue;
            const b = bound.binding(eid); if (b.tag == .Symbol && b.symbol != ID_NONE) symbols.push(b.symbol);
        }
        sortU32(symbols.sliceMut()); dedupU32(*symbols);
        const fs_mut = _.files.sliceMut();
        fs_mut[file].cache.ctor_symbols.clear(); fs_mut[file].cache.ctor_symbols.appendSlice(symbols.slice());
        fs_mut[file].cache.ctor_symbols_ready = true;
    }
    fn computeConstructorMemberNames(*_, file: FileId) {
        const fs = _.files.slice(); if (file >= fs.len) return;
        const hir = &fs[file].hir; const bound = &fs[file].bound;
        let names = List<Atom>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const tag = hir.exprs[eid].tag; if (tag != .Dot && tag != .Index) continue;
            if (!isSeenToBeConstructor(hir, bound, eid)) continue;
            if (mk := hir.memberKeyNamed(eid)) { if (!containsU32(names.slice(), mk.name)) names.push(mk.name); }
        }
        const fs_mut = _.files.sliceMut();
        fs_mut[file].cache.ctor_member_names.clear(); fs_mut[file].cache.ctor_member_names.appendSlice(names.slice());
        fs_mut[file].cache.ctor_member_names_ready = true;
    }
    /// `Vector.fill = function () { this.x = 0 }` beside `Vector.prototype`.
    fn isStaticMethod(*_, file: FileId, func_expr: ExprId): bool {
        if (file >= _.files.len()) return false;
        const fs = _.files.slice(); const hir = &fs[file].hir;
        const bound = &fs[file].bound; const p = bound.parentOfExpr(func_expr);
        if (p.tag != .Expr || p.id == ID_NONE || p.id >= hir.exprs.len) return false;
        const node = hir.exprs[p.id]; if (node.tag != .Assign || node.assign.has_op || node.assign.value != func_expr) return false;
        const mk_opt = hir.memberKeyNamed(node.assign.target); if (mk_opt == null) return false;
        const mk = mk_opt.?; const obj = hir.skipTypeAssertions(mk.object);
        if (obj >= hir.exprs.len || hir.exprs[obj].tag != .Ident) return false;
        const b = bound.binding(obj); if (b.tag != .Symbol || b.symbol == ID_NONE) return false;
        const bytes = _.atomBytes(mk.name); if (bytes.len == 0 || bytes[0] < 'a' || bytes[0] > 'z') return false;
        if (!_.files.slice()[file].cache.ctor_symbols_ready) _.computeConstructorSymbols(file);
        if (!binarySearchU32(_.files.slice()[file].cache.ctor_symbols.slice(), b.symbol)) return false;
        if (!_.files.slice()[file].cache.ctor_member_names_ready) _.computeConstructorMemberNames(file);
        return !containsU32(_.files.slice()[file].cache.ctor_member_names.slice(), mk.name);
    }
    fn isNamedLikeMethod(name: Atom): bool {
        const bytes = _.atomBytes(name);
        for (b of bytes) { if (b == '_' || b == '$') continue; return b >= 'a' && b <= 'z'; }
        return false;
    }
    /// `{ sum: 0, add: function (n) { this.sum += n } }`: file constructs nothing by `add`.
    fn isMethodOfLiteral(*_, func_ref: FunctionRef, expr_id: ExprId): bool {
        if (func_ref.file >= _.files.len()) return false;
        const fs = _.files.slice(); const hir = &fs[func_ref.file].hir;
        const bound = &fs[func_ref.file].bound; const p = bound.parentOfExpr(expr_id);
        if (p.tag != .Prop || p.id >= bound.prop_owner.len) return false;
        const name_opt = hir.runtimePropertyKeyName(p.id); if (name_opt == null) return false;
        const name = name_opt.?; const owner_expr = bound.prop_owner[p.id];
        if (owner_expr >= hir.exprs.len || hir.exprs[owner_expr].tag != .Object) return false;
        const props = hir.exprs[owner_expr].props;
        let lists_stored_name = false; let pid: u32 = props.start;
        while (pid < props.end() && pid < hir.props.len) : (pid += 1) {
            if (pk := hir.runtimePropertyKeyName(pid)) {
                if (pk != name) {
                    for (st of fs[func_ref.file].this_stores) {
                        if (st.owner_fn == func_ref.function && st.name == pk) { lists_stored_name = true; break; }
                    }
                }
            }
            if (lists_stored_name) break;
        }
        if (!lists_stored_name && !_.isNamedLikeMethod(name)) return false;
        if (!_.files.slice()[func_ref.file].cache.ctor_member_names_ready) { _.computeConstructorMemberNames(func_ref.file); }
        return !containsU32(_.files.slice()[func_ref.file].cache.ctor_member_names.slice(), name);
    }
    fn readsMemberNobodyHasStored(*_, func_ref: FunctionRef): bool {
        if (_.handsThisOn(func_ref)) return false; if (func_ref.file >= _.files.len()) return false;
        const fs = _.files.slice(); const hir = &fs[func_ref.file].hir; const bound = &fs[func_ref.file].bound;
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            if (hir.exprs[eid].tag != .This) continue;
            const c = _.thisContainer(func_ref.file, eid); if (c == null || c.? != func_ref.function) continue;
            const p = bound.parentOfExpr(eid); if (p.tag != .Expr || p.id == ID_NONE) continue;
            const mk = hir.memberKeyNamed(p.id); if (mk == null || mk.?.object != eid) continue;
            let stored = false;
            for (st of fs[func_ref.file].this_stores) {
                if (st.owner_fn == func_ref.function && st.name == mk.?.name) { stored = true; break; }
            }
            if (!stored && !_.isDeadExpr(func_ref.file, eid)) return true;
        }
        return false;
    }
    pub fn isUsedLikeConstructor(*_, func_ref: FunctionRef): bool {
        if (_.isConstructedAtPath(func_ref)) return true; if (func_ref.file >= _.files.len()) return true;
        const fs = _.files.slice(); const hir = &fs[func_ref.file].hir; const bound = &fs[func_ref.file].bound;
        if (func_ref.function >= bound.fn_owners.len) return true;
        const owner = bound.fn_owners[func_ref.function];
        let sym: SymbolId = ID_NONE;
        if (owner.tag == .Expr) {
            if (ch := findConstantHolding(hir, bound, func_ref.function)) {
                sym = ch.symbol;
            } else {
                const expr_id = owner.id;
                if (!_.standsWhereAConstructorStands(func_ref.file, expr_id, declaresThis(hir, func_ref.function))) { return false; }
                if (_.isMethodOfLiteral(func_ref, expr_id)) return false;
                if (isStoredIntoMember(hir, bound, expr_id)) {
                    if (_.isInitializerAtPath(func_ref)) return false; if (_.isStaticMethod(func_ref.file, expr_id)) return false;
                    if (_.readsMemberNobodyHasStored(func_ref)) return false;
                }
                return true;
            }
        } else if (owner.tag == .Stmt) {
            sym = bound.declaredFnSymbol(func_ref.function);
        } else { return true; }
        if (sym == ID_NONE) return false;
        if (!_.files.slice()[func_ref.file].cache.decls_used_ready) { _.computeDeclarationsUsedLikeConstructors(func_ref.file); }
        return binarySearchU32(_.files.slice()[func_ref.file].cache.decls_used.slice(), sym);
    }
}
