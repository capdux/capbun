// Source: bun-v1.5.0 src/sema/check/aot/class_stores.rs | Eco: standalone
//! Class and constructor `this`-store indexing, prototype property definitions,
//! binding stores, and guaranteed-evaluation / birth-position analysis.
pub type FileId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type CallId = u32;
pub type ParamId = u32;
pub type PatId = u32;
pub type PropId = u32;
pub type MemberId = u32;
pub type VarId = u32;
pub type SymbolId = u32;
pub type Atom = u32;
pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const ATOM_NONE: Atom = 0;
pub const ATOM_PROTOTYPE: Atom = 1;
pub const ATOM_PROTO: Atom = 2;
pub const ATOM_LENGTH: Atom = 3;
pub const ATOM_GET: Atom = 4;
pub const ATOM_SET: Atom = 5;
pub const ATOM_VALUE: Atom = 6;
pub const ATOM_WRITABLE: Atom = 7;
pub const ATOM_ENUMERABLE: Atom = 8;
pub const ATOM_CONFIGURABLE: Atom = 9;
pub const ATOM_CALL: Atom = 10;
pub const ATOM_APPLY: Atom = 11;
pub const FLAG_ASYNC: u32 = 1 << 0;
pub const FLAG_GENERATOR: u32 = 1 << 1;
pub const FLAG_REST: u32 = 1 << 2;
pub const FLAG_STATIC: u32 = 1 << 3;
pub struct List<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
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
        unsafe {
            let p = _.ptr.?;
            p[_.len_val] = val;
        }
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
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}
pub struct IdRange {
    start: u32 = 0,
    len: u32 = 0,
    fn end(): u32 { return _.start + _.len; }
}
pub struct FunctionRef { file: FileId = 0, function: FnId = ID_NONE, }
pub struct ClassSidePair { class_id: ClassId = ID_NONE, side: ClassSide = .Instance, }
pub enum ClassSide: u8 { Instance, Static }
pub enum ObjectMemberKind: u8 { Field, Method, Getter, Setter }
pub enum StoreForm: u8 { Plain, Logical, Compound }
pub enum StoredBy: u8 { Owner, OwnerInEveryConstruction, Callee }
pub struct MemberForm { is_read_only: bool = false, is_not_enumerable: bool = false, is_not_configurable: bool = false, }
pub enum ThisOwnerTag: u8 { Instance, Static, Function }
pub struct ThisOwner {
    tag: ThisOwnerTag = .Instance,
    id: u32 = ID_NONE,
    fn eql(other: ThisOwner): bool { return _.tag == other.tag && _.id == other.id; }
    fn lessThan(other: ThisOwner): bool {
        const a: u8 = @intFromEnum(_.tag);
        const b: u8 = @intFromEnum(other.tag);
        if (a != b) return a < b;
        return _.id < other.id;
    }
    fn isConstructedBy(hir: *const HirFile, function: FnId): bool {
        if (_.tag == .Instance) { return function < hir.fns.len && hir.fns[function].kind == .Constructor; }
        if (_.tag == .Function) return function == _.id;
        return false;
    }
}
pub enum DefinitionTag: u8 { Accessor, Unknown }
pub struct Definition { tag: DefinitionTag = .Unknown, setter: FnId? = null, }
pub struct DefinedName {
    owner: ThisOwner = ThisOwner{},
    name: Atom = ATOM_NONE,
    definition: Definition = Definition{},
}
pub struct ThisStore {
    owner: ThisOwner = ThisOwner{},
    name: Atom = ATOM_NONE,
    assign: ExprId = ID_NONE,
    value: ExprId = ID_NONE,
    form: StoreForm = .Plain,
    stored_by: StoredBy = .Owner,
    defined: MemberForm = MemberForm{},
    birth: u32 = ID_NONE,
}
pub enum BindingStoreKindTag: u8 { Static, Prototype }
pub struct BindingStoreKind { tag: BindingStoreKindTag = .Static, member_kind: ObjectMemberKind = .Field, }
pub struct BindingStore {
    symbol: SymbolId = ID_NONE,
    kind: BindingStoreKind = BindingStoreKind{},
    name: Atom = ATOM_NONE,
    source: ExprId = ID_NONE,
    value: ExprId = ID_NONE,
    form: StoreForm = .Plain,
}
pub struct ComputedPrototypeKey { constructor: SymbolId = ID_NONE, key: ExprId = ID_NONE, source: ExprId = ID_NONE, }
pub struct FnAtomPair { function: FnId = ID_NONE, name: Atom = ATOM_NONE, }
pub struct FnPosAtom { function: FnId = ID_NONE, pos: u32 = 0, name: Atom = ATOM_NONE, }
pub struct FnSymPair { function: FnId = ID_NONE, symbol: SymbolId = ID_NONE, }
pub struct StoreIndex {
    this_stores: List<ThisStore> = List<ThisStore>{},
    binding_stores: List<BindingStore> = List<BindingStore>{},
    defined_names: List<DefinedName> = List<DefinedName>{},
    ~init() {
        _.this_stores.~init();
        _.binding_stores.~init();
        _.defined_names.~init();
    }
    pub fn allThisStores(): []const ThisStore { return _.this_stores.slice(); }
    pub fn thisStoresOf(owner: ThisOwner): []const ThisStore {
        const stores = _.this_stores.slice();
        let lo: usize = 0;
        let hi: usize = stores.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (stores[mid].owner.lessThan(owner)) { lo = mid + 1; } else { hi = mid; }
        }
        const start = lo;
        lo = start;
        hi = stores.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (stores[mid].owner.eql(owner)) { lo = mid + 1; } else { hi = mid; }
        }
        return stores[start..lo];
    }
    pub fn namesDefinedOnPrototypeOf(owner: ThisOwner): []const DefinedName {
        const names = _.defined_names.slice();
        let lo: usize = 0;
        let hi: usize = names.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (names[mid].owner.lessThan(owner)) { lo = mid + 1; } else { hi = mid; }
        }
        const start = lo;
        lo = start;
        hi = names.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (names[mid].owner.eql(owner)) { lo = mid + 1; } else { hi = mid; }
        }
        return names[start..lo];
    }
    pub fn bindingStoresOf(symbol: SymbolId): []const BindingStore {
        return findStoresOfBinding(_.binding_stores.slice(), symbol);
    }
}
pub struct WrittenStores {
    names_stored_into_this: List<FnAtomPair> = List<FnAtomPair>{},
    binding_stores: List<BindingStore> = List<BindingStore>{},
    prototype_functions: List<FnSymPair> = List<FnSymPair>{},
    named_prototype_literals: List<ExprId> = List<ExprId>{},
    computed_prototype_keys: List<ComputedPrototypeKey> = List<ComputedPrototypeKey>{},
    ~init() {
        _.names_stored_into_this.~init();
        _.binding_stores.~init();
        _.prototype_functions.~init();
        _.named_prototype_literals.~init();
        _.computed_prototype_keys.~init();
    }
    pub fn isNamedPrototypeLiteral(literal: ExprId): bool {
        const s = _.named_prototype_literals.slice();
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (s[mid] == literal) return true;
            if (s[mid] < literal) { lo = mid + 1; } else { hi = mid; }
        }
        return false;
    }
    pub fn namesStoredIntoThisOf(function: FnId): []const FnAtomPair {
        const names = _.names_stored_into_this.slice();
        let lo: usize = 0;
        let hi: usize = names.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (names[mid].function < function) { lo = mid + 1; } else { hi = mid; }
        }
        const start = lo;
        lo = start;
        hi = names.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (names[mid].function == function) { lo = mid + 1; } else { hi = mid; }
        }
        return names[start..lo];
    }
    pub fn bindingStoresOf(symbol: SymbolId): []const BindingStore {
        return findStoresOfBinding(_.binding_stores.slice(), symbol);
    }
    pub fn allBindingStores(): []const BindingStore { return _.binding_stores.slice(); }
    pub fn computedPrototypeKeysOf(constructor: SymbolId): []const ComputedPrototypeKey {
        const keys = _.computed_prototype_keys.slice();
        let lo: usize = 0;
        let hi: usize = keys.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (keys[mid].constructor < constructor) { lo = mid + 1; } else { hi = mid; }
        }
        const start = lo;
        lo = start;
        hi = keys.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (keys[mid].constructor == constructor) { lo = mid + 1; } else { hi = mid; }
        }
        return keys[start..lo];
    }
    pub fn findOnlyConstructorOf(function: FnId): SymbolId? {
        const fns = _.prototype_functions.slice();
        let lo: usize = 0;
        let hi: usize = fns.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (fns[mid].function < function) { lo = mid + 1; } else { hi = mid; }
        }
        const start = lo;
        lo = start;
        hi = fns.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (fns[mid].function == function) { lo = mid + 1; } else { hi = mid; }
        }
        if (lo - start == 1) return fns[start].symbol;
        return null;
    }
}
pub fn findStoresOfBinding(stores: []const BindingStore, symbol: SymbolId): []const BindingStore {
    let lo: usize = 0;
    let hi: usize = stores.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (stores[mid].symbol < symbol) { lo = mid + 1; } else { hi = mid; }
    }
    const start = lo;
    lo = start;
    hi = stores.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (stores[mid].symbol == symbol) { lo = mid + 1; } else { hi = mid; }
    }
    return stores[start..lo];
}
// --- HIR / Bound / PrototypeOperation standalone representation ---
pub enum BinOp: u8 { None, And, Or, Nullish, Comma, Compound }
pub enum UnOp: u8 { Not, Other }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method, Getter, Setter, Constructor, StaticBlock }
pub enum FnBodyTag: u8 { None, Expr, Block }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread }
pub enum PropKeyTag: u8 { None, Name, Private, Computed }
pub enum MemberKeyTag: u8 { None, Name, PrivateName, Computed }
pub enum PatKind: u8 { Ident, Other }
pub enum StmtKind: u8 { Expr, Return, If, Switch, Block, For, ForIn, ForOf, While, DoWhile, Try, Other }
pub enum ExprTag: u8 {
    Ident,
    This,
    Super,
    Assign,
    Binary,
    Unary,
    Cond,
    Dot,
    Index,
    Object,
    Array,
    Fn,
    Class,
    Call,
    New,
    Spread,
    String,
    True,
    False,
    Number,
    Regex,
    Template,
    TypeAssert,
    Other,
}
pub struct ExprNode {
    tag: ExprTag = .Other,
    pos: u32 = 0,
    end: u32 = 0,
    atom: Atom = ATOM_NONE,
    number_val: f64 = 0.0,
    fn_id: FnId = ID_NONE,
    class_id: ClassId = ID_NONE,
    call_id: CallId = ID_NONE,
    inner_expr: ExprId = ID_NONE,
    assign_op: BinOp = .None,
    assign_target: ExprId = ID_NONE,
    assign_value: ExprId = ID_NONE,
    bin_op: BinOp = .None,
    left: ExprId = ID_NONE,
    right: ExprId = ID_NONE,
    un_op: UnOp = .Other,
    operand: ExprId = ID_NONE,
    cond_yes: ExprId = ID_NONE,
    cond_no: ExprId = ID_NONE,
    member_obj: ExprId = ID_NONE,
    member_key_tag: MemberKeyTag = .None,
    member_name: Atom = ATOM_NONE,
    member_computed: ExprId = ID_NONE,
    props: IdRange = IdRange{},
    elements: IdRange = IdRange{},
}
pub struct FnInfo {
    kind: FnKind = .Decl,
    flags: u32 = 0,
    start: u32 = 0,
    body_tag: FnBodyTag = .Block,
    body_expr: ExprId = ID_NONE,
    params: IdRange = IdRange{},
}
pub struct ClassInfo { has_extends: bool = false, }
pub struct MemberInfo { flags: u32 = 0, }
pub struct CallInfo {
    callee: ExprId = ID_NONE,
    args: IdRange = IdRange{},
}
pub struct ParamInfo { pat: PatId = ID_NONE, default_expr: ExprId = ID_NONE, flags: u32 = 0, }
pub struct VarInfo { init_expr: ExprId = ID_NONE, }
pub struct PropInfo {
    kind: PropKind = .Init, key_tag: PropKeyTag = .None, key_name: Atom = ATOM_NONE,
    key_computed: ExprId = ID_NONE, value: ExprId = ID_NONE,
}
pub struct StmtInfo { kind: StmtKind = .Other, start: u32 = 0, return_val: ExprId = ID_NONE, }
pub struct CopiedFactory { sequence: ExprId = ID_NONE, function: ExprId = ID_NONE, call: CallId = ID_NONE, }
pub struct MemberKeyInfo { object: ExprId = ID_NONE, tag: MemberKeyTag = .None, name: Atom = ATOM_NONE, computed: ExprId = ID_NONE, }
pub enum BindingTag: u8 { Free, Symbol, Arguments, CommonJs }
pub struct Binding {
    tag: BindingTag = .Free,
    symbol: SymbolId = ID_NONE,
    fn eql(other: Binding): bool { return _.tag == other.tag && _.symbol == other.symbol; }
}
pub enum DeclTag: u8 { Var, Param, Other }
pub struct Decl { tag: DeclTag = .Other, id: u32 = ID_NONE }
pub enum FnOwnerTag: u8 { None, Expr, Stmt, Member, Type }
pub struct FnOwner { tag: FnOwnerTag = .None, id: u32 = ID_NONE }
pub enum ParentTag: u8 { None, Expr, Prop, Stmt, VarInit, FnBody, Other }
pub struct Parent { tag: ParentTag = .None, id: u32 = ID_NONE }
pub enum PatParentTag: u8 { None, Var, Param, Other }
pub struct PatParent { tag: PatParentTag = .None, id: u32 = ID_NONE }
pub enum BindingInitTag: u8 { None, Class, Function, Expression }
pub struct BindingInitializer { tag: BindingInitTag = .None, id: u32 = ID_NONE, }
pub struct StoreRecord { target: ExprId = ID_NONE }
pub struct SymbolInfo {
    stable: bool = false,
    stable_beside_evals: bool = false,
    visible_to_eval: bool = false,
    decls: IdRange = IdRange{},
    stores: IdRange = IdRange{},
    init_val: BindingInitializer = BindingInitializer{},
}
pub struct BoundFnInfo {
    owner: FnOwner = FnOwner{},
    returns: IdRange = IdRange{},
    class_id: ClassId = ID_NONE,
}
pub struct HirFile {
    exprs: []const ExprNode = [],
    fns: []const FnInfo = [],
    classes: []const ClassInfo = [],
    members: []const MemberInfo = [],
    calls: []const CallInfo = [],
    arg_ids: []const ExprId = [],
    params: []const ParamInfo = [],
    pats: []const PatKind = [],
    vars: []const VarInfo = [],
    props: []const PropInfo = [],
    stmts: []const StmtInfo = [],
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
                return MemberKeyInfo{
                    object: n.member_obj,
                    tag: n.member_key_tag,
                    name: n.member_name,
                    computed: n.member_computed,
                };
            }
        }
        return null;
    }
    fn callArgs(call_id: CallId): []const ExprId {
        if (call_id >= _.calls.len) {
            let empty: [0]ExprId = undefined;
            return empty[0..0];
        }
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
    expr_parents: []const Parent = [],
    stmt_parents: []const Parent = [],
    var_stmt: []const StmtId = [],
    pat_parent: []const PatParent = [],
    pat_symbol: []const SymbolId = [],
    expr_bindings: []const Binding = [],
    symbols: []const SymbolInfo = [],
    decls: []const Decl = [],
    stores: []const StoreRecord = [],
    fns: []const BoundFnInfo = [],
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
    fn isStableBinding(sym: SymbolId): bool {
        if (sym < _.symbols.len) return _.symbols[sym].stable;
        return false;
    }
    fn isStableBesideEvals(sym: SymbolId): bool {
        if (sym < _.symbols.len) return _.symbols[sym].stable_beside_evals;
        return false;
    }
    fn isVisibleToEval(sym: SymbolId): bool {
        if (sym < _.symbols.len) return _.symbols[sym].visible_to_eval;
        return false;
    }
    fn bindingInitializer(sym: SymbolId): BindingInitializer {
        if (sym < _.symbols.len) return _.symbols[sym].init_val;
        return BindingInitializer{};
    }
    fn symbolDecls(sym: SymbolId): []const Decl {
        if (sym >= _.symbols.len) {
            let empty: [0]Decl = undefined;
            return empty[0..0];
        }
        const r = _.symbols[sym].decls;
        const end = r.end();
        if (end <= _.decls.len) return _.decls[r.start..end];
        let empty: [0]Decl = undefined;
        return empty[0..0];
    }
    fn symbolStores(sym: SymbolId): []const StoreRecord {
        if (sym >= _.symbols.len) {
            let empty: [0]StoreRecord = undefined;
            return empty[0..0];
        }
        const r = _.symbols[sym].stores;
        const end = r.end();
        if (end <= _.stores.len) return _.stores[r.start..end];
        let empty: [0]StoreRecord = undefined;
        return empty[0..0];
    }
    fn fnReturns(fn_id: FnId): []const StmtId {
        if (fn_id >= _.fns.len) {
            let empty: [0]StmtId = undefined;
            return empty[0..0];
        }
        const r = _.fns[fn_id].returns;
        const end = r.end();
        if (end <= _.return_stmts.len) return _.return_stmts[r.start..end];
        let empty: [0]StmtId = undefined;
        return empty[0..0];
    }
    fn functionClass(fn_id: FnId): ClassId? {
        if (fn_id < _.fns.len && _.fns[fn_id].class_id != ID_NONE) return _.fns[fn_id].class_id;
        return null;
    }
}
pub enum NamedValueTag: u8 { None, Function, DefineField, CopyProperties, DefineProperty, DefineProperties }
pub struct NamedValue {
    tag: NamedValueTag = .None,
    func_ref: FunctionRef = FunctionRef{},
    arg0: u32 = 0,
    arg1: u32 = 0,
    arg2: u32 = 0,
}
pub enum ThisContainerTag: u8 { None, Function, ClassInstance, ClassStatic }
pub struct ThisContainer { tag: ThisContainerTag = .None, id: u32 = ID_NONE, }
pub struct ThisContainerEntry { expr_id: ExprId = ID_NONE, container: ThisContainer = ThisContainer{} }
pub struct NamedValueEntry { expr_id: ExprId = ID_NONE, value: NamedValue = NamedValue{} }
pub struct ConstStringEntry { expr_id: ExprId = ID_NONE, atom: Atom = ATOM_NONE }
pub struct SymbolMemberEntry { expr_id: ExprId = ID_NONE, atom: Atom = ATOM_NONE }
pub struct MemberFnClassEntry { fn_id: FnId = ID_NONE, class_id: ClassId = ID_NONE }
struct FnExitEntry { function: FnId = ID_NONE, pos: u32 = ID_NONE }
struct FirstExits {
    mentions_of_super: List<u32> = List<u32>{},
    of_functions: List<FnExitEntry> = List<FnExitEntry>{},
    fn findSuperBehind(start: u32): u32 {
        const s = _.mentions_of_super.slice();
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (s[mid] <= start) { lo = mid + 1; } else { hi = mid; }
        }
        if (lo < s.len) return s[lo];
        return 0;
    }
    fn getFnExit(function: FnId): u32? {
        for (e of _.of_functions.slice()) { if (e.function == function) return e.pos; }
        return null;
    }
    fn setFnExit(*_, function: FnId, pos: u32) {
        _.of_functions.push(FnExitEntry{ function: function, pos: pos });
    }
    ~init() {
        _.mentions_of_super.~init();
        _.of_functions.~init();
    }
}
struct HandedThisEntry {
    param: SymbolId = ID_NONE,
    owner: ThisOwner = ThisOwner{},
    birth: u32 = ID_NONE,
    helper: FnId = ID_NONE,
    fn lessThan(other: HandedThisEntry): bool {
        if (_.param != other.param) return _.param < other.param;
        if (!_.owner.eql(other.owner)) return _.owner.lessThan(other.owner);
        if (_.birth != other.birth) return _.birth < other.birth;
        return _.helper < other.helper;
    }
}
struct HolderArg { index: usize = 0, this_expr: ExprId = ID_NONE, is_surely_this: bool = false, }
enum DescriptorTag: u8 { Accessor, Data }
struct Descriptor {
    tag: DescriptorTag = .Accessor,
    entry: ExprId? = null,
    form: MemberForm = MemberForm{},
    value: ExprId = ID_NONE,
}
struct WrittenDefinition {
    name: Atom = ATOM_NONE,
    descriptor: Descriptor = Descriptor{},
}
struct DataDescResult {
    form: MemberForm = MemberForm{},
    value: ExprId = ID_NONE,
}
struct NameValuePair { name: Atom = ATOM_NONE, value: ExprId = ID_NONE, }
// --- Free helper functions from class_stores.rs ---
fn classifyStoreForm(op: BinOp): StoreForm {
    if (op == .None) return .Plain;
    if (op == .And || op == .Or || op == .Nullish) return .Logical;
    return .Compound;
}
fn findStatementAlwaysEvaluating(hir: *const HirFile, bound: *const BoundFile, init_expr: ExprId): StmtId? {
    let expr_id = init_expr;
    while (true) {
        const p = bound.parentOfExpr(expr_id);
        if (p.tag == .Stmt) {
            if (p.id == ID_NONE || p.id >= hir.stmts.len) return null;
            const sk = hir.stmts[p.id].kind;
            if (sk == .Expr || sk == .Return || sk == .If || sk == .Switch) return p.id;
            return null;
        }
        if (p.tag == .VarInit) {
            if (p.id < bound.var_stmt.len && bound.var_stmt[p.id] != ID_NONE) return bound.var_stmt[p.id];
            return null;
        }
        if (p.tag != .Expr || p.id == ID_NONE || p.id >= hir.exprs.len) return null;
        const pn = hir.exprs[p.id];
        const is_stored_val = pn.tag == .Assign && pn.assign_op == .None && pn.assign_value == expr_id;
        const is_seq = pn.tag == .Binary && pn.bin_op == .Comma;
        const is_left = pn.tag == .Binary && pn.left == expr_id;
        if (!is_stored_val && !is_seq && !is_left) return null;
        expr_id = p.id;
    }
}
fn exitsBefore(hir: *const HirFile, bound: *const BoundFile, statement: StmtId, place: u32): bool {
    if (statement >= hir.stmts.len) return false;
    const st = hir.stmts[statement];
    let end_pos = st.start;
    if (st.kind == .Return && st.return_val != ID_NONE && st.return_val < hir.exprs.len) {
        end_pos = hir.exprs[st.return_val].end;
    }
    if (end_pos >= place) return false;
    let around = bound.parentOfStmt(statement);
    while (around.tag == .Stmt) {
        if (around.id == ID_NONE || around.id >= hir.stmts.len) return false;
        const sk = hir.stmts[around.id].kind;
        if (sk == .For || sk == .ForIn || sk == .ForOf || sk == .While || sk == .DoWhile || sk == .Try) {
            return false;
        }
        around = bound.parentOfStmt(around.id);
    }
    return around.tag == .FnBody;
}
fn returnsCreatedObject(hir: *const HirFile, statement: StmtId): bool {
    if (statement >= hir.stmts.len || hir.stmts[statement].kind != .Return) return false;
    const val = hir.stmts[statement].return_val;
    if (val == ID_NONE) return false;
    const inner = hir.skipTypeAssertions(val);
    if (inner >= hir.exprs.len) return false;
    const t = hir.exprs[inner].tag;
    return t == .Regex || t == .Array || t == .Object || t == .Fn || t == .Class || t == .New;
}
fn findFunctionOfCopiedFactory(hir: *const HirFile, bound: *const BoundFile, sequence: ExprId): FnId? {
    const cf_opt = hir.copiedFactoryOf(sequence);
    if (cf_opt == null) return null;
    const fn_expr = cf_opt.?.function;
    if (fn_expr >= hir.exprs.len || hir.exprs[fn_expr].tag != .Fn) return null;
    const copy = hir.exprs[fn_expr].fn_id;
    if (copy >= hir.fns.len) return null;
    const finfo = hir.fns[copy];
    let val: ExprId = ID_NONE;
    if (finfo.body_tag == .None) return null;
    if (finfo.body_tag == .Expr) {
        val = finfo.body_expr;
    } else {
        const rets = bound.fnReturns(copy);
        if (rets.len == 0) return null;
        const first = rets[0];
        if (first >= hir.stmts.len || hir.stmts[first].kind != .Return) return null;
        val = hir.stmts[first].return_val;
    }
    if (val == ID_NONE) return null;
    return findStoredFunction(hir, bound, val);
}
pub fn findStoredFunction(hir: *const HirFile, bound: *const BoundFile, init_value: ExprId): FnId? {
    const value = hir.skipTypeAssertions(init_value);
    if (value >= hir.exprs.len) return null;
    const node = hir.exprs[value];
    let function: FnId = ID_NONE;
    if (node.tag == .Fn) {
        function = node.fn_id;
    } else if (node.tag == .Binary) {
        return findFunctionOfCopiedFactory(hir, bound, value);
    } else if (node.tag == .Ident) {
        const sym_opt = boundSymbol(hir, bound, value);
        if (sym_opt == null) return null;
        const sym = sym_opt.?;
        if (!bound.isStableBesideEvals(sym)) return null;
        const iv = bound.bindingInitializer(sym);
        if (iv.tag == .Function) {
            function = iv.id;
        } else if (iv.tag == .Expression) {
            const inner = hir.skipTypeAssertions(iv.id);
            if (inner >= hir.exprs.len) return null;
            if (hir.exprs[inner].tag == .Fn) {
                function = hir.exprs[inner].fn_id;
            } else if (hir.exprs[inner].tag == .Binary) {
                return findFunctionOfCopiedFactory(hir, bound, inner);
            } else { return null; }
        } else { return null; }
    } else { return null; }
    if (function < hir.fns.len && hir.fns[function].kind != .Arrow) return function;
    return null;
}
fn isInLoopOfFunctionBody(hir: *const HirFile, bound: *const BoundFile, expr_id: ExprId): bool {
    const body_opt = findStatementAlwaysEvaluating(hir, bound, expr_id);
    if (body_opt == null) return false;
    let body = body_opt.?;
    if (body >= hir.stmts.len || hir.stmts[body].kind != .Expr) return false;
    const p1 = bound.parentOfStmt(body);
    if (p1.tag == .Stmt && p1.id != ID_NONE && p1.id < hir.stmts.len && hir.stmts[p1.id].kind == .Block) {
        body = p1.id;
    }
    const p2 = bound.parentOfStmt(body);
    if (p2.tag != .Stmt || p2.id == ID_NONE || p2.id >= hir.stmts.len) return false;
    if (hir.stmts[p2.id].kind != .For) return false;
    return bound.parentOfStmt(p2.id).tag == .FnBody;
}
fn isReadAsValue(hir: *const HirFile, bound: *const BoundFile, access: ExprId): bool {
    const p = bound.parentOfExpr(access);
    if (p.tag == .VarInit) return true;
    if (p.tag == .Stmt) return p.id != ID_NONE && p.id < hir.stmts.len && hir.stmts[p.id].kind != .Expr;
    if (p.tag != .Expr || p.id == ID_NONE || p.id >= hir.exprs.len) return false;
    const pn = hir.exprs[p.id];
    if (pn.tag == .Index || pn.tag == .Dot || pn.tag == .Binary || pn.tag == .Template || pn.tag == .Cond) {
        return true;
    }
    if (pn.tag == .Assign) return pn.assign_target != access;
    if (pn.tag == .Call || pn.tag == .New) {
        if (pn.call_id < hir.calls.len) return hir.calls[pn.call_id].callee != access;
    }
    return false;
}
fn isOnlyReadByIndex(hir: *const HirFile, bound: *const BoundFile, list_expr: ExprId, mentions: []const ExprId): bool {
    const b = bound.binding(list_expr);
    for (mention of mentions) {
        if (!bound.binding(mention).eql(b)) continue;
        const p = bound.parentOfExpr(mention);
        if (p.tag != .Expr || p.id == ID_NONE || p.id >= hir.exprs.len) return false;
        const access = hir.exprs[p.id];
        let is_access = false;
        if (access.tag == .Index && access.member_obj == mention) is_access = true;
        if (access.tag == .Dot && access.member_obj == mention && access.member_name == ATOM_LENGTH) is_access = true;
        if (!is_access || !isReadAsValue(hir, bound, p.id)) return false;
    }
    return true;
}
fn storedValueKind(hir: *const HirFile, value: ExprId): ObjectMemberKind {
    if (value < hir.exprs.len && hir.exprs[value].tag == .Fn) {
        const fid = hir.exprs[value].fn_id;
        if (fid < hir.fns.len && hir.fns[fid].kind != .Arrow) return .Method;
    }
    return .Field;
}
fn addPrototypeLiteralStores(
    hir: *const HirFile,
    symbol: SymbolId,
    value: ExprId,
    stores: *List<BindingStore>,
    computed_keys: *List<ComputedPrototypeKey>,
) {
    if (value >= hir.exprs.len || hir.exprs[value].tag != .Object) return;
    const props = hir.exprs[value].props;
    let pid: u32 = props.start;
    while (pid < props.end() && pid < hir.props.len) : (pid += 1) {
        const prop = hir.props[pid];
        if (prop.kind == .Spread) continue;
        let mk: ObjectMemberKind = .Field;
        if (prop.kind == .Method) {
            mk = .Method;
        } else if (prop.kind == .Getter) {
            mk = .Getter;
        } else if (prop.kind == .Setter) {
            mk = .Setter;
        } else { mk = storedValueKind(hir, prop.value); }
        if (prop.key_tag == .Name && prop.key_name != ATOM_PROTO) {
            stores.push(BindingStore{
                symbol: symbol,
                kind: BindingStoreKind{ tag: .Prototype, member_kind: mk },
                name: prop.key_name,
                source: prop.value,
                value: prop.value,
                form: .Plain,
            });
        } else if (prop.key_tag == .Computed) {
            computed_keys.push(ComputedPrototypeKey{ constructor: symbol, key: prop.key_computed, source: prop.value, });
        }
    }
}
fn findThisThatMayBeHeldBy(hir: *const HirFile, bound: *const BoundFile, object: ExprId): ExprId? {
    if (object < hir.exprs.len && hir.exprs[object].tag == .This) return object;
    const val_opt = findStableInitializer(hir, bound, object);
    if (val_opt == null) return null;
    const val = val_opt.?;
    if (t := findThisInInitializer(hir, val)) return t;
    const inner = hir.skipTypeAssertions(val);
    if (inner >= hir.exprs.len || hir.exprs[inner].tag != .Cond) return null;
    const yes = hir.skipTypeAssertions(hir.exprs[inner].cond_yes);
    if (yes < hir.exprs.len && hir.exprs[yes].tag == .This) return yes;
    const no = hir.skipTypeAssertions(hir.exprs[inner].cond_no);
    if (no < hir.exprs.len && hir.exprs[no].tag == .This) return no;
    return null;
}
fn ownersHandingThisTo(handed_this: []const HandedThisEntry, parameter: SymbolId?): []const HandedThisEntry {
    if (parameter == null) {
        let empty: [0]HandedThisEntry = undefined;
        return empty[0..0];
    }
    const sym = parameter.?;
    let lo: usize = 0;
    let hi: usize = handed_this.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (handed_this[mid].param < sym) { lo = mid + 1; } else { hi = mid; }
    }
    const start = lo;
    lo = start;
    hi = handed_this.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (handed_this[mid].param == sym) { lo = mid + 1; } else { hi = mid; }
    }
    return handed_this[start..lo];
}
fn findPlainParameter(hir: *const HirFile, bound: *const BoundFile, function: FnId, index: usize): SymbolId? {
    if (function >= hir.fns.len) return null;
    const pr = hir.fns[function].params;
    if (index >= pr.len) return null;
    const pid = pr.start + (index as u32);
    if (pid >= hir.params.len) return null;
    const written = hir.params[pid];
    if (written.pat >= hir.pats.len || hir.pats[written.pat] != .Ident) return null;
    if (written.default_expr != ID_NONE || (written.flags & FLAG_REST) != 0) return null;
    if (written.pat >= bound.pat_symbol.len) return null;
    const sym = bound.pat_symbol[written.pat];
    if (bound.isStableBinding(sym)) return sym;
    return null;
}
fn findOperandAt(hir: *const HirFile, call: CallId, index: u32): ExprId? {
    const args = hir.callArgs(call);
    const idx = index as usize;
    if (idx >= args.len) return null;
    let i: usize = 0;
    while (i <= idx) : (i += 1) { if (args[i] < hir.exprs.len && hir.exprs[args[i]].tag == .Spread) return null; }
    return hir.skipTypeAssertions(args[idx]);
}
fn findWrittenBoolean(hir: *const HirFile, value: ExprId): bool? {
    const inner = hir.skipTypeAssertions(value);
    if (inner >= hir.exprs.len) return null;
    const n = hir.exprs[inner];
    if (n.tag == .True) return true;
    if (n.tag == .False) return false;
    if (n.tag == .Unary && n.un_op == .Not && n.operand < hir.exprs.len && hir.exprs[n.operand].tag == .Number) {
        return hir.exprs[n.operand].number_val == 0.0;
    }
    return null;
}
fn isWrittenAccessorDescriptor(hir: *const HirFile, descriptor: ExprId): bool {
    if (descriptor >= hir.exprs.len || hir.exprs[descriptor].tag != .Object) return false;
    const props = hir.exprs[descriptor].props;
    let has_half = false;
    let pid: u32 = props.start;
    while (pid < props.end() && pid < hir.props.len) : (pid += 1) {
        const prop = hir.props[pid];
        if (prop.key_tag != .Name) return false;
        const val = hir.skipTypeAssertions(prop.value);
        if (prop.key_name == ATOM_GET || prop.key_name == ATOM_SET) {
            if ((prop.kind != .Init && prop.kind != .Method) || val >= hir.exprs.len || hir.exprs[val].tag != .Fn) {
                return false;
            }
            has_half = true;
        } else if (prop.key_name == ATOM_ENUMERABLE || prop.key_name == ATOM_CONFIGURABLE) {
            if (prop.kind != .Init || findWrittenBoolean(hir, prop.value) == null) return false;
        } else { return false; }
    }
    return has_half;
}
fn findWrittenDataDescriptor(hir: *const HirFile, bound: *const BoundFile, descriptor: ExprId): DataDescResult? {
    let literal: ExprId = ID_NONE;
    let is_in_place = false;
    if (descriptor < hir.exprs.len && hir.exprs[descriptor].tag == .Object) {
        literal = descriptor;
        is_in_place = true;
    } else {
        const holder = boundSymbol(hir, bound, descriptor);
        if (holder == null || !bound.isStableBinding(holder.?)) return null;
        const iv = bound.bindingInitializer(holder.?);
        if (iv.tag != .Expression) return null;
        literal = hir.skipTypeAssertions(iv.id);
    }
    if (literal >= hir.exprs.len || hir.exprs[literal].tag != .Object) return null;
    let form = MemberForm{ is_read_only: true, is_not_enumerable: true, is_not_configurable: true };
    let val: ExprId = ID_NONE;
    const props = hir.exprs[literal].props;
    let pid: u32 = props.start;
    while (pid < props.end() && pid < hir.props.len) : (pid += 1) {
        const prop = hir.props[pid];
        if (prop.kind != .Init || prop.key_tag != .Name) return null;
        if (prop.key_name == ATOM_VALUE) {
            val = prop.value;
            continue;
        }
        const is_set_opt = findWrittenBoolean(hir, prop.value);
        if (is_set_opt == null) return null;
        const is_set = is_set_opt.?;
        if (prop.key_name == ATOM_WRITABLE) {
            form.is_read_only = !is_set;
        } else if (prop.key_name == ATOM_ENUMERABLE) {
            form.is_not_enumerable = !is_set;
        } else if (prop.key_name == ATOM_CONFIGURABLE) {
            form.is_not_configurable = !is_set;
        } else { return null; }
    }
    return DataDescResult{ form: form, value: if (is_in_place) val else ID_NONE };
}
fn findWrittenDefinitions(
    hir: *const HirFile,
    bound: *const BoundFile,
    call: CallId,
    callee: NamedValue?,
    out: *List<WrittenDefinition>,
): ExprId? {
    if (callee == null) return null;
    const nv = callee.?;
    if (nv.tag == .DefineProperty) {
        const obj_opt = findOperandAt(hir, call, nv.arg0);
        const key_opt = findOperandAt(hir, call, nv.arg1);
        const desc_opt = findOperandAt(hir, call, nv.arg2);
        if (obj_opt == null || key_opt == null || desc_opt == null) return null;
        const key = key_opt.?;
        if (key >= hir.exprs.len || hir.exprs[key].tag != .String) return null;
        const name = hir.exprs[key].atom;
        if (name == ATOM_PROTO) return null;
        const desc_expr = desc_opt.?;
        if (dd := findWrittenDataDescriptor(hir, bound, desc_expr)) {
            out.push(WrittenDefinition{
                name: name,
                descriptor: Descriptor{ tag: .Data, entry: null, form: dd.form, value: dd.value },
            });
            return obj_opt.?;
        }
        if (isWrittenAccessorDescriptor(hir, desc_expr)) {
            out.push(WrittenDefinition{ name: name, descriptor: Descriptor{ tag: .Accessor } });
            return obj_opt.?;
        }
        return null;
    }
    if (nv.tag == .DefineProperties) {
        const obj_opt = findOperandAt(hir, call, nv.arg0);
        const descs_opt = findOperandAt(hir, call, nv.arg1);
        if (obj_opt == null || descs_opt == null) return null;
        const descs = descs_opt.?;
        if (descs >= hir.exprs.len || hir.exprs[descs].tag != .Object) return null;
        const entries = hir.exprs[descs].props;
        let pid: u32 = entries.start;
        while (pid < entries.end() && pid < hir.props.len) : (pid += 1) {
            const prop = hir.props[pid];
            if (prop.kind != .Init || prop.key_tag != .Name || prop.key_name == ATOM_PROTO) continue;
            const d_expr = hir.skipTypeAssertions(prop.value);
            if (d_expr >= hir.exprs.len || hir.exprs[d_expr].tag != .Object) continue;
            if (dd := findWrittenDataDescriptor(hir, bound, d_expr)) {
                out.push(WrittenDefinition{
                    name: prop.key_name,
                    descriptor: Descriptor{ tag: .Data, entry: d_expr, form: dd.form, value: dd.value },
                });
            }
        }
        return obj_opt.?;
    }
    return null;
}
fn findThisHeldBy(hir: *const HirFile, bound: *const BoundFile, object: ExprId): ExprId? {
    if (object >= hir.exprs.len) return null;
    const node = hir.exprs[object];
    if (node.tag == .This) return object;
    let held: ExprId = ID_NONE;
    if (node.tag == .Assign && node.assign_op == .None) {
        held = node.assign_value;
    } else if (node.tag == .Call) {
        held = object;
    } else {
        let h_opt = findStableInitializer(hir, bound, object);
        if (h_opt == null) h_opt = findOnlyStoredValue(hir, bound, object);
        if (h_opt == null) return null;
        held = h_opt.?;
    }
    if (t := findThisInInitializer(hir, held)) return t;
    const inner = hir.skipTypeAssertions(held);
    if (inner >= hir.exprs.len || hir.exprs[inner].tag != .Call) return null;
    const call = hir.exprs[inner].call_id;
    const first_opt = findOperandAt(hir, call, 0);
    if (first_opt == null) return null;
    const first = first_opt.?;
    const is_this = first < hir.exprs.len && hir.exprs[first].tag == .This;
    let passed: ExprId? = null;
    if (is_this) {
        passed = first;
    } else if (node.tag == .Call) { passed = findThisHeldBy(hir, bound, first); }
    if (passed == null || call >= hir.calls.len) return null;
    const callee = hir.calls[call].callee;
    if (answersFirstOperand(hir, bound, callee, 3) || (is_this && callsFunctionReturningReceiver(hir, bound, callee))) {
        return passed;
    }
    return null;
}
fn answersFirstOperand(hir: *const HirFile, bound: *const BoundFile, callee: ExprId, depth: u32): bool {
    const fn_opt = findFunctionHeldBy(hir, bound, callee);
    if (fn_opt == null) return false;
    const param_opt = findPlainParameter(hir, bound, fn_opt.?, 0);
    if (param_opt == null) return false;
    for (stmt of bound.fnReturns(fn_opt.?)) {
        if (stmt < hir.stmts.len && hir.stmts[stmt].kind == .Return && hir.stmts[stmt].return_val != ID_NONE) {
            if (mayAnswer(hir, bound, hir.stmts[stmt].return_val, param_opt.?, depth)) return true;
        }
    }
    return false;
}
fn callsFunctionReturningReceiver(hir: *const HirFile, bound: *const BoundFile, init_callee: ExprId): bool {
    const callee = hir.skipTypeAssertions(init_callee);
    const mk = hir.memberKey(callee);
    if (mk == null || mk.?.tag != .Name || (mk.?.name != ATOM_CALL && mk.?.name != ATOM_APPLY)) return false;
    const made_opt = findStableInitializer(hir, bound, hir.skipTypeAssertions(mk.?.object));
    if (made_opt == null) return false;
    const made_inner = hir.skipTypeAssertions(made_opt.?);
    if (made_inner >= hir.exprs.len || hir.exprs[made_inner].tag != .Call) return false;
    const site = hir.exprs[made_inner].call_id;
    if (site >= hir.calls.len) return false;
    const maker_opt = findFunctionHeldBy(hir, bound, hir.calls[site].callee);
    if (maker_opt == null) return false;
    for (stmt of bound.fnReturns(maker_opt.?)) {
        if (stmt >= hir.stmts.len || hir.stmts[stmt].kind != .Return || hir.stmts[stmt].return_val == ID_NONE) continue;
        const rv = hir.skipTypeAssertions(hir.stmts[stmt].return_val);
        if (rv >= hir.exprs.len || hir.exprs[rv].tag != .Fn) continue;
        const inner_fn = hir.exprs[rv].fn_id;
        for (istmt of bound.fnReturns(inner_fn)) {
            if (istmt >= hir.stmts.len || hir.stmts[istmt].kind != .Return || hir.stmts[istmt].return_val == ID_NONE) continue;
            const iv = hir.skipTypeAssertions(hir.stmts[istmt].return_val);
            if (iv >= hir.exprs.len || hir.exprs[iv].tag != .Call) continue;
            const icall = hir.exprs[iv].call_id;
            if (first := findOperandAt(hir, icall, 0)) {
                if (first < hir.exprs.len && hir.exprs[first].tag == .This && icall < hir.calls.len) {
                    if (answersFirstOperand(hir, bound, hir.calls[icall].callee, 2)) return true;
                }
            }
        }
    }
    return false;
}
fn findFunctionHeldBy(hir: *const HirFile, bound: *const BoundFile, callee: ExprId): FnId? {
    const sym_opt = boundSymbol(hir, bound, hir.skipTypeAssertions(callee));
    if (sym_opt == null || !bound.isStableBesideEvals(sym_opt.?)) return null;
    const iv = bound.bindingInitializer(sym_opt.?);
    let function: FnId = ID_NONE;
    if (iv.tag == .Function) {
        function = iv.id;
    } else if (iv.tag == .Expression && iv.id < hir.exprs.len && hir.exprs[iv.id].tag == .Fn) {
        function = hir.exprs[iv.id].fn_id;
    } else { return null; }
    if (function < hir.fns.len && (hir.fns[function].flags & (FLAG_ASYNC | FLAG_GENERATOR)) == 0) { return function; }
    return null;
}
fn mayAnswer(hir: *const HirFile, bound: *const BoundFile, init_value: ExprId, parameter: SymbolId, depth: u32): bool {
    const value = hir.skipTypeAssertions(init_value);
    if (value >= hir.exprs.len) return false;
    const node = hir.exprs[value];
    if (node.tag == .Ident) {
        if (s := boundSymbol(hir, bound, value)) return s == parameter;
        return false;
    }
    if (node.tag == .Cond) {
        return mayAnswer(hir, bound, node.cond_yes, parameter, depth)
            || mayAnswer(hir, bound, node.cond_no, parameter, depth);
    }
    if (node.tag == .Binary && (node.bin_op == .Or || node.bin_op == .Comma)) {
        return mayAnswer(hir, bound, node.right, parameter, depth);
    }
    if (node.tag == .Call && depth > 0 && node.call_id < hir.calls.len) {
        if (first := findOperandAt(hir, node.call_id, 0)) {
            if (s := boundSymbol(hir, bound, first)) {
                if (s == parameter) return answersFirstOperand(hir, bound, hir.calls[node.call_id].callee, depth - 1);
            }
        }
    }
    return false;
}
fn findOnlyStoredValue(hir: *const HirFile, bound: *const BoundFile, object: ExprId): ExprId? {
    const var_opt = boundSymbol(hir, bound, object);
    if (var_opt == null) return null;
    const sym = var_opt.?;
    const decls = bound.symbolDecls(sym);
    if (decls.len != 1 || decls[0].tag != .Var) return null;
    const pat = decls[0].id;
    if (pat >= bound.pat_parent.len || bound.pat_parent[pat].tag != .Var) return null;
    const decl_id = bound.pat_parent[pat].id;
    const stores = bound.symbolStores(sym);
    if (stores.len != 1) return null;
    if (decl_id >= hir.vars.len || hir.vars[decl_id].init_expr != ID_NONE || bound.isVisibleToEval(sym)) return null;
    const p = bound.parentOfExpr(stores[0].target);
    if (p.tag != .Expr || p.id == ID_NONE || p.id >= hir.exprs.len) return null;
    const n = hir.exprs[p.id];
    if (n.tag == .Assign && n.assign_op == .None && n.assign_target == stores[0].target) return n.assign_value;
    return null;
}
pub fn findStableInitializer(hir: *const HirFile, bound: *const BoundFile, object: ExprId): ExprId? {
    const sym_opt = boundSymbol(hir, bound, object);
    if (sym_opt == null || !bound.isStableBinding(sym_opt.?)) return null;
    const iv = bound.bindingInitializer(sym_opt.?);
    if (iv.tag == .Expression && iv.id != ID_NONE) return iv.id;
    return null;
}
fn findThisInInitializer(hir: *const HirFile, init_val: ExprId): ExprId? {
    let val = init_val;
    const inner = hir.skipTypeAssertions(val);
    if (inner < hir.exprs.len && hir.exprs[inner].tag == .Binary && hir.exprs[inner].bin_op == .Or) {
        val = hir.exprs[inner].right;
    }
    const final_v = hir.skipTypeAssertions(val);
    if (final_v < hir.exprs.len && hir.exprs[final_v].tag == .This) return final_v;
    return null;
}
pub fn findPrototypeObjectHeldBy(hir: *const HirFile, bound: *const BoundFile, object: ExprId): ExprId? {
    const sym_opt = boundSymbol(hir, bound, object);
    if (sym_opt == null || !bound.isStableBinding(sym_opt.?)) return null;
    const iv = bound.bindingInitializer(sym_opt.?);
    if (iv.tag != .Expression) return null;
    const val = hir.skipTypeAssertions(iv.id);
    if (isPrototypeProperty(hir, val)) return val;
    return null;
}
pub fn isPrototypeProperty(hir: *const HirFile, e: ExprId): bool {
    if (mk := hir.memberKey(e)) return mk.tag == .Name && mk.name == ATOM_PROTOTYPE;
    return false;
}
fn isSetterOfDescriptor(hir: *const HirFile, bound: *const BoundFile, function: FnId): bool {
    if (function >= bound.fns.len || bound.fns[function].owner.tag != .Expr) return false;
    const p = bound.parentOfExpr(bound.fns[function].owner.id);
    if (p.tag != .Prop || p.id >= hir.props.len) return false;
    return hir.props[p.id].key_tag == .Name && hir.props[p.id].key_name == ATOM_SET;
}
fn findNameDefinedOnPrototype(hir: *const HirFile, bound: *const BoundFile, call: CallId): DefinedName? {
    const args = hir.callArgs(call);
    if (args.len < 3) return null;
    let found_sym: SymbolId = ID_NONE;
    let found_name: Atom = ATOM_NONE;
    let desc_idx: usize = 0;
    let i: usize = 1;
    while (i < args.len) : (i += 1) {
        const operand = args[i];
        if (operand < hir.exprs.len && hir.exprs[operand].tag == .String) {
            if (sym := prototypeObjectSymbol(hir, bound, args[i - 1])) {
                found_sym = sym;
                found_name = hir.exprs[operand].atom;
                desc_idx = i + 1;
                break;
            }
        }
    }
    if (found_sym == ID_NONE || desc_idx >= args.len) return null;
    const owner_opt = findOwnerHeldBy(hir, bound, found_sym);
    if (owner_opt == null) return null;
    const descriptor = args[desc_idx];
    if (descriptor >= hir.exprs.len || hir.exprs[descriptor].tag != .Object) {
        return DefinedName{ owner: owner_opt.?, name: found_name, definition: Definition{ tag: .Unknown } };
    }
    if (!isWrittenAccessorDescriptor(hir, descriptor)) return null;
    let setter: FnId? = null;
    const props = hir.exprs[descriptor].props;
    let pid: u32 = props.start;
    while (pid < props.end() && pid < hir.props.len) : (pid += 1) {
        if (hir.props[pid].key_tag == .Name && hir.props[pid].key_name == ATOM_SET) {
            const v = hir.skipTypeAssertions(hir.props[pid].value);
            if (v < hir.exprs.len && hir.exprs[v].tag == .Fn) setter = hir.exprs[v].fn_id;
            break;
        }
    }
    return DefinedName{
        owner: owner_opt.?,
        name: found_name,
        definition: Definition{ tag: .Accessor, setter: setter },
    };
}
fn findOwnerHeldBy(hir: *const HirFile, bound: *const BoundFile, symbol: SymbolId): ThisOwner? {
    const iv = bound.bindingInitializer(symbol);
    if (iv.tag == .Class) return ThisOwner{ tag: .Instance, id: iv.id };
    if (iv.tag == .Function) return ThisOwner{ tag: .Function, id: iv.id };
    if (iv.tag == .Expression) {
        const v = hir.skipTypeAssertions(iv.id);
        if (v < hir.exprs.len) {
            if (hir.exprs[v].tag == .Class) return ThisOwner{ tag: .Instance, id: hir.exprs[v].class_id };
            if (hir.exprs[v].tag == .Fn) return ThisOwner{ tag: .Function, id: hir.exprs[v].fn_id };
        }
    }
    return null;
}
pub fn boundSymbol(hir: *const HirFile, bound: *const BoundFile, e: ExprId): SymbolId? {
    if (e >= hir.exprs.len || hir.exprs[e].tag != .Ident) return null;
    const b = bound.binding(e);
    if (b.tag == .Symbol && b.symbol != ID_NONE) return b.symbol;
    return null;
}
fn prototypeObjectSymbol(hir: *const HirFile, bound: *const BoundFile, object: ExprId): SymbolId? {
    const mk = hir.memberKey(object);
    if (mk == null || mk.?.tag != .Name || mk.?.name != ATOM_PROTOTYPE) return null;
    return boundSymbol(hir, bound, hir.skipTypeAssertions(mk.?.object));
}
fn findNamedLiteralLocal(hir: *const HirFile, bound: *const BoundFile, name: ExprId): ExprId? {
    let cur = hir.skipTypeAssertions(name);
    if (cur < hir.exprs.len && hir.exprs[cur].tag == .Call) {
        const args = hir.callArgs(hir.exprs[cur].call_id);
        if (args.len == 2) {
            const target = hir.skipTypeAssertions(args[0]);
            const source = hir.skipTypeAssertions(args[1]);
            if (target < hir.exprs.len && source < hir.exprs.len
                && hir.exprs[target].tag == .New && hir.exprs[source].tag == .Object) { return source; }
        }
    }
    let followed: [8]SymbolId = undefined;
    let followed_len: usize = 0;
    while (cur < hir.exprs.len && hir.exprs[cur].tag == .Ident) {
        const sym_opt = boundSymbol(hir, bound, cur);
        if (sym_opt == null) return null;
        const sym = sym_opt.?;
        let i: usize = 0;
        while (i < followed_len) : (i += 1) { if (followed[i] == sym) return null; }
        if (followed_len >= 8) return null;
        followed[followed_len] = sym;
        followed_len += 1;
        const held = findStableInitializer(hir, bound, cur);
        if (held == null) return null;
        cur = hir.skipTypeAssertions(held.?);
    }
    if (followed_len > 0 && cur < hir.exprs.len && hir.exprs[cur].tag == .Object) return cur;
    return null;
}
// --- Sorting helpers ---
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
    let w: usize = 1;
    let r: usize = 1;
    while (r < s.len) : (r += 1) {
        if (s[r] != s[w - 1]) { s[w] = s[r]; w += 1; }
    }
    list.len_val = w;
}
fn sortFnPosAtom(items: []FnPosAtom) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && (items[j - 1].function > key.function || (items[j - 1].function == key.function && items[j - 1].pos > key.pos))) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}
fn sortBindingStores(items: []BindingStore, hir: *const HirFile) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        const kpos: u32 = if (key.source < hir.exprs.len) hir.exprs[key.source].pos else 0;
        let j: usize = i;
        while (j > 0) : (j -= 1) {
            const prev = items[j - 1];
            const ppos: u32 = if (prev.source < hir.exprs.len) hir.exprs[prev.source].pos else 0;
            const gt = prev.symbol > key.symbol
                || (prev.symbol == key.symbol && (ppos > kpos || (ppos == kpos && prev.source > key.source)));
            if (!gt) break;
            items[j] = prev;
        }
        items[j] = key;
    }
}
fn sortFnSymPairs(items: []FnSymPair) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && (items[j - 1].function > key.function || (items[j - 1].function == key.function && items[j - 1].symbol > key.symbol))) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}
fn dedupFnSymPairs(list: *List<FnSymPair>) {
    let s = list.sliceMut();
    if (s.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < s.len) : (r += 1) {
        if (s[r].function != s[w - 1].function || s[r].symbol != s[w - 1].symbol) {
            s[w] = s[r];
            w += 1;
        }
    }
    list.len_val = w;
}
fn sortComputedKeys(items: []ComputedPrototypeKey) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && (items[j - 1].constructor > key.constructor || (items[j - 1].constructor == key.constructor && items[j - 1].key > key.key))) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}
fn sortDefinedNames(items: []DefinedName) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0) : (j -= 1) {
            const prev = items[j - 1];
            const gt = key.owner.lessThan(prev.owner) || (key.owner.eql(prev.owner) && key.name < prev.name);
            if (!gt) break;
            items[j] = prev;
        }
        items[j] = key;
    }
}
fn sortThisStores(items: []ThisStore, hir: *const HirFile) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        const kpos: u32 = if (key.assign < hir.exprs.len) hir.exprs[key.assign].pos else 0;
        let j: usize = i;
        while (j > 0) : (j -= 1) {
            const prev = items[j - 1];
            const ppos: u32 = if (prev.assign < hir.exprs.len) hir.exprs[prev.assign].pos else 0;
            const gt = key.owner.lessThan(prev.owner)
                || (key.owner.eql(prev.owner) && (kpos < ppos || (kpos == ppos && key.assign < prev.assign)));
            if (!gt) break;
            items[j] = prev;
        }
        items[j] = key;
    }
}
fn sortHandedThis(items: []HandedThisEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && key.lessThan(items[j - 1])) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
fn dedupHandedThis(list: *List<HandedThisEntry>) {
    let s = list.sliceMut();
    if (s.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < s.len) : (r += 1) {
        if (s[r].param != s[w - 1].param || !s[r].owner.eql(s[w - 1].owner)) {
            s[w] = s[r];
            w += 1;
        }
    }
    list.len_val = w;
}
// --- FileContext & Queries ---
pub struct FileContext {
    hir: HirFile = HirFile{},
    bound: BoundFile = BoundFile{},
    dead_exprs: []const ExprId = [],
    dead_stmts: []const StmtId = [],
    this_containers: []const ThisContainerEntry = [],
    named_values: []const NamedValueEntry = [],
    const_strings: []const ConstStringEntry = [],
    symbol_members: []const SymbolMemberEntry = [],
    member_fn_classes: []const MemberFnClassEntry = [],
    written_ready: bool = false,
    written_stores: WrittenStores = WrittenStores{},
    store_index_ready: bool = false,
    store_index: StoreIndex = StoreIndex{},
    ~init() {
        _.written_stores.~init();
        _.store_index.~init();
    }
}
pub struct Queries {
    files: List<FileContext> = List<FileContext>{},
    atom_strings: []const []const u8 = [],
    ~init() {
        for (*f of _.files.sliceMut()) f.~init();
        _.files.~init();
    }
    fn atomBytes(atom: Atom): []const u8 {
        if (atom < _.atom_strings.len) return _.atom_strings[atom];
        return "";
    }
    fn isDeadExpr(file: FileId, expr_id: ExprId): bool {
        const fs = _.files.slice();
        if (file >= fs.len) return false;
        for (d of fs[file].dead_exprs) { if (d == expr_id) return true; }
        return false;
    }
    fn isDeadStmt(file: FileId, stmt_id: StmtId): bool {
        const fs = _.files.slice();
        if (file >= fs.len) return false;
        for (d of fs[file].dead_stmts) { if (d == stmt_id) return true; }
        return false;
    }
    fn isNeverEvaluated(file: FileId, expr_id: ExprId): bool {
        const fs = _.files.slice();
        if (file >= fs.len) return true;
        return fs[file].bound.parentOfExpr(expr_id).tag == .None || _.isDeadExpr(file, expr_id);
    }
    fn thisContainer(file: FileId, expr_id: ExprId): ThisContainer {
        const fs = _.files.slice();
        if (file >= fs.len) return ThisContainer{};
        for (e of fs[file].this_containers) { if (e.expr_id == expr_id) return e.container; }
        return ThisContainer{};
    }
    fn findNamedValue(file: FileId, expr_id: ExprId): NamedValue? {
        const fs = _.files.slice();
        if (file >= fs.len) return null;
        for (e of fs[file].named_values) { if (e.expr_id == expr_id) return e.value; }
        return null;
    }
    fn constantString(file: FileId, expr_id: ExprId): Atom? {
        const fs = _.files.slice();
        if (file >= fs.len) return null;
        for (e of fs[file].const_strings) { if (e.expr_id == expr_id) return e.atom; }
        return null;
    }
    fn symbolMemberName(file: FileId, expr_id: ExprId): Atom? {
        const fs = _.files.slice();
        if (file >= fs.len) return null;
        for (e of fs[file].symbol_members) { if (e.expr_id == expr_id) return e.atom; }
        return null;
    }
    fn classOfMemberFn(file: FileId, function: FnId): ClassId? {
        const fs = _.files.slice();
        if (file >= fs.len) return null;
        for (e of fs[file].member_fn_classes) { if (e.fn_id == function) return e.class_id; }
        return null;
    }
    pub fn classAndSideOfMemberFn(file: FileId, function: FnId): ClassSidePair? {
        const cls = _.classOfMemberFn(file, function);
        if (cls == null) return null;
        const fs = _.files.slice();
        if (file >= fs.len || function >= fs[file].bound.fns.len) return null;
        const owner = fs[file].bound.fns[function].owner;
        if (owner.tag != .Member || owner.id >= fs[file].hir.members.len) return null;
        const side: ClassSide = if ((fs[file].hir.members[owner.id].flags & FLAG_STATIC) != 0) .Static else .Instance;
        return ClassSidePair{ class_id: cls.?, side: side };
    }
    pub fn computeWrittenStores(*_, file: FileId) {
        const fs = _.files.slice();
        if (file >= fs.len || fs[file].written_ready) return;
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        let stored_into_this = List<FnPosAtom>{};
        let binding_stores = List<BindingStore>{};
        let named_proto_lits = List<ExprId>{};
        let computed_proto_keys = List<ComputedPrototypeKey>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const node = hir.exprs[eid];
            if (node.tag != .Assign) continue;
            if (bound.parentOfExpr(eid).tag == .None || _.isDeadExpr(file, eid)) continue;
            const mk_opt = hir.memberKey(node.assign_target);
            if (mk_opt == null) continue;
            const mk = mk_opt.?;
            if (mk.tag == .Computed) {
                let obj = hir.skipTypeAssertions(mk.object);
                if (held := findPrototypeObjectHeldBy(hir, bound, obj)) obj = held;
                if (sym := prototypeObjectSymbol(hir, bound, obj)) {
                    computed_proto_keys.push(ComputedPrototypeKey{ constructor: sym, key: mk.computed, source: eid, });
                }
                continue;
            }
            if (mk.tag != .Name || mk.name == ATOM_PROTO) continue;
            const name = mk.name;
            const form = classifyStoreForm(node.assign_op);
            let value = node.assign_value;
            if (name == ATOM_PROTOTYPE && form == .Plain) {
                if (lit := findNamedLiteralLocal(hir, bound, value)) {
                    named_proto_lits.push(lit);
                    value = lit;
                }
            }
            let obj = hir.skipTypeAssertions(mk.object);
            if (held := findPrototypeObjectHeldBy(hir, bound, obj)) obj = held;
            if (this_e := findThisHeldBy(hir, bound, obj)) {
                const tc = _.thisContainer(file, this_e);
                if (tc.tag == .Function && tc.id < bound.fns.len && bound.fns[tc.id].owner.tag != .Member) {
                    stored_into_this.push(FnPosAtom{ function: tc.id, pos: node.pos, name: name });
                }
            } else if (sym := boundSymbol(hir, bound, obj)) {
                if (name != ATOM_PROTOTYPE) {
                    binding_stores.push(BindingStore{
                        symbol: sym,
                        kind: BindingStoreKind{ tag: .Static },
                        name: name,
                        source: eid,
                        value: value,
                        form: form,
                    });
                } else if (form == .Plain) {
                    addPrototypeLiteralStores(hir, sym, value, *binding_stores, *computed_proto_keys);
                }
            } else if (psym := prototypeObjectSymbol(hir, bound, obj)) {
                const mkind: ObjectMemberKind = if (form == .Compound) .Field else storedValueKind(hir, value);
                binding_stores.push(BindingStore{
                    symbol: psym,
                    kind: BindingStoreKind{ tag: .Prototype, member_kind: mkind },
                    name: name,
                    source: eid,
                    value: value,
                    form: form,
                });
            }
        }
        sortFnPosAtom(stored_into_this.sliceMut());
        let names_into_this = List<FnAtomPair>{};
        for (it of stored_into_this.slice()) {
            let dup = false;
            for (ex of names_into_this.slice()) {
                if (ex.function == it.function && ex.name == it.name) { dup = true; break; }
            }
            if (!dup) names_into_this.push(FnAtomPair{ function: it.function, name: it.name });
        }
        sortBindingStores(binding_stores.sliceMut(), hir);
        let proto_fns = List<FnSymPair>{};
        for (bs of binding_stores.slice()) {
            if (bs.kind.tag == .Prototype) {
                if (fid := findStoredFunction(hir, bound, bs.value)) {
                    proto_fns.push(FnSymPair{ function: fid, symbol: bs.symbol });
                }
            }
        }
        sortFnSymPairs(proto_fns.sliceMut());
        dedupFnSymPairs(*proto_fns);
        sortU32(named_proto_lits.sliceMut());
        dedupU32(*named_proto_lits);
        sortComputedKeys(computed_proto_keys.sliceMut());
        const fs_mut = _.files.sliceMut();
        fs_mut[file].written_stores.names_stored_into_this.clear();
        fs_mut[file].written_stores.names_stored_into_this.appendSlice(names_into_this.slice());
        fs_mut[file].written_stores.binding_stores.clear();
        fs_mut[file].written_stores.binding_stores.appendSlice(binding_stores.slice());
        fs_mut[file].written_stores.prototype_functions.clear();
        fs_mut[file].written_stores.prototype_functions.appendSlice(proto_fns.slice());
        fs_mut[file].written_stores.named_prototype_literals.clear();
        fs_mut[file].written_stores.named_prototype_literals.appendSlice(named_proto_lits.slice());
        fs_mut[file].written_stores.computed_prototype_keys.clear();
        fs_mut[file].written_stores.computed_prototype_keys.appendSlice(computed_proto_keys.slice());
        fs_mut[file].written_ready = true;
    }
    pub fn findConstructorOfPrototypeFunction(*_, func_ref: FunctionRef): SymbolId? {
        if (func_ref.file >= _.files.len()) return null;
        _.computeWrittenStores(func_ref.file);
        return _.files.slice()[func_ref.file].written_stores.findOnlyConstructorOf(func_ref.function);
    }
    pub fn computeStoreIndex(*_, file: FileId) {
        if (file >= _.files.len()) return;
        if (_.files.slice()[file].store_index_ready) return;
        _.computeWrittenStores(file);
        const fs = _.files.slice();
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        let has_this = false;
        let super_positions = List<u32>{};
        let ident_mentions = List<ExprId>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const t = hir.exprs[eid].tag;
            if (t == .This) has_this = true;
            if (t == .Super) super_positions.push(hir.exprs[eid].pos);
            if (t == .Ident) ident_mentions.push(eid);
        }
        if (!has_this) {
            const fs_mut = _.files.sliceMut();
            fs_mut[file].store_index.this_stores.clear();
            fs_mut[file].store_index.defined_names.clear();
            fs_mut[file].store_index.binding_stores.clear();
            fs_mut[file].store_index.binding_stores.appendSlice(fs_mut[file].written_stores.binding_stores.slice());
            fs_mut[file].store_index_ready = true;
            return;
        }
        sortU32(super_positions.sliceMut());
        let first_exits = FirstExits{ mentions_of_super: move super_positions };
        let first_returns = List<FnExitEntry>{};
        let this_stores = List<ThisStore>{};
        let defined_names = List<DefinedName>{};
        let handed_this = List<HandedThisEntry>{};
        _.findParametersHandedThis(file, *first_exits, *handed_this);
        eid = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const node = hir.exprs[eid];
            if (node.tag != .Assign) continue;
            const form = classifyStoreForm(node.assign_op);
            if (bound.parentOfExpr(eid).tag == .None || _.isDeadExpr(file, eid)) continue;
            const mk_opt = hir.memberKey(node.assign_target);
            if (mk_opt == null) continue;
            const mk = mk_opt.?;
            let names = List<Atom>{};
            if (mk.tag == .Name && mk.name != ATOM_PROTO) {
                names.push(mk.name);
            } else if (mk.tag == .Computed) {
                const obj_inner = hir.skipTypeAssertions(mk.object);
                const is_this = obj_inner < hir.exprs.len && hir.exprs[obj_inner].tag == .This;
                let cname = _.findConstantName(file, mk.computed);
                if (cname == null && is_this) cname = _.symbolMemberName(file, mk.computed);
                if (n := cname) {
                    names.push(n);
                } else { _.findListedNames(file, eid, mk.computed, ident_mentions.slice(), *names); }
            } else { continue; }
            let obj = hir.skipTypeAssertions(mk.object);
            if (held := findPrototypeObjectHeldBy(hir, bound, obj)) obj = held;
            const obj_sym = boundSymbol(hir, bound, obj);
            const handing = ownersHandingThisTo(handed_this.slice(), obj_sym);
            for (name of names.slice()) {
                for (h of handing) {
                    const birth: u32 = if (_.isAlwaysEvaluatedIn(file, h.helper, eid, *first_returns)) h.birth else ID_NONE;
                    this_stores.push(ThisStore{
                        owner: h.owner,
                        name: name,
                        assign: eid,
                        value: node.assign_value,
                        form: form,
                        stored_by: .Callee,
                        defined: MemberForm{},
                        birth: birth,
                    });
                }
                if (this_e := findThisHeldBy(hir, bound, obj)) {
                    if (owner := _.thisOwner(file, this_e)) {
                        const every = form == .Plain && _.isInEveryConstruction(file, owner, eid, *first_exits);
                        this_stores.push(ThisStore{
                            owner: owner,
                            name: name,
                            assign: eid,
                            value: node.assign_value,
                            form: form,
                            stored_by: if (every) .OwnerInEveryConstruction else .Owner,
                            defined: MemberForm{},
                            birth: if (every) node.pos else ID_NONE,
                        });
                    }
                }
            }
        }
        _.addDefinitionsOnThis(file, handed_this.slice(), *first_exits, *first_returns, *this_stores, *defined_names);
        sortDefinedNames(defined_names.sliceMut());
        sortThisStores(this_stores.sliceMut(), hir);
        const fs_mut = _.files.sliceMut();
        fs_mut[file].store_index.this_stores.clear();
        fs_mut[file].store_index.this_stores.appendSlice(this_stores.slice());
        fs_mut[file].store_index.defined_names.clear();
        fs_mut[file].store_index.defined_names.appendSlice(defined_names.slice());
        fs_mut[file].store_index.binding_stores.clear();
        fs_mut[file].store_index.binding_stores.appendSlice(fs_mut[file].written_stores.binding_stores.slice());
        fs_mut[file].store_index_ready = true;
    }
    pub fn namesUnderComputedPrototypeKeysOf(*_, file: FileId, constructor: SymbolId, out: *List<Atom>) {
        if (file >= _.files.len()) return;
        _.computeWrittenStores(file);
        const fs = _.files.slice();
        const hir = &fs[file].hir;
        let mentions = List<ExprId>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) { if (hir.exprs[eid].tag == .Ident) mentions.push(eid); }
        for (it of fs[file].written_stores.computedPrototypeKeysOf(constructor)) {
            let cname = _.findConstantName(file, it.key);
            if (cname == null) cname = _.symbolMemberName(file, it.key);
            if (n := cname) {
                _.pushUniqueAtom(out, n);
            } else {
                let listed = List<Atom>{};
                _.findListedNames(file, it.source, it.key, mentions.slice(), *listed);
                for (ln of listed.slice()) _.pushUniqueAtom(out, ln);
            }
        }
    }
    fn pushUniqueAtom(out: *List<Atom>, atom: Atom) {
        for (a of out.slice()) { if (a == atom) return; }
        out.push(atom);
    }
    fn findConstantName(file: FileId, key: ExprId): Atom? {
        const fs = _.files.slice();
        if (file >= fs.len || key >= fs[file].hir.exprs.len) return null;
        if (fs[file].hir.exprs[key].tag != .Ident) return null;
        const name_opt = _.constantString(file, key);
        if (name_opt == null) return null;
        const name = name_opt.?;
        const text = _.atomBytes(name);
        const may_be_index = text.len > 0 && text[0] >= '0' && text[0] <= '9';
        if (name != ATOM_PROTO && !may_be_index) return name;
        return null;
    }
    fn findListedNames(file: FileId, assign: ExprId, key: ExprId, mentions: []const ExprId, out: *List<Atom>) {
        const fs = _.files.slice();
        if (file >= fs.len) return;
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        if (key >= hir.exprs.len || hir.exprs[key].tag != .Index) return;
        const list_expr = hir.exprs[key].member_obj;
        if (!isInLoopOfFunctionBody(hir, bound, assign) || !isOnlyReadByIndex(hir, bound, list_expr, mentions)) return;
        _.findWrittenNames(hir, bound, list_expr, out);
    }
    fn findWrittenNames(hir: *const HirFile, bound: *const BoundFile, list_expr: ExprId, out: *List<Atom>) {
        const written_opt = findStableInitializer(hir, bound, list_expr);
        if (written_opt == null) return;
        const inner = hir.skipTypeAssertions(written_opt.?);
        if (inner >= hir.exprs.len || hir.exprs[inner].tag != .Array) return;
        const elems = hir.exprs[inner].elements;
        let tmp = List<Atom>{};
        let idx: u32 = elems.start;
        while (idx < elems.end() && idx < hir.arg_ids.len) : (idx += 1) {
            const elem = hir.arg_ids[idx];
            if (elem >= hir.exprs.len || hir.exprs[elem].tag != .String) return;
            const name = hir.exprs[elem].atom;
            if (name == ATOM_PROTO) return;
            const text = _.atomBytes(name);
            if (text.len == 0 || (text[0] >= '0' && text[0] <= '9')) return;
            tmp.push(name);
        }
        out.appendSlice(tmp.slice());
    }
    fn findParametersHandedThis(file: FileId, first_exits: *FirstExits, out: *List<HandedThisEntry>) {
        const fs = _.files.slice();
        if (file >= fs.len) return;
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        let holders = List<HolderArg>{};
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const node = hir.exprs[eid];
            if (node.tag != .Call || node.call_id >= hir.calls.len) continue;
            holders.clear();
            const args = hir.callArgs(node.call_id);
            let idx: usize = 0;
            while (idx < args.len) : (idx += 1) {
                const operand = args[idx];
                if (operand < hir.exprs.len && hir.exprs[operand].tag == .Spread) break;
                const op_inner = hir.skipTypeAssertions(operand);
                if (this_e := findThisThatMayBeHeldBy(hir, bound, op_inner)) {
                    holders.push(HolderArg{
                        index: idx,
                        this_expr: this_e,
                        is_surely_this: findThisHeldBy(hir, bound, op_inner) != null,
                    });
                }
            }
            if (holders.isEmpty() || _.isNeverEvaluated(file, eid)) continue;
            const nv_opt = _.findNamedValue(file, hir.calls[node.call_id].callee);
            if (nv_opt == null || nv_opt.?.tag != .Function) continue;
            const callee = nv_opt.?.func_ref;
            if (callee.file != file) continue;
            for (h of holders.slice()) {
                const owner_opt = _.thisOwner(file, h.this_expr);
                const param_opt = findPlainParameter(hir, bound, callee.function, h.index);
                if (owner_opt == null || param_opt == null) continue;
                const owner = owner_opt.?;
                if (owner.tag != .Instance && owner.tag != .Function) continue;
                const at_birth = h.is_surely_this && _.isInEveryConstruction(file, owner, eid, first_exits);
                out.push(HandedThisEntry{
                    param: param_opt.?,
                    owner: owner,
                    birth: if (at_birth) node.pos else ID_NONE,
                    helper: callee.function,
                });
            }
        }
        sortHandedThis(out.sliceMut());
        dedupHandedThis(out);
    }
    fn addDefinitionsOnThis(
        file: FileId,
        handed_this: []const HandedThisEntry,
        first_exits: *FirstExits,
        first_returns: *List<FnExitEntry>,
        this_stores: *List<ThisStore>,
        defined_names: *List<DefinedName>,
    ) {
        const fs = _.files.slice();
        if (file >= fs.len) return;
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        let eid: u32 = 0;
        while (eid < hir.exprs.len) : (eid += 1) {
            const node = hir.exprs[eid];
            if (node.tag != .Call || node.call_id >= hir.calls.len) continue;
            const call = node.call_id;
            if (dn := findNameDefinedOnPrototype(hir, bound, call)) {
                if (!_.isNeverEvaluated(file, eid)) defined_names.push(dn);
            }
            let is_given_this = false;
            for (operand of hir.callArgs(call)) {
                const op = hir.skipTypeAssertions(operand);
                if (findThisThatMayBeHeldBy(hir, bound, op) != null
                    || findThisHeldBy(hir, bound, op) != null
                    || ownersHandingThisTo(handed_this, boundSymbol(hir, bound, op)).len > 0) {
                    is_given_this = true;
                    break;
                }
            }
            if (!is_given_this) continue;
            const callee = _.findNamedValue(file, hir.calls[call].callee);
            if (nv := callee) {
                if (nv.tag == .DefineField) {
                    const op0 = findOperandAt(hir, call, nv.arg0);
                    const op1 = findOperandAt(hir, call, nv.arg1);
                    const op2 = findOperandAt(hir, call, nv.arg2);
                    if (st := _.findFieldDefinedBy(file, eid, op0, op1, op2, first_exits)) { this_stores.push(st); }
                    continue;
                }
                if (nv.tag == .CopyProperties) {
                    _.addFieldsAssignedBy(file, eid, call, nv.arg0, first_exits, this_stores);
                    continue;
                }
            }
            let definitions = List<WrittenDefinition>{};
            const obj_opt = findWrittenDefinitions(hir, bound, call, callee, *definitions);
            if (obj_opt == null || _.isNeverEvaluated(file, eid)) continue;
            const obj = obj_opt.?;
            if (this_e := findThisThatMayBeHeldBy(hir, bound, obj)) {
                if (owner := _.thisOwner(file, this_e)) {
                    if (owner.tag != .Static) {
                        const birth: u32 = if (_.isInEveryConstruction(file, owner, eid, first_exits)) node.pos else ID_NONE;
                        _.pushDefinitionStores(hir, eid, owner, birth, ID_NONE, definitions.slice(), this_stores);
                    }
                }
            }
            for (h of ownersHandingThisTo(handed_this, boundSymbol(hir, bound, obj))) {
                const birth: u32 = if (_.isAlwaysEvaluatedIn(file, h.helper, eid, first_returns)) h.birth else ID_NONE;
                _.pushDefinitionStores(hir, eid, h.owner, birth, h.helper, definitions.slice(), this_stores);
            }
        }
    }
    fn pushDefinitionStores(
        hir: *const HirFile,
        site: ExprId,
        owner: ThisOwner,
        birth: u32,
        helper: FnId,
        definitions: []const WrittenDefinition,
        this_stores: *List<ThisStore>,
    ) {
        const fills_new_object = helper == ID_NONE
            && birth != ID_NONE
            && owner.tag == .Instance
            && owner.id < hir.classes.len
            && !hir.classes[owner.id].has_extends;
        for (it of definitions) {
            let assign_e = site;
            let val_e: ExprId = ID_NONE;
            let form_m = MemberForm{};
            if (it.descriptor.tag == .Data) {
                assign_e = it.descriptor.entry ?? site;
                val_e = it.descriptor.value;
                form_m = it.descriptor.form;
            } else if (!fills_new_object) { continue; }
            this_stores.push(ThisStore{
                owner: owner,
                name: it.name,
                assign: assign_e,
                value: val_e,
                form: .Plain,
                stored_by: if (helper != ID_NONE) .Callee else .Owner,
                defined: form_m,
                birth: birth,
            });
        }
    }
    /// `Object.assign(this, { a, b: 1 })`, which the lowering stores name by name.
    fn addFieldsAssignedBy(
        file: FileId,
        site: ExprId,
        call: CallId,
        target: u32,
        first_exits: *FirstExits,
        this_stores: *List<ThisStore>,
    ) {
        const fs = _.files.slice();
        if (file >= fs.len) return;
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        const obj_opt = findOperandAt(hir, call, target);
        if (obj_opt == null || _.isNeverEvaluated(file, site)) return;
        const this_opt = findThisHeldBy(hir, bound, obj_opt.?);
        if (this_opt == null) return;
        const owner_opt = _.thisOwner(file, this_opt.?);
        if (owner_opt == null || owner_opt.?.tag == .Static) return;
        const owner = owner_opt.?;
        const every = _.isInEveryConstruction(file, owner, site, first_exits);
        const stored_by: StoredBy = if (every) .OwnerInEveryConstruction else .Owner;
        const birth: u32 = if (every) hir.exprs[site].pos else ID_NONE;
        const args = hir.callArgs(call);
        let idx: usize = (target as usize) + 1;
        while (idx < args.len) : (idx += 1) {
            const src = hir.skipTypeAssertions(args[idx]);
            if (src >= hir.exprs.len || hir.exprs[src].tag != .Object) continue;
            const props = hir.exprs[src].props;
            let pairs = List<NameValuePair>{};
            let all_plain = true;
            let pid: u32 = props.start;
            while (pid < props.end() && pid < hir.props.len) : (pid += 1) {
                const prop = hir.props[pid];
                const is_plain = prop.kind == .Init || prop.kind == .Shorthand;
                if (is_plain && prop.key_tag == .Name && prop.key_name != ATOM_PROTO) {
                    pairs.push(NameValuePair{ name: prop.key_name, value: prop.value });
                } else {
                    all_plain = false;
                    break;
                }
            }
            if (!all_plain) continue;
            for (nv of pairs.slice()) {
                this_stores.push(ThisStore{
                    owner: owner,
                    name: nv.name,
                    assign: nv.value,
                    value: nv.value,
                    form: .Plain,
                    stored_by: stored_by,
                    defined: MemberForm{},
                    birth: birth,
                });
            }
        }
    }
    fn findFieldDefinedBy(
        file: FileId,
        site: ExprId,
        obj_opt: ExprId?,
        key_opt: ExprId?,
        val_opt: ExprId?,
        first_exits: *FirstExits,
    ): ThisStore? {
        const fs = _.files.slice();
        if (file >= fs.len) return null;
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        if (obj_opt == null || key_opt == null) return null;
        const key = key_opt.?;
        if (key >= hir.exprs.len || hir.exprs[key].tag != .String) return null;
        const name = hir.exprs[key].atom;
        const this_opt = findThisHeldBy(hir, bound, obj_opt.?);
        if (this_opt == null || name == ATOM_PROTO || _.isNeverEvaluated(file, site)) return null;
        const stmt_opt = findStatementAlwaysEvaluating(hir, bound, site);
        if (stmt_opt == null) return null;
        const p = bound.parentOfStmt(stmt_opt.?);
        if (p.tag != .FnBody) return null;
        const owner_opt = _.thisOwner(file, this_opt.?);
        if (owner_opt == null || !owner_opt.?.isConstructedBy(hir, p.id)) return null;
        const owner = owner_opt.?;
        const every = _.isInEveryConstruction(file, owner, site, first_exits);
        return ThisStore{
            owner: owner,
            name: name,
            assign: site,
            value: val_opt ?? ID_NONE,
            form: .Plain,
            stored_by: if (every) .OwnerInEveryConstruction else .Owner,
            defined: MemberForm{},
            birth: if (every) hir.exprs[site].pos else ID_NONE,
        };
    }
    fn thisOwner(file: FileId, this_expr: ExprId): ThisOwner? {
        const fs = _.files.slice();
        if (file >= fs.len) return null;
        const tc = _.thisContainer(file, this_expr);
        if (tc.tag == .None) return null;
        if (tc.tag == .ClassInstance) return ThisOwner{ tag: .Instance, id: tc.id };
        if (tc.tag == .ClassStatic) return ThisOwner{ tag: .Static, id: tc.id };
        const function = tc.id;
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        if (function >= hir.fns.len) return null;
        const kind = hir.fns[function].kind;
        if (kind == .Decl || kind == .Expr) return ThisOwner{ tag: .Function, id: function };
        if (kind == .StaticBlock) {
            if (cls := bound.functionClass(function)) return ThisOwner{ tag: .Static, id: cls };
            return null;
        }
        if (kind == .Method && isSetterOfDescriptor(hir, bound, function)) {
            return ThisOwner{ tag: .Function, id: function };
        }
        if (kind == .Method || kind == .Getter || kind == .Setter || kind == .Constructor) {
            if (cs := _.classAndSideOfMemberFn(file, function)) {
                return ThisOwner{ tag: if (cs.side == .Static) .Static else .Instance, id: cs.class_id, };
            }
        }
        return null;
    }
    pub fn isEvaluatedInEveryConstruction(constructor: FunctionRef, call_expr: ExprId): bool {
        let first_exits = FirstExits{};
        return _.isInEveryConstruction(
            constructor.file,
            ThisOwner{ tag: .Function, id: constructor.function },
            call_expr,
            *first_exits,
        );
    }
    pub fn isEvaluatedBeforeReturns(func_ref: FunctionRef, expr_id: ExprId): bool {
        let first_returns = List<FnExitEntry>{};
        return _.isAlwaysEvaluatedIn(func_ref.file, func_ref.function, expr_id, *first_returns);
    }
    fn isInEveryConstruction(file: FileId, owner: ThisOwner, assign: ExprId, first_exits: *FirstExits): bool {
        const fs = _.files.slice();
        if (file >= fs.len) return false;
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        const stmt_opt = findStatementAlwaysEvaluating(hir, bound, assign);
        if (stmt_opt == null) return false;
        const stmt = stmt_opt.?;
        const p = bound.parentOfStmt(stmt);
        if (p.tag != .FnBody) return false;
        const function = p.id;
        if (!owner.isConstructedBy(hir, function) || function >= hir.fns.len) return false;
        let first_super: u32 = 0;
        if (owner.tag == .Instance && owner.id < hir.classes.len && hir.classes[owner.id].has_extends) {
            first_super = first_exits.findSuperBehind(hir.fns[function].start);
        }
        let first_exit: u32 = ID_NONE;
        if (cached := first_exits.getFnExit(function)) {
            first_exit = cached;
        } else {
            first_exit = _.findFirstExitWithThis(file, function, first_super);
            first_exits.setFnExit(function, first_exit);
        }
        return stmt < hir.stmts.len && hir.stmts[stmt].start <= first_exit;
    }
    fn isAlwaysEvaluatedIn(file: FileId, function: FnId, expr_id: ExprId, first_returns: *List<FnExitEntry>): bool {
        const fs = _.files.slice();
        if (file >= fs.len) return false;
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        if (function >= hir.fns.len || (hir.fns[function].flags & (FLAG_ASYNC | FLAG_GENERATOR)) != 0) return false;
        const stmt_opt = findStatementAlwaysEvaluating(hir, bound, expr_id);
        if (stmt_opt == null) return false;
        const stmt = stmt_opt.?;
        const p = bound.parentOfStmt(stmt);
        if (p.tag != .FnBody || p.id != function) return false;
        let first_ret: u32 = ID_NONE;
        let found = false;
        for (e of first_returns.slice()) {
            if (e.function == function) { first_ret = e.pos; found = true; break; }
        }
        if (!found) {
            for (rstmt of bound.fnReturns(function)) {
                if (!_.isDeadStmt(file, rstmt) && rstmt < hir.stmts.len) {
                    if (hir.stmts[rstmt].start < first_ret) first_ret = hir.stmts[rstmt].start;
                }
            }
            first_returns.push(FnExitEntry{ function: function, pos: first_ret });
        }
        return stmt < hir.stmts.len && hir.stmts[stmt].start <= first_ret;
    }
    fn findFirstExitWithThis(file: FileId, function: FnId, first_super: u32): u32 {
        const fs = _.files.slice();
        if (file >= fs.len) return ID_NONE;
        const hir = &fs[file].hir;
        const bound = &fs[file].bound;
        let best: u32 = ID_NONE;
        for (rstmt of bound.fnReturns(function)) {
            if (_.isDeadStmt(file, rstmt)) continue;
            if (returnsCreatedObject(hir, rstmt)) continue;
            if (exitsBefore(hir, bound, rstmt, first_super)) continue;
            if (rstmt < hir.stmts.len && hir.stmts[rstmt].start < best) { best = hir.stmts[rstmt].start; }
        }
        return best;
    }
}
