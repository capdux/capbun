// Source: bun-v1.5.0 src/sema/fold/known_sets.rs | Eco: standalone
//! Computes finite sets of known constant values for expressions, identifiers, and array iterations.

pub type ExprId = u32;
pub type StmtId = u32;
pub type SymbolId = u32;
pub type Atom = u32;
pub type CallId = u32;
pub type BranchesId = u32;
pub type VarDeclId = u32;
pub type PatId = u32;
pub type ExportSpecId = u32;
pub type ImportEqualsId = u32;

pub const NO_ID: u32 = 0xFFFF_FFFF;
pub const MOST_VALUES_IN_A_KNOWN_SET: usize = 32;
pub const ATOM_LENGTH: Atom = 1;
pub const ATOM_EMPTY: Atom = 0;

pub struct IdList { start: u32 = 0, len: u32 = 0 }
pub struct Branches { yes: ExprId = NO_ID, no: ExprId = NO_ID }
pub struct CallData { callee: ExprId = NO_ID, chain: Chain = .No }
pub struct VarDeclData { init: ExprId = NO_ID }
pub struct ImplicitRef { binding: Binding = .None }
pub struct BinaryExpr { op: BinOp = .Other, left: ExprId = NO_ID, right: ExprId = NO_ID }
pub struct UnaryExpr { op: UnOp = .Other, operand: ExprId = NO_ID }
pub struct IndexExpr { obj: ExprId = NO_ID, index: ExprId = NO_ID }
pub struct DotExpr { obj: ExprId = NO_ID, chain: Chain = .No }
pub struct ForOfStmt { left: StmtId = NO_ID, expr: ExprId = NO_ID, is_await: bool = false }
pub struct ForInStmt { left: StmtId = NO_ID }
pub struct ValueSpan { first: u32 = 0, count: u32 = 0 }
pub struct ElementSource { list: ExprId = NO_ID, walked: ExprId = NO_ID }

pub enum LinkForm: u8 { Dot, Bracket }
pub enum RuntimeValueKind: u8 { Function, Object, Primitive }
pub enum BinOp: u8 { Add, And, Or, Nullish, Other }
pub enum UnOp: u8 { Delete, Not, Other }
pub enum Chain: u8 { No, Optional }
pub enum BindingKind: u8 { Const, Let, Var, Other }
pub enum BindingStability: u8 { Stable, Unstable }
pub enum Decision: u8 { Unknown, Folded, Dead }

pub union(enum) DefineRoot { Global: Atom, Import: Atom }
pub union(enum) DefineValue { RuntimeValue: RuntimeValueKind, Constant: Constant, None }
pub union(enum) Constant { Number: f64, String: Atom, Boolean: bool, Null, Undefined, BigInt: Atom }
pub union(enum) FoldedValue { Constant: Constant, ConstantOutsideDeadZone: Constant, Unknown }
pub union(enum) StoredByMocks { Nothing, Variables: []const SymbolId, EveryExport }
pub union(enum) MemberKey { Name: Atom, Computed: ExprId }
pub union(enum) StmtKind { ForOf: ForOfStmt, ForIn: ForInStmt, Other }
pub union(enum) Binding { Symbol: SymbolId, None }
pub union(enum) Decl { Var: PatId, Other }
pub union(enum) Parent { None, Expr: ExprId, Stmt: StmtId }
pub union(enum) PatParent { Var: VarDeclId, Other }
pub union(enum) NodeData { Expr: ExprId, Stmt: StmtId }
union(enum) Found { NotLookedAt, InProgress, Unknown, Values: ValueSpan }
union(enum) Source { Unknown, Initializer: ExprId, Element: ElementSource }
union(enum) Origin { Initializer: ExprId, ElementOf: ExprId }
union(enum) Part { Unknown, Constant: Constant, Asked: Asked }

pub union(enum) ExprKind {
    Ident: Atom, Array: IdList, Cond: BranchesId, Binary: BinaryExpr, Unary: UnaryExpr,
    Template: IdList, TaggedTemplate: CallId, Call: CallId, Index: IndexExpr, Dot: DotExpr, Other,
}

union(enum) Asked {
    Value: ExprId,
    Elements: ExprId,
    fn expression(): ExprId { return switch (_) { .Value e => e, .Elements e => e }; }
}

pub struct Buf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    ~init() { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn mutSlice(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn push(*_, val: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.ptr != null) std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        if (_.ptr != null) { let p = _.ptr.?; unsafe { p[_.len] = val; } _.len += 1; }
    }
    fn pop(*_): T? { if (_.len == 0) return null; _.len -= 1; if (p := _.ptr) return unsafe { p[_.len] }; return null; }
    fn last(): T? { if (_.len == 0) return null; if (p := _.ptr) return unsafe { p[_.len - 1] }; return null; }
    fn clear(*_) { _.len = 0; }
    fn truncate(*_, n: usize) { if (n < _.len) _.len = n; }
    fn extendSlice(*_, items: []const T) { for (it of items) _.push(it); }
}

pub struct KvMap<K, V> {
    keys: Buf<K> = Buf<K>{},
    vals: Buf<V> = Buf<V>{},
    fn get(key: K): V? {
        const ks = _.keys.slice(); const vs = _.vals.slice();
        let i: usize = 0;
        while (i < ks.len) : (i += 1) { if (ks[i] == key) return vs[i]; }
        return null;
    }
    fn insert(*_, key: K, val: V) {
        const ks = _.keys.slice(); let vs = _.vals.mutSlice();
        let i: usize = 0;
        while (i < ks.len) : (i += 1) { if (ks[i] == key) { vs[i] = val; return; } }
        _.keys.push(key); _.vals.push(val);
    }
    ~init() {}
}

pub struct PositionSet {
    words: Buf<u64> = Buf<u64>{}, bit_len: usize = 0,
    static fn create(count: usize): PositionSet {
        let s = PositionSet{ bit_len: count };
        let i: usize = 0;
        while (i < (count + 63) / 64) : (i += 1) s.words.push(0);
        return s;
    }
    fn insert(*_, idx: usize) {
        if (idx >= _.bit_len) return;
        let sl = _.words.mutSlice();
        sl[idx / 64] |= (@as(u64, 1) << @as(u6, @intCast(idx % 64)));
    }
    fn contains(idx: usize): bool {
        if (idx >= _.bit_len) return false;
        return (_.words.slice()[idx / 64] & (@as(u64, 1) << @as(u6, @intCast(idx % 64)))) != 0;
    }
    ~init() {}
}

struct Parts {
    values: Buf<Constant> = Buf<Constant>{},
    ends: Buf<usize> = Buf<usize>{},
    fn push(*_, items: []const Constant) { _.values.extendSlice(items); _.ends.push(_.values.len); }
    ~init() {}
}

pub type OptU32 = u32?;
pub type OptDefineValue = DefineValue?;
pub type OptMemberKey = MemberKey?;
pub type OptDecl = Decl?;
pub type OptConstant = Constant?;

pub struct FoldInputsView {
    ctx: *!? = null,
    stored_by_mocks: StoredByMocks = .Nothing,
    max_string_bytes_val: usize = 1024 * 1024,
    root_fn: (*const fn (*!?, DefineRoot) OptU32)? = null,
    child_fn: (*const fn (*!?, u32, Atom, LinkForm) OptU32)? = null,
    value_of_fn: (*const fn (*!?, u32) OptDefineValue)? = null,
    fn root(r: DefineRoot): u32? { if (f := _.root_fn) return f(_.ctx, r); return null; }
    fn child(path: u32, name: Atom, form: LinkForm): u32? { if (f := _.child_fn) return f(_.ctx, path, name, form); return null; }
    fn valueOf(path: u32): DefineValue? { if (f := _.value_of_fn) return f(_.ctx, path); return null; }
    fn maxStringBytes(): usize { return _.max_string_bytes_val; }
}

pub struct AtomsView {
    ctx: *!? = null,
    intern_fn: (*const fn (*!?, []const u8) Atom)? = null,
    apply_unary_fn: (*const fn (*!?, UnOp, Constant) OptConstant)? = null,
    apply_binary_fn: (*const fn (*!?, BinOp, Constant, Constant, usize) OptConstant)? = null,
    apply_template_fn: (*const fn (*!?, []const Atom, []const Constant, usize) OptConstant)? = null,
    fn intern(bytes: []const u8): Atom { if (f := _.intern_fn) return f(_.ctx, bytes); return ATOM_EMPTY; }
    fn applyUnary(op: UnOp, val: Constant): Constant? { if (f := _.apply_unary_fn) return f(_.ctx, op, val); return null; }
    fn applyBinary(op: BinOp, left: Constant, right: Constant, max_bytes: usize): Constant? {
        if (f := _.apply_binary_fn) return f(_.ctx, op, left, right, max_bytes); return null;
    }
    fn applyTemplate(texts: []const Atom, run: []const Constant, max_bytes: usize): Constant? {
        if (f := _.apply_template_fn) return f(_.ctx, texts, run, max_bytes); return null;
    }
}

pub struct HirView {
    ctx: *!? = null,
    exprs: []const ExprKind = [],
    stmts: []const StmtKind = [],
    calls: []const CallData = [],
    branches_list: []const Branches = [],
    var_decls: []const VarDeclData = [],
    id_pool: []const u32 = [],
    export_specs_len: usize = 0,
    import_equals_len: usize = 0,
    type_assertion_operand_fn: (*const fn (*!?, ExprId) OptU32)? = null,
    member_key_fn: (*const fn (*!?, ExprId) OptMemberKey)? = null,
    skip_type_assertions_fn: (*const fn (*!?, ExprId) ExprId)? = null,
    template_of_fn: (*const fn (*!?, CallId) ExprId)? = null,
    template_texts_fn: (*const fn (*!?, IdList) IdList)? = null,
    ends_before_fn: (*const fn (*!?, ExprId, ExprId) bool)? = null,
    fn exprKind(e: ExprId): ExprKind? { const i: usize = @intCast(e); return if (i < _.exprs.len) _.exprs[i] else null; }
    fn stmtKind(s: StmtId): StmtKind? { const i: usize = @intCast(s); return if (i < _.stmts.len) _.stmts[i] else null; }
    fn callAt(c: CallId): CallData { const i: usize = @intCast(c); return if (i < _.calls.len) _.calls[i] else CallData{}; }
    fn branchesAt(b: BranchesId): Branches { const i: usize = @intCast(b); return if (i < _.branches_list.len) _.branches_list[i] else Branches{}; }
    fn varDeclAt(v: VarDeclId): VarDeclData { const i: usize = @intCast(v); return if (i < _.var_decls.len) _.var_decls[i] else VarDeclData{}; }
    fn ids(list: IdList): []const u32 {
        const s: usize = @intCast(list.start); const end = s + @as(usize, @intCast(list.len));
        return if (end <= _.id_pool.len) _.id_pool[s..end] else [];
    }
    fn typeAssertionOperand(e: ExprId): ExprId? { if (f := _.type_assertion_operand_fn) return f(_.ctx, e); return null; }
    fn memberKey(e: ExprId): MemberKey? { if (f := _.member_key_fn) return f(_.ctx, e); return null; }
    fn skipTypeAssertions(e: ExprId): ExprId { if (f := _.skip_type_assertions_fn) return f(_.ctx, e); return e; }
    fn templateOf(c: CallId): ExprId { if (f := _.template_of_fn) return f(_.ctx, c); return NO_ID; }
    fn templateTexts(subs: IdList): IdList { if (f := _.template_texts_fn) return f(_.ctx, subs); return IdList{}; }
    fn endsBefore(a: ExprId, b: ExprId): bool { if (f := _.ends_before_fn) return f(_.ctx, a, b); return a < b; }
}

pub struct BoundView {
    ctx: *!? = null,
    symbols_len: usize = 0,
    implicit_refs: []const ImplicitRef = [],
    pat_parent: []const PatParent = [],
    var_stmt: []const StmtId = [],
    parent_of_expr_fn: (*const fn (*!?, ExprId) Parent)? = null,
    parent_of_stmt_fn: (*const fn (*!?, StmtId) Parent)? = null,
    assignment_target_fn: (*const fn (*!?, ExprId) bool)? = null,
    exported_binding_fn: (*const fn (*!?, ExportSpecId) Binding)? = null,
    entity_root_binding_fn: (*const fn (*!?, ImportEqualsId) Binding)? = null,
    symbol_has_export_fn: (*const fn (*!?, SymbolId) bool)? = null,
    binding_fn: (*const fn (*!?, ExprId) Binding)? = null,
    is_evaluated_ident_fn: (*const fn (*!?, ExprId) bool)? = null,
    is_store_target_fn: (*const fn (*!?, ExprId) bool)? = null,
    has_dynamic_lookup_fn: (*const fn (*!?, NodeData) bool)? = null,
    binding_kind_fn: (*const fn (*!?, SymbolId) BindingKind)? = null,
    binding_stability_fn: (*const fn (*!?, SymbolId) BindingStability)? = null,
    is_visible_to_eval_fn: (*const fn (*!?, SymbolId) bool)? = null,
    init_decl_fn: (*const fn (*!?, SymbolId) OptDecl)? = null,
    fn parentOfExpr(e: ExprId): Parent { if (f := _.parent_of_expr_fn) return f(_.ctx, e); return .None; }
    fn parentOfStmt(s: StmtId): Parent { if (f := _.parent_of_stmt_fn) return f(_.ctx, s); return .None; }
    fn hasAssignmentTarget(e: ExprId): bool { if (f := _.assignment_target_fn) return f(_.ctx, e); return false; }
    fn exportedBinding(spec: ExportSpecId): Binding { if (f := _.exported_binding_fn) return f(_.ctx, spec); return .None; }
    fn entityRootBinding(ie: ImportEqualsId): Binding { if (f := _.entity_root_binding_fn) return f(_.ctx, ie); return .None; }
    fn symbolHasExport(sym: SymbolId): bool { if (f := _.symbol_has_export_fn) return f(_.ctx, sym); return false; }
    fn bindingOf(e: ExprId): Binding { if (f := _.binding_fn) return f(_.ctx, e); return .None; }
    fn isEvaluatedIdent(e: ExprId): bool { if (f := _.is_evaluated_ident_fn) return f(_.ctx, e); return false; }
    fn isStoreTarget(e: ExprId): bool { if (f := _.is_store_target_fn) return f(_.ctx, e); return false; }
    fn hasDynamicLookup(node: NodeData): bool { if (f := _.has_dynamic_lookup_fn) return f(_.ctx, node); return false; }
    fn bindingKind(sym: SymbolId): BindingKind { if (f := _.binding_kind_fn) return f(_.ctx, sym); return .Other; }
    fn bindingStability(sym: SymbolId): BindingStability { if (f := _.binding_stability_fn) return f(_.ctx, sym); return .Unstable; }
    fn isVisibleToEval(sym: SymbolId): bool { if (f := _.is_visible_to_eval_fn) return f(_.ctx, sym); return false; }
    fn initializingDeclaration(sym: SymbolId): Decl? { if (f := _.init_decl_fn) return f(_.ctx, sym); return null; }
}

pub struct DecisionsView {
    ctx: *!? = null,
    is_dead_expr_fn: (*const fn (*!?, ExprId) bool)? = null,
    constant_fn: (*const fn (*!?, ExprId) FoldedValue)? = null,
    decision_fn: (*const fn (*!?, ExprId) Decision)? = null,
    fn isDeadExpr(e: ExprId): bool { if (f := _.is_dead_expr_fn) return f(_.ctx, e); return false; }
    fn constantAt(e: ExprId): FoldedValue { if (f := _.constant_fn) return f(_.ctx, e); return .Unknown; }
    fn decisionAt(e: ExprId): Decision { if (f := _.decision_fn) return f(_.ctx, e); return .Unknown; }
}

pub struct ListHolders {
    handed_on: PositionSet = PositionSet{},
    handed_on_ready: bool = false,
    named_without_expr: PositionSet = PositionSet{},
    named_ready: bool = false,

    fn isReachedWithoutMention(*_, hir: HirView, bound: BoundView, variable: SymbolId): bool {
        if (!_.named_ready) {
            _.named_without_expr = PositionSet.create(bound.symbols_len);
            let i: usize = 0;
            while (i < hir.export_specs_len) : (i += 1) {
                switch (bound.exportedBinding(@intCast(i))) { .Symbol sym => _.named_without_expr.insert(@intCast(sym)), .None => {} }
            }
            let j: usize = 0;
            while (j < hir.import_equals_len) : (j += 1) {
                switch (bound.entityRootBinding(@intCast(j))) { .Symbol sym => _.named_without_expr.insert(@intCast(sym)), .None => {} }
            }
            for (imp of bound.implicit_refs) {
                switch (imp.binding) { .Symbol sym => _.named_without_expr.insert(@intCast(sym)), .None => {} }
            }
            _.named_ready = true;
        }
        return _.named_without_expr.contains(@intCast(variable)) || bound.symbolHasExport(variable);
    }

    fn isHandedOn(*_, hir: HirView, bound: BoundView, inputs: FoldInputsView, atoms: AtomsView, decisions: DecisionsView, holder: SymbolId): bool {
        if (!_.handed_on_ready) {
            const join_atom = nameOfJoin(inputs, atoms);
            _.handed_on = PositionSet.create(bound.symbols_len);
            let i: usize = 0;
            while (i < hir.exprs.len) : (i += 1) {
                const mention: ExprId = @intCast(i);
                const is_ident = switch (hir.exprs[i]) { .Ident => true, else => false };
                if (!is_ident) continue;
                const variable = switch (bound.bindingOf(mention)) { .Symbol sym => sym, .None => continue };
                if (!_.handed_on.contains(@intCast(variable))
                    && bound.isEvaluatedIdent(mention)
                    && !decisions.isDeadExpr(mention)
                    && !leavesListAsWritten(hir, bound, join_atom, mention))
                {
                    _.handed_on.insert(@intCast(variable));
                }
            }
            _.handed_on_ready = true;
        }
        return _.handed_on.contains(@intCast(holder));
    }

    ~init() {}
}

fn nameOfMethod(inputs: FoldInputsView, atoms: AtomsView, cls: []const u8, method_name: []const u8): Atom? {
    const method = atoms.intern(method_name);
    let path: u32 = 0;
    if (r := inputs.root(DefineRoot{ Global: atoms.intern(cls) })) path = r else return null;
    if (p1 := inputs.child(path, atoms.intern("prototype"), .Dot)) path = p1 else return null;
    if (p2 := inputs.child(path, method, .Dot)) path = p2 else return null;
    if (val := inputs.valueOf(path)) {
        const is_fn = switch (val) { .RuntimeValue rk => rk == .Function, else => false };
        if (is_fn) return method;
    }
    return null;
}

pub fn nameOfJoin(inputs: FoldInputsView, atoms: AtomsView): Atom? { return nameOfMethod(inputs, atoms, "Array", "join"); }
pub fn nameOfSplit(inputs: FoldInputsView, atoms: AtomsView): Atom? { return nameOfMethod(inputs, atoms, "String", "split"); }
pub fn nameOfReplace(inputs: FoldInputsView, atoms: AtomsView): Atom? {
    if (nameOfMethod(inputs, atoms, "RegExp", "exec") == null) return null;
    return nameOfMethod(inputs, atoms, "String", "replace");
}
pub fn isPrototypeOfPatternsLocked(inputs: FoldInputsView, atoms: AtomsView): bool {
    return nameOfMethod(inputs, atoms, "RegExp", "exec") != null;
}

pub fn outermostCast(hir: HirView, bound: BoundView, start: ExprId): ExprId {
    let e = start;
    while (true) {
        const above = switch (bound.parentOfExpr(e)) { .Expr p => p, else => break };
        if (hir.typeAssertionOperand(above) != null) e = above else break;
    }
    return e;
}

fn isOnlyRead(hir: HirView, bound: BoundView, access_in: ExprId): bool {
    const access = outermostCast(hir, bound, access_in);
    if (bound.hasAssignmentTarget(access)) return false;
    const user = switch (bound.parentOfExpr(access)) { .Expr u => u, else => return true };
    if (kind := hir.exprKind(user)) {
        return switch (kind) {
            .Unary u => u.op != .Delete,
            .TaggedTemplate => false,
            .Call c => hir.callAt(c).callee != access,
            else => true,
        };
    }
    return false;
}

fn isCalled(hir: HirView, bound: BoundView, access: ExprId): bool {
    const callee = outermostCast(hir, bound, access);
    const user = switch (bound.parentOfExpr(callee)) { .Expr u => u, else => return false };
    if (kind := hir.exprKind(user)) {
        return switch (kind) {
            .Call c => hir.callAt(c).callee == callee && hir.callAt(c).chain == .No,
            else => false,
        };
    }
    return false;
}

fn leavesListAsWritten(hir: HirView, bound: BoundView, join_atom: Atom?, mention: ExprId): bool {
    const list = outermostCast(hir, bound, mention);
    return switch (bound.parentOfExpr(list)) {
        .Stmt walk => blk: {
            if (sk := hir.stmtKind(walk)) {
                break :blk switch (sk) { .ForOf fo => fo.expr == list && !fo.is_await, else => false };
            }
            break :blk false;
        },
        .Expr access => blk: {
            if (kind := hir.exprKind(access)) {
                break :blk switch (kind) {
                    .Index ix => ix.obj == list && isOnlyRead(hir, bound, access),
                    .Dot d => blk2: {
                        if (d.obj != list) break :blk2 false;
                        if (mk := hir.memberKey(access)) {
                            break :blk2 switch (mk) {
                                .Name name => blk3: {
                                    if (name == ATOM_LENGTH) break :blk3 isOnlyRead(hir, bound, access);
                                    if (ja := join_atom) break :blk3 ja == name && d.chain == .No && isCalled(hir, bound, access);
                                    break :blk3 false;
                                },
                                .Computed => false,
                            };
                        }
                        break :blk2 false;
                    },
                    else => false,
                };
            }
            break :blk false;
        },
        .None => false,
    };
}

fn combinesValues(kind: ExprKind): bool {
    return switch (kind) {
        .Cond => true,
        .Template exprs => exprs.len > 0,
        .Binary b => b.op == .Add || b.op == .And || b.op == .Or || b.op == .Nullish,
        else => false,
    };
}

pub fn isSameValue(left: Constant, right: Constant): bool {
    return switch (left) {
        .Number l => switch (right) {
            .Number r => @as(u64, @bitCast(l)) == @as(u64, @bitCast(r)) || (std.math.isNan(l) && std.math.isNan(r)),
            else => false,
        },
        .String l => switch (right) { .String r => l == r, else => false },
        .Boolean l => switch (right) { .Boolean r => l == r, else => false },
        .Null => switch (right) { .Null => true, else => false },
        .Undefined => switch (right) { .Undefined => true, else => false },
        .BigInt l => switch (right) { .BigInt r => l == r, else => false },
    };
}

fn addDistinct(values: *Buf<Constant>, first: usize, value: Constant): bool {
    const sl = values.slice();
    let i = first;
    while (i < sl.len) : (i += 1) { if (isSameValue(sl[i], value)) return true; }
    if (sl.len - first == MOST_VALUES_IN_A_KNOWN_SET) return false;
    values.push(value);
    return true;
}

fn binarySearchSymbol(vars: []const SymbolId, target: SymbolId): bool {
    let lo: usize = 0; let hi = vars.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (vars[mid] < target) lo = mid + 1 else if (vars[mid] > target) hi = mid else return true;
    }
    return false;
}

pub struct KnownSets {
    hir: HirView = HirView{},
    bound: BoundView = BoundView{},
    decisions: DecisionsView = DecisionsView{},
    inputs: FoldInputsView = FoldInputsView{},
    atoms: AtomsView = AtomsView{},
    found: KvMap<ExprId, Found> = KvMap<ExprId, Found>{},
    sources: KvMap<SymbolId, Source> = KvMap<SymbolId, Source>{},
    values: Buf<Constant> = Buf<Constant>{},
    waiting: Buf<Asked> = Buf<Asked>{},
    holders: ListHolders = ListHolders{},

    static fn create(hir: HirView, bound: BoundView, decisions: DecisionsView, inputs: FoldInputsView, atoms: AtomsView): KnownSets {
        return KnownSets{ hir: hir, bound: bound, decisions: decisions, inputs: inputs, atoms: atoms };
    }

    fn of(*_, e: ExprId): []const Constant {
        let may_have_set = false;
        if (kind := _.hir.exprKind(e)) may_have_set = switch (kind) { .Ident => true, else => combinesValues(kind) };
        const has_parent = switch (_.bound.parentOfExpr(e)) { .None => false, else => true };
        if (may_have_set && has_parent && !_.decisions.isDeadExpr(e) && !_.isJoinedByParent(e)) {
            switch (_.part(e)) {
                .Asked asked => switch (_.find(asked)) {
                    .Values span => {
                        const f: usize = @intCast(span.first);
                        const c: usize = @intCast(span.count);
                        return _.values.slice()[f .. f + c];
                    },
                    else => {},
                },
                else => {},
            }
        }
        let empty: [0]Constant = undefined;
        return empty[0..0];
    }

    fn isJoinedByParent(e: ExprId): bool {
        const above = switch (_.bound.parentOfExpr(e)) { .Expr p => p, else => return false };
        const ak = _.hir.exprKind(above);
        const ek = _.hir.exprKind(e);
        if (ak == null || ek == null) return false;
        return switch (ak.?) {
            .Binary ab => switch (ek.?) { .Binary eb => ab.op == .Add && eb.op == .Add && ab.left == e, else => false },
            .TaggedTemplate call => switch (ek.?) { .Template => _.hir.templateOf(call) == e, else => false },
            else => false,
        };
    }

    fn constantOf(e: ExprId): Constant? {
        return switch (_.decisions.constantAt(e)) { .Constant c => c, .ConstantOutsideDeadZone c => c, .Unknown => null };
    }

    fn isFollowed(written: ExprId): bool {
        if (kind := _.hir.exprKind(_.hir.skipTypeAssertions(written))) {
            return switch (kind) { .Ident => true, else => combinesValues(kind) };
        }
        return false;
    }

    fn part(*_, written: ExprId): Part {
        const e = _.hir.skipTypeAssertions(written);
        if (c := _.constantOf(e)) return Part{ Constant: c };
        if (kind := _.hir.exprKind(e)) {
            return switch (kind) {
                .Ident => switch (_.sourceOfRead(e)) {
                    .Initializer val => if (c := _.constantOf(val)) Part{ Constant: c } else Part{ Asked: Asked{ Value: e } },
                    .Element => Part{ Asked: Asked{ Value: e } },
                    .Unknown => .Unknown,
                },
                else => if (combinesValues(kind)) Part{ Asked: Asked{ Value: e } } else .Unknown,
            };
        }
        return .Unknown;
    }

    fn partOfSource(*_, src: Source): Part {
        return switch (src) {
            .Initializer val => _.part(val),
            .Element el => Part{ Asked: Asked{ Elements: el.list } },
            .Unknown => .Unknown,
        };
    }

    fn isPlainRead(name: ExprId): bool {
        return _.bound.isEvaluatedIdent(name) && !_.bound.isStoreTarget(name) && !_.bound.hasDynamicLookup(NodeData{ Expr: name });
    }

    fn sourceOfRead(*_, read: ExprId): Source {
        const variable = switch (_.bound.bindingOf(read)) { .Symbol sym => sym, .None => return .Unknown };
        if (!_.isPlainRead(read)) return .Unknown;
        const src = _.sourceOf(variable);
        return switch (src) {
            .Initializer val => if (_.hir.endsBefore(val, read)) src else .Unknown,
            .Element el => if (_.hir.endsBefore(el.walked, read)) src else .Unknown,
            .Unknown => .Unknown,
        };
    }

    fn sourceOf(*_, variable: SymbolId): Source {
        if (cached := _.sources.get(variable)) return cached;
        const src = _.findSource(variable);
        _.sources.insert(variable, src);
        return src;
    }

    fn findSource(*_, variable: SymbolId): Source {
        if (origin := _.findOrigin(variable)) {
            return switch (origin) {
                .Initializer val => if (_.constantOf(val) != null || _.isFollowed(val)) Source{ Initializer: val } else .Unknown,
                .ElementOf walked => if (list := _.findIteratedList(walked)) Source{ Element: ElementSource{ list: list, walked: walked } } else .Unknown,
            };
        }
        return .Unknown;
    }

    fn findOrigin(*_, variable: SymbolId): Origin? {
        const bk = _.bound.bindingKind(variable);
        if (!((bk == .Const || bk == .Let) && _.bound.bindingStability(variable) == .Stable
            && !_.bound.isVisibleToEval(variable) && !_.isStoredByMocks(variable))) return null;
        const decl_opt = _.bound.initializingDeclaration(variable);
        if (decl_opt == null) return null;
        const pat_id = switch (decl_opt.?) { .Var p => p, .Other => return null };
        const pat_idx: usize = @intCast(pat_id);
        if (pat_idx >= _.bound.pat_parent.len) return null;
        const decl_id = switch (_.bound.pat_parent[pat_idx]) { .Var d => d, .Other => return null };
        const decl_idx: usize = @intCast(decl_id);
        if (decl_idx >= _.bound.var_stmt.len) return null;
        const stmt_id = _.bound.var_stmt[decl_idx];
        let above_kind: StmtKind? = null;
        switch (_.bound.parentOfStmt(stmt_id)) { .Stmt above => above_kind = _.hir.stmtKind(above), else => {} }
        if (ak := above_kind) {
            switch (ak) {
                .ForOf fo => { if (fo.left == stmt_id) return if (!fo.is_await) Origin{ ElementOf: fo.expr } else null; },
                .ForIn fi => { if (fi.left == stmt_id) return null; },
                .Other => {},
            }
        }
        const init_expr = _.hir.varDeclAt(decl_id).init;
        return if (init_expr != NO_ID) Origin{ Initializer: init_expr } else null;
    }

    fn isStoredByMocks(*_, variable: SymbolId): bool {
        return switch (_.inputs.stored_by_mocks) {
            .Nothing => false,
            .Variables vars => binarySearchSymbol(vars, variable),
            .EveryExport => _.holders.isReachedWithoutMention(_.hir, _.bound, variable),
        };
    }

    fn findIteratedList(*_, walked: ExprId): ExprId? {
        const written = _.hir.skipTypeAssertions(walked);
        if (kind := _.hir.exprKind(written)) {
            switch (kind) { .Array => return written, .Ident => {}, else => return null }
        } else return null;
        const holder = switch (_.bound.bindingOf(written)) { .Symbol sym => sym, .None => return null };
        const origin_opt = _.findOrigin(holder);
        if (origin_opt == null) return null;
        const val = switch (origin_opt.?) { .Initializer v => v, .ElementOf => return null };
        const list = _.hir.skipTypeAssertions(val);
        let is_array = false;
        if (lk := _.hir.exprKind(list)) is_array = switch (lk) { .Array => true, else => false };
        const stays = is_array
            && _.bound.bindingKind(holder) == .Const
            && _.isPlainRead(written)
            && val < written
            && !_.holders.isReachedWithoutMention(_.hir, _.bound, holder)
            && !_.holders.isHandedOn(_.hir, _.bound, _.inputs, _.atoms, _.decisions, holder);
        return if (stays) list else null;
    }

    fn foundFor(asked: Asked): Found {
        if (f := _.found.get(asked.expression())) return f;
        return .NotLookedAt;
    }

    fn find(*_, asked: Asked): Found {
        _.waiting.push(asked);
        while (top := _.waiting.last()) {
            const at = top.expression();
            switch (_.foundFor(top)) {
                .NotLookedAt => {
                    _.found.insert(at, .InProgress);
                    if (!_.pushParts(top)) _.found.insert(at, .Unknown);
                },
                .InProgress => {
                    * = _.waiting.pop();
                    _.found.insert(at, _.joinParts(top));
                },
                .Unknown, .Values => { * = _.waiting.pop(); },
            }
        }
        return _.foundFor(asked);
    }

    fn pushPart(*_, p: Part): bool {
        const asked = switch (p) { .Asked a => a, .Constant => return true, .Unknown => return false };
        return switch (_.foundFor(asked)) {
            .NotLookedAt => blk: { _.waiting.push(asked); break :blk true; },
            .Values => true,
            .InProgress, .Unknown => false,
        };
    }

    fn pushOperand(*_, written: ExprId): bool { return _.pushPart(_.part(written)); }

    fn pushParts(*_, asked: Asked): bool {
        const e = switch (asked) {
            .Elements list => {
                const lk = _.hir.exprKind(list);
                if (lk == null) return false;
                const items = switch (lk.?) { .Array arr => arr, else => return false };
                for (item of _.hir.ids(items)) { if (!_.pushOperand(item)) return false; }
                return true;
            },
            .Value expr => expr,
        };
        if (_.decisions.decisionAt(e) != .Unknown) return false;
        const ek = _.hir.exprKind(e);
        if (ek == null) return false;
        return switch (ek.?) {
            .Cond branches_id => blk: {
                const br = _.hir.branchesAt(branches_id);
                if (!_.decisions.isDeadExpr(br.yes) && !_.pushOperand(br.yes)) break :blk false;
                if (!_.decisions.isDeadExpr(br.no) && !_.pushOperand(br.no)) break :blk false;
                break :blk true;
            },
            .Binary bin => blk: {
                if (bin.op == .Add) {
                    let leftmost = e;
                    while (true) {
                        const cur = _.hir.exprKind(leftmost);
                        if (cur == null) break;
                        switch (cur.?) {
                            .Binary b => {
                                if (b.op != .Add) break;
                                if (!_.pushOperand(b.right)) break :blk false;
                                leftmost = b.left;
                            },
                            else => break,
                        }
                    }
                    break :blk _.pushOperand(leftmost);
                }
                if (!_.pushOperand(bin.left)) break :blk false;
                if (!_.decisions.isDeadExpr(bin.right)) * = _.pushOperand(bin.right);
                break :blk true;
            },
            .Template exprs => blk: {
                for (sub of _.hir.ids(exprs)) { if (!_.pushOperand(sub)) break :blk false; }
                break :blk true;
            },
            .Ident => _.pushPart(_.partOfSource(_.sourceOfRead(e))),
            else => false,
        };
    }

    fn joinParts(*_, asked: Asked): Found {
        switch (asked) {
            .Value read => {
                if (rk := _.hir.exprKind(read)) {
                    switch (rk) { .Ident => return _.findValuesOfRead(read), else => {} }
                }
            },
            .Elements => {},
        }
        const first = _.values.len;
        if (!_.addValuesOf(asked, first) || _.values.len == first) {
            _.values.truncate(first);
            return .Unknown;
        }
        return Found{ Values: ValueSpan{ first: @intCast(first), count: @intCast(_.values.len - first) } };
    }

    fn findValuesOfRead(*_, read: ExprId): Found {
        return switch (_.partOfSource(_.sourceOfRead(read))) {
            .Constant c => blk: {
                _.values.push(c);
                break :blk Found{ Values: ValueSpan{ first: @intCast(_.values.len - 1), count: 1 } };
            },
            .Asked given => switch (_.foundFor(given)) { .Values span => Found{ Values: span }, else => .Unknown },
            .Unknown => .Unknown,
        };
    }

    fn valuesOf(*_, written: ExprId, out: *Buf<Constant>): bool {
        out.clear();
        const asked = switch (_.part(written)) {
            .Unknown => return false,
            .Constant c => { out.push(c); return true; },
            .Asked a => a,
        };
        return switch (_.foundFor(asked)) {
            .Values span => blk: {
                const f: usize = @intCast(span.first); const c: usize = @intCast(span.count);
                out.extendSlice(_.values.slice()[f .. f + c]);
                break :blk true;
            },
            else => false,
        };
    }

    fn addValuesOfPart(*_, written: ExprId, first: usize): bool {
        let vals = Buf<Constant>{};
        if (!_.valuesOf(written, *vals)) return false;
        for (v of vals.slice()) { if (!addDistinct(*_.values, first, v)) return false; }
        return true;
    }

    fn addValuesOf(*_, asked: Asked, first: usize): bool {
        const e = switch (asked) {
            .Elements list => {
                const lk = _.hir.exprKind(list);
                if (lk == null) return false;
                const items = switch (lk.?) { .Array arr => arr, else => return false };
                for (item of _.hir.ids(items)) { if (!_.addValuesOfPart(item, first)) return false; }
                return true;
            },
            .Value expr => expr,
        };
        const ek = _.hir.exprKind(e);
        if (ek == null) return false;
        return switch (ek.?) {
            .Cond branches_id => blk: {
                const br = _.hir.branchesAt(branches_id);
                if (!_.decisions.isDeadExpr(br.yes) && !_.addValuesOfPart(br.yes, first)) break :blk false;
                if (!_.decisions.isDeadExpr(br.no) && !_.addValuesOfPart(br.no, first)) break :blk false;
                break :blk true;
            },
            .Binary bin => if (bin.op == .Add) _.addSums(e, first) else _.addResultsOfChoice(bin.op, bin.left, bin.right, first),
            .Template exprs => _.addTexts(exprs, first),
            else => false,
        };
    }

    fn isTruthy(val: Constant): bool? {
        if (res := _.atoms.applyUnary(.Not, val)) {
            return switch (res) { .Boolean is_falsy => !is_falsy, else => null };
        }
        return null;
    }

    fn addResultsOfChoice(*_, op: BinOp, left: ExprId, right: ExprId, first: usize): bool {
        let left_vals = Buf<Constant>{};
        if (!_.valuesOf(left, *left_vals)) return false;
        let goes_on_to_right = false;
        for (val of left_vals.slice()) {
            let is_result = false;
            if (op == .Or) {
                if (t := _.isTruthy(val)) is_result = t else return false;
            } else if (op == .And) {
                if (t := _.isTruthy(val)) is_result = !t else return false;
            } else if (op == .Nullish) {
                is_result = switch (val) { .Undefined, .Null => false, else => true };
            } else return false;
            if (is_result) {
                if (!addDistinct(*_.values, first, val)) return false;
            } else {
                goes_on_to_right = true;
            }
        }
        if (goes_on_to_right && !_.decisions.isDeadExpr(right)) return _.addValuesOfPart(right, first);
        return true;
    }

    fn addSums(*_, outermost: ExprId, first: usize): bool {
        let addends = Buf<ExprId>{};
        let leftmost = outermost;
        while (true) {
            const cur = _.hir.exprKind(leftmost);
            if (cur == null) break;
            switch (cur.?) {
                .Binary b => { if (b.op != .Add) break; addends.push(b.right); leftmost = b.left; },
                else => break,
            }
        }
        addends.push(leftmost);
        let parts = Parts{};
        let tmp = Buf<Constant>{};
        let i = addends.len;
        const sl = addends.slice();
        while (i > 0) {
            i -= 1;
            if (!_.valuesOf(sl[i], *tmp)) return false;
            parts.push(tmp.slice());
        }
        return _.addJoined(parts, first);
    }

    fn addTexts(*_, substitutions: IdList, first: usize): bool {
        const text_ids = _.hir.ids(_.hir.templateTexts(substitutions));
        const sub_ids = _.hir.ids(substitutions);
        if (text_ids.len == 0) return false;
        let parts = Parts{};
        let single: [1]Constant = [ Constant{ String: text_ids[0] } ];
        parts.push(single[0..1]);
        let tmp = Buf<Constant>{};
        let i: usize = 0;
        const pair_len = if (sub_ids.len < text_ids.len - 1) sub_ids.len else text_ids.len - 1;
        while (i < pair_len) : (i += 1) {
            if (!_.valuesOf(sub_ids[i], *tmp)) return false;
            parts.push(tmp.slice());
            single[0] = Constant{ String: text_ids[i + 1] };
            parts.push(single[0..1]);
        }
        return _.addJoined(parts, first);
    }

    fn addJoined(*_, parts: Parts, first: usize): bool {
        const ends = parts.ends.slice();
        const pvals = parts.values.slice();
        if (ends.len == 0) return false;
        let begin = ends[0];
        let joined = Buf<Constant>{};
        joined.extendSlice(pvals[0..begin]);
        let longer = Buf<Constant>{};
        let idx: usize = 1;
        while (idx < ends.len) {
            let end = ends[idx]; idx += 1;
            const is_run = (end - begin) == 1;
            while (is_run && idx < ends.len && (ends[idx] - end) == 1) { end = ends[idx]; idx += 1; }
            const next = pvals[begin..end];
            const step = if (is_run) next.len else 1;
            for (start of joined.slice()) {
                let off: usize = 0;
                while (off < next.len) : (off += step) {
                    const chunk_end = if (off + step <= next.len) off + step else next.len;
                    if (val := _.append(start, next[off..chunk_end])) {
                        if (!addDistinct(*longer, 0, val)) return false;
                    } else return false;
                }
            }
            const tp = joined.ptr; const tl = joined.len; const tc = joined.cap;
            joined.ptr = longer.ptr; joined.len = longer.len; joined.cap = longer.cap;
            longer.ptr = tp; longer.len = tl; longer.cap = tc;
            longer.clear();
            begin = end;
        }
        for (val of joined.slice()) { if (!addDistinct(*_.values, first, val)) return false; }
        return true;
    }

    fn append(start_in: Constant, run_in: []const Constant): Constant? {
        const max_bytes = _.inputs.maxStringBytes();
        let start = start_in;
        let run = run_in;
        while (run.len > 0) {
            switch (start) {
                .String text => {
                    let texts = Buf<Atom>{};
                    texts.push(text);
                    let k: usize = 0;
                    while (k < run.len) : (k += 1) texts.push(ATOM_EMPTY);
                    return _.atoms.applyTemplate(texts.slice(), run, max_bytes);
                },
                else => {},
            }
            if (next_val := _.atoms.applyBinary(.Add, start, run[0], max_bytes)) start = next_val else return null;
            run = run[1..];
        }
        return start;
    }

    ~init() {}
}
