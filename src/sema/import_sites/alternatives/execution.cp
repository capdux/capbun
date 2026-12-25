// Source: bun-v1.5.0 src/sema/import_sites/alternatives/execution.rs | Eco: standalone
//! Abstract/symbolic execution over HIR to resolve dynamic import-site operand values,
//! tracking mutable bindings, objects, arrays, classes, control flow, and exception paths.
pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type FnId = u32;
pub type ClassId = u32; pub type MemberId = u32; pub type PropId = u32; pub type PatId = u32;
pub type PatPropId = u32; pub type PatElemId = u32; pub type ParamId = u32; pub type VarDeclId = u32;
pub type CaseId = u32; pub type CallId = u32; pub type BranchesId = u32; pub type SymbolId = u32;
pub type ScopeId = u32; pub type ExportSpecId = u32; pub const NONE_ID: u32 = 0xFFFF_FFFF; pub const MOST_STEPS: u32 = 1 << 15;
pub const MOST_STEPS_WITH_THROWS: u32 = 1 << 17; pub const SIZE_OF_STEP: usize = 16; pub const MOST_STATES: usize = 256;
pub const MOST_ROUNDS: usize = 8; pub const DEEPEST_CALL: usize = 16; pub const DEEPEST_CONSTRUCTION: usize = 64;
pub const KNOWN_UNDEFINED: Atom = 1; pub const KNOWN_ENV: Atom = 2; pub const KNOWN_GLOBAL_THIS: Atom = 3;
pub const KNOWN_GLOBAL: Atom = 4; pub const KNOWN_EVAL: Atom = 5; pub const KNOWN_OBJECT: Atom = 6;
pub const KNOWN_PROCESS: Atom = 7; pub const FLAG_STATIC: u16 = 1 << 0; pub const FLAG_ASYNC: u16 = 1 << 1;
pub const FLAG_GENERATOR: u16 = 1 << 2; pub const FLAG_REST: u16 = 1 << 3;
pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,
    static fn fromSlice(s: []const u8): ByteBuf { let b = ByteBuf{}; b.appendSlice(s); return b; }
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 16) 16 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return; _.ensureCap(_.len_val + s.len);
        unsafe { let p = _.ptr.?; @memcpy(p[_.len_val..(_.len_val + s.len)], s); }
        _.len_val += s.len;
    }
    fn push(*_, b: u8) { _.ensureCap(_.len_val + 1); unsafe { _.ptr.?[_.len_val] = b; } _.len_val += 1; }
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]u8 = undefined; return e[0..0]; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    fn cloneBuf(): ByteBuf { return ByteBuf.fromSlice(_.slice()); }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}
pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    static fn withCapacity(cap: usize): List<T> { let out = List<T>{}; if (cap > 0) out.ensureCap(cap); return out; }
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) { _.ensureCap(_.len_val + 1); unsafe { _.ptr.?[_.len_val] = val; } _.len_val += 1; }
    fn pop(*_): T? { if (_.len_val == 0) return null; _.len_val -= 1; return unsafe { _.ptr.?[_.len_val] }; }
    fn extendSlice(*_, items: []const T) {
        if (items.len == 0) return; _.ensureCap(_.len_val + items.len); let i: usize = 0;
        while (i < items.len) : (i += 1) { unsafe { _.ptr.?[_.len_val + i] = items[i]; } }
        _.len_val += items.len;
    }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn get(idx: usize): T? { if (idx >= _.len_val) return null; return unsafe { _.ptr.?[idx] }; }
    fn set(*_, idx: usize, val: T) { if (idx < _.len_val) unsafe { _.ptr.?[idx] = val; } }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    fn truncate(*_, n: usize) { if (n < _.len_val) _.len_val = n; }
    fn cloneList(): List<T> { let out = List<T>.withCapacity(_.len_val); out.extendSlice(_.slice()); return out; }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}
fn bytesEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false; let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}
fn bytesHasPrefix(s: []const u8, prefix: []const u8): bool { if (s.len < prefix.len) return false; return bytesEql(s[0..prefix.len], prefix); }
fn isIdentPart(b: u8): bool { return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_' || b == '$' || b >= 128; }
fn formatUsize(val: usize): ByteBuf {
    let buf = ByteBuf{};
    if (val == 0) { buf.push('0'); return buf; }
    let digits: [24]u8 = undefined; let n: usize = 0; let v = val;
    while (v > 0 && n < 24) : (n += 1) { digits[n] = @as(u8, @intCast('0' + (v % 10))); v /= 10; }
    let i = n;
    while (i > 0) { i -= 1; buf.push(digits[i]); }
    return buf;
}
fn containsU32(s: []const u32, v: u32): bool { for (x of s) { if (x == v) return true; } return false; }
fn insertUniqueU32(list: *List<u32>, v: u32): bool { if (containsU32(list.slice(), v)) return false; list.push(v); return true; }
fn removeU32(list: *List<u32>, v: u32): bool {
    let s = list.sliceMut(); let i: usize = 0;
    while (i < s.len) : (i += 1) { if (s[i] == v) { s[i] = s[s.len - 1]; list.truncate(s.len - 1); return true; } }
    return false;
}
fn containsUsize(s: []const usize, v: usize): bool { for (x of s) { if (x == v) return true; } return false; }
fn insertUniqueUsize(list: *List<usize>, v: usize): bool { if (containsUsize(list.slice(), v)) return false; list.push(v); return true; }
// HIR, Binding, Fold & Follower standalone representations
pub struct IdList { start: u32 = 0, len_val: u32 = 0 }
pub struct SpanRange { start: u32 = 0, end: u32 = 0, fn contains(pos: u32): bool { return pos >= _.start && pos < _.end; } }
pub enum Chain: u8 { No, Yes }
pub enum BinOp: u8 { Add, Or, And, Nullish, Comma, EqEq, NotEq, EqEqEq, NotEqEq, In, Instanceof, Other }
pub enum UnOp: u8 { Not, Typeof, Void, Plus, Minus, BitNot, Update, Delete, Other }
pub enum FnKind: u8 { Arrow, Expr, Decl, Method, Other }
pub enum VarKind: u8 { Var, Let, Const, Using, AwaitUsing }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread }
pub enum MemberKind: u8 { Property, Method, Getter, Setter, Constructor, StaticBlock }
pub enum CodeUnitTag: u8 { File, Function }
pub struct CodeUnit {
    tag: CodeUnitTag = .File, fn_id: FnId = NONE_ID,
    fn eql(other: CodeUnit): bool { return _.tag == other.tag && _.fn_id == other.fn_id; }
}
pub enum BindingKind: u8 {
    Var, Let, Const, Param, Import, Function, Class, Other,
    fn isImmutable(): bool { return _ == .Const || _ == .Import; }
}
pub enum PathFunction: u8 { Join, Resolve }
pub enum TextOrigin: u8 { Written, OwnDirectory, OwnDirectoryUrl, Resolved }
pub struct Text {
    start: ByteBuf = ByteBuf{}, has_end: bool = false, end: ByteBuf = ByteBuf{}, origin: TextOrigin = .Written,
    static fn whole(bytes: []const u8): Text { return Text{ start: ByteBuf.fromSlice(bytes), has_end: false, origin: .Written }; }
    fn startsAtOwnDirectory(): bool { return _.origin == .OwnDirectory || _.origin == .OwnDirectoryUrl; }
    fn cloneText(): Text { return Text{ start: _.start.cloneBuf(), has_end: _.has_end, end: _.end.cloneBuf(), origin: _.origin, }; }
    fn eql(other: Text): bool {
        return _.origin == other.origin && _.has_end == other.has_end
            && bytesEql(_.start.slice(), other.start.slice())
            && (!_.has_end || bytesEql(_.end.slice(), other.end.slice()));
    }
    ~init() { _.start.~init(); _.end.~init(); }
}
pub union(enum) Constant {
    Undefined, Null, Boolean: bool, Number: f64, String: Atom, BigInt: u64,
    fn eql(other: Constant): bool {
        return switch (_) {
            .Undefined => switch (other) { .Undefined => true, else => false },
            .Null => switch (other) { .Null => true, else => false },
            .Boolean a => switch (other) { .Boolean b => a == b, else => false },
            .Number a => switch (other) { .Number b => a == b, else => false },
            .String a => switch (other) { .String b => a == b, else => false },
            .BigInt a => switch (other) { .BigInt b => a == b, else => false },
        };
    }
    fn discr(): u8 { return switch (_) { .Undefined => 0, .Null => 1, .Boolean => 2, .Number => 3, .String => 4, .BigInt => 5 }; }
}
pub struct ResolvedInfo { specifier: Atom = 0, path: ByteBuf = ByteBuf{}, ~init() { _.path.~init(); } }
pub union(enum) Held {
    Primitive: Constant, Text: Text, Url: Text, Resolved: ResolvedInfo,
    fn cloneHeld(): Held {
        return switch (_) {
            .Primitive c => Held{ Primitive: c },
            .Text t => Held{ Text: t.cloneText() },
            .Url u => Held{ Url: u.cloneText() },
            .Resolved r => Held{ Resolved: ResolvedInfo{ specifier: r.specifier, path: r.path.cloneBuf() } },
        };
    }
    fn eql(other: Held): bool {
        return switch (_) {
            .Primitive a => switch (other) { .Primitive b => a.eql(b), else => false },
            .Text a => switch (other) { .Text b => a.eql(b), else => false },
            .Url a => switch (other) { .Url b => a.eql(b), else => false },
            .Resolved a => switch (other) { .Resolved b => a.specifier == b.specifier && bytesEql(a.path.slice(), b.path.slice()), else => false },
        };
    }
    fn deinit(*_) {
        switch (_) {
            .Text *t => t.~init(),
            .Url *u => u.~init(),
            .Resolved *r => r.~init(),
            .Primitive => {},
        }
    }
}
pub union(enum) FoldedValue { Unknown, Constant: Constant, ConstantOutsideDeadZone: Constant }
pub union(enum) MemberKey { Name: Atom, PrivateName: Atom, Computed: ExprId }
pub struct MemberAccess { object: ExprId = NONE_ID, key: MemberKey = .Computed }
pub union(enum) PropKey { Name: Atom, Computed: ExprId, Other }
pub struct Branches { yes: ExprId = NONE_ID, no: ExprId = NONE_ID }
pub struct Call { callee: ExprId = NONE_ID, args: IdList = IdList{}, chain: Chain = .No }
pub struct BinaryData { op: BinOp = .Other, left: ExprId = NONE_ID, right: ExprId = NONE_ID }
pub struct UnaryData { op: UnOp = .Other, operand: ExprId = NONE_ID }
pub struct AssignData { op: BinOp? = null, target: ExprId = NONE_ID, value: ExprId = NONE_ID }
pub struct CondData { test_expr: ExprId = NONE_ID, branches: BranchesId = NONE_ID }
pub struct DotData { obj: ExprId = NONE_ID, name: Atom = 0, chain: Chain = .No }
pub struct IndexData { obj: ExprId = NONE_ID, idx: ExprId = NONE_ID, chain: Chain = .No }
pub struct ImportCallData { args: IdList = IdList{} }
pub union(enum) ExprKind {
    Ident: Atom, This, Super, ImportMeta, NewTarget: u8, Regex: u8, BigInt: u64, Missing,
    Template: IdList, Binary: BinaryData, Cond: CondData, Unary: UnaryData, Assign: AssignData,
    Object: IdList, Array: IdList, Fn: FnId, Class: ClassId, Dot: DotData, Index: IndexData,
    Call: CallId, New: CallId, Await: ExprId, TaggedTemplate: CallId, ImportCall: ImportCallData,
    Spread: ExprId, TypeAssertion: ExprId, Other,
}
pub struct ExprInfo { kind: ExprKind = .Other, pos: u32 = 0 }
pub struct PropInfo { kind: PropKind = .Init, key: PropKey = .Other, value: ExprId = NONE_ID }
pub struct PatPropInfo { key: PropKey = .Other, value: PatId = NONE_ID, default_expr: ExprId = NONE_ID, is_rest: bool = false }
pub struct PatElemInfo { pat: PatId = NONE_ID, default_expr: ExprId = NONE_ID, is_rest: bool = false }
pub union(enum) PatKind { Ident: Atom, Object: IdList, Array: IdList, Missing }
pub struct PatInfo { kind: PatKind = .Missing }
pub struct VarDeclInfo { kind: VarKind = .Let, pat: PatId = NONE_ID, init_expr: ExprId = NONE_ID }
pub struct ParamInfo { pat: PatId = NONE_ID, flags: u16 = 0, default_expr: ExprId = NONE_ID }
pub union(enum) FnBody { Expr: ExprId, Block: IdList, None }
pub struct FnInfo { kind: FnKind = .Other, flags: u16 = 0, params: IdList = IdList{}, body: FnBody = .None }
pub struct MemberInfo { kind: MemberKind = .Property, flags: u16 = 0, key: PropKey = .Other, func: FnId = NONE_ID, init_expr: ExprId = NONE_ID }
pub struct ClassInfo { ext_expr: ExprId = NONE_ID, members: IdList = IdList{} }
pub struct CaseInfo { test_expr: ExprId = NONE_ID, body: IdList = IdList{} }
pub struct IfStmtData { test_expr: ExprId = NONE_ID, yes: StmtId = NONE_ID, no: StmtId = NONE_ID }
pub struct ForOfData { left: StmtId = NONE_ID, expr: ExprId = NONE_ID, body: StmtId = NONE_ID, is_await: bool = false }
pub struct ForInData { left: StmtId = NONE_ID, expr: ExprId = NONE_ID, body: StmtId = NONE_ID }
pub struct ForData { init_stmt: StmtId = NONE_ID, test_expr: ExprId = NONE_ID, update: ExprId = NONE_ID, body: StmtId = NONE_ID }
pub struct WhileData { test_expr: ExprId = NONE_ID, body: StmtId = NONE_ID }
pub struct SwitchData { expr: ExprId = NONE_ID, cases: IdList = IdList{} }
pub struct TryData { block: StmtId = NONE_ID, param: VarDeclId = NONE_ID, handler: StmtId = NONE_ID, finalizer: StmtId = NONE_ID }
pub union(enum) StmtKind {
    Expr: ExprId, Directive: ExprId, Var: IdList, If: IfStmtData, Block: IdList,
    ForOf: ForOfData, ForIn: ForInData, For: ForData, While: WhileData, DoWhile: WhileData,
    Switch: SwitchData, Try: TryData, Throw: ExprId, Return: ExprId, Class: ClassId,
    Break: Atom, Continue: Atom, ExportDefault: ExprId, ExportAssign: ExprId,
    Labeled: StmtId, With: StmtId, Module: StmtId, Other,
}
pub struct StmtInfo { kind: StmtKind = .Other, start: u32 = 0, end: u32 = 0 }
pub union(enum) Decl { Fn: FnId, Class: ClassId, ExportSpec: ExportSpecId, Var: PatId, Param: PatId, Other }
pub union(enum) Binding { Symbol: SymbolId, Free }
pub union(enum) BindingInitializer { Expression: ExprId, PatternProperty: ExprId, Function: FnId, Class: ClassId, Other }
pub union(enum) Parent { Expr: ExprId, Stmt: StmtId, VarInit: VarDeclId, Prop: PropId, Case: CaseId, FnBody: FnId, File, None }
pub union(enum) PatParent { Param: ParamId, Var: VarDeclId, Prop: PatId, Elem: PatId, None }
pub union(enum) FnOwner { Expr: ExprId, Stmt: StmtId, Member: MemberId, Other }
pub union(enum) MemberOwner { Class: ClassId, Other }
pub union(enum) ClassOwner { Expr: ExprId, Stmt: StmtId }
pub struct ScopeInfo { parent: ScopeId = NONE_ID, unit: CodeUnit = CodeUnit{} }
pub struct SymbolStore { target: ExprId = NONE_ID }
pub struct SymbolInfo {
    kind: BindingKind = .Other, scope: ScopeId = NONE_ID, decls: []const Decl = [], stores: []const SymbolStore = [],
    exports: []const SymbolId = [], initializer: BindingInitializer = .Other,
}
pub struct Interner {
    entries: List<ByteBuf> = List<ByteBuf>{},
    fn intern(*_, raw: []const u8): Atom {
        const s = _.entries.slice(); let i: usize = 0;
        while (i < s.len) : (i += 1) { if (bytesEql(s[i].slice(), raw)) return @as(Atom, @intCast(i + 1)); }
        _.entries.push(ByteBuf.fromSlice(raw)); return @as(Atom, @intCast(_.entries.len()));
    }
    fn bytes(atom: Atom): []const u8 {
        if (atom == 0) return ""; const idx: usize = atom - 1; const s = _.entries.slice(); if (idx >= s.len) return "";
        return s[idx].slice();
    }
    ~init() { let s = _.entries.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); _.entries.~init(); }
}
pub struct HirView {
    text: []const u8 = "", body: IdList = IdList{}, exprs: []const ExprInfo = [], stmts: []const StmtInfo = [],
    calls: []const Call = [], branches_list: []const Branches = [], props: []const PropInfo = [], pats: []const PatInfo = [],
    pat_props: []const PatPropInfo = [], pat_elems: []const PatElemInfo = [], var_decls: []const VarDeclInfo = [],
    params: []const ParamInfo = [], fns: []const FnInfo = [], members: []const MemberInfo = [], classes: []const ClassInfo = [],
    cases: []const CaseInfo = [], id_pool: []const u32 = [], template_texts_pool: []const Atom = [],
    fn ids(list: IdList): []const u32 {
        const start: usize = list.start; const end = start + list.len_val; if (end > _.id_pool.len) return _.id_pool[0..0];
        return _.id_pool[start..end];
    }
    fn skipTypeAssertions(e: ExprId): ExprId {
        let cur = e; let guard: usize = 0;
        while (guard < 64 && cur < _.exprs.len) : (guard += 1) { switch (_.exprs[cur].kind) { .TypeAssertion inner => { cur = inner; }, else => break, } }
        return cur;
    }
    fn memberKey(e: ExprId): MemberAccess? {
        if (e >= _.exprs.len) return null;
        return switch (_.exprs[e].kind) {
            .Dot d => MemberAccess{ object: d.obj, key: MemberKey{ Name: d.name } },
            .Index idx => MemberAccess{ object: idx.obj, key: MemberKey{ Computed: idx.idx } },
            else => null,
        };
    }
    fn branches(id: BranchesId): Branches { if (id >= _.branches_list.len) return Branches{}; return _.branches_list[id]; }
    fn runtimePropertyKey(id: PropId): PropKey { if (id >= _.props.len) return .Other; return _.props[id].key; }
    fn runtimeBindingKey(id: PatPropId): PropKey { if (id >= _.pat_props.len) return .Other; return _.pat_props[id].key; }
}
pub struct ExprBindingEntry { expr: ExprId = NONE_ID, binding: Binding = .Free }
pub struct ExprParentEntry { expr: ExprId = NONE_ID, parent: Parent = .None }
pub struct StmtParentEntry { stmt: StmtId = NONE_ID, parent: Parent = .None }
pub struct ExportedBindingEntry { spec: ExportSpecId = NONE_ID, binding: Binding = .Free }
pub struct BoundView {
    file_symbol: SymbolId = 0, scopes: []const ScopeInfo = [], symbols: []const SymbolInfo = [], fn_owners: []const FnOwner = [],
    member_owners: []const MemberOwner = [], class_owners: []const ClassOwner = [], var_stmt: []const StmtId = [],
    prop_owner: []const ExprId = [], case_stmt: []const StmtId = [], pat_parent: []const PatParent = [],
    expr_bindings: []const ExprBindingEntry = [], expr_parents: []const ExprParentEntry = [],
    stmt_parents: []const StmtParentEntry = [], exported_bindings: []const ExportedBindingEntry = [],
    fn binding(e: ExprId): Binding {
        for (entry of _.expr_bindings) { if (entry.expr == e) return entry.binding; }
        return .Free;
    }
    fn parentOfExpr(e: ExprId): Parent {
        for (entry of _.expr_parents) { if (entry.expr == e) return entry.parent; }
        return .None;
    }
    fn parentOfStmt(s: StmtId): Parent {
        for (entry of _.stmt_parents) { if (entry.stmt == s) return entry.parent; }
        return .None;
    }
    fn exportedBinding(spec: ExportSpecId): Binding {
        for (entry of _.exported_bindings) { if (entry.spec == spec) return entry.binding; }
        return .Free;
    }
    fn storesTo(sym: SymbolId): []const SymbolStore { if (sym >= _.symbols.len) return []; return _.symbols[sym].stores; }
    fn bindingKind(sym: SymbolId): BindingKind { if (sym >= _.symbols.len) return .Other; return _.symbols[sym].kind; }
    fn bindingInitializer(sym: SymbolId): BindingInitializer { if (sym >= _.symbols.len) return .Other; return _.symbols[sym].initializer; }
    fn symbolScope(sym: SymbolId): ScopeId { if (sym >= _.symbols.len) return NONE_ID; return _.symbols[sym].scope; }
    fn codeUnit(scope: ScopeId): CodeUnit { if (scope >= _.scopes.len) return CodeUnit{}; return _.scopes[scope].unit; }
    fn declaredSymbol(decl_val: Decl): SymbolId? {
        let i: usize = 0;
        while (i < _.symbols.len) : (i += 1) {
            for (d of _.symbols[i].decls) {
                const matched = switch (decl_val) {
                    .Fn a => switch (d) { .Fn b => a == b, else => false },
                    .Class a => switch (d) { .Class b => a == b, else => false },
                    .Var a => switch (d) { .Var b => a == b, else => false },
                    .Param a => switch (d) { .Param b => a == b, else => false },
                    .ExportSpec a => switch (d) { .ExportSpec b => a == b, else => false },
                    .Other => false,
                }; if (matched) return @as(SymbolId, @intCast(i));
            }
        }
        return null;
    }
}
pub struct MemberStoreList { name: Atom = 0, stores: []const ExprId = [] }
pub struct MemberCallList { name: Atom = 0, calls: []const ExprId = [] }
pub struct WrittenMembers { stores_by_name: []const MemberStoreList = [], calls_by_name: []const MemberCallList = [], }
pub struct FollowerHooks {
    ctx: (*!)? = null, constant_fn: (*const fn((*!)?, ExprId): FoldedValue)? = null,
    names_own_directory_fn: (*const fn((*!)?, ExprId): bool)? = null, find_own_file_fn: (*const fn((*!)?, ExprId): Text?)? = null,
    find_export_of_path_fn: (*const fn((*!)?, ExprId): Atom?)? = null,
    find_path_joining_fn: (*const fn((*!)?, ExprId): PathFunction?)? = null,
    is_exported_fn: (*const fn((*!)?, SymbolId): bool)? = null, is_dead_fn: (*const fn((*!)?, ExprId): bool)? = null,
    outermost_cast_fn: (*const fn((*!)?, ExprId): ExprId)? = null,
    find_class_named_by_fn: (*const fn((*!)?, ExprId): ClassId?)? = null,
}
pub struct Follower {
    hir: HirView = HirView{}, bound: BoundView = BoundView{}, atoms: Interner = Interner{},
    written_members: WrittenMembers = WrittenMembers{}, hooks: FollowerHooks = FollowerHooks{},
    fn constant(e: ExprId): FoldedValue { if (f := _.hooks.constant_fn) return f(_.hooks.ctx, e); return .Unknown; }
    fn namesOwnDirectory(e: ExprId): bool { if (f := _.hooks.names_own_directory_fn) return f(_.hooks.ctx, e); return false; }
    fn findOwnFile(e: ExprId): Text? { if (f := _.hooks.find_own_file_fn) return f(_.hooks.ctx, e); return null; }
    fn findExportOfPath(e: ExprId): Atom? { if (f := _.hooks.find_export_of_path_fn) return f(_.hooks.ctx, e); return null; }
    fn findPathJoiningFunction(e: ExprId): PathFunction? { if (f := _.hooks.find_path_joining_fn) return f(_.hooks.ctx, e); return null; }
    fn isExported(sym: SymbolId): bool { if (f := _.hooks.is_exported_fn) return f(_.hooks.ctx, sym); return false; }
    fn isDead(e: ExprId): bool { if (f := _.hooks.is_dead_fn) return f(_.hooks.ctx, e); return false; }
    fn outermostCast(e: ExprId): ExprId { if (f := _.hooks.outermost_cast_fn) return f(_.hooks.ctx, e); return e; }
    fn findClassNamedBy(e: ExprId): ClassId? {
        if (f := _.hooks.find_class_named_by_fn) return f(_.hooks.ctx, e);
        if (e < _.hir.exprs.len) {
            switch (_.bound.binding(e)) {
                .Symbol sym => { switch (_.bound.bindingInitializer(sym)) { .Class cid => return cid, else => {}, } },
                .Free => {},
            }
        }
        return null;
    }
    fn heldConstant(c: Constant): Held {
        switch (c) { .String a => return Held{ Text: Text.whole(_.atoms.bytes(a)) }, else => return Held{ Primitive: c }, }
    }
    fn asText(h: *const Held): Text? {
        return switch (h.*) {
            .Text t => t.cloneText(),
            .Primitive c => switch (c) { .String a => Text.whole(_.atoms.bytes(a)), else => null, },
            else => null,
        };
    }
    fn joinParts(parts: []const Held): Held? {
        let buf = ByteBuf{}; let origin: TextOrigin = .Written; let has_end = false; let end_buf = ByteBuf{}; let i: usize = 0;
        while (i < parts.len) : (i += 1) {
            if (t := _.asText(&parts[i])) {
                let txt = t; if (i == 0) origin = txt.origin;
                if (!has_end) {
                    buf.appendSlice(txt.start.slice());
                    if (txt.has_end) { has_end = true; end_buf.appendSlice(txt.end.slice()); }
                } else {
                    end_buf.appendSlice(txt.start.slice());
                    if (txt.has_end) { end_buf.clear(); end_buf.appendSlice(txt.end.slice()); }
                }
            } else { return null; }
        }
        return Held{ Text: Text{ start: move buf, has_end: has_end, end: move end_buf, origin: origin } };
    }
    fn addValues(left: *const Held, right: *const Held): Held? {
        let pair: [2]Held = [ left.cloneHeld(), right.cloneHeld() ]; const res = _.joinParts(pair[0..2]);
        pair[0].deinit(); pair[1].deinit(); return res;
    }
    ~init() { _.atoms.~init(); }
}
fn isFreeName(hir: *const HirView, bound: *const BoundView, e: ExprId, names: []const Atom): bool {
    const clean = hir.skipTypeAssertions(e); if (clean >= hir.exprs.len) return false;
    switch (hir.exprs[clean].kind) {
        .Ident name => {
            switch (bound.binding(clean)) { .Free => return containsU32(names, name), .Symbol => return false, }
        }, else => return false,
    }
}
fn isProcessExpr(hir: *const HirView, bound: *const BoundView, e: ExprId): bool {
    const clean = hir.skipTypeAssertions(e); const proc_names: [1]Atom = [ KNOWN_PROCESS ];
    if (isFreeName(hir, bound, clean, proc_names[0..1])) return true;
    if (mk := hir.memberKey(clean)) {
        const is_proc_key = switch (mk.key) { .Name n => n == KNOWN_PROCESS, else => false };
        if (is_proc_key) { const globals: [2]Atom = [ KNOWN_GLOBAL_THIS, KNOWN_GLOBAL ]; return isFreeName(hir, bound, mk.object, globals[0..2]); }
    }
    return false;
}
// Symbolic Execution Value, Object, Environment & State
pub union(enum) Value {
    Held: Held, Object: usize, Function: FnId, Class: ClassId, Environment, EnvironmentVariable: Atom, OfEnvironment: ExprId,
    Unknown,
    fn cloneVal(): Value {
        return switch (_) {
            .Held h => Value{ Held: h.cloneHeld() },
            .Object id => Value{ Object: id },
            .Function f => Value{ Function: f },
            .Class c => Value{ Class: c },
            .Environment => .Environment,
            .EnvironmentVariable a => Value{ EnvironmentVariable: a },
            .OfEnvironment e => Value{ OfEnvironment: e },
            .Unknown => .Unknown,
        };
    }
    fn eql(other: Value): bool {
        return switch (_) {
            .Held a => switch (other) { .Held b => a.eql(b), else => false },
            .Object a => switch (other) { .Object b => a == b, else => false },
            .Function a => switch (other) { .Function b => a == b, else => false },
            .Class a => switch (other) { .Class b => a == b, else => false },
            .Environment => switch (other) { .Environment => true, else => false },
            .EnvironmentVariable a => switch (other) { .EnvironmentVariable b => a == b, else => false },
            .OfEnvironment a => switch (other) { .OfEnvironment b => a == b, else => false },
            .Unknown => switch (other) { .Unknown => true, else => false },
        };
    }
    fn deinit(*_) { switch (_) { .Held *h => h.deinit(), else => {}, } }
}
pub fn undefinedVal(): Value { return Value{ Held: Held{ Primitive: .Undefined } }; }
pub union(enum) ObjectForm {
    Literal, Instance: ClassId, List,
    fn eql(other: ObjectForm): bool {
        return switch (_) {
            .Literal => switch (other) { .Literal => true, else => false },
            .Instance a => switch (other) { .Instance b => a == b, else => false },
            .List => switch (other) { .List => true, else => false },
        };
    }
}
pub struct ObjectField {
    key: ByteBuf = ByteBuf{}, val: Value = .Unknown,
    fn cloneField(): ObjectField { return ObjectField{ key: _.key.cloneBuf(), val: _.val.cloneVal() }; }
    fn eql(other: ObjectField): bool { return bytesEql(_.key.slice(), other.key.slice()) && _.val.eql(other.val); }
    ~init() { _.key.~init(); _.val.deinit(); }
}
pub struct Object {
    form: ObjectForm = .Literal,
    is_shared: bool = false, is_read: bool = false, fields: List<ObjectField> = List<ObjectField>{},
    fn cloneObj(): Object {
        let fs = List<ObjectField>.withCapacity(_.fields.len()); for (f of _.fields.slice()) fs.push(f.cloneField());
        return Object{ form: _.form, is_shared: _.is_shared, is_read: _.is_read, fields: move fs };
    }
    fn eql(other: Object): bool {
        if (!_.form.eql(other.form) || _.is_shared != other.is_shared || _.is_read != other.is_read) return false;
        const a = _.fields.slice(); const b = other.fields.slice(); if (a.len != b.len) return false; let i: usize = 0;
        while (i < a.len) : (i += 1) { if (!a[i].eql(b[i])) return false; }
        return true;
    }
    ~init() { let s = _.fields.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); _.fields.~init(); }
}
pub union(enum) Known {
    Nothing, Truthy, Falsy, Equals: ByteBuf,
    fn cloneKnown(): Known {
        return switch (_) {
            .Nothing => .Nothing, .Truthy => .Truthy, .Falsy => .Falsy,
            .Equals b => Known{ Equals: b.cloneBuf() },
        };
    }
    fn eql(other: Known): bool {
        return switch (_) {
            .Nothing => switch (other) { .Nothing => true, else => false },
            .Truthy => switch (other) { .Truthy => true, else => false },
            .Falsy => switch (other) { .Falsy => true, else => false },
            .Equals a => switch (other) { .Equals b => bytesEql(a.slice(), b.slice()), else => false },
        };
    }
    fn deinit(*_) { switch (_) { .Equals *b => b.~init(), else => {} } }
}
pub struct EnvironmentVariable {
    known: Known = .Nothing, differs: List<ByteBuf> = List<ByteBuf>{},
    fn cloneEnvVar(): EnvironmentVariable {
        let ds = List<ByteBuf>.withCapacity(_.differs.len()); for (d of _.differs.slice()) ds.push(d.cloneBuf());
        return EnvironmentVariable{ known: _.known.cloneKnown(), differs: move ds };
    }
    fn eql(other: EnvironmentVariable): bool {
        if (!_.known.eql(other.known)) return false; const a = _.differs.slice(); const b = other.differs.slice();
        if (a.len != b.len) return false; let i: usize = 0;
        while (i < a.len) : (i += 1) { if (!bytesEql(a[i].slice(), b[i].slice())) return false; }
        return true;
    }
    fn differsContains(text: []const u8): bool {
        for (d of _.differs.slice()) { if (bytesEql(d.slice(), text)) return true; }
        return false;
    }
    ~init() { _.known.deinit(); let s = _.differs.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); _.differs.~init(); }
}
pub struct VarEntry {
    symbol: SymbolId = NONE_ID, val: Value = .Unknown,
    fn cloneEntry(): VarEntry { return VarEntry{ symbol: _.symbol, val: _.val.cloneVal() }; }
    ~init() { _.val.deinit(); }
}
pub struct EnvEntry {
    name: Atom = 0, env_var: EnvironmentVariable = EnvironmentVariable{},
    fn cloneEntry(): EnvEntry { return EnvEntry{ name: _.name, env_var: _.env_var.cloneEnvVar() }; }
    ~init() { _.env_var.~init(); }
}
pub struct ConstTruth { symbol: SymbolId = NONE_ID, truth: bool = false }
pub struct State {
    variables: List<VarEntry> = List<VarEntry>{}, objects: List<Object> = List<Object>{},
    environment: List<EnvEntry> = List<EnvEntry>{}, constants: List<ConstTruth> = List<ConstTruth>{},
    fn size(): usize { let total = _.variables.len(); for (obj of _.objects.slice()) total += 1 + obj.fields.len(); return total; }
    fn cloneState(): State {
        let vars = List<VarEntry>.withCapacity(_.variables.len()); for (v of _.variables.slice()) vars.push(v.cloneEntry());
        let objs = List<Object>.withCapacity(_.objects.len()); for (o of _.objects.slice()) objs.push(o.cloneObj());
        let envs = List<EnvEntry>.withCapacity(_.environment.len()); for (e of _.environment.slice()) envs.push(e.cloneEntry());
        return State{ variables: move vars, objects: move objs, environment: move envs, constants: _.constants.cloneList(), };
    }
    fn eql(other: State): bool {
        const ea = _.environment.slice(); const eb = other.environment.slice(); if (ea.len != eb.len) return false; let i: usize = 0;
        while (i < ea.len) : (i += 1) { if (ea[i].name != eb[i].name || !ea[i].env_var.eql(eb[i].env_var)) return false; }
        const ca = _.constants.slice(); const cb = other.constants.slice(); if (ca.len != cb.len) return false; let c: usize = 0;
        while (c < ca.len) : (c += 1) { if (ca[c].symbol != cb[c].symbol || ca[c].truth != cb[c].truth) return false; }
        const va = _.variables.slice(); const vb = other.variables.slice(); if (va.len != vb.len) return false;
        for (ve of va) {
            let found = false;
            for (oe of vb) { if (oe.symbol == ve.symbol) { if (!ve.val.eql(oe.val)) return false; found = true; break; } }
            if (!found) return false;
        }
        const oa = _.objects.slice(); const ob = other.objects.slice(); if (oa.len != ob.len) return false; let k: usize = 0;
        while (k < oa.len) : (k += 1) { if (!oa[k].eql(ob[k])) return false; }
        return true;
    }
    fn getVariable(sym: SymbolId): Value? {
        for (v of _.variables.slice()) { if (v.symbol == sym) return v.val.cloneVal(); }
        return null;
    }
    fn hasVariable(sym: SymbolId): bool { for (v of _.variables.slice()) { if (v.symbol == sym) return true; } return false; }
    fn setVariable(*_, sym: SymbolId, val: Value) {
        let s = _.variables.sliceMut(); let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].symbol == sym) { s[i].val.deinit(); s[i].val = val.cloneVal(); return; } }
        _.variables.push(VarEntry{ symbol: sym, val: val.cloneVal() });
    }
    fn addObject(*_, move obj: Object): Value { const idx = _.objects.len(); _.objects.push(move obj); return Value{ Object: idx }; }
    fn markRead(*_, obj_idx: usize) { if (obj_idx < _.objects.len()) _.objects.sliceMut()[obj_idx].is_read = true; }
    fn setField(*_, obj_idx: usize, key: []const u8, val: Value) {
        if (obj_idx >= _.objects.len()) return; let fields = &_.objects.sliceMut()[obj_idx].fields; let s = fields.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (bytesEql(s[i].key.slice(), key)) { s[i].val.deinit(); s[i].val = val.cloneVal(); return; } }
        fields.push(ObjectField{ key: ByteBuf.fromSlice(key), val: val.cloneVal() });
    }
    fn share(*_, val: *const Value) {
        let pending = List<Value>{}; pending.push(val.cloneVal());
        while (!pending.isEmpty()) {
            let v = pending.pop().?;
            switch (v) {
                .Object id => {
                    if (id < _.objects.len() && !_.objects.slice()[id].is_shared) {
                        _.objects.sliceMut()[id].is_shared = true;
                        for (f of _.objects.slice()[id].fields.slice()) { pending.push(f.val.cloneVal()); }
                    }
                }, else => {},
            }
            v.deinit();
        }
    }
    fn ensureEnvVar(*_, name: Atom): usize {
        const s = _.environment.slice(); let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].name == name) return i; }
        const idx = _.environment.len(); _.environment.push(EnvEntry{ name: name }); return idx;
    }
    ~init() {
        let vs = _.variables.sliceMut(); let vi: usize = 0; while (vi < vs.len) : (vi += 1) vs[vi].~init(); _.variables.~init();
        let os = _.objects.sliceMut(); let oi: usize = 0; while (oi < os.len) : (oi += 1) os[oi].~init(); _.objects.~init();
        let es = _.environment.sliceMut(); let ei: usize = 0; while (ei < es.len) : (ei += 1) es[ei].~init(); _.environment.~init();
        _.constants.~init();
    }
}
pub union(enum) Flow {
    Next, Break, Continue, Return: Value,
    fn cloneFlow(): Flow {
        return switch (_) {
            .Next => .Next, .Break => .Break, .Continue => .Continue,
            .Return v => Flow{ Return: v.cloneVal() },
        };
    }
    fn eql(other: Flow): bool {
        return switch (_) {
            .Next => switch (other) { .Next => true, else => false },
            .Break => switch (other) { .Break => true, else => false },
            .Continue => switch (other) { .Continue => true, else => false },
            .Return a => switch (other) { .Return b => a.eql(b), else => false },
        };
    }
    fn deinit(*_) { switch (_) { .Return *v => v.deinit(), else => {} } }
}
pub struct Loop {
    left: StmtId = NONE_ID, test_expr: ExprId = NONE_ID, update: ExprId = NONE_ID, body: StmtId = NONE_ID,
    static fn over(left: StmtId, body: StmtId): Loop { return Loop{ left: left, test_expr: NONE_ID, update: NONE_ID, body: body }; }
}
pub union(enum) Use { Over, MayRun, Within: FnId }
pub union(enum) Around { File, Function: FnId, Unknown }
pub struct Throws {
    followed: bool = false, functions_around_code: List<FnId> = List<FnId>{},
    static fn ignored(): Throws { return Throws{ followed: false }; }
    static fn followedIn(bound: *const BoundView): Throws {
        let out = Throws{ followed: true }; let i: usize = 0;
        while (i < bound.scopes.len) : (i += 1) {
            const parent = bound.scopes[i].parent; if (parent == NONE_ID) continue; const around = bound.codeUnit(parent);
            const cur = bound.codeUnit(@as(ScopeId, @intCast(i)));
            if (around.tag == .Function && !around.eql(cur)) { * = insertUniqueU32(*out.functions_around_code, around.fn_id); }
        }
        return out;
    }
    fn areFollowed(): bool { return _.followed; }
    ~init() { _.functions_around_code.~init(); }
}
pub struct Attempt {
    before: State = State{}, thrown: List<State> = List<State>{}, has_calls: bool = false,
    variables: List<SymbolId> = List<SymbolId>{}, objects: List<usize> = List<usize>{},
    ~init() {
        _.before.~init(); let ts = _.thrown.sliceMut(); let i: usize = 0; while (i < ts.len) : (i += 1) ts[i].~init();
        _.thrown.~init(); _.variables.~init(); _.objects.~init();
    }
}
pub struct ExecutedValues {
    values: List<Held> = List<Held>{}, are_all: bool = false,
    ~init() { let vs = _.values.sliceMut(); let i: usize = 0; while (i < vs.len) : (i += 1) vs[i].deinit(); _.values.~init(); }
}
pub struct ExecutedEntry { operand: ExprId = NONE_ID, executed: ExecutedValues = ExecutedValues{}, ~init() { _.executed.~init(); } }
pub struct OperandQuery { operand: ExprId = NONE_ID, has_path: bool = false }
pub struct SeenEntry {
    operand: ExprId = NONE_ID, has_values: bool = true, values: List<Held> = List<Held>{},
    ~init() { let vs = _.values.sliceMut(); let i: usize = 0; while (i < vs.len) : (i += 1) vs[i].deinit(); _.values.~init(); }
}
// Tuple-like result structs for Ways<T>
pub struct StateFlow { state: State = State{}, flow: Flow = .Next, ~init() { _.state.~init(); _.flow.deinit(); } }
pub struct StateValue { state: State = State{}, val: Value = .Unknown, ~init() { _.state.~init(); _.val.deinit(); } }
pub struct StateBool { state: State = State{}, flag: bool = false, ~init() { _.state.~init(); } }
pub struct StateValues {
    state: State = State{}, vals: List<Value> = List<Value>{},
    ~init() { _.state.~init(); let vs = _.vals.sliceMut(); let i: usize = 0; while (i < vs.len) : (i += 1) vs[i].deinit(); _.vals.~init(); }
}
pub struct StateKey { state: State = State{}, has_key: bool = false, key: ByteBuf = ByteBuf{}, ~init() { _.state.~init(); _.key.~init(); } }
pub struct StatePlace { state: State = State{}, place: usize = 0, ~init() { _.state.~init(); } }
pub struct StateFields {
    state: State = State{}, fields: List<ObjectField> = List<ObjectField>{},
    ~init() { _.state.~init(); let fs = _.fields.sliceMut(); let i: usize = 0; while (i < fs.len) : (i += 1) fs[i].~init(); _.fields.~init(); }
}
pub struct CalledItem {
    state: State = State{}, func: Value = .Unknown, receiver: Value = .Unknown,
    ~init() { _.state.~init(); _.func.deinit(); _.receiver.deinit(); }
}
pub type StateList = List<State>; pub type StateFlowList = List<StateFlow>; pub type StateValueList = List<StateValue>;
pub type StateBoolList = List<StateBool>; pub type StateValuesList = List<StateValues>; pub type StateKeyList = List<StateKey>;
pub type StateFieldsList = List<StateFields>; pub type HeldList = List<Held>;
pub type FnExprPair = struct { func: FnId = NONE_ID, expr: ExprId = NONE_ID };
pub struct WaitingUses { around: FnId = NONE_ID, items: List<FnExprPair> = List<FnExprPair>{}, ~init() { _.items.~init(); } }
pub struct SymFnPair { symbol: SymbolId = NONE_ID, func: FnId = NONE_ID }
pub struct MethodNameEntry { func: FnId = NONE_ID, name: ByteBuf = ByteBuf{}, count: u32 = 0, ~init() { _.name.~init(); } }
pub struct MethodMatch { kind: MemberKind = .Method, func: FnId = NONE_ID }
fn freeStateList(list: *StateList) { let s = list.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); list.clear(); }
fn freeStateFlowList(list: *StateFlowList) { let s = list.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); list.clear(); }
fn freeStateValueList(list: *StateValueList) { let s = list.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); list.clear(); }
fn freeStateBoolList(list: *StateBoolList) { let s = list.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); list.clear(); }
fn freeStateValuesList(list: *StateValuesList) { let s = list.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); list.clear(); }
fn freeStateKeyList(list: *StateKeyList) { let s = list.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); list.clear(); }
fn freeStateFieldsList(list: *StateFieldsList) { let s = list.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); list.clear(); }
fn freeCalledList(list: *List<CalledItem>) { let s = list.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); list.clear(); }
fn freeHeldList(list: *HeldList) { let s = list.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].deinit(); list.clear(); }
fn freeValueList(list: *List<Value>) { let s = list.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].deinit(); list.clear(); }
fn freeFieldList(list: *List<ObjectField>) { let s = list.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); list.clear(); }
fn heldListContains(list: []const Held, needle: *const Held): bool {
    for (h of list) { if (h.eql(needle.*)) return true; }
    return false;
}
pub fn listOf(vals: []const Value): Object {
    let fields = List<ObjectField>.withCapacity(vals.len); let i: usize = 0;
    while (i < vals.len) : (i += 1) { fields.push(ObjectField{ key: formatUsize(i), val: vals[i].cloneVal() }); }
    return Object{ form: .List, is_shared: false, is_read: false, fields: move fields };
}
pub fn withText(follower: *const Follower, val: *const Value): Value {
    switch (val.*) {
        .Held h => {
            switch (h) {
                .Primitive c => {
                    switch (c) { .String => return Value{ Held: follower.heldConstant(c) }, else => return val.cloneVal(), }
                }, else => return val.cloneVal(),
            }
        }, else => return val.cloneVal(),
    }
}
pub fn joinWholeTexts(parts: []const Value, function: PathFunction): Text? {
    let segs = List<ByteBuf>{}; let origin: TextOrigin = .Written; let i: usize = 0;
    while (i < parts.len) : (i += 1) {
        const is_text = switch (parts[i]) { .Held h => switch (h) { .Text => true, else => false }, else => false };
        if (!is_text) { let ss = segs.sliceMut(); let j: usize = 0; while (j < ss.len) : (j += 1) ss[j].~init(); return null; }
        const txt_ptr: *const Text = switch (parts[i]) { .Held h => switch (h) { .Text t => &t, else => unreachable }, else => unreachable };
        if (txt_ptr.has_end || txt_ptr.origin == .OwnDirectoryUrl || (i > 0 && txt_ptr.startsAtOwnDirectory())) {
            let ss = segs.sliceMut(); let j: usize = 0; while (j < ss.len) : (j += 1) ss[j].~init(); return null;
        }
        const raw = txt_ptr.start.slice();
        if (i == 0) {
            origin = txt_ptr.origin;
            if (origin == .Written && (function == .Resolve || bytesHasPrefix(raw, "/"))) {
                let ss = segs.sliceMut(); let j: usize = 0; while (j < ss.len) : (j += 1) ss[j].~init(); return null;
            }
        }
        // Split segment by '/' and normalize '.' and '..'
        let pos: usize = 0;
        while (pos <= raw.len) {
            let next = pos;
            while (next < raw.len && raw[next] != '/') : (next += 1) {}
            const seg = raw[pos..next];
            if (seg.len == 0 || bytesEql(seg, ".")) {
                // skip
            } else if (bytesEql(seg, "..")) {
                if (segs.isEmpty()) { let ss = segs.sliceMut(); let j: usize = 0; while (j < ss.len) : (j += 1) ss[j].~init(); return null; }
                if (!segs.isEmpty()) { let mut_p = segs.pop().?; mut_p.~init(); }
            } else { segs.push(ByteBuf.fromSlice(seg)); }
            if (next >= raw.len) break; pos = next + 1;
        }
    }
    let written = ByteBuf{};
    if (origin != .Written) {
        written.push('.');
        for (seg of segs.slice()) { written.push('/'); written.appendSlice(seg.slice()); }
    } else if (segs.isEmpty()) {
        written.push('.');
    } else {
        let k: usize = 0;
        while (k < segs.len()) : (k += 1) { if (k > 0) written.push('/'); written.appendSlice(segs.slice()[k].slice()); }
    }
    let ss = segs.sliceMut(); let j: usize = 0; while (j < ss.len) : (j += 1) ss[j].~init();
    return Text{ start: move written, has_end: false, origin: origin };
}
pub fn mayDependOnStores(follower: *const Follower, operand: ExprId, has_path: bool): bool {
    const hir = &follower.hir; const bound = &follower.bound; let met = List<SymbolId>{}; let pending = List<ExprId>{};
    pending.push(operand);
    while (raw_e := pending.pop()) {
        const e = hir.skipTypeAssertions(raw_e); const is_unknown = switch (follower.constant(e)) { .Unknown => true, else => false };
        if (!is_unknown || follower.namesOwnDirectory(e) || follower.findOwnFile(e) != null) continue;
        if (e >= hir.exprs.len) continue;
        switch (hir.exprs[e].kind) {
            .Ident => {
                switch (bound.binding(e)) {
                    .Symbol sym => {
                        if (bound.storesTo(sym).len > 0) return true;
                        switch (bound.bindingInitializer(sym)) {
                            .Expression src => { if (insertUniqueU32(*met, sym)) pending.push(src); },
                            .PatternProperty => return true,
                            .Function => {},
                            .Class => {},
                            .Other => { if (has_path) return true; },
                        }
                    },
                    .Free => {},
                }
            },
            .Dot => return true,
            .Index => return true,
            .This => return true,
            .Assign => return true,
            .Call call_id => {
                if (call_id < hir.calls.len) {
                    const call = hir.calls[call_id]; const callee = hir.skipTypeAssertions(call.callee);
                    const is_of_path = follower.findExportOfPath(callee) != null || follower.findPathJoiningFunction(callee) != null;
                    let is_own = false;
                    switch (bound.binding(callee)) {
                        .Symbol sym => {
                            switch (bound.bindingInitializer(sym)) {
                                .Function => { is_own = true; },
                                .Expression => { is_own = true; },
                                else => {},
                            }
                        },
                        .Free => {},
                    }
                    if (!is_of_path && is_own) return true;
                    if (!is_of_path) { if (mk := hir.memberKey(callee)) pending.push(mk.object); }
                    pending.extendSlice(hir.ids(call.args));
                }
            },
            .New call_id => {
                if (call_id < hir.calls.len) {
                    const call = hir.calls[call_id]; const callee = hir.skipTypeAssertions(call.callee);
                    const is_of_path = follower.findExportOfPath(callee) != null || follower.findPathJoiningFunction(callee) != null;
                    let is_own = false;
                    switch (bound.binding(callee)) {
                        .Symbol sym => {
                            switch (bound.bindingInitializer(sym)) {
                                .Function => { is_own = true; },
                                .Expression => { is_own = true; },
                                else => {},
                            }
                        },
                        .Free => {},
                    }
                    if (!is_of_path && is_own) return true;
                    if (!is_of_path) { if (mk := hir.memberKey(callee)) pending.push(mk.object); }
                    pending.extendSlice(hir.ids(call.args));
                }
            },
            .Template exprs => pending.extendSlice(hir.ids(exprs)),
            .Array items => pending.extendSlice(hir.ids(items)),
            .Spread list_e => pending.push(list_e),
            .Await awaited => pending.push(awaited),
            .Binary b => { pending.push(b.left); pending.push(b.right); },
            .Cond c => { const br = hir.branches(c.branches); pending.push(br.yes); pending.push(br.no); },
            else => {},
        }
    }
    return false;
}
// Execution engine (symbolic evaluator with state merging & exception tracking)
fn hirOf(f: *const Follower!): *const HirView { return unsafe { &f.hir }; }
fn boundOf(f: *const Follower!): *const BoundView { return unsafe { &f.bound }; }
fn atomsOf(f: *const Follower!): *const Interner { return unsafe { &f.atoms }; }
pub struct Execution {
    follower: *const Follower!, operands: List<ExprId> = List<ExprId>{}, seen: List<SeenEntry> = List<SeenEntry>{},
    functions_run: List<FnId> = List<FnId>{}, escaped: List<FnId> = List<FnId>{},
    escaped_classes: List<ClassId> = List<ClassId>{}, keys_read: List<ByteBuf> = List<ByteBuf>{},
    symbols_read: List<SymbolId> = List<SymbolId>{}, ends: StateList = StateList{}, unreachable_fns: List<FnId> = List<FnId>{},
    calls: List<FnId> = List<FnId>{}, loops: List<SpanRange> = List<SpanRange>{}, functions_running: List<FnId> = List<FnId>{},
    constructions_running: usize = 0, receivers: List<Value> = List<Value>{}, attempts: List<Attempt> = List<Attempt>{},
    throws: Throws = Throws{}, may_throw: bool = false, steps_left: u32 = MOST_STEPS,
    static fn new(follower: *const Follower!, move operands: List<ExprId>, move throws: Throws): Execution {
        const steps: u32 = if (throws.areFollowed()) MOST_STEPS_WITH_THROWS else MOST_STEPS;
        return Execution{ follower: follower, operands: move operands, throws: move throws, steps_left: steps, };
    }
    fn insertKeyRead(*_, key: []const u8) {
        for (k of _.keys_read.slice()) { if (bytesEql(k.slice(), key)) return; }
        _.keys_read.push(ByteBuf.fromSlice(key));
    }
    fn recordSeen(*_, e: ExprId, val: *const Value) {
        let idx: usize? = null; let i: usize = 0; const s = _.seen.slice();
        while (i < s.len) : (i += 1) { if (s[i].operand == e) { idx = i; break; } }
        if (idx == null) { idx = _.seen.len(); _.seen.push(SeenEntry{ operand: e, has_values: true }); }
        let entry = &_.seen.sliceMut()[idx.?]; let wt = unsafe { withText(_.follower, val) };
        const is_resolvable = switch (wt) {
            .Held h => switch (h) { .Text => true, .Url => true, .Resolved => true, .Primitive => false },
            else => false,
        };
        if (is_resolvable) {
            if (entry.has_values) {
                switch (wt) {
                    .Held h => {
                        if (!heldListContains(entry.values.slice(), &h)) { entry.values.push(h.cloneHeld()); }
                    }, else => {},
                }
            }
        } else { entry.has_values = false; freeHeldList(*entry.values); }
        wt.deinit();
    }
    fn findKnownValues(*_): List<SeenEntry> {
        let out = List<SeenEntry>{}; if (!_.runFile()) return out; let known = List<SeenEntry>{}; let ss = _.seen.sliceMut();
        let i: usize = 0;
        while (i < ss.len) : (i += 1) {
            if (ss[i].has_values && !ss[i].values.isEmpty()) {
                let vals = List<Held>.withCapacity(ss[i].values.len()); for (v of ss[i].values.slice()) vals.push(v.cloneHeld());
                known.push(SeenEntry{ operand: ss[i].operand, has_values: true, values: move vals });
            }
        }
        if (known.isEmpty()) return known; _.findUnreachableFunctions();
        if (!_.hasSeenEveryStore()) {
            let ks = known.sliceMut(); let k: usize = 0; while (k < ks.len) : (k += 1) ks[k].~init(); known.clear(); return known;
        }
        let ks = known.sliceMut(); let k: usize = 0;
        while (k < ks.len) : (k += 1) {
            if (!_.mayRunAgain(ks[k].operand)) {
                let vals = List<Held>.withCapacity(ks[k].values.len()); for (v of ks[k].values.slice()) vals.push(v.cloneHeld());
                out.push(SeenEntry{ operand: ks[k].operand, has_values: true, values: move vals });
            }
            ks[k].~init();
        }
        return out;
    }
    fn runFile(*_): bool {
        const hir_v = hirOf(_.follower); const ends_opt = _.runList(State{}, hir_v.body); if (ends_opt == null) return false;
        let ends = ends_opt.?;
        for (sf of ends.slice()) {
            let exported = List<Value>{};
            for (ve of sf.state.variables.slice()) { if (unsafe { _.follower.isExported(ve.symbol) }) { exported.push(ve.val.cloneVal()); } }
            for (v of exported.slice()) { _.escape(&sf.state, &v); }
            freeValueList(*exported);
        }
        const bound_v = boundOf(_.follower);
        if (bound_v.file_symbol < bound_v.symbols.len) {
            for (sym of bound_v.symbols[bound_v.file_symbol].exports) {
                if (sym >= bound_v.symbols.len) continue;
                for (decl_val of bound_v.symbols[sym].decls) {
                    switch (decl_val) {
                        .Fn f => { * = insertUniqueU32(*_.escaped, f); },
                        .Class cid => _.escapeClass(cid),
                        .ExportSpec spec => {
                            switch (bound_v.exportedBinding(spec)) {
                                .Symbol local => {
                                    switch (bound_v.bindingInitializer(local)) {
                                        .Function f => { * = insertUniqueU32(*_.escaped, f); },
                                        .Class cid => _.escapeClass(cid),
                                        else => {},
                                    }
                                },
                                .Free => {},
                            }
                        }, else => {},
                    }
                }
            }
        }
        freeStateList(*_.ends); for (sf of ends.slice()) _.ends.push(sf.state.cloneState()); freeStateFlowList(*ends); return true;
    }
    fn findUnreachableFunctions(*_) {
        const hir_v = hirOf(_.follower); const bound_v = boundOf(_.follower); let names = List<SymFnPair>{};
        let methods = List<MethodNameEntry>{}; let fi: usize = 0;
        while (fi < hir_v.fns.len) : (fi += 1) {
            const func = @as(FnId, @intCast(fi));
            if (containsU32(_.functions_run.slice(), func) || containsU32(_.escaped.slice(), func)) continue;
            if (sym := _.findOnlyName(func)) {
                names.push(SymFnPair{ symbol: sym, func: func }); * = insertUniqueU32(*_.unreachable_fns, func);
            } else if (mname := _.findNameOfMethod(func)) { methods.push(MethodNameEntry{ func: func, name: ByteBuf.fromSlice(mname), count: 0 }); }
        }
        if (!methods.isEmpty() && !_.callsByComputedKey()) {
            let lengths: [256]u64 = undefined; let li: usize = 0; while (li < 256) : (li += 1) lengths[li] = 0;
            for (m of methods.slice()) { const s = m.name.slice(); if (s.len > 0) lengths[s[0]] |= (@as(u64, 1) << @as(u6, @intCast(s.len % 64))); }
            const text = hir_v.text; let pos: usize = 0;
            while (pos < text.len) {
                while (pos < text.len && !isIdentPart(text[pos])) : (pos += 1) {}
                const start = pos;
                while (pos < text.len && isIdentPart(text[pos])) : (pos += 1) {}
                if (pos > start) {
                    const word = text[start..pos];
                    if ((lengths[word[0]] & (@as(u64, 1) << @as(u6, @intCast(word.len % 64)))) != 0) {
                        let ms = methods.sliceMut(); let mi: usize = 0;
                        while (mi < ms.len) : (mi += 1) { if (bytesEql(ms[mi].name.slice(), word)) ms[mi].count += 1; }
                    }
                }
            }
            for (m of methods.slice()) { if (m.count == 1) * = insertUniqueU32(*_.unreachable_fns, m.func); }
        }
        let ms = methods.sliceMut(); let mi: usize = 0; while (mi < ms.len) : (mi += 1) ms[mi].~init(); let uses = List<FnExprPair>{};
        let ei: usize = 0;
        while (ei < hir_v.exprs.len) : (ei += 1) {
            const e = @as(ExprId, @intCast(ei)); const is_ident = switch (hir_v.exprs[ei].kind) { .Ident => true, else => false };
            if (!is_ident || unsafe { _.follower.isDead(e) }) continue;
            switch (bound_v.binding(e)) {
                .Symbol sym => {
                    for (pair of names.slice()) {
                        if (pair.symbol == sym) {
                            if (_.isCallee(e)) { uses.push(FnExprPair{ func: pair.func, expr: e }); }
                            else { * = removeU32(*_.unreachable_fns, pair.func); }
                            break;
                        }
                    }
                },
                .Free => {},
            }
        }
        let waiting = List<WaitingUses>{};
        while (item := uses.pop()) {
            if (!containsU32(_.unreachable_fns.slice(), item.func)) continue;
            switch (_.findUse(item.expr)) {
                .MayRun => {
                    * = removeU32(*_.unreachable_fns, item.func); let ws = waiting.sliceMut(); let wi: usize = 0;
                    while (wi < ws.len) : (wi += 1) { if (ws[wi].around == item.func) { uses.extendSlice(ws[wi].items.slice()); ws[wi].items.clear(); } }
                },
                .Within around => {
                    let ws = waiting.sliceMut(); let found_w = false; let wi: usize = 0;
                    while (wi < ws.len) : (wi += 1) { if (ws[wi].around == around) { ws[wi].items.push(item); found_w = true; break; } }
                    if (!found_w) { let nw = WaitingUses{ around: around }; nw.items.push(item); waiting.push(move nw); }
                },
                .Over => {},
            }
        }
        let ws = waiting.sliceMut(); let wi: usize = 0; while (wi < ws.len) : (wi += 1) ws[wi].~init();
    }
    fn findOnlyName(func: FnId): SymbolId? {
        const hir_v = hirOf(_.follower); const bound_v = boundOf(_.follower); if (func >= bound_v.fn_owners.len) return null;
        let sym_opt: SymbolId? = null;
        switch (bound_v.fn_owners[func]) {
            .Stmt => { sym_opt = bound_v.declaredSymbol(Decl{ Fn: func }); },
            .Expr written => {
                const whole = unsafe { _.follower.outermostCast(written) };
                switch (bound_v.parentOfExpr(whole)) {
                    .VarInit decl_id => {
                        if (decl_id < hir_v.var_decls.len) {
                            const pat = hir_v.var_decls[decl_id].pat;
                            if (pat < hir_v.pats.len) {
                                const is_id = switch (hir_v.pats[pat].kind) { .Ident => true, else => false };
                                if (is_id) sym_opt = _.declaredSymbol(pat);
                            }
                        }
                    }, else => return null,
                }
            }, else => return null,
        }
        if (sym := sym_opt) { if (sym < bound_v.symbols.len && bound_v.storesTo(sym).len == 0 && bound_v.symbols[sym].decls.len == 1) { return sym; } }
        return null;
    }
    fn findNameOfMethod(func: FnId): ([]const u8)? {
        const hir_v = hirOf(_.follower); const bound_v = boundOf(_.follower); const atoms_v = atomsOf(_.follower);
        if (func >= bound_v.fn_owners.len) return null; let key: PropKey = .Other;
        switch (bound_v.fn_owners[func]) {
            .Member m => { if (m >= hir_v.members.len || hir_v.members[m].kind == .Constructor) return null; key = hir_v.members[m].key; },
            .Expr written => {
                switch (bound_v.parentOfExpr(written)) {
                    .Prop p => { key = hir_v.runtimePropertyKey(p); },
                    else => return null,
                }
            }, else => return null,
        }
        switch (key) {
            .Name name_atom => {
                const name = atoms_v.bytes(name_atom);
                if (bytesEql(name, "then") || bytesEql(name, "toJSON") || bytesEql(name, "toString") || bytesEql(name, "valueOf")) return null;
                return name;
            }, else => return null,
        }
    }
    fn callsByComputedKey(): bool {
        const hir_v = hirOf(_.follower); let i: usize = 0;
        while (i < hir_v.exprs.len) : (i += 1) {
            switch (hir_v.exprs[i].kind) {
                .Call call_id => {
                    if (call_id < hir_v.calls.len) {
                        const callee = hir_v.skipTypeAssertions(hir_v.calls[call_id].callee);
                        if (mk := hir_v.memberKey(callee)) {
                            const is_comp = switch (mk.key) { .Computed => true, else => false }; if (is_comp) return true;
                        }
                    }
                }, else => {},
            }
        }
        return false;
    }
    fn isCallee(e: ExprId): bool {
        const hir_v = hirOf(_.follower); const bound_v = boundOf(_.follower); const whole = unsafe { _.follower.outermostCast(e) };
        switch (bound_v.parentOfExpr(whole)) {
            .Expr above => {
                if (above < hir_v.exprs.len) {
                    switch (hir_v.exprs[above].kind) {
                        .Call call_id => return call_id < hir_v.calls.len && hir_v.calls[call_id].callee == whole,
                        else => return false,
                    }
                }
                return false;
            }, else => return false,
        }
    }
    fn changesUnreadList(call_e: ExprId): bool {
        const hir_v = hirOf(_.follower); const bound_v = boundOf(_.follower); if (call_e >= hir_v.exprs.len) return false;
        const call_id: CallId = switch (hir_v.exprs[call_e].kind) { .Call cid => cid, else => return false };
        if (call_id >= hir_v.calls.len) return false;
        const mk_opt = hir_v.memberKey(hir_v.skipTypeAssertions(hir_v.calls[call_id].callee)); if (mk_opt == null) return false;
        const list_e = hir_v.skipTypeAssertions(mk_opt.?.object);
        const sym: SymbolId = switch (bound_v.binding(list_e)) { .Symbol s => s, .Free => return false };
        if (bound_v.storesTo(sym).len > 0) return false;
        for (st of _.ends.slice()) {
            let v_opt = st.getVariable(sym); if (v_opt == null) return false; let v = v_opt.?.cloneVal(); let ok = false;
            switch (v) {
                .Object id => {
                    if (id < st.objects.len() && st.objects.slice()[id].form.eql(.List) && !st.objects.slice()[id].is_read) ok = true;
                }, else => {},
            }
            v.deinit(); if (!ok) return false;
        }
        return true;
    }
    fn isUnseen(e: ExprId): bool { return !unsafe { _.follower.isDead(e) } && _.mayRunAgain(e); }
    fn hasSeenEveryStore(): bool {
        const bound_v = boundOf(_.follower); const wm = unsafe { &_.follower.written_members }; const atoms_v = atomsOf(_.follower);
        for (key_buf of _.keys_read.slice()) {
            const key = key_buf.slice();
            for (ms of wm.stores_by_name) {
                if (bytesEql(atoms_v.bytes(ms.name), key)) { for (st_e of ms.stores) { if (_.isUnseen(st_e)) return false; } } }
        }
        const mut_methods: [6][]const u8 = [ "assign", "push", "unshift", "splice", "pop", "shift" ];
        for (method of mut_methods) {
            for (mc of wm.calls_by_name) {
                if (bytesEql(atoms_v.bytes(mc.name), method)) {
                    for (call_e of mc.calls) { if (_.isUnseen(call_e) && !_.changesUnreadList(call_e)) return false; }
                }
            }
        }
        for (sym of _.symbols_read.slice()) { for (st of bound_v.storesTo(sym)) { if (_.isUnseen(st.target)) return false; } }
        return true;
    }
    fn mayRunAgain(e: ExprId): bool { return switch (_.findUse(e)) { .MayRun => true, else => false }; }
    fn findUse(e: ExprId): Use {
        const hir_v = hirOf(_.follower); const bound_v = boundOf(_.follower); if (e >= hir_v.exprs.len) return .MayRun;
        const place = hir_v.exprs[e].pos;
        for (r of _.loops.slice()) { if (r.contains(place)) return .MayRun; }
        let around = _.findAround(bound_v.parentOfExpr(e)); let guard: usize = 0;
        while (guard < 128) : (guard += 1) {
            const func: FnId = switch (around) {
                .File => return .Over,
                .Unknown => return .MayRun,
                .Function f => f,
            }; if (containsU32(_.unreachable_fns.slice(), func)) return Use{ Within: func };
            if (containsU32(_.escaped.slice(), func) || !containsU32(_.functions_run.slice(), func)) return .MayRun;
            if (func >= bound_v.fn_owners.len) return .MayRun;
            around = switch (bound_v.fn_owners[func]) {
                .Expr written => _.findAround(bound_v.parentOfExpr(written)),
                .Stmt declared => _.findAround(bound_v.parentOfStmt(declared)),
                .Member m => blk: {
                    if (m < bound_v.member_owners.len) {
                        switch (bound_v.member_owners[m]) {
                            .Class cid => {
                                if (cid < bound_v.class_owners.len) {
                                    switch (bound_v.class_owners[cid]) {
                                        .Expr w => break :blk _.findAround(bound_v.parentOfExpr(w)),
                                        .Stmt d => break :blk _.findAround(bound_v.parentOfStmt(d)),
                                    }
                                }
                            },
                            .Other => {},
                        }
                    }
                    break :blk .Unknown;
                },
                .Other => .Unknown,
            };
        }
        return .MayRun;
    }
    fn findAround(parent_in: Parent): Around {
        const bound_v = boundOf(_.follower); let parent = parent_in; let guard: usize = 0;
        while (guard < 256) : (guard += 1) {
            parent = switch (parent) {
                .Expr above => bound_v.parentOfExpr(above),
                .Stmt s => bound_v.parentOfStmt(s),
                .VarInit d => if (d < bound_v.var_stmt.len) Parent{ Stmt: bound_v.var_stmt[d] } else .None,
                .Prop p => if (p < bound_v.prop_owner.len) Parent{ Expr: bound_v.prop_owner[p] } else .None,
                .Case c => if (c < bound_v.case_stmt.len) Parent{ Stmt: bound_v.case_stmt[c] } else .None,
                .FnBody f => return Around{ Function: f },
                .File => return .File,
                .None => return .Unknown,
            };
        }
        return .Unknown;
    }
    fn escape(*_, state: *const State, val: *const Value) {
        let pending = List<Value>{}; pending.push(val.cloneVal()); let met = List<usize>{};
        while (!pending.isEmpty()) {
            let v = pending.pop().?;
            switch (v) {
                .Function f => { * = insertUniqueU32(*_.escaped, f); },
                .Class cid => _.escapeClass(cid),
                .Object id => {
                    if (id < state.objects.len() && insertUniqueUsize(*met, id)) {
                        switch (state.objects.slice()[id].form) { .Instance cid => _.escapeClass(cid), else => {}, }
                        for (f of state.objects.slice()[id].fields.slice()) pending.push(f.val.cloneVal());
                    }
                }, else => {},
            }
            v.deinit();
        }
    }
    fn escapeClass(*_, cls_id: ClassId) {
        const hir_v = hirOf(_.follower); let next: ClassId? = cls_id;
        while (cid := next) {
            if (!insertUniqueU32(*_.escaped_classes, cid)) break;
            if (cid < hir_v.classes.len) {
                for (mid of hir_v.ids(hir_v.classes[cid].members)) {
                    if (mid < hir_v.members.len && hir_v.members[mid].kind != .Property) { * = insertUniqueU32(*_.escaped, hir_v.members[mid].func); }
                }
            }
            next = _.findClassExtended(cid);
        }
    }
    fn lineage(cls_id: ClassId): List<ClassId> {
        let out = List<ClassId>{}; let cur: ClassId? = cls_id;
        while (cid := cur) { if (!insertUniqueU32(*out, cid)) break; cur = _.findClassExtended(cid); }
        return out;
    }
    fn findClassExtended(cls_id: ClassId): ClassId? {
        const hir_v = hirOf(_.follower); if (cls_id >= hir_v.classes.len) return null; const ext = hir_v.classes[cls_id].ext_expr;
        if (ext == NONE_ID) return null; const heritage = hir_v.skipTypeAssertions(ext);
        if (found := unsafe { _.follower.findClassNamedBy(heritage) }) { if (found != cls_id) return found; }
        return null;
    }
    fn consumeSteps(*_, count: u32): bool { if (_.steps_left < count) return false; _.steps_left -= count; return true; }
    fn mergeFlows(*_, move ways: StateFlowList): StateFlowList? {
        if (ways.len() < 2) return ways; let size: usize = 0; for (w of ways.slice()) size += w.state.size();
        const steps = @as(u32, @intCast(size / SIZE_OF_STEP));
        if (!_.consumeSteps(steps)) { freeStateFlowList(*ways); return null; }
        let out = StateFlowList{};
        for (w of ways.slice()) {
            let dup = false;
            for (ex of out.slice()) { if (ex.flow.eql(w.flow) && ex.state.eql(w.state)) { dup = true; break; } }
            if (!dup) out.push(StateFlow{ state: w.state.cloneState(), flow: w.flow.cloneFlow() });
        }
        freeStateFlowList(*ways); return out;
    }
    fn mergeValues(*_, move ways: StateValueList): StateValueList? {
        if (ways.len() < 2) return ways; let size: usize = 0; for (w of ways.slice()) size += w.state.size();
        const steps = @as(u32, @intCast(size / SIZE_OF_STEP));
        if (!_.consumeSteps(steps)) { freeStateValueList(*ways); return null; }
        let out = StateValueList{};
        for (w of ways.slice()) {
            let dup = false;
            for (ex of out.slice()) { if (ex.val.eql(w.val) && ex.state.eql(w.state)) { dup = true; break; } }
            if (!dup) out.push(StateValue{ state: w.state.cloneState(), val: w.val.cloneVal() });
        }
        freeStateValueList(*ways); return out;
    }
    fn mergeStates(*_, move ways: StateList): StateList? {
        if (ways.len() < 2) return ways; let size: usize = 0; for (w of ways.slice()) size += w.size();
        const steps = @as(u32, @intCast(size / SIZE_OF_STEP));
        if (!_.consumeSteps(steps)) { freeStateList(*ways); return null; }
        let out = StateList{};
        for (w of ways.slice()) {
            let dup = false;
            for (ex of out.slice()) { if (ex.eql(w)) { dup = true; break; } }
            if (!dup) out.push(w.cloneState());
        }
        freeStateList(*ways); return out;
    }
    fn limitBools(*_, move ways: StateBoolList): StateBoolList? {
        if (ways.len() <= MOST_STATES) return ways; let size: usize = 0; for (w of ways.slice()) size += w.state.size();
        const steps = @as(u32, @intCast(size / SIZE_OF_STEP));
        if (!_.consumeSteps(steps)) { freeStateBoolList(*ways); return null; }
        let out = StateBoolList{};
        for (w of ways.slice()) {
            let dup = false;
            for (ex of out.slice()) { if (ex.flag == w.flag && ex.state.eql(w.state)) { dup = true; break; } }
            if (!dup) out.push(StateBool{ state: w.state.cloneState(), flag: w.flag });
        }
        freeStateBoolList(*ways);
        if (out.len() > MOST_STATES) { freeStateBoolList(*out); return null; }
        return out;
    }
    fn limitStates(*_, move ways: StateList): StateList? {
        if (ways.len() <= MOST_STATES) return ways; const merged_opt = _.mergeStates(move ways); if (merged_opt == null) return null;
        let merged = merged_opt.?;
        if (merged.len() > MOST_STATES) { freeStateList(*merged); return null; }
        return merged;
    }
    fn limitStateValues(*_, move ways: StateValuesList): StateValuesList? {
        if (ways.len() <= MOST_STATES) return ways; let size: usize = 0; for (w of ways.slice()) size += w.state.size();
        const steps = @as(u32, @intCast(size / SIZE_OF_STEP));
        if (!_.consumeSteps(steps)) { freeStateValuesList(*ways); return null; }
        let out = StateValuesList{};
        for (w of ways.slice()) {
            let dup = false;
            for (ex of out.slice()) {
                if (ex.vals.len() == w.vals.len() && ex.state.eql(w.state)) {
                    let same = true; let i: usize = 0;
                    while (i < ex.vals.len()) : (i += 1) { if (!ex.vals.slice()[i].eql(w.vals.slice()[i])) { same = false; break; } }
                    if (same) { dup = true; break; }
                }
            }
            if (!dup) {
                let vs = List<Value>.withCapacity(w.vals.len()); for (v of w.vals.slice()) vs.push(v.cloneVal());
                out.push(StateValues{ state: w.state.cloneState(), vals: move vs });
            }
        }
        freeStateValuesList(*ways);
        if (out.len() > MOST_STATES) { freeStateValuesList(*out); return null; }
        return out;
    }
    fn limitStateFields(*_, move ways: StateFieldsList): StateFieldsList? {
        if (ways.len() <= MOST_STATES) return ways; let size: usize = 0; for (w of ways.slice()) size += w.state.size();
        const steps = @as(u32, @intCast(size / SIZE_OF_STEP));
        if (!_.consumeSteps(steps)) { freeStateFieldsList(*ways); return null; }
        let out = StateFieldsList{};
        for (w of ways.slice()) {
            let dup = false;
            for (ex of out.slice()) {
                if (ex.fields.len() == w.fields.len() && ex.state.eql(w.state)) {
                    let same = true; let i: usize = 0;
                    while (i < ex.fields.len()) : (i += 1) { if (!ex.fields.slice()[i].eql(w.fields.slice()[i])) { same = false; break; } }
                    if (same) { dup = true; break; }
                }
            }
            if (!dup) {
                let fs = List<ObjectField>.withCapacity(w.fields.len()); for (f of w.fields.slice()) fs.push(f.cloneField());
                out.push(StateFields{ state: w.state.cloneState(), fields: move fs });
            }
        }
        freeStateFieldsList(*ways);
        if (out.len() > MOST_STATES) { freeStateFieldsList(*out); return null; }
        return out;
    }
    fn setVariable(*_, state: *State, sym: SymbolId, val: Value) {
        if (!_.attempts.isEmpty()) { * = insertUniqueU32(*_.attempts.sliceMut()[_.attempts.len() - 1].variables, sym); }
        state.setVariable(sym, val.cloneVal());
    }
    fn setField(*_, state: *State, obj_idx: usize, key: []const u8, val: Value) { _.noteChange(obj_idx); state.setField(obj_idx, key, val.cloneVal()); }
    fn noteChange(*_, obj_idx: usize) {
        if (!_.attempts.isEmpty()) { * = insertUniqueUsize(*_.attempts.sliceMut()[_.attempts.len() - 1].objects, obj_idx); }
    }
    fn share(*_, state: *State, val: *const Value) {
        switch (val.*) { .Object id => _.noteChange(id), else => {}, }
        state.share(val);
    }
    fn runList(*_, state: State, statements: IdList): StateFlowList? {
        const hir_v = hirOf(_.follower); let running = StateList{}; running.push(state.cloneState()); let ended = StateFlowList{};
        for (stmt_id of hir_v.ids(statements)) {
            let next = StateFlowList{};
            for (st of running.slice()) {
                const ran_opt = _.run(st.cloneState(), stmt_id);
                if (ran_opt == null) { freeStateList(*running); freeStateFlowList(*ended); freeStateFlowList(*next); return null; }
                let ran = ran_opt.?;
                for (sf of ran.slice()) next.push(StateFlow{ state: sf.state.cloneState(), flow: sf.flow.cloneFlow() });
                freeStateFlowList(*ran);
            }
            freeStateList(*running); const merged_opt = _.mergeFlows(move next);
            if (merged_opt == null) { freeStateFlowList(*ended); return null; }
            let merged = merged_opt.?;
            if (merged.len() > MOST_STATES) { freeStateFlowList(*merged); freeStateFlowList(*ended); return null; }
            for (sf of merged.slice()) {
                switch (sf.flow) {
                    .Next => running.push(sf.state.cloneState()),
                    else => ended.push(StateFlow{ state: sf.state.cloneState(), flow: sf.flow.cloneFlow() }),
                }
            }
            freeStateFlowList(*merged);
        }
        for (st of running.slice()) ended.push(StateFlow{ state: st.cloneState(), flow: .Next }); freeStateList(*running);
        return ended;
    }
    fn run(*_, state: State, stmt_id: StmtId): StateFlowList? {
        if (!_.consumeSteps(1)) {  return null; }
        const hir_v = hirOf(_.follower);
        if (stmt_id >= hir_v.stmts.len) { let out = StateFlowList{}; out.push(StateFlow{ state: state.cloneState(), flow: .Next }); return out; }
        switch (hir_v.stmts[stmt_id].kind) {
            .Expr e => {
                const ways_opt = _.evaluate(state.cloneState(), e); if (ways_opt == null) return null; let ways = ways_opt.?;
                let out = StateFlowList.withCapacity(ways.len());
                for (sv of ways.slice()) out.push(StateFlow{ state: sv.state.cloneState(), flow: .Next }); freeStateValueList(*ways);
                return out;
            },
            .Directive e => {
                const ways_opt = _.evaluate(state.cloneState(), e); if (ways_opt == null) return null; let ways = ways_opt.?;
                let out = StateFlowList.withCapacity(ways.len());
                for (sv of ways.slice()) out.push(StateFlow{ state: sv.state.cloneState(), flow: .Next }); freeStateValueList(*ways);
                return out;
            },
            .Var decls => {
                let states = StateList{}; states.push(state.cloneState());
                for (decl_id of hir_v.ids(decls)) {
                    if (decl_id >= hir_v.var_decls.len) continue; const declared = hir_v.var_decls[decl_id];
                    const is_name = declared.pat < hir_v.pats.len && switch (hir_v.pats[declared.pat].kind) { .Ident => true, else => false };
                    if (declared.init_expr == NONE_ID) {
                        if (is_name) {
                            if (sym := _.declaredSymbol(declared.pat)) {
                                let ss = states.sliceMut(); let si: usize = 0;
                                while (si < ss.len) : (si += 1) { if (!ss[si].hasVariable(sym)) _.setVariable(*ss[si], sym, undefinedVal()); }
                            }
                        }
                        continue;
                    }
                    let bound_states = StateList{};
                    for (st of states.slice()) {
                        const ways_opt = if (is_name) _.evaluateMember(st.cloneState(), declared.init_expr) else _.evaluate(st.cloneState(), declared.init_expr);
                        if (ways_opt == null) { freeStateList(*states); freeStateList(*bound_states); return null; }
                        let ways = ways_opt.?;
                        for (sv of ways.slice()) {
                            if (declared.kind == .Using || declared.kind == .AwaitUsing) _.notePossibleThrow(&sv.state);
                            const b_opt = _.bind(sv.state.cloneState(), declared.pat, sv.val.cloneVal());
                            if (b_opt == null) { freeStateValueList(*ways); freeStateList(*states); freeStateList(*bound_states); return null; }
                            let bs = b_opt.?; for (bst of bs.slice()) bound_states.push(bst.cloneState()); freeStateList(*bs);
                        }
                        freeStateValueList(*ways);
                    }
                    freeStateList(*states); states = move bound_states;
                }
                let out = StateFlowList.withCapacity(states.len());
                for (st of states.slice()) out.push(StateFlow{ state: st.cloneState(), flow: .Next }); freeStateList(*states);
                return out;
            },
            .If data => {
                const dec_opt = _.decide(state.cloneState(), data.test_expr); if (dec_opt == null) return null; let decs = dec_opt.?;
                let ways = StateFlowList{};
                for (sb of decs.slice()) {
                    const branch = if (sb.flag) data.yes else data.no;
                    if (branch != NONE_ID) {
                        const ran_opt = _.run(sb.state.cloneState(), branch);
                        if (ran_opt == null) { freeStateBoolList(*decs); freeStateFlowList(*ways); return null; }
                        let ran = ran_opt.?;
                        for (sf of ran.slice()) ways.push(StateFlow{ state: sf.state.cloneState(), flow: sf.flow.cloneFlow() });
                        freeStateFlowList(*ran);
                    } else { ways.push(StateFlow{ state: sb.state.cloneState(), flow: .Next }); }
                }
                freeStateBoolList(*decs); return _.mergeFlows(move ways);
            },
            .Block stmts => return _.runList(state.cloneState(), stmts),
            .ForOf data => return _.runForOf(state.cloneState(), stmt_id, data),
            .ForIn data => {
                const ev_opt = _.evaluate(state.cloneState(), data.expr); if (ev_opt == null) return null; let evs = ev_opt.?;
                let ways = StateFlowList{};
                for (sv of evs.slice()) {
                    const is_unk = switch (sv.val) { .Unknown => true, else => false }; if (is_unk) _.notePossibleThrow(&sv.state);
                    const around = Loop.over(data.left, data.body); const ran_opt = _.runLoop(sv.state.cloneState(), stmt_id, around);
                    if (ran_opt == null) { freeStateValueList(*evs); freeStateFlowList(*ways); return null; }
                    let ran = ran_opt.?;
                    for (sf of ran.slice()) ways.push(StateFlow{ state: sf.state.cloneState(), flow: sf.flow.cloneFlow() });
                    freeStateFlowList(*ran);
                }
                freeStateValueList(*evs); return _.mergeFlows(move ways);
            },
            .For data => {
                let init_flows = StateFlowList{};
                if (data.init_stmt != NONE_ID) {
                    const ran_opt = _.run(state.cloneState(), data.init_stmt); if (ran_opt == null) return null;
                    init_flows = ran_opt.?;
                } else { init_flows.push(StateFlow{ state: state.cloneState(), flow: .Next }); }
                let ways = StateFlowList{};
                for (sf of init_flows.slice()) {
                    const around = Loop{ left: NONE_ID, test_expr: data.test_expr, update: data.update, body: data.body };
                    const ran_opt = _.runLoop(sf.state.cloneState(), stmt_id, around);
                    if (ran_opt == null) { freeStateFlowList(*init_flows); freeStateFlowList(*ways); return null; }
                    let ran = ran_opt.?;
                    for (r of ran.slice()) ways.push(StateFlow{ state: r.state.cloneState(), flow: r.flow.cloneFlow() });
                    freeStateFlowList(*ran);
                }
                freeStateFlowList(*init_flows); return _.mergeFlows(move ways);
            },
            .While data => {
                const around = Loop{ left: NONE_ID, test_expr: data.test_expr, update: NONE_ID, body: data.body };
                return _.runLoop(state.cloneState(), stmt_id, around);
            },
            .DoWhile data => {
                const around = Loop{ left: NONE_ID, test_expr: data.test_expr, update: NONE_ID, body: data.body };
                const first_opt = _.run(state.cloneState(), data.body); if (first_opt == null) return null; let first = first_opt.?;
                let ways = StateFlowList{};
                for (sf of first.slice()) {
                    switch (sf.flow) {
                        .Next => {
                            const ran_opt = _.runLoop(sf.state.cloneState(), stmt_id, around);
                            if (ran_opt == null) { freeStateFlowList(*first); freeStateFlowList(*ways); return null; }
                            let ran = ran_opt.?;
                            for (r of ran.slice()) ways.push(StateFlow{ state: r.state.cloneState(), flow: r.flow.cloneFlow() });
                            freeStateFlowList(*ran);
                        },
                        .Continue => {
                            const ran_opt = _.runLoop(sf.state.cloneState(), stmt_id, around);
                            if (ran_opt == null) { freeStateFlowList(*first); freeStateFlowList(*ways); return null; }
                            let ran = ran_opt.?;
                            for (r of ran.slice()) ways.push(StateFlow{ state: r.state.cloneState(), flow: r.flow.cloneFlow() });
                            freeStateFlowList(*ran);
                        },
                        .Break => ways.push(StateFlow{ state: sf.state.cloneState(), flow: .Next }),
                        .Return v => ways.push(StateFlow{ state: sf.state.cloneState(), flow: Flow{ Return: v.cloneVal() } }),
                    }
                }
                freeStateFlowList(*first); return _.mergeFlows(move ways);
            },
            .Switch data => return _.runSwitch(state.cloneState(), data.expr, data.cases),
            .Try data => {
                if (data.finalizer == NONE_ID) return _.runCaught(state.cloneState(), data.block, data.param, data.handler);
                _.may_throw = true; const follows_throws = _.throws.areFollowed(); if (follows_throws) _.beginAttempt(&state);
                const ways_opt = _.runCaught(state.cloneState(), data.block, data.param, data.handler);
                let thrown = if (follows_throws) _.endAttempt(true) else StateList{};
                if (ways_opt == null) { freeStateList(*thrown); return null; }
                let ways = ways_opt.?; let ends = StateFlowList{};
                for (sf of ways.slice()) {
                    const fin_opt = _.run(sf.state.cloneState(), data.finalizer);
                    if (fin_opt == null) { freeStateFlowList(*ways); freeStateList(*thrown); freeStateFlowList(*ends); return null; }
                    let fins = fin_opt.?;
                    for (last of fins.slice()) {
                        const fl = switch (last.flow) { .Next => sf.flow.cloneFlow(), else => last.flow.cloneFlow() };
                        ends.push(StateFlow{ state: last.state.cloneState(), flow: move fl });
                    }
                    freeStateFlowList(*fins);
                }
                freeStateFlowList(*ways); const merged_thrown_opt = _.mergeStates(move thrown);
                if (merged_thrown_opt == null) { freeStateFlowList(*ends); return null; }
                let merged_thrown = merged_thrown_opt.?;
                for (st of merged_thrown.slice()) {
                    const fin_opt = _.run(st.cloneState(), data.finalizer);
                    if (fin_opt == null) { freeStateList(*merged_thrown); freeStateFlowList(*ends); return null; }
                    let fins = fin_opt.?;
                    for (last of fins.slice()) {
                        switch (last.flow) {
                            .Next => {
                                if (!_.noteThrow(last.state.cloneState())) {
                                    freeStateFlowList(*fins); freeStateList(*merged_thrown); freeStateFlowList(*ends); return null;
                                }
                            }, else => ends.push(StateFlow{ state: last.state.cloneState(), flow: last.flow.cloneFlow() }),
                        }
                    }
                    freeStateFlowList(*fins);
                }
                freeStateList(*merged_thrown); return _.mergeFlows(move ends);
            },
            .Throw thrown_e => {
                const ev_opt = _.evaluate(state.cloneState(), thrown_e); if (ev_opt == null) return null; let evs = ev_opt.?;
                for (sv of evs.slice()) {
                    _.escape(&sv.state, &sv.val);
                    if (!_.noteThrow(sv.state.cloneState())) { freeStateValueList(*evs); return null; }
                }
                freeStateValueList(*evs); return StateFlowList{};
            },
            .Return val_e => {
                if (val_e == NONE_ID) {
                    let out = StateFlowList{}; out.push(StateFlow{ state: state.cloneState(), flow: Flow{ Return: undefinedVal() } }); return out;
                }
                const ev_opt = _.evaluate(state.cloneState(), val_e); if (ev_opt == null) return null; let evs = ev_opt.?;
                let out = StateFlowList.withCapacity(evs.len());
                for (sv of evs.slice()) out.push(StateFlow{ state: sv.state.cloneState(), flow: Flow{ Return: sv.val.cloneVal() } });
                freeStateValueList(*evs); return out;
            },
            .Class cid => {
                const cls_opt = _.runClass(state.cloneState(), cid); if (cls_opt == null) return null; let cs = cls_opt.?;
                let out = StateFlowList.withCapacity(cs.len());
                for (st of cs.slice()) out.push(StateFlow{ state: st.cloneState(), flow: .Next }); freeStateList(*cs); return out;
            },
            .Break label => {
                if (label != 0) {  return null; }
                let out = StateFlowList{}; out.push(StateFlow{ state: state.cloneState(), flow: .Break }); return out;
            },
            .Continue label => {
                if (label != 0) {  return null; }
                let out = StateFlowList{}; out.push(StateFlow{ state: state.cloneState(), flow: .Continue }); return out;
            },
            .ExportDefault val_e => {
                const ev_opt = _.evaluate(state.cloneState(), val_e); if (ev_opt == null) return null; let evs = ev_opt.?;
                let out = StateFlowList.withCapacity(evs.len());
                for (sv of evs.slice()) { _.escape(&sv.state, &sv.val); out.push(StateFlow{ state: sv.state.cloneState(), flow: .Next }); }
                freeStateValueList(*evs); return out;
            },
            .ExportAssign val_e => {
                const ev_opt = _.evaluate(state.cloneState(), val_e); if (ev_opt == null) return null; let evs = ev_opt.?;
                let out = StateFlowList.withCapacity(evs.len());
                for (sv of evs.slice()) { _.escape(&sv.state, &sv.val); out.push(StateFlow{ state: sv.state.cloneState(), flow: .Next }); }
                freeStateValueList(*evs); return out;
            },
            .Labeled => {  return null; },
            .With => {  return null; },
            .Module => {  return null; },
            .Other => { let out = StateFlowList{}; out.push(StateFlow{ state: state.cloneState(), flow: .Next }); return out; },
        }
    }
    fn runCaught(*_, state: State, block: StmtId, param: VarDeclId, handler: StmtId): StateFlowList? {
        const hir_v = hirOf(_.follower); if (_.throws.areFollowed() && handler == NONE_ID) return _.run(state.cloneState(), block);
        _.beginAttempt(&state); const ways_opt = _.run(state.cloneState(), block); let thrown = _.endAttempt(handler != NONE_ID);
        if (ways_opt == null) { freeStateList(*thrown); return null; }
        let ways = ways_opt.?;
        if (handler != NONE_ID) {
            const merged_opt = _.mergeStates(move thrown);
            if (merged_opt == null) { freeStateFlowList(*ways); return null; }
            let merged = merged_opt.?;
            for (st of merged.slice()) {
                let bound_states = StateList{};
                if (param != NONE_ID && param < hir_v.var_decls.len) {
                    const b_opt = _.bind(st.cloneState(), hir_v.var_decls[param].pat, .Unknown);
                    if (b_opt == null) { freeStateList(*merged); freeStateFlowList(*ways); return null; }
                    bound_states = b_opt.?;
                } else { bound_states.push(st.cloneState()); }
                for (bst of bound_states.slice()) {
                    const h_opt = _.run(bst.cloneState(), handler);
                    if (h_opt == null) { freeStateList(*bound_states); freeStateList(*merged); freeStateFlowList(*ways); return null; }
                    let hs = h_opt.?;
                    for (sf of hs.slice()) ways.push(StateFlow{ state: sf.state.cloneState(), flow: sf.flow.cloneFlow() });
                    freeStateFlowList(*hs);
                }
                freeStateList(*bound_states);
            }
            freeStateList(*merged);
        } else { freeStateList(*thrown); }
        return _.mergeFlows(move ways);
    }
    fn beginAttempt(*_, state: *const State) { _.attempts.push(Attempt{ before: state.cloneState(), has_calls: false }); }
    fn notePossibleThrow(*_, state: *const State) {
        if (_.attempts.isEmpty()) return; _.may_throw = true; const last_idx = _.attempts.len() - 1;
        if (!_.throws.areFollowed() || _.attempts.slice()[last_idx].has_calls) return;
        _.attempts.sliceMut()[last_idx].thrown.push(state.cloneState());
        if (_.attempts.slice()[last_idx].thrown.len() > 2 * MOST_STATES) {
            let taken = StateList{}; for (st of _.attempts.slice()[last_idx].thrown.slice()) taken.push(st.cloneState());
            freeStateList(*_.attempts.sliceMut()[last_idx].thrown);
            if (limited := _.limitStates(move taken)) {
                _.attempts.sliceMut()[last_idx].thrown = move limited;
            } else { _.attempts.sliceMut()[last_idx].has_calls = true; }
        }
    }
    fn isPlainValue(val: *const Value): bool {
        return switch (val.*) {
            .Held h => switch (h) {
                .Primitive c => switch (c) { .BigInt => false, else => true },
                .Text => true, .Url => true, .Resolved => true,
            },
            .EnvironmentVariable => true, .OfEnvironment => true,
            else => false,
        };
    }
    fn noteConversion(*_, state: *const State, vals: []const Value) {
        for (v of vals) { if (!_.isPlainValue(&v)) { _.notePossibleThrow(state); return; } }
    }
    fn noteMemberRead(*_, state: *const State, obj: *const Value, is_optional: bool) {
        const is_safe = switch (obj.*) {
            .Object => true, .Function => true, .Environment => true,
            .EnvironmentVariable => is_optional,
            .Held h => switch (h) {
                .Primitive c => switch (c) { .Undefined => is_optional, .Null => is_optional, else => true },
                else => true,
            }, else => false,
        }; if (!is_safe) _.notePossibleThrow(state);
    }
    fn noteThrow(*_, state: State): bool {
        if (_.attempts.isEmpty()) {  return true; }
        const last_idx = _.attempts.len() - 1; _.attempts.sliceMut()[last_idx].thrown.push(state.cloneState());
        if (_.attempts.slice()[last_idx].thrown.len() > 2 * MOST_STATES) {
            let taken = StateList{}; for (st of _.attempts.slice()[last_idx].thrown.slice()) taken.push(st.cloneState());
            freeStateList(*_.attempts.sliceMut()[last_idx].thrown); const limited_opt = _.limitStates(move taken);
            if (limited_opt == null) return false; _.attempts.sliceMut()[last_idx].thrown = limited_opt.?;
        }
        return true;
    }
    fn endAttempt(*_, is_caught: bool): StateList {
        let out = StateList{}; const att_opt = _.attempts.pop(); if (att_opt == null) return out; let attempt = att_opt.?;
        for (st of attempt.thrown.slice()) out.push(st.cloneState());
        if (attempt.has_calls && is_caught) {
            let st = attempt.before.cloneState(); for (sym of attempt.variables.slice()) st.setVariable(sym, .Unknown);
            const count = st.objects.len();
            for (obj_idx of attempt.objects.slice()) { if (obj_idx < count) { const v = Value{ Object: obj_idx }; st.share(&v); } }
            let kept = List<ConstTruth>{};
            for (ct of st.constants.slice()) { if (!containsU32(attempt.variables.slice(), ct.symbol)) kept.push(ct); }
            st.constants.clear(); st.constants.extendSlice(kept.slice()); out.push(st.cloneState());
        }
        if (!_.attempts.isEmpty()) {
            let around = &_.attempts.sliceMut()[_.attempts.len() - 1];
            for (sym of attempt.variables.slice()) * = insertUniqueU32(*around.variables, sym);
            for (obj_idx of attempt.objects.slice()) * = insertUniqueUsize(*around.objects, obj_idx);
            if (attempt.has_calls && !is_caught) around.has_calls = true;
        }
        attempt.~init(); return out;
    }
    fn runForOf(*_, state: State, stmt_id: StmtId, data: ForOfData): StateFlowList? {
        const ev_opt = _.evaluate(state.cloneState(), data.expr); if (ev_opt == null) return null; let evs = ev_opt.?;
        let ends = StateFlowList{};
        for (sv of evs.slice()) {
            let cur_state = sv.state.cloneState(); let is_known_list = false; let list_id: usize = 0;
            if (!data.is_await) {
                switch (sv.val) {
                    .Object id => {
                        if (id < cur_state.objects.len() && cur_state.objects.slice()[id].form.eql(.List)) { is_known_list = true; list_id = id; }
                    }, else => {},
                }
            }
            if (!is_known_list) {
                _.notePossibleThrow(&cur_state); const around = Loop.over(data.left, data.body);
                const ran_opt = _.runLoop(cur_state.cloneState(), stmt_id, around);
                if (ran_opt == null) { freeStateValueList(*evs); freeStateFlowList(*ends); return null; }
                let ran = ran_opt.?;
                for (sf of ran.slice()) ends.push(StateFlow{ state: sf.state.cloneState(), flow: sf.flow.cloneFlow() });
                freeStateFlowList(*ran); continue;
            }
            cur_state.markRead(list_id); let items = List<Value>{};
            for (f of cur_state.objects.slice()[list_id].fields.slice()) items.push(f.val.cloneVal()); let running = StateList{};
            running.push(cur_state.cloneState());
            for (item of items.slice()) {
                let after = StateList{};
                for (st of running.slice()) {
                    const bl_opt = _.bindLeft(st.cloneState(), data.left, item.cloneVal());
                    if (bl_opt == null) { freeValueList(*items); freeStateList(*running); freeStateList(*after); freeStateValueList(*evs); freeStateFlowList(*ends); return null; }
                    let bls = bl_opt.?;
                    for (bst of bls.slice()) {
                        const ran_opt = _.run(bst.cloneState(), data.body);
                        if (ran_opt == null) { freeStateList(*bls); freeValueList(*items); freeStateList(*running); freeStateList(*after); freeStateValueList(*evs); freeStateFlowList(*ends); return null; }
                        let ran = ran_opt.?;
                        for (sf of ran.slice()) {
                            switch (sf.flow) {
                                .Next => after.push(sf.state.cloneState()),
                                .Continue => after.push(sf.state.cloneState()),
                                .Break => ends.push(StateFlow{ state: sf.state.cloneState(), flow: .Next }),
                                .Return v => ends.push(StateFlow{ state: sf.state.cloneState(), flow: Flow{ Return: v.cloneVal() } }),
                            }
                        }
                        freeStateFlowList(*ran);
                    }
                    freeStateList(*bls);
                }
                freeStateList(*running); const merged_opt = _.mergeStates(move after);
                if (merged_opt == null) { freeValueList(*items); freeStateValueList(*evs); freeStateFlowList(*ends); return null; }
                let merged = merged_opt.?;
                if (merged.len() > MOST_STATES) { freeStateList(*merged); freeValueList(*items); freeStateValueList(*evs); freeStateFlowList(*ends); return null; }
                running = move merged;
            }
            freeValueList(*items); for (st of running.slice()) ends.push(StateFlow{ state: st.cloneState(), flow: .Next });
            freeStateList(*running);
        }
        freeStateValueList(*evs); return _.mergeFlows(move ends);
    }
    fn bindLeft(*_, state: State, left: StmtId, val: Value): StateList? {
        const hir_v = hirOf(_.follower);
        if (left >= hir_v.stmts.len) {   return null; }
        switch (hir_v.stmts[left].kind) {
            .Var decls => {
                const ids = hir_v.ids(decls);
                if (ids.len == 0 || ids[0] >= hir_v.var_decls.len) {   return null; }
                return _.bind(state.cloneState(), hir_v.var_decls[ids[0]].pat, val.cloneVal());
            },
            .Expr target => return _.store(state.cloneState(), target, val.cloneVal()),
            else => {   return null; },
        }
    }
    fn runLoop(*_, state: State, stmt_id: StmtId, around: Loop): StateFlowList? {
        const hir_v = hirOf(_.follower); const first_call = _.calls.len(); let met = StateList{}; let pending = StateList{};
        pending.push(state.cloneState()); let ends = StateFlowList{}; let round: usize = 0;
        while (true) : (round += 1) {
            if (round == MOST_ROUNDS) {
                if (stmt_id < hir_v.stmts.len) _.loops.push(SpanRange{ start: hir_v.stmts[stmt_id].start, end: hir_v.stmts[stmt_id].end });
                let ci = first_call; while (ci < _.calls.len()) : (ci += 1) * = insertUniqueU32(*_.escaped, _.calls.slice()[ci]);
                for (st of pending.slice()) ends.push(StateFlow{ state: st.cloneState(), flow: .Next }); break;
            }
            let entered = StateList{};
            for (st of pending.slice()) {
                let already = false;
                for (m of met.slice()) { if (m.eql(st)) { already = true; break; } }
                if (already) continue; met.push(st.cloneState());
                if (around.left != NONE_ID) {
                    ends.push(StateFlow{ state: st.cloneState(), flow: .Next });
                    const bl_opt = _.bindLeft(st.cloneState(), around.left, .Unknown);
                    if (bl_opt == null) { freeStateList(*met); freeStateList(*pending); freeStateList(*entered); freeStateFlowList(*ends); return null; }
                    let bls = bl_opt.?; for (bst of bls.slice()) entered.push(bst.cloneState()); freeStateList(*bls);
                } else if (around.test_expr != NONE_ID) {
                    const dec_opt = _.decide(st.cloneState(), around.test_expr);
                    if (dec_opt == null) { freeStateList(*met); freeStateList(*pending); freeStateList(*entered); freeStateFlowList(*ends); return null; }
                    let decs = dec_opt.?;
                    for (sb of decs.slice()) {
                        if (sb.flag) entered.push(sb.state.cloneState())
                        else ends.push(StateFlow{ state: sb.state.cloneState(), flow: .Next });
                    }
                    freeStateBoolList(*decs);
                } else { entered.push(st.cloneState()); }
            }
            freeStateList(*pending); let after = StateList{};
            for (st of entered.slice()) {
                const ran_opt = _.run(st.cloneState(), around.body);
                if (ran_opt == null) { freeStateList(*met); freeStateList(*entered); freeStateList(*after); freeStateFlowList(*ends); return null; }
                let ran = ran_opt.?;
                for (sf of ran.slice()) {
                    switch (sf.flow) {
                        .Next => {
                            if (around.update != NONE_ID) {
                                const upd_opt = _.evaluate(sf.state.cloneState(), around.update);
                                if (upd_opt == null) { freeStateFlowList(*ran); freeStateList(*met); freeStateList(*entered); freeStateList(*after); freeStateFlowList(*ends); return null; }
                                let upds = upd_opt.?; for (sv of upds.slice()) after.push(sv.state.cloneState());
                                freeStateValueList(*upds);
                            } else { after.push(sf.state.cloneState()); }
                        },
                        .Continue => {
                            if (around.update != NONE_ID) {
                                const upd_opt = _.evaluate(sf.state.cloneState(), around.update);
                                if (upd_opt == null) { freeStateFlowList(*ran); freeStateList(*met); freeStateList(*entered); freeStateList(*after); freeStateFlowList(*ends); return null; }
                                let upds = upd_opt.?; for (sv of upds.slice()) after.push(sv.state.cloneState());
                                freeStateValueList(*upds);
                            } else { after.push(sf.state.cloneState()); }
                        },
                        .Break => ends.push(StateFlow{ state: sf.state.cloneState(), flow: .Next }),
                        .Return v => ends.push(StateFlow{ state: sf.state.cloneState(), flow: Flow{ Return: v.cloneVal() } }),
                    }
                }
                freeStateFlowList(*ran);
            }
            freeStateList(*entered); const merged_p_opt = _.mergeStates(move after);
            if (merged_p_opt == null) { freeStateList(*met); freeStateFlowList(*ends); return null; }
            pending = merged_p_opt.?;
            let ends_copy = StateFlowList.withCapacity(ends.len()); for (ef of ends.slice()) ends_copy.push(StateFlow{ state: ef.state.cloneState(), flow: ef.flow.cloneFlow() }); freeStateFlowList(*ends); const merged_e_opt = _.mergeFlows(move ends_copy);
            if (merged_e_opt == null) { freeStateList(*met); freeStateList(*pending); return null; }
            ends = merged_e_opt.?; if (pending.isEmpty()) break;
            if (pending.len() + ends.len() > MOST_STATES) { freeStateList(*met); freeStateList(*pending); freeStateFlowList(*ends); return null; }
        }
        freeStateList(*met); freeStateList(*pending); return ends;
    }
    fn runSwitch(*_, state: State, expr: ExprId, cases: IdList): StateFlowList? {
        const hir_v = hirOf(_.follower); const ev_opt = _.evaluate(state.cloneState(), expr); if (ev_opt == null) return null;
        let evs = ev_opt.?; let ends = StateFlowList{}; const case_ids = hir_v.ids(cases);
        for (sv of evs.slice()) {
            let testing = StateList{}; testing.push(sv.state.cloneState()); let entered = List<StatePlace>{}; let place: usize = 0;
            let default_place: usize? = null;
            while (place < case_ids.len) : (place += 1) {
                const cid = case_ids[place]; if (cid >= hir_v.cases.len) continue; const test_e = hir_v.cases[cid].test_expr;
                if (test_e == NONE_ID) { default_place = place; continue; }
                let after = StateList{};
                for (st of testing.slice()) {
                    const tev_opt = _.evaluate(st.cloneState(), test_e);
                    if (tev_opt == null) {
                        freeStateList(*testing); freeStateList(*after);
                        let es = entered.sliceMut(); let ei: usize = 0; while (ei < es.len) : (ei += 1) es[ei].~init();
                        freeStateValueList(*evs); freeStateFlowList(*ends); return null;
                    }
                    let tevs = tev_opt.?;
                    for (tsv of tevs.slice()) {
                        let cmp = _.compare(tsv.state.cloneState(), &sv.val, &tsv.val);
                        for (sb of cmp.slice()) {
                            if (sb.flag) entered.push(StatePlace{ state: sb.state.cloneState(), place: place })
                            else after.push(sb.state.cloneState());
                        }
                        freeStateBoolList(*cmp);
                    }
                    freeStateValueList(*tevs);
                }
                freeStateList(*testing); testing = move after;
            }
            if (dp := default_place) {
                for (st of testing.slice()) entered.push(StatePlace{ state: st.cloneState(), place: dp });
            } else { for (st of testing.slice()) ends.push(StateFlow{ state: st.cloneState(), flow: .Next }); }
            freeStateList(*testing);
            for (ent of entered.slice()) {
                let running = StateList{}; running.push(ent.state.cloneState()); let p = ent.place;
                while (p < case_ids.len) : (p += 1) {
                    const cid = case_ids[p]; if (cid >= hir_v.cases.len) continue; let after = StateList{};
                    for (st of running.slice()) {
                        const ran_opt = _.runList(st.cloneState(), hir_v.cases[cid].body);
                        if (ran_opt == null) {
                            freeStateList(*running); freeStateList(*after);
                            let es = entered.sliceMut(); let ei: usize = 0; while (ei < es.len) : (ei += 1) es[ei].~init();
                            freeStateValueList(*evs); freeStateFlowList(*ends); return null;
                        }
                        let ran = ran_opt.?;
                        for (sf of ran.slice()) {
                            switch (sf.flow) {
                                .Next => after.push(sf.state.cloneState()),
                                .Break => ends.push(StateFlow{ state: sf.state.cloneState(), flow: .Next }),
                                else => ends.push(StateFlow{ state: sf.state.cloneState(), flow: sf.flow.cloneFlow() }),
                            }
                        }
                        freeStateFlowList(*ran);
                    }
                    freeStateList(*running); running = move after;
                }
                for (st of running.slice()) ends.push(StateFlow{ state: st.cloneState(), flow: .Next }); freeStateList(*running);
            }
            let es = entered.sliceMut(); let ei: usize = 0; while (ei < es.len) : (ei += 1) es[ei].~init();
        }
        freeStateValueList(*evs); return _.mergeFlows(move ends);
    }
    fn writtenTextOf(val: *const Value): ByteBuf? {
        const atoms_v = atomsOf(_.follower);
        switch (val.*) {
            .Held h => {
                switch (h) {
                    .Text t => { if (!t.has_end && t.origin == .Written) return t.start.cloneBuf(); return null; },
                    .Primitive c => {
                        switch (c) { .String a => return ByteBuf.fromSlice(atoms_v.bytes(a)), else => return null, }
                    }, else => return null,
                }
            }, else => return null,
        }
    }
    fn compareEnvVar(*_, state: State, name: Atom, other: *const Value): StateBoolList {
        let st = state.cloneState(); let out = StateBoolList{}; const env_idx = st.ensureEnvVar(name);
        if (txt := _.writtenTextOf(other)) {
            const env_var = &st.environment.slice()[env_idx].env_var;
            switch (env_var.known) {
                .Equals known => {
                    const is_eq = bytesEql(known.slice(), txt.slice()); out.push(StateBool{ state: st.cloneState(), flag: is_eq });
                    return out;
                }, else => {},
            }
            const known_contradicts = switch (env_var.known) {
                .Truthy => txt.isEmpty(),
                .Falsy => !txt.isEmpty(),
                else => false,
            };
            if (env_var.differsContains(txt.slice()) || known_contradicts) { out.push(StateBool{ state: st.cloneState(), flag: false }); return out; }
            let equal_st = st.cloneState(); const eq_idx = equal_st.ensureEnvVar(name);
            equal_st.environment.sliceMut()[eq_idx].env_var.known.deinit();
            equal_st.environment.sliceMut()[eq_idx].env_var.known = Known{ Equals: txt.cloneBuf() };
            st.environment.sliceMut()[env_idx].env_var.differs.push(txt.cloneBuf());
            out.push(StateBool{ state: move equal_st, flag: true }); out.push(StateBool{ state: st.cloneState(), flag: false });
            return out;
        }
        const is_prim = switch (other.*) { .Held h => switch (h) { .Primitive => true, else => false }, else => false };
        if (is_prim) {
            const undef = undefinedVal();
            if (!other.eql(undef)) { out.push(StateBool{ state: st.cloneState(), flag: false }); return out; }
            const env_var = &st.environment.slice()[env_idx].env_var;
            switch (env_var.known) {
                .Equals => { out.push(StateBool{ state: st.cloneState(), flag: false }); return out; },
                .Truthy => { out.push(StateBool{ state: st.cloneState(), flag: false }); return out; },
                else => {
                    out.push(StateBool{ state: st.cloneState(), flag: true });
                    out.push(StateBool{ state: st.cloneState(), flag: false }); return out;
                },
            }
        }
        out.push(StateBool{ state: st.cloneState(), flag: true }); out.push(StateBool{ state: st.cloneState(), flag: false });
        return out;
    }
    fn compare(*_, state: State, left: *const Value, right: *const Value): StateBoolList {
        switch (left.*) { .EnvironmentVariable name => return _.compareEnvVar(state.cloneState(), name, right), else => {}, }
        switch (right.*) { .EnvironmentVariable name => return _.compareEnvVar(state.cloneState(), name, left), else => {}, }
        let out = StateBoolList{};
        switch (left.*) {
            .Held lh => {
                switch (lh) {
                    .Primitive lc => {
                        switch (right.*) {
                            .Held rh => {
                                switch (rh) {
                                    .Primitive rc => { out.push(StateBool{ state: state.cloneState(), flag: lc.eql(rc) }); return out; },
                                    else => {},
                                }
                            }, else => {},
                        }
                    }, else => {},
                }
            }, else => {},
        }
        if (lt := _.writtenTextOf(left)) {
            if (rt := _.writtenTextOf(right)) {
                const eq = bytesEql(lt.slice(), rt.slice()); out.push(StateBool{ state: state.cloneState(), flag: eq }); return out;
            }
        }
        out.push(StateBool{ state: state.cloneState(), flag: true }); out.push(StateBool{ state: state.cloneState(), flag: false });
        return out;
    }
    fn isMissingVal(val: *const Value): bool {
        return switch (val.*) {
            .Held h => switch (h) {
                .Primitive c => switch (c) { .Undefined => true, .Null => true, else => false },
                else => false,
            }, else => false,
        };
    }
    fn nonStringPrimKind(val: *const Value): u8? {
        return switch (val.*) {
            .Held h => switch (h) { .Primitive c => switch (c) { .String => null, else => c.discr() }, else => null, },
            else => null,
        };
    }
    fn compareLoosely(*_, state: State, left: *const Value, right: *const Value): StateBoolList {
        let out = StateBoolList{}; const lm = _.isMissingVal(left); const rm = _.isMissingVal(right);
        if (lm && rm) { out.push(StateBool{ state: state.cloneState(), flag: true }); return out; }
        const l_env = switch (left.*) { .EnvironmentVariable => true, else => false };
        const r_env = switch (right.*) { .EnvironmentVariable => true, else => false };
        if (l_env && rm) { const u = undefinedVal(); return _.compare(state.cloneState(), left, &u); }
        if (r_env && lm) { const u = undefinedVal(); return _.compare(state.cloneState(), right, &u); }
        if (lm || rm) return _.compare(state.cloneState(), left, right);
        const l_ep = l_env || switch (left.*) { .Held h => switch (h) { .Primitive => true, else => false }, else => false };
        const r_ep = r_env || switch (right.*) { .Held h => switch (h) { .Primitive => true, else => false }, else => false };
        if (l_ep && r_ep) {
            const lk = _.nonStringPrimKind(left); const rk = _.nonStringPrimKind(right);
            let same_k = (rk == null); if (a := lk) { same_k = false; if (b := rk) { same_k = (a == b); } }
            if (!same_k) {
                out.push(StateBool{ state: state.cloneState(), flag: true });
                out.push(StateBool{ state: state.cloneState(), flag: false }); return out;
            }
        }
        return _.compare(state.cloneState(), left, right);
    }
    fn decide(*_, state: State, raw_test: ExprId): StateBoolList? {
        const hir_v = hirOf(_.follower); const bound_v = boundOf(_.follower); const test_e = hir_v.skipTypeAssertions(raw_test);
        if (test_e >= hir_v.exprs.len) {
            let out = StateBoolList{}; out.push(StateBool{ state: state.cloneState(), flag: true }); out.push(StateBool{ state: state.cloneState(), flag: false }); return out;
        }
        switch (hir_v.exprs[test_e].kind) {
            .Unary u => {
                if (u.op == .Not) {
                    const inner_opt = _.decide(state.cloneState(), u.operand); if (inner_opt == null) return null;
                    let inner = inner_opt.?; let out = StateBoolList{}; out.ensureCap(inner.len());
                    for (sb of inner.slice()) out.push(StateBool{ state: sb.state.cloneState(), flag: !sb.flag });
                    freeStateBoolList(*inner); return out;
                }
            },
            .Binary b => {
                if (b.op == .And || b.op == .Or) {
                    const left_opt = _.decide(state.cloneState(), b.left); if (left_opt == null) return null; let lefts = left_opt.?;
                    let ways = StateBoolList{};
                    for (sb of lefts.slice()) {
                        if (sb.flag == (b.op == .And)) {
                            const right_opt = _.decide(sb.state.cloneState(), b.right);
                            if (right_opt == null) { freeStateBoolList(*lefts); freeStateBoolList(*ways); return null; }
                            let rights = right_opt.?;
                            for (rb of rights.slice()) ways.push(StateBool{ state: rb.state.cloneState(), flag: rb.flag });
                            freeStateBoolList(*rights);
                        } else { ways.push(StateBool{ state: sb.state.cloneState(), flag: sb.flag }); }
                    }
                    freeStateBoolList(*lefts); return _.limitBools(move ways);
                }
                if (b.op == .EqEqEq || b.op == .NotEqEq || b.op == .EqEq || b.op == .NotEq) {
                    const is_neg = b.op == .NotEqEq || b.op == .NotEq; const is_loose = b.op == .EqEq || b.op == .NotEq;
                    const l_opt = _.evaluate(state.cloneState(), b.left); if (l_opt == null) return null; let ls = l_opt.?;
                    let ways = StateBoolList{};
                    for (lv of ls.slice()) {
                        const r_opt = _.evaluate(lv.state.cloneState(), b.right);
                        if (r_opt == null) { freeStateValueList(*ls); freeStateBoolList(*ways); return null; }
                        let rs = r_opt.?;
                        for (rv of rs.slice()) {
                            _.noteOperation(&rv.state, b.op, &lv.val, &rv.val);
                            let cmp = if (is_loose) _.compareLoosely(rv.state.cloneState(), &lv.val, &rv.val) else _.compare(rv.state.cloneState(), &lv.val, &rv.val);
                            for (cb of cmp.slice()) ways.push(StateBool{ state: cb.state.cloneState(), flag: cb.flag != is_neg });
                            freeStateBoolList(*cmp);
                        }
                        freeStateValueList(*rs);
                    }
                    freeStateValueList(*ls); return ways;
                }
            }, else => {},
        }
        const ev_opt = _.evaluate(state.cloneState(), test_e); if (ev_opt == null) return null; let evs = ev_opt.?;
        let ways = StateBoolList{}; let const_sym: SymbolId? = null;
        const is_ident = switch (hir_v.exprs[test_e].kind) { .Ident => true, else => false };
        if (is_ident) {
            switch (bound_v.binding(test_e)) {
                .Symbol sym => { if (bound_v.bindingKind(sym) == .Const) const_sym = sym; },
                .Free => {},
            }
        }
        for (sv of evs.slice()) {
            let ts = _.findTruth(sv.state.cloneState(), &sv.val, const_sym);
            for (sb of ts.slice()) ways.push(StateBool{ state: sb.state.cloneState(), flag: sb.flag }); freeStateBoolList(*ts);
        }
        freeStateValueList(*evs); return ways;
    }
    fn findTruth(*_, state: State, val: *const Value, constant_sym: SymbolId?): StateBoolList {
        let st = state.cloneState(); let out = StateBoolList{}; let truth: bool? = null;
        switch (val.*) {
            .Held h => {
                switch (h) {
                    .Text t => { if (!t.has_end) truth = !t.start.isEmpty() else if (!t.start.isEmpty()) truth = true; },
                    .Primitive c => {
                        switch (c) {
                            .Undefined => { truth = false; },
                            .Null => { truth = false; },
                            .Boolean b => { truth = b; },
                            .Number num => { truth = (num != 0.0 && !std.math.isNan(num)); },
                            .String a => { truth = atomsOf(_.follower).bytes(a).len > 0; },
                            .BigInt => {},
                        }
                    },
                    .Url => { truth = true; },
                    .Resolved => { truth = true; },
                }
            },
            .Object => { truth = true; },
            .Function => { truth = true; },
            .Class => { truth = true; },
            .Environment => { truth = true; },
            .EnvironmentVariable name => {
                const env_idx = st.ensureEnvVar(name);
                switch (st.environment.slice()[env_idx].env_var.known) {
                    .Nothing => {
                        let set_st = st.cloneState(); const s_idx = set_st.ensureEnvVar(name);
                        set_st.environment.sliceMut()[s_idx].env_var.known = .Truthy;
                        st.environment.sliceMut()[env_idx].env_var.known = .Falsy;
                        out.push(StateBool{ state: move set_st, flag: true });
                        out.push(StateBool{ state: st.cloneState(), flag: false }); return out;
                    },
                    .Truthy => { truth = true; },
                    .Falsy => { truth = false; },
                    .Equals txt => { truth = !txt.isEmpty(); },
                }
            },
            .OfEnvironment => {},
            .Unknown => {},
        }
        if (t := truth) { out.push(StateBool{ state: st.cloneState(), flag: t }); return out; }
        if (csym := constant_sym) {
            for (ct of st.constants.slice()) { if (ct.symbol == csym) { out.push(StateBool{ state: st.cloneState(), flag: ct.truth }); return out; } }
            let t_st = st.cloneState(); t_st.constants.push(ConstTruth{ symbol: csym, truth: true });
            st.constants.push(ConstTruth{ symbol: csym, truth: false }); out.push(StateBool{ state: move t_st, flag: true });
            out.push(StateBool{ state: st.cloneState(), flag: false }); return out;
        }
        out.push(StateBool{ state: st.cloneState(), flag: true }); out.push(StateBool{ state: st.cloneState(), flag: false });
        return out;
    }
    fn evaluate(*_, state: State, e: ExprId): StateValueList? {
        if (!_.consumeSteps(1)) {  return null; }
        const hir_v = hirOf(_.follower); const ev_opt = _.evaluateWritten(state.cloneState(), hir_v.skipTypeAssertions(e));
        if (ev_opt == null) return null; let evs = ev_opt.?; let ways = StateValueList{};
        for (sv of evs.slice()) {
            switch (sv.val) {
                .OfEnvironment written => {
                    const inner_opt = _.evaluate(sv.state.cloneState(), written);
                    if (inner_opt == null) { freeStateValueList(*evs); freeStateValueList(*ways); return null; }
                    let inners = inner_opt.?;
                    for (iv of inners.slice()) ways.push(StateValue{ state: iv.state.cloneState(), val: iv.val.cloneVal() });
                    freeStateValueList(*inners);
                }, else => ways.push(StateValue{ state: sv.state.cloneState(), val: sv.val.cloneVal() }),
            }
        }
        freeStateValueList(*evs); let ws = ways.sliceMut(); let wi: usize = 0;
        while (wi < ws.len) : (wi += 1) {
            switch (ws[wi].val) {
                .Object id => {
                    if (id < ws[wi].state.objects.len() && ws[wi].state.objects.slice()[id].is_shared) { ws[wi].val.deinit(); ws[wi].val = .Unknown; }
                }, else => {},
            }
        }
        const merged_opt = _.mergeValues(move ways); if (merged_opt == null) return null; let merged = merged_opt.?;
        if (merged.len() > MOST_STATES) { freeStateValueList(*merged); return null; }
        if (containsU32(_.operands.slice(), e)) { for (sv of merged.slice()) _.recordSeen(e, &sv.val); }
        return merged;
    }
    fn evaluateMember(*_, state: State, raw_e: ExprId): StateValueList? {
        const hir_v = hirOf(_.follower); const e = hir_v.skipTypeAssertions(raw_e);
        if (e < hir_v.exprs.len) {
            const chooses = switch (hir_v.exprs[e].kind) { .Binary => true, .Cond => true, .Template => true, else => false, };
            if (chooses && _.isOfEnvironment(e)) {
                let out = StateValueList{}; out.push(StateValue{ state: state.cloneState(), val: Value{ OfEnvironment: e } });
                return out;
            }
        }
        return _.evaluate(state.cloneState(), e);
    }
    fn isOfEnvironment(root_e: ExprId): bool {
        const hir_v = hirOf(_.follower); const atoms_v = atomsOf(_.follower); let pending = List<ExprId>{}; pending.push(root_e);
        while (raw_e := pending.pop()) {
            const e = hir_v.skipTypeAssertions(raw_e);
            const is_unk = switch (unsafe { _.follower.constant(e) }) { .Unknown => true, else => false }; if (!is_unk) continue;
            if (e >= hir_v.exprs.len) return false;
            switch (hir_v.exprs[e].kind) {
                .Binary b => {
                    if (b.op == .Or || b.op == .And || b.op == .Nullish || b.op == .Add
                        || b.op == .EqEq || b.op == .NotEq || b.op == .EqEqEq || b.op == .NotEqEq) {
                        pending.push(b.left); pending.push(b.right);
                    } else return false;
                },
                .Cond c => { const br = hir_v.branches(c.branches); pending.push(c.test_expr); pending.push(br.yes); pending.push(br.no); },
                .Template exprs => pending.extendSlice(hir_v.ids(exprs)),
                .Unary u => { if (u.op == .Not) pending.push(u.operand) else return false; },
                .Dot => {
                    if (mk := hir_v.memberKey(e)) {
                        switch (mk.key) {
                            .Name name => {
                                if (!_.namesEnvironment(hir_v.skipTypeAssertions(mk.object)) || _.setsMember(atoms_v.bytes(name))) return false;
                            }, else => return false,
                        }
                    } else return false;
                },
                .Index => {
                    if (mk := hir_v.memberKey(e)) {
                        switch (mk.key) {
                            .Name name => {
                                if (!_.namesEnvironment(hir_v.skipTypeAssertions(mk.object)) || _.setsMember(atoms_v.bytes(name))) return false;
                            }, else => return false,
                        }
                    } else return false;
                }, else => return false,
            }
        }
        return true;
    }
    fn evaluateMembers(*_, state: State, all: []const ExprId): StateValuesList? { return _.evaluateEach(state.cloneState(), all, true); }
    fn evaluateAll(*_, state: State, all: []const ExprId): StateValuesList? { return _.evaluateEach(state.cloneState(), all, false); }
    fn evaluateEach(*_, state: State, all: []const ExprId, are_members: bool): StateValuesList? {
        const hir_v = hirOf(_.follower); let ways = StateValuesList{}; ways.push(StateValues{ state: state.cloneState() });
        for (e of all) {
            let longer = StateValuesList{}; let is_spread = false; let written_e = e;
            if (e < hir_v.exprs.len) { switch (hir_v.exprs[e].kind) { .Spread list_e => { is_spread = true; written_e = list_e; }, else => {}, } }
            for (svs of ways.slice()) {
                const ev_opt = if (are_members && !is_spread) _.evaluateMember(svs.state.cloneState(), written_e) else _.evaluate(svs.state.cloneState(), written_e);
                if (ev_opt == null) { freeStateValuesList(*ways); freeStateValuesList(*longer); return null; }
                let evs = ev_opt.?;
                for (sv of evs.slice()) {
                    let st = sv.state.cloneState(); let vals = List<Value>.withCapacity(svs.vals.len() + 1);
                    for (v of svs.vals.slice()) vals.push(v.cloneVal());
                    if (is_spread) {
                        let ok = false;
                        switch (sv.val) {
                            .Object id => {
                                if (id < st.objects.len() && st.objects.slice()[id].form.eql(.List)) {
                                    st.markRead(id); for (f of st.objects.slice()[id].fields.slice()) vals.push(f.val.cloneVal());
                                    ok = true;
                                }
                            }, else => {},
                        }
                        if (!ok) {
                            st.~init(); freeValueList(*vals);
                            freeStateValueList(*evs); freeStateValuesList(*ways); freeStateValuesList(*longer); return null;
                        }
                    } else { vals.push(sv.val.cloneVal()); }
                    longer.push(StateValues{ state: st.cloneState(), vals: move vals });
                }
                freeStateValueList(*evs);
            }
            freeStateValuesList(*ways); const lim_opt = _.limitStateValues(move longer); if (lim_opt == null) return null;
            ways = lim_opt.?;
        }
        return ways;
    }
    fn oneVal(state: State, val: Value): StateValueList {
        let out = StateValueList{}; out.push(StateValue{ state: state.cloneState(), val: val.cloneVal() }); return out;
    }
    fn evaluateWritten(*_, state: State, e: ExprId): StateValueList? {
        const hir_v = hirOf(_.follower); const bound_v = boundOf(_.follower); const atoms_v = atomsOf(_.follower);
        switch (unsafe { _.follower.constant(e) }) {
            .Constant c => return _.oneVal(state.cloneState(), Value{ Held: Held{ Primitive: c } }),
            .ConstantOutsideDeadZone c => return _.oneVal(state.cloneState(), Value{ Held: Held{ Primitive: c } }),
            .Unknown => {},
        }
        if (unsafe { _.follower.namesOwnDirectory(e) }) {
            return _.oneVal(state.cloneState(), Value{ Held: Held{ Text: Text{ start: ByteBuf.fromSlice("."), has_end: false, origin: .OwnDirectory } } });
        }
        if (own_file := unsafe { _.follower.findOwnFile(e) }) { return _.oneVal(state.cloneState(), Value{ Held: Held{ Text: move own_file } }); }
        if (e >= hir_v.exprs.len) {  return null; }
        switch (hir_v.exprs[e].kind) {
            .Ident => { const v = _.valueOfName(&state, e); return _.oneVal(state.cloneState(), move v); },
            .This => {
                const recv = if (_.receivers.isEmpty()) Value.Unknown else _.receivers.slice()[_.receivers.len() - 1].cloneVal();
                return _.oneVal(state.cloneState(), move recv);
            },
            .Template exprs => {
                const expr_ids = hir_v.ids(exprs); const ways_opt = _.evaluateAll(state.cloneState(), expr_ids);
                if (ways_opt == null) return null; let ways = ways_opt.?; let out = StateValueList.withCapacity(ways.len());
                const tstart: usize = exprs.start;
                for (svs of ways.slice()) {
                    let parts = List<Value>{};
                    if (tstart < hir_v.template_texts_pool.len) {
                        parts.push(Value{ Held: Held{ Text: Text.whole(atoms_v.bytes(hir_v.template_texts_pool[tstart])) } });
                    }
                    let vi: usize = 0;
                    while (vi < svs.vals.len()) : (vi += 1) {
                        parts.push(svs.vals.slice()[vi].cloneVal());
                        if (tstart + 1 + vi < hir_v.template_texts_pool.len) {
                            parts.push(Value{ Held: Held{ Text: Text.whole(atoms_v.bytes(hir_v.template_texts_pool[tstart + 1 + vi])) } });
                        }
                    }
                    _.noteConversion(&svs.state, parts.slice()); const joined = _.joinTexts(parts.slice()); freeValueList(*parts);
                    out.push(StateValue{ state: svs.state.cloneState(), val: move joined });
                }
                freeStateValuesList(*ways); return out;
            },
            .Binary b => return _.evaluateBinary(state.cloneState(), b.op, b.left, b.right),
            .Cond c => {
                const br = hir_v.branches(c.branches); const dec_opt = _.decide(state.cloneState(), c.test_expr);
                if (dec_opt == null) return null; let decs = dec_opt.?; let ways = StateValueList{};
                for (sb of decs.slice()) {
                    const ev_opt = _.evaluate(sb.state.cloneState(), if (sb.flag) br.yes else br.no);
                    if (ev_opt == null) { freeStateBoolList(*decs); freeStateValueList(*ways); return null; }
                    let evs = ev_opt.?;
                    for (sv of evs.slice()) ways.push(StateValue{ state: sv.state.cloneState(), val: sv.val.cloneVal() });
                    freeStateValueList(*evs);
                }
                freeStateBoolList(*decs); return ways;
            },
            .Unary u => {
                const ev_opt = _.evaluate(state.cloneState(), u.operand); if (ev_opt == null) return null; let evs = ev_opt.?;
                let ways = StateValueList{};
                for (sv of evs.slice()) {
                    let st = sv.state.cloneState();
                    if (u.op != .Not && u.op != .Typeof && u.op != .Void) {
                        let one: [1]Value = [ sv.val.cloneVal() ]; _.noteConversion(&st, one[0..1]); one[0].deinit();
                    }
                    if (u.op != .Plus && u.op != .Minus && u.op != .BitNot && u.op != .Not && u.op != .Typeof && u.op != .Void) {
                        const written = hir_v.skipTypeAssertions(u.operand);
                        switch (bound_v.binding(written)) {
                            .Symbol sym => _.setVariable(*st, sym, .Unknown),
                            .Free => { st.~init(); freeStateValueList(*evs); freeStateValueList(*ways); return null; },
                        }
                    }
                    ways.push(StateValue{ state: st.cloneState(), val: .Unknown });
                }
                freeStateValueList(*evs); return ways;
            },
            .Assign a => return _.evaluateAssignment(state.cloneState(), a.op, a.target, a.value),
            .Object props => {
                let ways = StateFieldsList{}; ways.push(StateFields{ state: state.cloneState() });
                for (pid of hir_v.ids(props)) {
                    if (pid >= hir_v.props.len) { freeStateFieldsList(*ways); return null; }
                    const prop = hir_v.props[pid]; const pkey = hir_v.runtimePropertyKey(pid); let longer = StateFieldsList{};
                    for (sfs of ways.slice()) {
                        if (prop.kind == .Spread) {
                            const ev_opt = _.evaluate(sfs.state.cloneState(), prop.value);
                            if (ev_opt == null) { freeStateFieldsList(*ways); freeStateFieldsList(*longer); return null; }
                            let evs = ev_opt.?;
                            for (sv of evs.slice()) {
                                let fs = List<ObjectField>.withCapacity(sfs.fields.len());
                                for (f of sfs.fields.slice()) fs.push(f.cloneField()); let ok = false;
                                switch (sv.val) {
                                    .Object oid => {
                                        if (oid < sv.state.objects.len()) {
                                            for (sf of sv.state.objects.slice()[oid].fields.slice()) {
                                                let replaced = false; let fmut = fs.sliceMut(); let fi: usize = 0;
                                                while (fi < fmut.len) : (fi += 1) {
                                                    if (bytesEql(fmut[fi].key.slice(), sf.key.slice())) {
                                                        fmut[fi].val.deinit(); fmut[fi].val = sf.val.cloneVal(); replaced = true; break;
                                                    }
                                                }
                                                if (!replaced) fs.push(sf.cloneField());
                                            }
                                            ok = true;
                                        }
                                    }, else => {},
                                }
                                if (!ok) { freeFieldList(*fs); freeStateValueList(*evs); freeStateFieldsList(*ways); freeStateFieldsList(*longer); return null; }
                                longer.push(StateFields{ state: sv.state.cloneState(), fields: move fs });
                            }
                            freeStateValueList(*evs);
                        } else if (prop.kind == .Init || prop.kind == .Shorthand || prop.kind == .Method) {
                            let name_atom: Atom? = null;
                            switch (pkey) { .Name na => { name_atom = na; }, else => {} }
                            if (name_atom == null) { freeStateFieldsList(*ways); freeStateFieldsList(*longer); return null; }
                            const key_bytes = atoms_v.bytes(name_atom.?);
                            const ev_opt = _.evaluateMember(sfs.state.cloneState(), prop.value);
                            if (ev_opt == null) { freeStateFieldsList(*ways); freeStateFieldsList(*longer); return null; }
                            let evs = ev_opt.?;
                            for (sv of evs.slice()) {
                                let fs = List<ObjectField>.withCapacity(sfs.fields.len() + 1);
                                for (f of sfs.fields.slice()) { if (!bytesEql(f.key.slice(), key_bytes)) fs.push(f.cloneField()); }
                                fs.push(ObjectField{ key: ByteBuf.fromSlice(key_bytes), val: sv.val.cloneVal() });
                                longer.push(StateFields{ state: sv.state.cloneState(), fields: move fs });
                            }
                            freeStateValueList(*evs);
                        } else { freeStateFieldsList(*ways); freeStateFieldsList(*longer); return null; }
                    }
                    freeStateFieldsList(*ways); const lim_opt = _.limitStateFields(move longer); if (lim_opt == null) return null;
                    ways = lim_opt.?;
                }
                let out = StateValueList.withCapacity(ways.len());
                for (sfs of ways.slice()) {
                    let st = sfs.state.cloneState(); let fs = List<ObjectField>.withCapacity(sfs.fields.len());
                    for (f of sfs.fields.slice()) fs.push(f.cloneField());
                    const obj_val = st.addObject(Object{ form: .Literal, is_shared: false, is_read: false, fields: move fs });
                    out.push(StateValue{ state: st.cloneState(), val: move obj_val });
                }
                freeStateFieldsList(*ways); return out;
            },
            .Array items => {
                const item_ids = hir_v.ids(items);
                for (it of item_ids) {
                    if (it < hir_v.exprs.len) {
                        const is_miss = switch (hir_v.exprs[it].kind) { .Missing => true, else => false };
                        if (is_miss) {  return null; }
                    }
                }
                const ways_opt = _.evaluateMembers(state.cloneState(), item_ids); if (ways_opt == null) return null;
                let ways = ways_opt.?; let out = StateValueList.withCapacity(ways.len());
                for (svs of ways.slice()) {
                    let st = svs.state.cloneState(); const obj_val = st.addObject(listOf(svs.vals.slice()));
                    out.push(StateValue{ state: st.cloneState(), val: move obj_val });
                }
                freeStateValuesList(*ways); return out;
            },
            .Fn func => return _.oneVal(state.cloneState(), Value{ Function: func }),
            .Class cid => {
                const cls_opt = _.runClass(state.cloneState(), cid); if (cls_opt == null) return null; let cs = cls_opt.?;
                let out = StateValueList.withCapacity(cs.len());
                for (st of cs.slice()) out.push(StateValue{ state: st.cloneState(), val: Value{ Class: cid } }); freeStateList(*cs);
                return out;
            },
            .Dot d => return _.evaluateMemberAccess(state.cloneState(), e, d.chain != .No),
            .Index idx => return _.evaluateMemberAccess(state.cloneState(), e, idx.chain != .No),
            .Call call_id => {
                if (call_id >= hir_v.calls.len) {  return null; }
                return _.evaluateCall(state.cloneState(), e, hir_v.calls[call_id]);
            },
            .New call_id => {
                if (call_id >= hir_v.calls.len) {  return null; }
                return _.evaluateNew(state.cloneState(), hir_v.calls[call_id]);
            },
            .Await awaited => {
                const ev_opt = _.evaluate(state.cloneState(), awaited); if (ev_opt == null) return null; let evs = ev_opt.?;
                let out = StateValueList.withCapacity(evs.len());
                for (sv of evs.slice()) {
                    let st = sv.state.cloneState(); _.notePossibleThrow(&st);
                    out.push(StateValue{ state: st.cloneState(), val: .Unknown });
                }
                freeStateValueList(*evs); return out;
            },
            .TaggedTemplate call_id => {
                if (call_id >= hir_v.calls.len) {  return null; }
                const ev_opt = _.evaluateAll(state.cloneState(), hir_v.ids(hir_v.calls[call_id].args));
                if (ev_opt == null) return null; let evs = ev_opt.?; let ways = StateValueList{}; const u = undefinedVal();
                for (svs of evs.slice()) {
                    let res = _.callUnknown(svs.state.cloneState(), &u, svs.vals.slice());
                    for (r of res.slice()) ways.push(StateValue{ state: r.state.cloneState(), val: r.val.cloneVal() });
                    freeStateValueList(*res);
                }
                freeStateValuesList(*evs); return ways;
            },
            .ImportCall data => {
                const ev_opt = _.evaluateAll(state.cloneState(), hir_v.ids(data.args)); if (ev_opt == null) return null;
                let evs = ev_opt.?; let out = StateValueList.withCapacity(evs.len());
                for (svs of evs.slice()) out.push(StateValue{ state: svs.state.cloneState(), val: .Unknown });
                freeStateValuesList(*evs); return out;
            },
            .Regex => return _.oneVal(state.cloneState(), .Unknown),
            .ImportMeta => return _.oneVal(state.cloneState(), .Unknown),
            .BigInt => return _.oneVal(state.cloneState(), .Unknown),
            .Super => return _.oneVal(state.cloneState(), .Unknown),
            .NewTarget => return _.oneVal(state.cloneState(), .Unknown),
            else => {  return null; },
        }
    }
    fn evaluateMemberAccess(*_, state: State, e: ExprId, is_optional: bool): StateValueList? {
        const hir_v = hirOf(_.follower); if (_.namesEnvironment(e)) return _.oneVal(state.cloneState(), .Environment);
        const mk_opt = hir_v.memberKey(e);
        if (mk_opt == null) {  return null; }
        const mk = mk_opt.?; const obj_opt = _.evaluate(state.cloneState(), mk.object); if (obj_opt == null) return null;
        let objs = obj_opt.?; let ways = StateValueList{};
        for (ov of objs.slice()) {
            const key_opt = _.evaluateKey(ov.state.cloneState(), mk.key);
            if (key_opt == null) { freeStateValueList(*objs); freeStateValueList(*ways); return null; }
            let keys = key_opt.?;
            for (kv of keys.slice()) {
                _.noteMemberRead(&kv.state, &ov.val, is_optional);
                const key_slice: ([]const u8)? = if (kv.has_key) kv.key.slice() else null;
                const rd_opt = _.readField(kv.state.cloneState(), &ov.val, key_slice);
                if (rd_opt == null) { freeStateKeyList(*keys); freeStateValueList(*objs); freeStateValueList(*ways); return null; }
                let rds = rd_opt.?;
                for (rv of rds.slice()) ways.push(StateValue{ state: rv.state.cloneState(), val: rv.val.cloneVal() });
                freeStateValueList(*rds);
            }
            freeStateKeyList(*keys);
        }
        freeStateValueList(*objs); return ways;
    }
    fn valueOfName(*_, state: *const State, name_e: ExprId): Value {
        const hir_v = hirOf(_.follower); const bound_v = boundOf(_.follower);
        switch (bound_v.binding(name_e)) {
            .Symbol sym => {
                * = insertUniqueU32(*_.symbols_read, sym); if (v := state.getVariable(sym)) return v;
                const kind = bound_v.bindingKind(sym); if (kind == .Let || kind == .Const) _.notePossibleThrow(state);
                if (bound_v.storesTo(sym).len > 0) return .Unknown;
                return switch (bound_v.bindingInitializer(sym)) {
                    .Function f => Value{ Function: f },
                    .Class cid => Value{ Class: cid },
                    else => .Unknown,
                };
            },
            .Free => {
                const undef_arr: [1]Atom = [ KNOWN_UNDEFINED ];
                if (isFreeName(hir_v, bound_v, name_e, undef_arr[0..1])) return undefinedVal(); return .Unknown;
            },
        }
    }
    fn namesEnvironment(e: ExprId): bool {
        const hir_v = hirOf(_.follower); const bound_v = boundOf(_.follower);
        if (mk := hir_v.memberKey(e)) {
            const is_env = switch (mk.key) { .Name n => n == KNOWN_ENV, else => false };
            if (is_env) return isProcessExpr(hir_v, bound_v, mk.object);
        }
        return false;
    }
    fn evaluateKey(*_, state: State, key: MemberKey): StateKeyList? {
        const atoms_v = atomsOf(_.follower);
        switch (key) {
            .Name name => {
                let out = StateKeyList{};
                out.push(StateKey{ state: state.cloneState(), has_key: true, key: ByteBuf.fromSlice(atoms_v.bytes(name)) });
                return out;
            },
            .PrivateName name => {
                let buf = ByteBuf{}; buf.push('#'); buf.appendSlice(atoms_v.bytes(name)); let out = StateKeyList{};
                out.push(StateKey{ state: state.cloneState(), has_key: true, key: move buf }); return out;
            },
            .Computed comp => {
                const ev_opt = _.evaluate(state.cloneState(), comp); if (ev_opt == null) return null; let evs = ev_opt.?;
                let out = StateKeyList.withCapacity(evs.len());
                for (sv of evs.slice()) {
                    let has_k = false; let kbuf = ByteBuf{};
                    switch (sv.val) {
                        .Held h => {
                            if (txt := unsafe { _.follower.asText(&h) }) {
                                if (!txt.has_end && !txt.startsAtOwnDirectory()) { has_k = true; kbuf = txt.start.cloneBuf(); }
                            }
                        }, else => {},
                    }
                    out.push(StateKey{ state: sv.state.cloneState(), has_key: has_k, key: move kbuf });
                }
                freeStateValueList(*evs); return out;
            },
        }
    }
    fn readField(*_, state: State, obj: *const Value, key_opt: ([]const u8)?): StateValueList? {
        if (key_opt == null) return _.oneVal(state.cloneState(), .Unknown); let st = state.cloneState(); const key = key_opt.?;
        let val: Value = .Unknown;
        switch (obj.*) {
            .Object id => {
                if (id < st.objects.len()) {
                    st.markRead(id); let found_field = false;
                    for (f of st.objects.slice()[id].fields.slice()) {
                        if (bytesEql(f.key.slice(), key)) { val = f.val.cloneVal(); found_field = true; break; }
                    }
                    if (!found_field) {
                        switch (st.objects.slice()[id].form) {
                            .Instance cid => {
                                if (m := _.findMethod(cid, key)) {
                                    if (m.kind == .Getter) {
                                        let empty: [0]Value = undefined;
                                        return _.callFunction(st.cloneState(), m.func, obj.cloneVal(), empty[0..0]);
                                    }
                                    val = Value{ Function: m.func };
                                } else { _.insertKeyRead(key); return _.oneVal(st.cloneState(), undefinedVal()); }
                            },
                            .List => { val = .Unknown; },
                            .Literal => { val = undefinedVal(); },
                        }
                    }
                }
            },
            .Environment => {
                if (_.setsMember(key)) {
                    val = .Unknown;
                } else {
                    // Intern key via atoms lookup; fallback hash if not interned
                    const atoms_v = atomsOf(_.follower); let found_atom: Atom = 0; const es = atoms_v.entries.slice();
                    let ai: usize = 0;
                    while (ai < es.len) : (ai += 1) { if (bytesEql(es[ai].slice(), key)) { found_atom = @as(Atom, @intCast(ai + 1)); break; } }
                    val = Value{ EnvironmentVariable: found_atom };
                }
            }, else => { val = .Unknown; },
        }
        _.insertKeyRead(key); return _.oneVal(st.cloneState(), val.cloneVal());
    }
    fn setsMember(key: []const u8): bool {
        const wm = unsafe { &_.follower.written_members }; const atoms_v = atomsOf(_.follower);
        for (ms of wm.stores_by_name) { if (bytesEql(atoms_v.bytes(ms.name), key) && ms.stores.len > 0) return true; }
        return false;
    }
    fn findMethod(cls_id: ClassId, key: []const u8): MethodMatch? {
        const hir_v = hirOf(_.follower); const atoms_v = atomsOf(_.follower); let lin = _.lineage(cls_id);
        for (cid of lin.slice()) {
            if (cid >= hir_v.classes.len) continue;
            for (mid of hir_v.ids(hir_v.classes[cid].members)) {
                if (mid >= hir_v.members.len) continue; const m = hir_v.members[mid]; if ((m.flags & FLAG_STATIC) != 0) continue;
                if (m.kind != .Method && m.kind != .Getter) continue;
                switch (m.key) {
                    .Name na => { if (bytesEql(atoms_v.bytes(na), key)) return MethodMatch{ kind: m.kind, func: m.func }; },
                    else => {},
                }
            }
        }
        return null;
    }
    fn joinTexts(parts: []const Value): Value {
        let helds = HeldList.withCapacity(parts.len);
        for (p of parts) {
            switch (p) {
                .Held h => {
                    switch (h) {
                        .Text => helds.push(h.cloneHeld()),
                        .Primitive => helds.push(h.cloneHeld()),
                        else => { freeHeldList(*helds); return .Unknown; },
                    }
                }, else => { freeHeldList(*helds); return .Unknown; },
            }
        }
        const joined = unsafe { _.follower.joinParts(helds.slice()) }; freeHeldList(*helds);
        if (j := joined) return Value{ Held: move j }; return .Unknown;
    }
    fn add(left: *const Value, right: *const Value): Value {
        const l_held = switch (left.*) { .Held => true, else => false };
        const r_held = switch (right.*) { .Held => true, else => false }; if (!l_held || !r_held) return .Unknown;
        let lw = unsafe { withText(_.follower, left) }; let rw = unsafe { withText(_.follower, right) }; let res: Value = .Unknown;
        switch (lw) {
            .Held lh => {
                switch (rw) {
                    .Held rh => { if (sum := unsafe { _.follower.addValues(&lh, &rh) }) res = Value{ Held: move sum }; },
                    else => {},
                }
            }, else => {},
        }
        lw.deinit(); rw.deinit(); return res;
    }
    fn evaluateBinary(*_, state: State, op: BinOp, left: ExprId, right: ExprId): StateValueList? {
        let ways = StateValueList{};
        if (op == .And || op == .Or) {
            const l_opt = _.evaluate(state.cloneState(), left); if (l_opt == null) return null; let ls = l_opt.?;
            for (lv of ls.slice()) {
                let ts = _.findTruth(lv.state.cloneState(), &lv.val, null);
                for (sb of ts.slice()) {
                    if (sb.flag == (op == .And)) {
                        const r_opt = _.evaluate(sb.state.cloneState(), right);
                        if (r_opt == null) { freeStateBoolList(*ts); freeStateValueList(*ls); freeStateValueList(*ways); return null; }
                        let rs = r_opt.?;
                        for (rv of rs.slice()) ways.push(StateValue{ state: rv.state.cloneState(), val: rv.val.cloneVal() });
                        freeStateValueList(*rs);
                    } else { ways.push(StateValue{ state: sb.state.cloneState(), val: lv.val.cloneVal() }); }
                }
                freeStateBoolList(*ts);
            }
            freeStateValueList(*ls); return ways;
        }
        if (op == .Nullish) {
            const l_opt = _.evaluate(state.cloneState(), left); if (l_opt == null) return null; let ls = l_opt.?;
            for (lv of ls.slice()) {
                let ms = _.findMissing(lv.state.cloneState(), &lv.val);
                for (sb of ms.slice()) {
                    if (sb.flag) {
                        const r_opt = _.evaluate(sb.state.cloneState(), right);
                        if (r_opt == null) { freeStateBoolList(*ms); freeStateValueList(*ls); freeStateValueList(*ways); return null; }
                        let rs = r_opt.?;
                        for (rv of rs.slice()) ways.push(StateValue{ state: rv.state.cloneState(), val: rv.val.cloneVal() });
                        freeStateValueList(*rs);
                    } else { ways.push(StateValue{ state: sb.state.cloneState(), val: lv.val.cloneVal() }); }
                }
                freeStateBoolList(*ms);
            }
            freeStateValueList(*ls); return ways;
        }
        if (op == .Comma) {
            const l_opt = _.evaluate(state.cloneState(), left); if (l_opt == null) return null; let ls = l_opt.?;
            for (lv of ls.slice()) {
                const r_opt = _.evaluate(lv.state.cloneState(), right);
                if (r_opt == null) { freeStateValueList(*ls); freeStateValueList(*ways); return null; }
                let rs = r_opt.?; for (rv of rs.slice()) ways.push(StateValue{ state: rv.state.cloneState(), val: rv.val.cloneVal() });
                freeStateValueList(*rs);
            }
            freeStateValueList(*ls); return ways;
        }
        const l_opt = _.evaluate(state.cloneState(), left); if (l_opt == null) return null; let ls = l_opt.?;
        for (lv of ls.slice()) {
            const r_opt = _.evaluate(lv.state.cloneState(), right);
            if (r_opt == null) { freeStateValueList(*ls); freeStateValueList(*ways); return null; }
            let rs = r_opt.?;
            for (rv of rs.slice()) {
                _.noteOperation(&rv.state, op, &lv.val, &rv.val);
                const val = if (op == .Add) _.add(&lv.val, &rv.val) else Value.Unknown;
                ways.push(StateValue{ state: rv.state.cloneState(), val: val.cloneVal() });
            }
            freeStateValueList(*rs);
        }
        freeStateValueList(*ls); return ways;
    }
    fn noteOperation(*_, state: *const State, op: BinOp, left: *const Value, right: *const Value) {
        if (op == .EqEqEq || op == .NotEqEq) return;
        if ((op == .EqEq || op == .NotEq) && (_.isMissingVal(left) || _.isMissingVal(right))) return;
        if (op == .In) {
            const r_obj = switch (right.*) { .Object => true, else => false };
            if (r_obj) {
                let one: [1]Value = [ left.cloneVal() ]; _.noteConversion(state, one[0..1]); one[0].deinit();
            } else { _.notePossibleThrow(state); }
            return;
        }
        if (op == .Instanceof) {
            const r_fn = switch (right.*) { .Function => true, .Class => true, else => false }; if (!r_fn) _.notePossibleThrow(state);
            return;
        }
        let pair: [2]Value = [ left.cloneVal(), right.cloneVal() ]; _.noteConversion(state, pair[0..2]);
        pair[0].deinit(); pair[1].deinit();
    }
    fn findMissing(*_, state: State, val: *const Value): StateBoolList {
        let out = StateBoolList{};
        switch (val.*) {
            .Held h => {
                const is_m = switch (h) {
                    .Primitive c => switch (c) { .Undefined => true, .Null => true, else => false },
                    else => false,
                }; out.push(StateBool{ state: state.cloneState(), flag: is_m });
            },
            .EnvironmentVariable name => {
                let st = state.cloneState(); const idx = st.ensureEnvVar(name);
                switch (st.environment.slice()[idx].env_var.known) {
                    .Truthy => out.push(StateBool{ state: st.cloneState(), flag: false }),
                    .Equals => out.push(StateBool{ state: st.cloneState(), flag: false }),
                    .Falsy => {
                        out.push(StateBool{ state: st.cloneState(), flag: true });
                        out.push(StateBool{ state: st.cloneState(), flag: false });
                    },
                    .Nothing => {
                        let missing = st.cloneState(); const m_idx = missing.ensureEnvVar(name);
                        missing.environment.sliceMut()[m_idx].env_var.known = .Falsy;
                        out.push(StateBool{ state: move missing, flag: true });
                        out.push(StateBool{ state: st.cloneState(), flag: false });
                    },
                }
            },
            .Unknown => {
                out.push(StateBool{ state: state.cloneState(), flag: true });
                out.push(StateBool{ state: state.cloneState(), flag: false });
            }, else => out.push(StateBool{ state: state.cloneState(), flag: false }),
        }
        return out;
    }
    fn evaluateAssignment(*_, state: State, op_opt: BinOp?, raw_target: ExprId, val_e: ExprId): StateValueList? {
        const hir_v = hirOf(_.follower); const target = hir_v.skipTypeAssertions(raw_target);
        if (target < hir_v.exprs.len) {
            switch (hir_v.exprs[target].kind) {
                .Array targets => {
                    if (op_opt != null) {  return null; }
                    const ev_opt = _.evaluate(state.cloneState(), val_e); if (ev_opt == null) return null; let evs = ev_opt.?;
                    let ways = StateValueList{};
                    for (sv of evs.slice()) {
                        let st = sv.state.cloneState(); let list_id: usize? = null;
                        switch (sv.val) { .Object id => { list_id = id; }, else => {} }
                        if (list_id == null || list_id.? >= st.objects.len()) { st.~init(); freeStateValueList(*evs); freeStateValueList(*ways); return null; }
                        st.markRead(list_id.?); let items = List<Value>{};
                        for (f of st.objects.slice()[list_id.?].fields.slice()) items.push(f.val.cloneVal()); let states = StateList{};
                        states.push(st.cloneState()); const tids = hir_v.ids(targets); let place: usize = 0;
                        while (place < tids.len) : (place += 1) {
                            let item_val = if (place < items.len()) items.slice()[place].cloneVal() else undefinedVal();
                            let after = StateList{};
                            for (cur of states.slice()) {
                                const st_opt = _.store(cur.cloneState(), tids[place], item_val.cloneVal());
                                if (st_opt == null) {
                                    item_val.deinit();
                                    freeValueList(*items); freeStateList(*states); freeStateList(*after); freeStateValueList(*evs); freeStateValueList(*ways);
                                    return null;
                                }
                                let sts = st_opt.?; for (s of sts.slice()) after.push(s.cloneState()); freeStateList(*sts);
                            }
                            item_val.deinit(); freeStateList(*states); states = move after;
                        }
                        freeValueList(*items);
                        for (s of states.slice()) ways.push(StateValue{ state: s.cloneState(), val: sv.val.cloneVal() });
                        freeStateList(*states);
                    }
                    freeStateValueList(*evs); return ways;
                }, else => {},
            }
        }
        let ways = StateValueList{};
        if (op_opt == null) {
            const ev_opt = _.evaluate(state.cloneState(), val_e); if (ev_opt == null) return null; let evs = ev_opt.?;
            for (sv of evs.slice()) {
                const st_opt = _.store(sv.state.cloneState(), target, sv.val.cloneVal());
                if (st_opt == null) { freeStateValueList(*evs); freeStateValueList(*ways); return null; }
                let sts = st_opt.?; for (s of sts.slice()) ways.push(StateValue{ state: s.cloneState(), val: sv.val.cloneVal() });
                freeStateList(*sts);
            }
            freeStateValueList(*evs); return ways;
        }
        const op = op_opt.?;
        if (op == .Or || op == .And || op == .Nullish) {
            const h_opt = _.evaluate(state.cloneState(), target); if (h_opt == null) return null; let hs = h_opt.?;
            for (hv of hs.slice()) {
                let decs = if (op == .Nullish) _.findMissing(hv.state.cloneState(), &hv.val) else _.findTruth(hv.state.cloneState(), &hv.val, null);
                for (sb of decs.slice()) {
                    if (sb.flag != (op != .Or)) { ways.push(StateValue{ state: sb.state.cloneState(), val: hv.val.cloneVal() }); continue; }
                    const ev_opt = _.evaluate(sb.state.cloneState(), val_e);
                    if (ev_opt == null) { freeStateBoolList(*decs); freeStateValueList(*hs); freeStateValueList(*ways); return null; }
                    let evs = ev_opt.?;
                    for (sv of evs.slice()) {
                        const st_opt = _.store(sv.state.cloneState(), target, sv.val.cloneVal());
                        if (st_opt == null) { freeStateValueList(*evs); freeStateBoolList(*decs); freeStateValueList(*hs); freeStateValueList(*ways); return null; }
                        let sts = st_opt.?;
                        for (s of sts.slice()) ways.push(StateValue{ state: s.cloneState(), val: sv.val.cloneVal() });
                        freeStateList(*sts);
                    }
                    freeStateValueList(*evs);
                }
                freeStateBoolList(*decs);
            }
            freeStateValueList(*hs); return ways;
        }
        const h_opt = _.evaluate(state.cloneState(), target); if (h_opt == null) return null; let hs = h_opt.?;
        for (hv of hs.slice()) {
            const ev_opt = _.evaluate(hv.state.cloneState(), val_e);
            if (ev_opt == null) { freeStateValueList(*hs); freeStateValueList(*ways); return null; }
            let evs = ev_opt.?;
            for (sv of evs.slice()) {
                _.noteOperation(&sv.state, op, &hv.val, &sv.val);
                let res_val = if (op == .Add) _.add(&hv.val, &sv.val) else Value.Unknown;
                const st_opt = _.store(sv.state.cloneState(), target, res_val.cloneVal());
                if (st_opt == null) { res_val.deinit(); freeStateValueList(*evs); freeStateValueList(*hs); freeStateValueList(*ways); return null; }
                let sts = st_opt.?; for (s of sts.slice()) ways.push(StateValue{ state: s.cloneState(), val: res_val.cloneVal() });
                res_val.deinit(); freeStateList(*sts);
            }
            freeStateValueList(*evs);
        }
        freeStateValueList(*hs); return ways;
    }
    fn store(*_, state: State, raw_target: ExprId, val: Value): StateList? {
        const hir_v = hirOf(_.follower); const bound_v = boundOf(_.follower); const target = hir_v.skipTypeAssertions(raw_target);
        if (target >= hir_v.exprs.len) {   return null; }
        switch (hir_v.exprs[target].kind) {
            .Ident => {
                let st = state.cloneState(); _.noteStore(&st, target);
                switch (bound_v.binding(target)) {
                    .Symbol sym => _.setVariable(*st, sym, val.cloneVal()),
                    .Free => { _.escape(&st, &val); },
                }
                let out = StateList{}; out.push(st.cloneState()); return out;
            },
            .Dot => return _.storeMember(state.cloneState(), target, val.cloneVal()),
            .Index => return _.storeMember(state.cloneState(), target, val.cloneVal()),
            else => {   return null; },
        }
    }
    fn storeMember(*_, state: State, target: ExprId, val: Value): StateList? {
        const hir_v = hirOf(_.follower); const mk_opt = hir_v.memberKey(target);
        if (mk_opt == null) {   return null; }
        const mk = mk_opt.?; const obj_opt = _.evaluate(state.cloneState(), mk.object);
        if (obj_opt == null) {  return null; }
        let objs = obj_opt.?; let states = StateList{};
        for (ov of objs.slice()) {
            const key_opt = _.evaluateKey(ov.state.cloneState(), mk.key);
            if (key_opt == null) {  freeStateValueList(*objs); freeStateList(*states); return null; }
            let keys = key_opt.?;
            for (kv of keys.slice()) {
                let st = kv.state.cloneState();
                switch (ov.val) {
                    .Object oid => {
                        if (!kv.has_key || oid >= st.objects.len()) {
                            st.~init();  freeStateKeyList(*keys); freeStateValueList(*objs); freeStateList(*states); return null;
                        }
                        const key_s = kv.key.slice();
                        switch (st.objects.slice()[oid].form) {
                            .List => { st.~init();  freeStateKeyList(*keys); freeStateValueList(*objs); freeStateList(*states); return null; },
                            .Instance cid => {
                                if (_.hasSetter(cid, key_s)) { st.~init();  freeStateKeyList(*keys); freeStateValueList(*objs); freeStateList(*states); return null; }
                            },
                            .Literal => {},
                        }
                        _.setField(*st, oid, key_s, val.cloneVal());
                    }, else => { _.notePossibleThrow(&st); _.escape(&st, &val); },
                }
                states.push(st.cloneState());
            }
            freeStateKeyList(*keys);
        }
        freeStateValueList(*objs); return states;
    }
    fn noteStore(*_, state: *const State, name_e: ExprId) {
        const bound_v = boundOf(_.follower);
        const may_throw = switch (bound_v.binding(name_e)) {
            .Symbol sym => switch (bound_v.bindingKind(sym)) {
                .Let => !state.hasVariable(sym),
                else => bound_v.bindingKind(sym).isImmutable(),
            },
            .Free => true,
        }; if (may_throw) _.notePossibleThrow(state);
    }
    fn hasSetter(cls_id: ClassId, key: []const u8): bool {
        const hir_v = hirOf(_.follower); const atoms_v = atomsOf(_.follower); let lin = _.lineage(cls_id);
        for (cid of lin.slice()) {
            if (cid >= hir_v.classes.len) continue;
            for (mid of hir_v.ids(hir_v.classes[cid].members)) {
                if (mid >= hir_v.members.len) continue; const m = hir_v.members[mid];
                if (m.kind == .Setter) { switch (m.key) { .Name na => { if (bytesEql(atoms_v.bytes(na), key)) return true; }, else => {}, } }
            }
        }
        return false;
    }
    fn bind(*_, state: State, pattern: PatId, val: Value): StateList? {
        const hir_v = hirOf(_.follower); const atoms_v = atomsOf(_.follower);
        if (pattern >= hir_v.pats.len) {   return null; }
        switch (hir_v.pats[pattern].kind) {
            .Ident => {
                let st = state.cloneState(); if (sym := _.declaredSymbol(pattern)) _.setVariable(*st, sym, val.cloneVal());
                let out = StateList{}; out.push(st.cloneState()); return out;
            },
            .Object props => {
                _.noteMemberRead(&state, &val, false); let states = StateList{}; states.push(state.cloneState());
                for (pid of hir_v.ids(props)) {
                    if (pid >= hir_v.pat_props.len) {  freeStateList(*states); return null; }
                    let name_atom: Atom? = null;
                    switch (hir_v.runtimeBindingKey(pid)) { .Name na => { name_atom = na; }, else => {} }
                    const prop = hir_v.pat_props[pid];
                    if (name_atom == null || prop.is_rest) {  freeStateList(*states); return null; }
                    const key_s = atoms_v.bytes(name_atom.?); let after = StateList{};
                    for (st of states.slice()) {
                        const rd_opt = _.readField(st.cloneState(), &val, key_s);
                        if (rd_opt == null) {  freeStateList(*states); freeStateList(*after); return null; }
                        let rds = rd_opt.?;
                        for (rv of rds.slice()) {
                            const hd_opt = _.orDefault(rv.state.cloneState(), rv.val.cloneVal(), prop.default_expr);
                            if (hd_opt == null) { freeStateValueList(*rds);  freeStateList(*states); freeStateList(*after); return null; }
                            let hds = hd_opt.?;
                            for (hv of hds.slice()) {
                                const b_opt = _.bind(hv.state.cloneState(), prop.value, hv.val.cloneVal());
                                if (b_opt == null) { freeStateValueList(*hds); freeStateValueList(*rds);  freeStateList(*states); freeStateList(*after); return null; }
                                let bs = b_opt.?; for (bst of bs.slice()) after.push(bst.cloneState()); freeStateList(*bs);
                            }
                            freeStateValueList(*hds);
                        }
                        freeStateValueList(*rds);
                    }
                    freeStateList(*states); states = move after;
                }
                return states;
            },
            .Array elems => {
                _.noteIteration(&state, &val); let states = StateList{}; states.push(state.cloneState());
                const eids = hir_v.ids(elems); let place: usize = 0;
                while (place < eids.len) : (place += 1) {
                    const eid = eids[place];
                    if (eid >= hir_v.pat_elems.len) {  freeStateList(*states); return null; }
                    const elem = hir_v.pat_elems[eid];
                    if (elem.is_rest) {  freeStateList(*states); return null; }
                    if (elem.pat < hir_v.pats.len) {
                        const is_miss = switch (hir_v.pats[elem.pat].kind) { .Missing => true, else => false }; if (is_miss) continue;
                    }
                    let key_buf = formatUsize(place); let after = StateList{};
                    for (st of states.slice()) {
                        const rd_opt = _.readField(st.cloneState(), &val, key_buf.slice());
                        if (rd_opt == null) {  freeStateList(*states); freeStateList(*after); return null; }
                        let rds = rd_opt.?;
                        for (rv of rds.slice()) {
                            const hd_opt = _.orDefault(rv.state.cloneState(), rv.val.cloneVal(), elem.default_expr);
                            if (hd_opt == null) { freeStateValueList(*rds);  freeStateList(*states); freeStateList(*after); return null; }
                            let hds = hd_opt.?;
                            for (hv of hds.slice()) {
                                const b_opt = _.bind(hv.state.cloneState(), elem.pat, hv.val.cloneVal());
                                if (b_opt == null) { freeStateValueList(*hds); freeStateValueList(*rds);  freeStateList(*states); freeStateList(*after); return null; }
                                let bs = b_opt.?; for (bst of bs.slice()) after.push(bst.cloneState()); freeStateList(*bs);
                            }
                            freeStateValueList(*hds);
                        }
                        freeStateValueList(*rds);
                    }
                    freeStateList(*states); states = move after;
                }
                return states;
            },
            .Missing => {  let out = StateList{}; out.push(state.cloneState()); return out; },
        }
    }
    fn noteIteration(*_, state: *const State, val: *const Value) {
        let is_list = false;
        switch (val.*) {
            .Object id => { if (id < state.objects.len() && state.objects.slice()[id].form.eql(.List)) is_list = true; },
            else => {},
        }
        if (!is_list) _.notePossibleThrow(state);
    }
    fn declaredSymbol(pattern: PatId): SymbolId? {
        const bound_v = boundOf(_.follower); let whole = pattern; let guard: usize = 0;
        while (guard < 128 && whole < bound_v.pat_parent.len) : (guard += 1) {
            switch (bound_v.pat_parent[whole]) {
                .Param => return bound_v.declaredSymbol(Decl{ Param: pattern }),
                .Var => return bound_v.declaredSymbol(Decl{ Var: pattern }),
                .Prop around => { whole = around; },
                .Elem around => { whole = around; },
                .None => return null,
            }
        }
        return null;
    }
    fn orDefault(*_, state: State, val: Value, default_e: ExprId): StateValueList? {
        switch (val) {
            .OfEnvironment written => {
                const ev_opt = _.evaluate(state.cloneState(), written); if (ev_opt == null) return null; let evs = ev_opt.?;
                let ways = StateValueList{};
                for (sv of evs.slice()) {
                    const od_opt = _.orDefault(sv.state.cloneState(), sv.val.cloneVal(), default_e);
                    if (od_opt == null) { freeStateValueList(*evs); freeStateValueList(*ways); return null; }
                    let ods = od_opt.?;
                    for (ov of ods.slice()) ways.push(StateValue{ state: ov.state.cloneState(), val: ov.val.cloneVal() });
                    freeStateValueList(*ods);
                }
                freeStateValueList(*evs); return ways;
            }, else => {},
        }
        if (default_e != NONE_ID) {
            const u = undefinedVal();
            if (val.eql(u)) {  return _.evaluate(state.cloneState(), default_e); }
            const is_unk = switch (val) { .Unknown => true, else => false };
            if (is_unk) {
                const ev_opt = _.evaluate(state.cloneState(), default_e);
                if (ev_opt == null) {   return null; }
                let evs = ev_opt.?; evs.push(StateValue{ state: state.cloneState(), val: val.cloneVal() }); return evs;
            }
        }
        return _.oneVal(state.cloneState(), val.cloneVal());
    }
    fn evaluateCall(*_, state: State, e: ExprId, call: Call): StateValueList? {
        const hir_v = hirOf(_.follower); const bound_v = boundOf(_.follower); const atoms_v = atomsOf(_.follower);
        const callee = hir_v.skipTypeAssertions(call.callee);
        if (callee < hir_v.exprs.len) {
            const is_super = switch (hir_v.exprs[callee].kind) { .Super => true, else => false };
            if (is_super) return _.callSuper(state.cloneState(), e, call);
        }
        if (pfn := unsafe { _.follower.findPathJoiningFunction(callee) }) {
            const ev_opt = _.evaluateAll(state.cloneState(), hir_v.ids(call.args)); if (ev_opt == null) return null;
            let evs = ev_opt.?; let out = StateValueList.withCapacity(evs.len());
            for (svs of evs.slice()) {
                _.notePathParts(&svs.state, svs.vals.slice()); const v = _.joinPath(svs.vals.slice(), pfn);
                out.push(StateValue{ state: svs.state.cloneState(), val: move v });
            }
            freeStateValuesList(*evs); return out;
        }
        if (exp_path := unsafe { _.follower.findExportOfPath(callee) }) {
            if (bytesEql(atoms_v.bytes(exp_path), "dirname") && call.args.len_val == 1) {
                const ev_opt = _.evaluateAll(state.cloneState(), hir_v.ids(call.args)); if (ev_opt == null) return null;
                let evs = ev_opt.?; let out = StateValueList.withCapacity(evs.len());
                for (svs of evs.slice()) {
                    _.notePathParts(&svs.state, svs.vals.slice()); let vals = List<Value>.withCapacity(svs.vals.len() + 1);
                    for (v of svs.vals.slice()) vals.push(v.cloneVal()); vals.push(Value{ Held: Held{ Text: Text.whole("..") } });
                    const res = _.joinPath(vals.slice(), .Join); freeValueList(*vals);
                    out.push(StateValue{ state: svs.state.cloneState(), val: move res });
                }
                freeStateValuesList(*evs); return out;
            }
        }
        const eval_arr: [1]Atom = [ KNOWN_EVAL ];
        if (isFreeName(hir_v, bound_v, callee, eval_arr[0..1])) {  return null; }
        const member_opt = hir_v.memberKey(callee);
        if (mk := member_opt) {
            const is_assign = switch (mk.key) { .Name na => bytesEql(atoms_v.bytes(na), "assign"), else => false };
            const obj_arr: [1]Atom = [ KNOWN_OBJECT ];
            if (is_assign && isFreeName(hir_v, bound_v, hir_v.skipTypeAssertions(mk.object), obj_arr[0..1])) {
                return _.assignObjects(state.cloneState(), call);
            }
        }
        let ways = StateValueList{}; let called = List<CalledItem>{};
        if (mk := member_opt) {
            const obj_opt = _.evaluate(state.cloneState(), mk.object); if (obj_opt == null) return null; let objs = obj_opt.?;
            for (ov of objs.slice()) {
                const key_opt = _.evaluateKey(ov.state.cloneState(), mk.key);
                if (key_opt == null) { freeStateValueList(*objs); freeCalledList(*called); freeStateValueList(*ways); return null; }
                let keys = key_opt.?;
                for (kv of keys.slice()) {
                    let handled_list = false;
                    if (kv.has_key) {
                        switch (ov.val) {
                            .Object lid => {
                                if (lid < kv.state.objects.len() && kv.state.objects.slice()[lid].form.eql(.List)) {
                                    const lm_opt = _.callListMethod(kv.state.cloneState(), lid, kv.key.slice(), call);
                                    if (lm_opt == null) { freeStateKeyList(*keys); freeStateValueList(*objs); freeCalledList(*called); freeStateValueList(*ways); return null; }
                                    let lms = lm_opt.?;
                                    for (rv of lms.slice()) ways.push(StateValue{ state: rv.state.cloneState(), val: rv.val.cloneVal() });
                                    freeStateValueList(*lms); handled_list = true;
                                }
                            }, else => {},
                        }
                    }
                    if (handled_list) continue; const ks: ([]const u8)? = if (kv.has_key) kv.key.slice() else null;
                    const rd_opt = _.readField(kv.state.cloneState(), &ov.val, ks);
                    if (rd_opt == null) { freeStateKeyList(*keys); freeStateValueList(*objs); freeCalledList(*called); freeStateValueList(*ways); return null; }
                    let rds = rd_opt.?;
                    for (rv of rds.slice()) called.push(CalledItem{ state: rv.state.cloneState(), func: rv.val.cloneVal(), receiver: ov.val.cloneVal() });
                    freeStateValueList(*rds);
                }
                freeStateKeyList(*keys);
            }
            freeStateValueList(*objs);
        } else {
            const fn_opt = _.evaluate(state.cloneState(), callee); if (fn_opt == null) return null; let fns = fn_opt.?;
            for (fv of fns.slice()) called.push(CalledItem{ state: fv.state.cloneState(), func: fv.val.cloneVal(), receiver: undefinedVal() });
            freeStateValueList(*fns);
        }
        for (item of called.slice()) {
            const is_known = switch (item.func) { .Function => true, else => false };
            const args_opt = _.evaluateEach(item.state.cloneState(), hir_v.ids(call.args), !is_known);
            if (args_opt == null) { freeCalledList(*called); freeStateValueList(*ways); return null; }
            let args_list = args_opt.?;
            for (svs of args_list.slice()) {
                switch (item.func) {
                    .Function fid => {
                        const res_opt = _.callFunction(svs.state.cloneState(), fid, item.receiver.cloneVal(), svs.vals.slice());
                        if (res_opt == null) { freeStateValuesList(*args_list); freeCalledList(*called); freeStateValueList(*ways); return null; }
                        let res = res_opt.?;
                        for (rv of res.slice()) ways.push(StateValue{ state: rv.state.cloneState(), val: rv.val.cloneVal() });
                        freeStateValueList(*res);
                    },
                    else => {
                        let res = _.callUnknown(svs.state.cloneState(), &item.receiver, svs.vals.slice());
                        for (rv of res.slice()) ways.push(StateValue{ state: rv.state.cloneState(), val: rv.val.cloneVal() });
                        freeStateValueList(*res);
                    },
                }
            }
            freeStateValuesList(*args_list);
        }
        freeCalledList(*called); return ways;
    }
    fn callUnknown(*_, state: State, receiver: *const Value, passed: []const Value): StateValueList {
        let st = state.cloneState();
        for (v of passed) { _.escape(&st, &v); _.share(*st, &v); }
        _.escape(&st, receiver); _.share(*st, receiver);
        if (!_.attempts.isEmpty()) _.attempts.sliceMut()[_.attempts.len() - 1].has_calls = true;
        return _.oneVal(st.cloneState(), .Unknown);
    }
    fn notePathParts(*_, state: *const State, parts: []const Value) {
        for (p of parts) {
            const is_txt = switch (p) {
                .Held h => switch (h) {
                    .Text => true, .Resolved => true,
                    .Primitive c => switch (c) { .String => true, else => false },
                    .Url => false,
                }, else => false,
            };
            if (!is_txt) { _.notePossibleThrow(state); return; }
        }
    }
    fn joinPath(parts: []const Value, function: PathFunction): Value {
        let converted = List<Value>.withCapacity(parts.len); for (p of parts) converted.push(unsafe { withText(_.follower, &p) });
        const joined = joinWholeTexts(converted.slice(), function); freeValueList(*converted);
        if (path := joined) return Value{ Held: Held{ Text: move path } }; return .Unknown;
    }
    fn assignObjects(*_, state: State, call: Call): StateValueList? {
        const hir_v = hirOf(_.follower); const ev_opt = _.evaluateAll(state.cloneState(), hir_v.ids(call.args));
        if (ev_opt == null) return null; let evs = ev_opt.?; let ways = StateValueList{};
        for (svs of evs.slice()) {
            let st = svs.state.cloneState(); const passed = svs.vals.slice();
            if (passed.len == 0) { st.~init(); freeStateValuesList(*evs); freeStateValueList(*ways); return null; }
            let target_id: usize? = null;
            switch (passed[0]) { .Object id => { target_id = id; }, else => {} }
            if (target_id == null) { st.~init(); freeStateValuesList(*evs); freeStateValueList(*ways); return null; }
            let si: usize = 1;
            while (si < passed.len) : (si += 1) {
                switch (passed[si]) {
                    .Object src_id => {
                        if (src_id >= st.objects.len()) { st.~init(); freeStateValuesList(*evs); freeStateValueList(*ways); return null; }
                        let copy_fs = List<ObjectField>{};
                        for (f of st.objects.slice()[src_id].fields.slice()) copy_fs.push(f.cloneField());
                        for (f of copy_fs.slice()) _.setField(*st, target_id.?, f.key.slice(), f.val.cloneVal());
                        freeFieldList(*copy_fs);
                    },
                    .Held h => {
                        const is_ok_prim = switch (h) { .Primitive c => switch (c) { .String => false, else => true }, else => false };
                        if (!is_ok_prim) { st.~init(); freeStateValuesList(*evs); freeStateValueList(*ways); return null; }
                    }, else => { st.~init(); freeStateValuesList(*evs); freeStateValueList(*ways); return null; },
                }
            }
            ways.push(StateValue{ state: st.cloneState(), val: Value{ Object: target_id.? } });
        }
        freeStateValuesList(*evs); return ways;
    }
    fn callListMethod(*_, state: State, list_id: usize, method: []const u8, call: Call): StateValueList? {
        const hir_v = hirOf(_.follower); const ev_opt = _.evaluateAll(state.cloneState(), hir_v.ids(call.args));
        if (ev_opt == null) return null; let evs = ev_opt.?; let ways = StateValueList{};
        for (svs of evs.slice()) {
            let st = svs.state.cloneState(); const passed = svs.vals.slice();
            if (bytesEql(method, "push")) {
                _.noteChange(list_id);
                for (v of passed) {
                    if (list_id < st.objects.len()) {
                        const place = st.objects.slice()[list_id].fields.len();
                        st.objects.sliceMut()[list_id].fields.push(ObjectField{ key: formatUsize(place), val: v.cloneVal() });
                    }
                }
                ways.push(StateValue{ state: st.cloneState(), val: .Unknown }); continue;
            }
            if ((bytesEql(method, "forEach") || bytesEql(method, "map")) && passed.len > 0) {
                let cb_fn: FnId? = null;
                switch (passed[0]) { .Function fid => { cb_fn = fid; }, else => {} }
                if (fid := cb_fn) {
                    st.markRead(list_id); let items = List<Value>{};
                    if (list_id < st.objects.len()) { for (f of st.objects.slice()[list_id].fields.slice()) items.push(f.val.cloneVal()); }
                    let running = StateValuesList{}; running.push(StateValues{ state: st.cloneState() });
                    for (item of items.slice()) {
                        let after = StateValuesList{};
                        for (r of running.slice()) {
                            let cb_args: [3]Value = [ item.cloneVal(), .Unknown, Value{ Object: list_id } ];
                            const cal_opt = _.callFunction(r.state.cloneState(), fid, undefinedVal(), cb_args[0..3]);
                            cb_args[0].deinit(); cb_args[1].deinit(); cb_args[2].deinit();
                            if (cal_opt == null) { freeValueList(*items); freeStateValuesList(*running); freeStateValuesList(*after); freeStateValuesList(*evs); freeStateValueList(*ways); return null; }
                            let cals = cal_opt.?;
                            for (cv of cals.slice()) {
                                let made = List<Value>.withCapacity(r.vals.len() + 1);
                                for (m of r.vals.slice()) made.push(m.cloneVal()); made.push(cv.val.cloneVal());
                                after.push(StateValues{ state: cv.state.cloneState(), vals: move made });
                            }
                            freeStateValueList(*cals);
                        }
                        freeStateValuesList(*running); const lim_opt = _.limitStateValues(move after);
                        if (lim_opt == null) { freeValueList(*items); freeStateValuesList(*evs); freeStateValueList(*ways); return null; }
                        running = lim_opt.?;
                    }
                    freeValueList(*items); const is_map = bytesEql(method, "map");
                    for (r of running.slice()) {
                        let rst = r.state.cloneState();
                        const res_v = if (is_map) rst.addObject(listOf(r.vals.slice())) else undefinedVal();
                        ways.push(StateValue{ state: move rst, val: move res_v });
                    }
                    freeStateValuesList(*running); continue;
                }
            }
            if (bytesEql(method, "pop") || bytesEql(method, "shift") || bytesEql(method, "unshift")
                || bytesEql(method, "splice") || bytesEql(method, "sort") || bytesEql(method, "reverse") || bytesEql(method, "fill")) {
                st.~init(); freeStateValuesList(*evs); freeStateValueList(*ways); return null;
            }
            const recv = Value{ Object: list_id }; let unk = _.callUnknown(st.cloneState(), &recv, passed);
            for (u of unk.slice()) ways.push(StateValue{ state: u.state.cloneState(), val: u.val.cloneVal() });
            freeStateValueList(*unk);
        }
        freeStateValuesList(*evs); return ways;
    }
    fn callFunction(*_, state: State, func: FnId, receiver: Value, passed: []const Value): StateValueList? {
        const hir_v = hirOf(_.follower);
        if (func >= hir_v.fns.len) {   return null; }
        const f_info = hir_v.fns[func];
        const is_refused = ((f_info.flags & (FLAG_ASYNC | FLAG_GENERATOR)) != 0)
            || containsU32(_.functions_running.slice(), func)
            || _.functions_running.len() >= DEEPEST_CALL;
        if (is_refused) {
            let st = state.cloneState(); _.notePossibleThrow(&st); const fv = Value{ Function: func }; _.escape(&st, &fv);
            for (v of passed) { _.escape(&st, &v); _.share(*st, &v); }
            _.escape(&st, &receiver); _.share(*st, &receiver); return _.oneVal(st.cloneState(), .Unknown);
        }
        * = insertUniqueU32(*_.functions_run, func); _.calls.push(func); _.functions_running.push(func);
        const is_arrow = f_info.kind == .Arrow; if (!is_arrow) _.receivers.push(receiver.cloneVal()); let states = StateList{};
        states.push(state.cloneState()); let is_followed = true; const param_ids = hir_v.ids(f_info.params); let place: usize = 0;
        while (place < param_ids.len) : (place += 1) {
            const pid = param_ids[place];
            if (pid >= hir_v.params.len) { is_followed = false; break; }
            const param = hir_v.params[pid]; let after = StateList{};
            for (st of states.slice()) {
                let cur = st.cloneState();
                const val = if ((param.flags & FLAG_REST) != 0)
                    cur.addObject(listOf(if (place < passed.len) passed[place..passed.len] else passed[passed.len..passed.len]))
                else if (place < passed.len)
                    passed[place].cloneVal()
                else
                    undefinedVal();
                const od_opt = _.orDefault(cur.cloneState(), val.cloneVal(), param.default_expr);
                if (od_opt == null) { is_followed = false; continue; }
                let ods = od_opt.?;
                for (ov of ods.slice()) {
                    const b_opt = _.bind(ov.state.cloneState(), param.pat, ov.val.cloneVal());
                    if (b_opt == null) { is_followed = false; continue; }
                    let bs = b_opt.?; for (bst of bs.slice()) after.push(bst.cloneState()); freeStateList(*bs);
                }
                freeStateValueList(*ods);
            }
            freeStateList(*states); states = move after;
        }
        let ways = StateValueList{};
        for (st of states.slice()) {
            switch (f_info.body) {
                .Expr expr_id => {
                    const ran_opt = _.evaluate(st.cloneState(), expr_id);
                    if (ran_opt != null) {
                        let r = ran_opt.?;
                        for (sv of r.slice()) ways.push(StateValue{ state: sv.state.cloneState(), val: sv.val.cloneVal() });
                        freeStateValueList(*r);
                    } else { is_followed = false; }
                },
                .Block stmts => {
                    const ran_opt = _.runList(st.cloneState(), stmts);
                    if (ran_opt != null) {
                        let r = ran_opt.?;
                        for (sf of r.slice()) {
                            const ret_val = switch (sf.flow) { .Return v => v.cloneVal(), else => undefinedVal() };
                            ways.push(StateValue{ state: sf.state.cloneState(), val: move ret_val });
                        }
                        freeStateFlowList(*r);
                    } else { is_followed = false; }
                },
                .None => { is_followed = false; },
            }
        }
        freeStateList(*states);
        if (!is_arrow) { if (!_.receivers.isEmpty()) { let r = _.receivers.pop().?; r.deinit(); } }
        * = _.functions_running.pop();
        if (_.throws.areFollowed() && !containsU32(_.throws.functions_around_code.slice(), func)) {
            let ws = ways.sliceMut(); let wi: usize = 0; while (wi < ws.len) : (wi += 1) _.forgetVariables(*ws[wi].state, func);
        }
        if (!is_followed) { freeStateValueList(*ways); return null; }
        return _.mergeValues(move ways);
    }
    fn forgetVariables(state: *State, func: FnId) {
        const bound_v = boundOf(_.follower); const target_unit = CodeUnit{ tag: .Function, fn_id: func };
        let kept_vars = List<VarEntry>{}; let vs = state.variables.sliceMut(); let i: usize = 0;
        while (i < vs.len) : (i += 1) {
            const unit = bound_v.codeUnit(bound_v.symbolScope(vs[i].symbol));
            if (!unit.eql(target_unit)) kept_vars.push(vs[i].cloneEntry()); vs[i].~init();
        }
        state.variables.clear(); for (kv of kept_vars.slice()) state.variables.push(kv.cloneEntry());
        let kvs = kept_vars.sliceMut(); let ki: usize = 0; while (ki < kvs.len) : (ki += 1) kvs[ki].~init();
        let kept_consts = List<ConstTruth>{};
        for (ct of state.constants.slice()) { if (!bound_v.codeUnit(bound_v.symbolScope(ct.symbol)).eql(target_unit)) kept_consts.push(ct); }
        state.constants.clear(); state.constants.extendSlice(kept_consts.slice());
    }
    fn evaluateNew(*_, state: State, call: Call): StateValueList? {
        const hir_v = hirOf(_.follower); const cal_opt = _.evaluate(state.cloneState(), call.callee); if (cal_opt == null) return null;
        let cals = cal_opt.?; let ways = StateValueList{};
        for (cv of cals.slice()) {
            const is_known = switch (cv.val) { .Class => true, else => false };
            const args_opt = _.evaluateEach(cv.state.cloneState(), hir_v.ids(call.args), !is_known);
            if (args_opt == null) { freeStateValueList(*cals); freeStateValueList(*ways); return null; }
            let args_list = args_opt.?;
            for (svs of args_list.slice()) {
                switch (cv.val) {
                    .Class cid => {
                        let st = svs.state.cloneState();
                        const obj_val = st.addObject(Object{ form: ObjectForm{ Instance: cid }, is_shared: false, is_read: false });
                        const con_opt = _.construct(st.cloneState(), cid, &obj_val, svs.vals.slice());
                        if (con_opt == null) { freeStateValuesList(*args_list); freeStateValueList(*cals); freeStateValueList(*ways); return null; }
                        let cons = con_opt.?;
                        for (rv of cons.slice()) ways.push(StateValue{ state: rv.state.cloneState(), val: rv.val.cloneVal() });
                        freeStateValueList(*cons);
                    },
                    else => {
                        const u = undefinedVal(); let unk = _.callUnknown(svs.state.cloneState(), &u, svs.vals.slice());
                        for (rv of unk.slice()) ways.push(StateValue{ state: rv.state.cloneState(), val: rv.val.cloneVal() });
                        freeStateValueList(*unk);
                    },
                }
            }
            freeStateValuesList(*args_list);
        }
        freeStateValueList(*cals); return ways;
    }
    fn runClass(*_, state: State, cls_id: ClassId): StateList? {
        const hir_v = hirOf(_.follower);
        if (cls_id >= hir_v.classes.len) {  return null; }
        let states = StateList{}; states.push(state.cloneState()); const ext = hir_v.classes[cls_id].ext_expr;
        if (ext != NONE_ID) {
            const st = states.pop().?; const ev_opt = _.evaluate(st.cloneState(), ext); if (ev_opt == null) return null;
            let evs = ev_opt.?;
            for (sv of evs.slice()) {
                const is_cls = switch (sv.val) { .Class => true, else => false }; if (!is_cls) _.notePossibleThrow(&sv.state);
                states.push(sv.state.cloneState());
            }
            freeStateValueList(*evs);
        }
        for (mid of hir_v.ids(hir_v.classes[cls_id].members)) {
            if (mid >= hir_v.members.len) { freeStateList(*states); return null; }
            const m = hir_v.members[mid]; const is_comp = switch (m.key) { .Computed => true, else => false };
            if (m.kind == .StaticBlock || is_comp) { freeStateList(*states); return null; }
            if (m.kind != .Property || (m.flags & FLAG_STATIC) == 0 || m.init_expr == NONE_ID) continue; let after = StateList{};
            for (st of states.slice()) {
                _.receivers.push(Value{ Class: cls_id }); const ev_opt = _.evaluate(st.cloneState(), m.init_expr);
                if (!_.receivers.isEmpty()) { let r = _.receivers.pop().?; r.deinit(); }
                if (ev_opt == null) { freeStateList(*states); freeStateList(*after); return null; }
                let evs = ev_opt.?; for (sv of evs.slice()) after.push(sv.state.cloneState()); freeStateValueList(*evs);
            }
            freeStateList(*states); states = move after;
        }
        return states;
    }
    fn construct(*_, state: State, cls_id: ClassId, obj: *const Value, passed: []const Value): StateValueList? {
        if (_.functions_running.len() >= DEEPEST_CALL || _.constructions_running >= DEEPEST_CONSTRUCTION) { return null; }
        _.constructions_running += 1; const made = _.runConstruction(state.cloneState(), cls_id, obj, passed);
        _.constructions_running -= 1; return made;
    }
    fn runConstruction(*_, state: State, cls_id: ClassId, obj: *const Value, passed: []const Value): StateValueList? {
        const hir_v = hirOf(_.follower);
        if (cls_id >= hir_v.classes.len) {  return null; }
        let ctor_fn: FnId? = null;
        for (mid of hir_v.ids(hir_v.classes[cls_id].members)) {
            if (mid < hir_v.members.len && hir_v.members[mid].kind == .Constructor) { ctor_fn = hir_v.members[mid].func; break; }
        }
        const extended = _.findClassExtended(cls_id);
        if (hir_v.classes[cls_id].ext_expr != NONE_ID && extended == null) {  return null; }
        let states = StateList{};
        if (ext_cls := extended) {
            if (ctor_fn != null) {
                states.push(state.cloneState());
            } else {
                const par_opt = _.constructParent(state.cloneState(), ext_cls, obj, passed); if (par_opt == null) return null;
                const init_opt = _.initializeFields(par_opt.?, cls_id, obj); if (init_opt == null) return null; states = init_opt.?;
            }
        } else {
            let one_st = StateList{}; one_st.push(state.cloneState()); const init_opt = _.initializeFields(move one_st, cls_id, obj);
            if (init_opt == null) return null; states = init_opt.?;
        }
        if (ctor_fn == null) {
            let out = StateValueList.withCapacity(states.len());
            for (st of states.slice()) out.push(StateValue{ state: st.cloneState(), val: obj.cloneVal() }); freeStateList(*states);
            return out;
        }
        let made = StateValueList{};
        for (st of states.slice()) {
            const cal_opt = _.callFunction(st.cloneState(), ctor_fn.?, obj.cloneVal(), passed);
            if (cal_opt == null) { freeStateList(*states); freeStateValueList(*made); return null; }
            let cals = cal_opt.?;
            for (cv of cals.slice()) {
                const is_held = switch (cv.val) { .Held => true, else => false };
                const out_v = if (is_held) obj.cloneVal() else cv.val.cloneVal();
                made.push(StateValue{ state: cv.state.cloneState(), val: move out_v });
            }
            freeStateValueList(*cals);
        }
        freeStateList(*states); return made;
    }
    fn constructParent(*_, state: State, cls_id: ClassId, obj: *const Value, passed: []const Value): StateList? {
        const made_opt = _.construct(state.cloneState(), cls_id, obj, passed); if (made_opt == null) return null;
        let made = made_opt.?; let out = StateList.withCapacity(made.len());
        for (sv of made.slice()) {
            if (!sv.val.eql(obj.*)) { freeStateValueList(*made); freeStateList(*out); return null; }
            out.push(sv.state.cloneState());
        }
        freeStateValueList(*made); return out;
    }
    fn initializeFields(*_, move states_in: StateList, cls_id: ClassId, obj: *const Value): StateList? {
        const hir_v = hirOf(_.follower); const atoms_v = atomsOf(_.follower); let obj_id: usize? = null;
        switch (obj.*) { .Object id => { obj_id = id; }, else => {} }
        if (obj_id == null || cls_id >= hir_v.classes.len) { freeStateList(*states_in); return null; }
        let states = move states_in;
        for (mid of hir_v.ids(hir_v.classes[cls_id].members)) {
            if (mid >= hir_v.members.len) { freeStateList(*states); return null; }
            const m = hir_v.members[mid]; if (m.kind != .Property || (m.flags & FLAG_STATIC) != 0) continue;
            let name_atom: Atom? = null;
            switch (m.key) { .Name na => { name_atom = na; }, else => {} }
            if (name_atom == null) { freeStateList(*states); return null; }
            const key_s = atoms_v.bytes(name_atom.?); let after = StateList{};
            for (st of states.slice()) {
                let cur = st.cloneState();
                if (m.init_expr == NONE_ID) { _.setField(*cur, obj_id.?, key_s, undefinedVal()); after.push(cur.cloneState()); continue; }
                _.receivers.push(obj.cloneVal()); const ev_opt = _.evaluate(cur.cloneState(), m.init_expr);
                if (!_.receivers.isEmpty()) { let r = _.receivers.pop().?; r.deinit(); }
                if (ev_opt == null) { freeStateList(*states); freeStateList(*after); return null; }
                let evs = ev_opt.?;
                for (sv of evs.slice()) { let nst = sv.state.cloneState(); _.setField(*nst, obj_id.?, key_s, sv.val.cloneVal()); after.push(move nst); }
                freeStateValueList(*evs);
            }
            freeStateList(*states); states = move after;
        }
        return states;
    }
    fn callSuper(*_, state: State, e: ExprId, call: Call): StateValueList? {
        const hir_v = hirOf(_.follower); const bound_v = boundOf(_.follower); let ctor_fn: FnId? = null;
        switch (_.findAround(bound_v.parentOfExpr(e))) { .Function f => { ctor_fn = f; }, else => {} }
        if (ctor_fn == null || ctor_fn.? >= bound_v.fn_owners.len) {  return null; }
        let member_id: MemberId? = null;
        switch (bound_v.fn_owners[ctor_fn.?]) { .Member m => { member_id = m; }, else => {} }
        if (member_id == null || member_id.? >= bound_v.member_owners.len) {  return null; }
        let cls_id: ClassId? = null;
        switch (bound_v.member_owners[member_id.?]) { .Class c => { cls_id = c; }, else => {} }
        if (cls_id == null || _.receivers.isEmpty()) {  return null; }
        let obj = _.receivers.slice()[_.receivers.len() - 1].cloneVal(); const ext_opt = _.findClassExtended(cls_id.?);
        if (ext_opt == null) { obj.deinit();  return null; }
        const ev_opt = _.evaluateAll(state.cloneState(), hir_v.ids(call.args));
        if (ev_opt == null) { obj.deinit(); return null; }
        let evs = ev_opt.?; let ways = StateValueList{};
        for (svs of evs.slice()) {
            const par_opt = _.constructParent(svs.state.cloneState(), ext_opt.?, &obj, svs.vals.slice());
            if (par_opt == null) { obj.deinit(); freeStateValuesList(*evs); freeStateValueList(*ways); return null; }
            const init_opt = _.initializeFields(par_opt.?, cls_id.?, &obj);
            if (init_opt == null) { obj.deinit(); freeStateValuesList(*evs); freeStateValueList(*ways); return null; }
            let inits = init_opt.?; for (ist of inits.slice()) ways.push(StateValue{ state: ist.cloneState(), val: undefinedVal() });
            freeStateList(*inits);
        }
        obj.deinit(); freeStateValuesList(*evs); return ways;
    }
    ~init() {
        _.operands.~init(); let ss = _.seen.sliceMut(); let si: usize = 0; while (si < ss.len) : (si += 1) ss[si].~init();
        _.seen.~init(); _.functions_run.~init(); _.escaped.~init(); _.escaped_classes.~init();
        let ks = _.keys_read.sliceMut(); let ki: usize = 0; while (ki < ks.len) : (ki += 1) ks[ki].~init(); _.keys_read.~init();
        _.symbols_read.~init(); freeStateList(*_.ends); _.ends.~init();
        _.unreachable_fns.~init(); _.calls.~init(); _.loops.~init(); _.functions_running.~init();
        freeValueList(*_.receivers); _.receivers.~init();
        let att_s = _.attempts.sliceMut(); let ai: usize = 0; while (ai < att_s.len) : (ai += 1) att_s[ai].~init(); _.attempts.~init();
        _.throws.~init();
    }
}
pub fn findExecutedValues(follower: *const Follower!, queries: []const OperandQuery): List<ExecutedEntry> {
    let out = List<ExecutedEntry>{}; let operands = List<ExprId>{};
    for (q of queries) { if (unsafe { mayDependOnStores(follower, q.operand, q.has_path) }) { * = insertUniqueU32(*operands, q.operand); } }
    if (operands.isEmpty()) return out; let operands_copy = operands.cloneList();
    let exec = Execution.new(follower, move operands, Throws.ignored()); let known = exec.findKnownValues();
    const may_throw = exec.may_throw && !known.isEmpty(); let thrown = List<SeenEntry>{};
    if (may_throw) {
        let throws = unsafe { Throws.followedIn(&follower.bound) };
        let exec2 = Execution.new(follower, move operands_copy, move throws); thrown = exec2.findKnownValues();
    }
    let ks = known.sliceMut(); let i: usize = 0;
    while (i < ks.len) : (i += 1) {
        let vals = List<Held>.withCapacity(ks[i].values.len()); for (v of ks[i].values.slice()) vals.push(v.cloneHeld());
        let found_thrown = false; let ts = thrown.sliceMut(); let j: usize = 0;
        while (j < ts.len) : (j += 1) {
            if (ts[j].operand == ks[i].operand) {
                found_thrown = true;
                for (tv of ts[j].values.slice()) { if (!heldListContains(vals.slice(), &tv)) vals.push(tv.cloneHeld()); }
                break;
            }
        }
        const are_all = !may_throw || found_thrown;
        out.push(ExecutedEntry{ operand: ks[i].operand, executed: ExecutedValues{ values: move vals, are_all: are_all }, });
        ks[i].~init();
    }
    let ts = thrown.sliceMut(); let j: usize = 0; while (j < ts.len) : (j += 1) ts[j].~init(); return out;
}
