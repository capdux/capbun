// Source: bun-v1.5.0 src/sema/check/aot/inferred_from_use.rs | Eco: standalone
// AOT type inference from usage: subject graph, cycle detection (Tarjan SCC),
// persistent usage trees (patricia-trie MembersByName + DAG OrderOfNames),
// budget-bounded merging, call/receiver/member/int32/class inference queries.
pub const NONE_ID: u32 = 0xFFFF_FFFF; pub const TYPE_ID_ANY: u32 = 1; pub const TYPE_ID_NEVER: u32 = 2;
pub const TYPE_ID_UNKNOWN: u32 = 3; pub const TYPE_ID_NUMBER: u32 = 4; pub const TYPE_ID_STRING: u32 = 5;
pub const TYPE_ID_BOOLEAN: u32 = 6; pub const TYPE_ID_BIGINT: u32 = 7; pub const TYPE_ID_OBJECT: u32 = 8;
pub const TYPE_ID_UNDEFINED: u32 = 9; pub const TYPE_ID_NULL: u32 = 10; pub const TYPE_ID_VOID: u32 = 11;
pub const TYPE_ID_UNRESOLVED: u32 = 0xFFFF_FFFE; pub const TF_OBJECT: u64 = 1 << 2;
pub const TF_NULLABLE: u64 = 1 << 3; pub const TF_STRING_LIKE: u64 = 1 << 4;
pub const TF_NUMBER_LIKE: u64 = 1 << 5; pub const TF_ARRAY_OR_TUPLE: u64 = 1 << 6; pub const ATOM_LENGTH: u32 = 1;
pub const ATOM_CALL: u32 = 2; pub const ATOM_APPLY: u32 = 3; pub const ATOM_PROTOTYPE: u32 = 4;
pub const ATOM_FUNCTION: u32 = 5; pub const ATOM_CALLABLE_FUNCTION: u32 = 6; pub const ATOM_OBJECT: u32 = 7;
pub const ATOM_MAP: u32 = 8; pub const ATOM_SET: u32 = 9; pub const ATOM_WEAK_MAP: u32 = 10;
pub const ATOM_PROMISE: u32 = 11; pub const ATOM_REGEXP: u32 = 12; pub const ATOM_ERROR: u32 = 13;
pub const ATOM_SYMBOL: u32 = 14; pub const ATOM_ITERATOR: u32 = 15; pub const FLAG_NONE: u16 = 0;
pub const FLAG_REST: u16 = 1 << 0; pub const FLAG_ASYNC: u16 = 1 << 1; pub const FLAG_GENERATOR: u16 = 1 << 2;
pub const FLAG_STATIC: u16 = 1 << 3; pub const EXPR_FLAG_OPTIONAL_CHAIN_LINK: u16 = 1 << 0;
pub const PROP_FLAG_NONE: u16 = 0; pub const PROP_FLAG_OPTIONAL: u16 = 1 << 0;
pub const PROP_FLAG_METHOD: u16 = 1 << 1; pub const PROP_FLAG_READONLY: u16 = 1 << 2;
pub type Atom = u32; pub type FileId = u32; pub type Sym = u32; pub type SymbolId = u32; pub type ExprId = u32;
pub type StmtId = u32; pub type PatId = u32; pub type ParamId = u32; pub type PropId = u32;
pub type MemberId = u32; pub type VarDeclId = u32; pub type CallId = u32; pub type FnId = u32;
pub type ClassId = u32; pub type ScopeId = u32; pub type SigId = u32; pub type TypeId = u32;
pub type MapperId = u32; pub type BranchId = u32; pub type BuiltinClassIndex = u32;
pub const MAPPER_IDENTITY: MapperId = 0;
pub fn idIsNone(id: u32): bool { return id == NONE_ID; }
pub fn idIsSome(id: u32): bool { return id != NONE_ID; }
pub fn idSome(id: u32): u32? { if (id == NONE_ID) return null; return id; }
pub fn typeIsNever(ty: TypeId): bool { return ty == TYPE_ID_NEVER; }
pub fn numberOfPair(hi: u32, lo: u32): u64 { return ((hi as u64) << 32) | (lo as u64); }
// Core Safe RAII Containers (VecBuf, MapEntry, AssocMap)
pub struct VecBuf<T> {
    ptr: ([*]T!)? = null,
    len: usize = 0,
    cap: usize = 0,
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn isEmpty(): bool { return _.len == 0; }
    fn reserve(*_, extra: usize) {
        const need = _.len + extra;
        if (need <= _.cap) return;
        let nc = if (_.cap == 0) 8 else _.cap;
        while (nc < need) nc *= 2;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap = mem.len;
        }
    }
    fn push(*_, item: T) {
        if (_.len == _.cap) _.reserve(1);
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        return unsafe { _.ptr.?[_.len] };
    }
    fn last(): T? {
        if (_.len == 0) return null;
        return unsafe { _.ptr.?[_.len - 1] };
    }
    fn lastPtr(*_): (*T!)? {
        if (_.len == 0) return null;
        return unsafe { &_.ptr.?[_.len - 1] };
    }
    fn get(idx: usize): T? {
        if (idx >= _.len) return null;
        return unsafe { _.ptr.?[idx] };
    }
    fn getPtr(*_, idx: usize): (*T!)? {
        if (idx >= _.len) return null;
        return unsafe { &_.ptr.?[idx] };
    }
    fn set(*_, idx: usize, val: T) {
        if (idx < _.len) unsafe { _.ptr.?[idx] = val; }
    }
    fn clear(*_) { _.len = 0; }
    fn truncate(*_, new_len: usize) { if (new_len < _.len) _.len = new_len; }
    fn reverseRange(*_, start: usize) {
        if (start >= _.len) return;
        let lo = start;
        let hi = _.len - 1;
        while (lo < hi) {
            unsafe {
                const tmp = _.ptr.?[lo];
                _.ptr.?[lo] = _.ptr.?[hi];
                _.ptr.?[hi] = tmp;
            }
            lo += 1;
            hi -= 1;
        }
    }
    fn cloneShallow(): VecBuf<T> {
        let out = VecBuf<T>{};
        if (_.len == 0) return out;
        out.reserve(_.len);
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            out.push(unsafe { _.ptr.?[i] });
        }
        return out;
    }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap]); }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}
pub fn vecContainsU32(vec: VecBuf<u32>, needle: u32): bool {
    for (v of vec.slice()) { if (v == needle) return true; }
    return false;
}
pub fn vecPushUniqueU32(vec: *VecBuf<u32>, val: u32): bool {
    if (vecContainsU32(vec.*, val)) return false;
    vec.push(val);
    return true;
}
pub fn sliceContainsU32(items: []const u32, needle: u32): bool {
    for (v of items) { if (v == needle) return true; }
    return false;
}
pub fn sortU32Slice(items: []u32) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1] > key) : (j -= 1) { items[j] = items[j - 1]; }
        items[j] = key;
    }
}
pub fn dedupU32Vec(vec: *VecBuf<u32>) {
    if (vec.len < 2) return;
    let write: usize = 1;
    let read: usize = 1;
    while (read < vec.len) : (read += 1) {
        const cur = vec.get(read).?;
        const prev = vec.get(write - 1).?;
        if (cur != prev) { vec.set(write, cur); write += 1; }
    }
    vec.truncate(write);
}
// Standalone External Domain Types (HIR, Bind, Types, Answers, Checker)
pub enum FileRole: u8 { Checked, Inferred, TypesOnly, }
pub enum ClassSide: u8 { Instance, Static, }
pub enum GaveUp: u8 { Unresolved, ErrorType, FlowAnalysisDisabled, UnreachedNode, OutOfStack, }
pub enum QueryLimit: u8 { TermsReadForProduct, InferenceNodes, }
pub enum ObjectMemberKind: u8 { Property, Method, Getter, Setter, }
pub enum SignatureKind: u8 { Call, Construct, }
pub enum VarKind: u8 { Var, Let, Const, }
pub enum Chain: u8 { No, Start, Continue, }
pub enum UnOp: u8 {
    Plus,
    Minus,
    BitNot,
    PreInc,
    PreDec,
    PostInc,
    PostDec,
    Not,
    Typeof,
    Void,
    Delete,
}
pub enum BinOp: u8 {
    Add,
    Sub,
    Mul,
    Div,
    Rem,
    Pow,
    Shl,
    Shr,
    UShr,
    BitAnd,
    BitOr,
    BitXor,
    Lt,
    Le,
    Gt,
    Ge,
    EqEq,
    NotEq,
    EqEqEq,
    NotEqEq,
    And,
    Or,
    Nullish,
    In,
    Instanceof,
    Comma,
}
pub enum ExprTag: u8 {
    Ident,
    This,
    Call,
    New,
    Dot,
    Index,
    Object,
    Array,
    Other,
}
pub enum FnKind: u8 {
    Decl,
    Expr,
    Arrow,
    Method,
    Getter,
    Setter,
    Constructor,
    StaticBlock,
    CallSignature,
    ConstructSignature,
    FunctionType,
    ConstructorType,
    IndexSignature,
}
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread, }
pub enum MemberKind: u8 {
    Property,
    Method,
    Getter,
    Setter,
    Constructor,
    IndexSignature,
    StaticBlock,
}
pub struct IdRange {
    start: u32 = 0,
    len: u32 = 0,
    fn isEmpty(): bool { return _.len == 0; }
    fn count(): usize { return _.len as usize; }
    fn at(idx: usize): u32 { return _.start + (idx as u32); }
    fn positionOf(id: u32): usize? {
        if (id >= _.start && id < _.start + _.len) { return (id - _.start) as usize; }
        return null;
    }
}
pub struct ClassRef {
    file: FileId = NONE_ID,
    cls: ClassId = NONE_ID,
    fn eql(other: ClassRef): bool { return _.file == other.file && _.cls == other.cls; }
    fn cmp(other: ClassRef): i8 {
        if (_.file != other.file) return if (_.file < other.file) -1 else 1;
        if (_.cls != other.cls) return if (_.cls < other.cls) -1 else 1;
        return 0;
    }
}
pub struct FunctionRef {
    file: FileId = NONE_ID,
    function: FnId = NONE_ID,
    fn eql(other: FunctionRef): bool { return _.file == other.file && _.function == other.function; }
    fn cmp(other: FunctionRef): i8 {
        if (_.file != other.file) return if (_.file < other.file) -1 else 1;
        if (_.function != other.function) return if (_.function < other.function) -1 else 1;
        return 0;
    }
}
pub union(enum) ClassDeclaration {
    Class: ClassRef,
    Function: FunctionRef,
    fn eql(other: ClassDeclaration): bool {
        return switch (_) {
            .Class a => switch (other) { .Class b => a.eql(b), .Function => false, },
            .Function a => switch (other) { .Function b => a.eql(b), .Class => false, },
        };
    }
    fn sortKey(): u64 {
        return switch (_) {
            .Class c => numberOfPair(c.file, c.cls),
            .Function f => (1 as u64 << 63) | numberOfPair(f.file, f.function),
        };
    }
}
pub union(enum) MemberName {
    String: Atom,
    Private: Atom,
    Computed: u32,
    fn eql(other: MemberName): bool {
        return switch (_) {
            .String a => switch (other) { .String b => a == b, else => false },
            .Private a => switch (other) { .Private b => a == b, else => false },
            .Computed a => switch (other) { .Computed b => a == b, else => false },
        };
    }
}
pub union(enum) MemberKey { Name: Atom, PrivateName: Atom, Computed: ExprId, }
pub union(enum) PropKey {
    None,
    Name: Atom,
    Private: Atom,
    Computed: ExprId,
    fn eql(other: PropKey): bool {
        return switch (_) {
            .None => switch (other) { .None => true, else => false },
            .Name a => switch (other) { .Name b => a == b, else => false },
            .Private a => switch (other) { .Private b => a == b, else => false },
            .Computed a => switch (other) { .Computed b => a == b, else => false },
        };
    }
}
pub union(enum) Binding { Symbol: SymbolId, Arguments: FnId, CommonJs: u32, Free, }
pub union(enum) Decl {
    Var: PatId,
    Param: PatId,
    Fn: FnId,
    Class: ClassId,
    Interface: u32,
    Alias: u32,
    Enum: u32,
    EnumMember: u32,
    Module: u32,
    TypeParam: u32,
    Other: u32,
}
pub union(enum) Parent {
    None,
    File,
    Expr: ExprId,
    Stmt: StmtId,
    VarInit: VarDeclId,
    Prop: PropId,
    Other,
}
pub union(enum) PatParent { None, Var: VarDeclId, Param: ParamId, Prop: PropId, Elem: u32, }
pub union(enum) FnOwner { None, Stmt: StmtId, Expr: ExprId, Member: MemberId, Type: u32, }
pub union(enum) CodeUnit { File, Function: FnId, FieldInitializer: MemberId, }
pub union(enum) StoreKind { Assign, CompoundAssign: BinOp, Update: UnOp, Destructure, ForIn, ForOf, }
pub struct SymbolStore { kind: StoreKind, target: ExprId, }
pub union(enum) BindingInitializer { None, Function: FnId, Class: ClassId, Expression: ExprId, }
pub enum StoreForm: u8 { Plain, Compound, }
pub union(enum) ThisOwner { Instance: ClassId, Function: FnId, Static: ClassId, }
pub struct ThisStore { owner: ThisOwner, name: Atom, form: StoreForm, value: ExprId, }
pub union(enum) BindingStoreKind { Prototype: ObjectMemberKind, Static: ObjectMemberKind, Other, }
pub struct BindingStore { symbol: SymbolId, kind: BindingStoreKind, name: Atom, value: ExprId, }
pub union(enum) PrototypeOperation { CallFunction: u32, Other, }
pub union(enum) NamedValue { PrototypeOperation: PrototypeOperation, Other, }
pub union(enum) ShapeKind { Class: ClassRef, ClassConstructor: ClassRef, ConstructorFunctionInstance: FunctionRef, Other, }
pub struct TypeShape { kind: ShapeKind = ShapeKind.Other, }
pub struct ObjectLiteralOrigin { file: FileId, pos: u32 }
pub union(enum) ObjectOrigin {
    None,
    ObjectLiteral: ObjectLiteralOrigin,
    Other: u32,
    fn sortKey(): u64 {
        return switch (_) {
            .None => 0,
            .ObjectLiteral o => (1 as u64 << 62) | numberOfPair(o.file, o.pos),
            .Other v => (2 as u64 << 62) | (v as u64),
        };
    }
}
pub struct CheckedTypeResult {
    ok: TypeId? = null,
    gave_up: GaveUp? = null,
    static fn fromOk(ty: TypeId): CheckedTypeResult {
        return CheckedTypeResult{ ok: ty, gave_up: null };
    }
    static fn fromErr(g: GaveUp): CheckedTypeResult {
        return CheckedTypeResult{ ok: null, gave_up: g };
    }
    fn isOk(): bool { return _.ok != null; }
}
pub struct BoolOrGaveUp {
    ok: bool? = null,
    gave_up: GaveUp? = null,
    static fn fromOk(v: bool): BoolOrGaveUp {
        return BoolOrGaveUp{ ok: v, gave_up: null };
    }
    static fn fromErr(g: GaveUp): BoolOrGaveUp {
        return BoolOrGaveUp{ ok: null, gave_up: g };
    }
}
pub struct GivenProduct { is_given: bool = false, ran_out_of_terms: bool = false, }
pub struct ResolvedCall { signature: SigId = NONE_ID, declaration: FunctionRef? = null, }
pub struct SigParam {
    ty: TypeId = TYPE_ID_ANY,
    optional: bool = false,
    rest: bool = false,
    decl_file: FileId = NONE_ID,
    decl_param: ParamId = NONE_ID,
    fn isRest(): bool { return _.rest; }
    fn hasDeclaration(): bool { return _.decl_file != NONE_ID && _.decl_param != NONE_ID; }
}
pub union(enum) PropSource {
    Type: TypeId,
    Decl: u32,
    fn eql(other: PropSource): bool {
        return switch (_) {
            .Type a => switch (other) { .Type b => a == b, else => false },
            .Decl a => switch (other) { .Decl b => a == b, else => false },
        };
    }
}
pub struct Prop {
    name: Atom = 0,
    flags: u16 = PROP_FLAG_NONE,
    source: PropSource = PropSource{ Type: TYPE_ID_ANY },
    mapper: MapperId = MAPPER_IDENTITY,
    name_type: TypeId = TYPE_ID_UNRESOLVED,
}
pub struct MemberLookup {
    kind: u8 = 0, // 0 = Absent, 1 = Member, 2 = Index
    checked: TypeId? = null,
}
pub struct PropertyHolder { id: u32 = 0, }
pub struct ClassMemberSource { is_prototype_store: bool = false, store_expr: ExprId = NONE_ID, }
pub struct ClassShapeMember {
    side: ClassSide = ClassSide.Instance,
    name: MemberName = MemberName{ String: 0 },
    source: ClassMemberSource = ClassMemberSource{},
}
pub struct ClassShape {
    members: VecBuf<ClassShapeMember> = VecBuf<ClassShapeMember>{},
    names_stored_in_prototype: VecBuf<MemberName> = VecBuf<MemberName>{},
}
pub struct CondBranches { yes: ExprId = NONE_ID, no: ExprId = NONE_ID, }
pub struct CallNode {
    callee: ExprId = NONE_ID,
    args: IdRange = IdRange{},
    chain: Chain = Chain.No,
}
pub struct ExprDotData { object: ExprId, name: Atom }
pub struct ExprIndexData { object: ExprId, key: ExprId }
pub struct ExprUnaryData { op: UnOp, arg: ExprId }
pub struct ExprBinaryData { op: BinOp, left: ExprId, right: ExprId }
pub struct ExprAssignData { op: BinOp?, target: ExprId, value: ExprId }
pub struct ExprCondData { test_expr: ExprId, branches: BranchId }
pub union(enum) ExprKind {
    Missing,
    Ident: Atom,
    PrivateIdentifier: Atom,
    This,
    Super,
    Null,
    True,
    False,
    Number: u32,
    String: Atom,
    BigInt: u32,
    Regex,
    Template,
    Array: IdRange,
    Object: IdRange,
    Fn: FnId,
    Class: ClassId,
    Dot: ExprDotData,
    Index: ExprIndexData,
    PrivateDot: ExprDotData,
    Call: CallId,
    New: CallId,
    TaggedTemplate: CallId,
    Spread: ExprId,
    Unary: ExprUnaryData,
    Binary: ExprBinaryData,
    Assign: ExprAssignData,
    Cond: ExprCondData,
    As: ExprId,
    Satisfies: ExprId,
    AsConst: ExprId,
    NonNull: ExprId,
    Instantiation: ExprId,
    Await: ExprId,
    Yield: ExprId,
    Jsx,
    ImportCall,
    ImportMeta,
    NewTarget,
    JsxText,
}
pub struct ExprNode { kind: ExprKind = ExprKind.Missing, pos: u32 = 0, flags: u16 = 0, }
pub struct StmtForOfData { left: StmtId, is_await: bool }
pub union(enum) StmtKind { Empty, Var: IdRange, Return: ExprId, ForOf: StmtForOfData, ForIn, Other, }
pub struct StmtNode { kind: StmtKind = StmtKind.Empty, }
pub union(enum) PatKind { Missing, Ident: Atom, Object: IdRange, Array: IdRange, }
pub struct PatNode { kind: PatKind = PatKind.Missing, pos: u32 = 0, has_type_ann: bool = false, }
pub struct PatPropNode { key: PropKey = PropKey.None, value: PatId = NONE_ID, is_rest: bool = false, }
pub struct PatElemNode { pat: PatId = NONE_ID, is_rest: bool = false, }
pub struct VarDeclNode { pat: PatId = NONE_ID, init_expr: ExprId = NONE_ID, kind: VarKind = VarKind.Let, }
pub struct ParamNode { pat: PatId = NONE_ID, ty: u32 = NONE_ID, default_expr: ExprId = NONE_ID, flags: u16 = FLAG_NONE, }
pub struct PropNode { kind: PropKind = PropKind.Init, key: PropKey = PropKey.None, }
pub struct ClassMemberNode { kind: MemberKind = MemberKind.Property, key: PropKey = PropKey.None, flags: u16 = FLAG_NONE, }
pub struct ClassNode {
    members: IdRange = IdRange{},
    extends_expr: ExprId = NONE_ID,
}
pub union(enum) FnBody { None, Expr: ExprId, Block: IdRange, }
pub struct FnNode {
    kind: FnKind = FnKind.Decl,
    params: IdRange = IdRange{},
    body: FnBody = FnBody.None,
    this_param: u32 = NONE_ID,
    ret: u32 = NONE_ID,
    flags: u16 = FLAG_NONE,
    start: u32 = 0,
}
pub struct HirFile {
    exprs: VecBuf<ExprNode> = VecBuf<ExprNode>{},
    stmts: VecBuf<StmtNode> = VecBuf<StmtNode>{},
    pats: VecBuf<PatNode> = VecBuf<PatNode>{},
    pat_props: VecBuf<PatPropNode> = VecBuf<PatPropNode>{},
    pat_elems: VecBuf<PatElemNode> = VecBuf<PatElemNode>{},
    var_decls: VecBuf<VarDeclNode> = VecBuf<VarDeclNode>{},
    params: VecBuf<ParamNode> = VecBuf<ParamNode>{},
    props: VecBuf<PropNode> = VecBuf<PropNode>{},
    calls: VecBuf<CallNode> = VecBuf<CallNode>{},
    branches: VecBuf<CondBranches> = VecBuf<CondBranches>{},
    fns: VecBuf<FnNode> = VecBuf<FnNode>{},
    classes: VecBuf<ClassNode> = VecBuf<ClassNode>{},
    class_members: VecBuf<ClassMemberNode> = VecBuf<ClassMemberNode>{},
    numbers: VecBuf<f64> = VecBuf<f64>{},
    id_pool: VecBuf<u32> = VecBuf<u32>{},
    fn exprAt(id: ExprId): ExprNode {
        return _.exprs.get(id as usize) ?? ExprNode{};
    }
    fn stmtAt(id: StmtId): StmtNode {
        return _.stmts.get(id as usize) ?? StmtNode{};
    }
    fn patAt(id: PatId): PatNode {
        return _.pats.get(id as usize) ?? PatNode{};
    }
    fn patPropAt(id: u32): PatPropNode {
        return _.pat_props.get(id as usize) ?? PatPropNode{};
    }
    fn patElemAt(id: u32): PatElemNode {
        return _.pat_elems.get(id as usize) ?? PatElemNode{};
    }
    fn varDeclAt(id: VarDeclId): VarDeclNode {
        return _.var_decls.get(id as usize) ?? VarDeclNode{};
    }
    fn paramAt(id: ParamId): ParamNode {
        return _.params.get(id as usize) ?? ParamNode{};
    }
    fn propAt(id: PropId): PropNode {
        return _.props.get(id as usize) ?? PropNode{};
    }
    fn callAt(id: CallId): CallNode {
        return _.calls.get(id as usize) ?? CallNode{};
    }
    fn branchesAt(id: BranchId): CondBranches {
        return _.branches.get(id as usize) ?? CondBranches{};
    }
    fn fnAt(id: FnId): FnNode {
        return _.fns.get(id as usize) ?? FnNode{};
    }
    fn classAt(id: ClassId): ClassNode {
        return _.classes.get(id as usize) ?? ClassNode{};
    }
    fn classMemberAt(id: MemberId): ClassMemberNode {
        return _.class_members.get(id as usize) ?? ClassMemberNode{};
    }
    fn exprFlags(id: ExprId): u16 { return _.exprAt(id).flags; }
    fn idAt(range: IdRange, idx: usize): u32 {
        if (idx >= range.count()) return NONE_ID;
        const slot = range.start as usize + idx;
        return _.id_pool.get(slot) ?? NONE_ID;
    }
    fn memberKey(access: ExprId): MemberKeyWithObj? {
        const node = _.exprAt(access);
        return switch (node.kind) {
            .Dot d => MemberKeyWithObj{ object: d.object, key: MemberKey{ Name: d.name } },
            .PrivateDot d => MemberKeyWithObj{ object: d.object, key: MemberKey{ PrivateName: d.name } },
            .Index d => MemberKeyWithObj{ object: d.object, key: MemberKey{ Computed: d.key } },
            else => null,
        };
    }
    fn runtimeBindingKey(prop_id: u32): PropKey { return _.patPropAt(prop_id).key; }
    fn runtimePropertyKey(prop_id: PropId): PropKey { return _.propAt(prop_id).key; }
}
pub struct MemberKeyWithObj { object: ExprId, key: MemberKey, }
pub struct BoundFnInfo {
    owner: FnOwner = FnOwner.None,
    enclosing: FnId = NONE_ID,
    returns: IdRange = IdRange{},
}
pub struct BoundSymbolInfo {
    decls_start: u32 = 0,
    decls_len: u32 = 0,
    stores_start: u32 = 0,
    stores_len: u32 = 0,
    scope: ScopeId = NONE_ID,
    stable: bool = false,
    stable_beside_evals: bool = false,
}
pub struct BoundFile {
    expr_parents: VecBuf<Parent> = VecBuf<Parent>{},
    pat_parents: VecBuf<PatParent> = VecBuf<PatParent>{},
    param_fns: VecBuf<FnId> = VecBuf<FnId>{},
    prop_owners: VecBuf<ExprId> = VecBuf<ExprId>{},
    fn_symbols: VecBuf<SymbolId> = VecBuf<SymbolId>{},
    class_symbols: VecBuf<SymbolId> = VecBuf<SymbolId>{},
    fns: VecBuf<BoundFnInfo> = VecBuf<BoundFnInfo>{},
    symbols: VecBuf<BoundSymbolInfo> = VecBuf<BoundSymbolInfo>{},
    decls_pool: VecBuf<Decl> = VecBuf<Decl>{},
    stores_pool: VecBuf<SymbolStore> = VecBuf<SymbolStore>{},
    expr_bindings: VecBuf<Binding> = VecBuf<Binding>{},
    pat_bindings: VecBuf<Binding> = VecBuf<Binding>{},
    eval_idents: VecBuf<bool> = VecBuf<bool>{},
    scope_units: VecBuf<CodeUnit> = VecBuf<CodeUnit>{},
    id_pool: VecBuf<u32> = VecBuf<u32>{},
    runtime_computed: bool = false,
    fn parentOfExpr(expr: ExprId): Parent { return _.expr_parents.get(expr as usize) ?? Parent.None; }
    fn patParent(pat: PatId): PatParent { return _.pat_parents.get(pat as usize) ?? PatParent.None; }
    fn paramFn(param: ParamId): FnId { return _.param_fns.get(param as usize) ?? NONE_ID; }
    fn propOwner(prop: PropId): ExprId { return _.prop_owners.get(prop as usize) ?? NONE_ID; }
    fn fnSymbol(fn_id: FnId): SymbolId { return _.fn_symbols.get(fn_id as usize) ?? NONE_ID; }
    fn classSymbol(cls: ClassId): SymbolId { return _.class_symbols.get(cls as usize) ?? NONE_ID; }
    fn fnInfo(fn_id: FnId): BoundFnInfo {
        return _.fns.get(fn_id as usize) ?? BoundFnInfo{};
    }
    fn symbolInfo(sym: SymbolId): BoundSymbolInfo {
        return _.symbols.get(sym as usize) ?? BoundSymbolInfo{};
    }
    fn symbolDecls(sym: SymbolId): []const Decl {
        const info = _.symbolInfo(sym);
        const start = info.decls_start as usize;
        const end = start + (info.decls_len as usize);
        const all = _.decls_pool.slice();
        if (end > all.len) { let empty: [0]Decl = undefined; return empty[0..0]; }
        return all[start..end];
    }
    fn storesTo(sym: SymbolId): []const SymbolStore {
        const info = _.symbolInfo(sym);
        const start = info.stores_start as usize;
        const end = start + (info.stores_len as usize);
        const all = _.stores_pool.slice();
        if (end > all.len) { let empty: [0]SymbolStore = undefined; return empty[0..0]; }
        return all[start..end];
    }
    fn binding(expr: ExprId): Binding { return _.expr_bindings.get(expr as usize) ?? Binding.Free; }
    fn initializedBinding(pat: PatId): Binding { return _.pat_bindings.get(pat as usize) ?? Binding.Free; }
    fn isEvaluatedIdent(expr: ExprId): bool { return _.eval_idents.get(expr as usize) ?? true; }
    fn isStableBinding(sym: SymbolId): bool { return _.symbolInfo(sym).stable; }
    fn isStableBesideEvals(sym: SymbolId): bool { return _.symbolInfo(sym).stable_beside_evals; }
    fn symbolScope(sym: SymbolId): ScopeId { return _.symbolInfo(sym).scope; }
    fn codeUnit(scope: ScopeId): CodeUnit { return _.scope_units.get(scope as usize) ?? CodeUnit.File; }
    fn getAssignmentTarget(hir: *const HirFile, value: ExprId): ExprId? {
        const parent = _.parentOfExpr(value);
        switch (parent) {
            .Expr p => {
                if (idIsNone(p)) return null;
                switch (hir.exprAt(p).kind) {
                    .Assign a => { if (a.target == value) return a.target; return null; },
                    else => return null,
                }
            },
            else => return null,
        }
    }
    fn declaredSymbolOfFn(fn_id: FnId): SymbolId { return _.fnSymbol(fn_id); }
    fn bindingInitializer(hir: *const HirFile, sym: SymbolId): BindingInitializer {
        const decls = _.symbolDecls(sym);
        if (decls.len != 1) return BindingInitializer.None;
        return switch (decls[0]) {
            .Fn f => BindingInitializer{ Function: f },
            .Class c => BindingInitializer{ Class: c },
            .Var pat => switch (_.patParent(pat)) {
                .Var v => {
                    const init_e = hir.varDeclAt(v).init_expr;
                    if (idIsSome(init_e)) return BindingInitializer{ Expression: init_e };
                    return BindingInitializer.None;
                },
                else => BindingInitializer.None,
            },
            else => BindingInitializer.None,
        };
    }
    fn idAt(range: IdRange, idx: usize): u32 {
        if (idx >= range.count()) return NONE_ID;
        return _.id_pool.get(range.start as usize + idx) ?? NONE_ID;
    }
}
// Core Inference Subjects, States, Stacks, and Reference Indexing
pub union(enum) Subject {
    Binding: SymbolId,
    Pattern: PatId,
    This: FnId,
    Field: u32,
    Result: FnId,
    Expression: ExprId,
    Number: SymbolId,
    fn tagOrd(): u8 {
        return switch (_) {
            .Binding => 0,
            .Pattern => 1,
            .This => 2,
            .Field => 3,
            .Result => 4,
            .Expression => 5,
            .Number => 6,
        };
    }
    fn idVal(): u32 {
        return switch (_) {
            .Binding v => v,
            .Pattern v => v,
            .This v => v,
            .Field v => v,
            .Result v => v,
            .Expression v => v,
            .Number v => v,
        };
    }
    fn eql(other: Subject): bool { return _.tagOrd() == other.tagOrd() && _.idVal() == other.idVal(); }
    fn sortKey(): u64 { return ((_.tagOrd() as u64) << 32) | (_.idVal() as u64); }
}
pub fn sortSubjects(items: []Subject) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        const key_val = key.sortKey();
        let j = i;
        while (j > 0 && items[j - 1].sortKey() > key_val) : (j -= 1) { items[j] = items[j - 1]; }
        items[j] = key;
    }
}
pub struct UsageInProgressData { index: usize, assumed: RcUsage? }
pub struct UsageInCycleData { index: usize, found: RcUsage }
pub union(enum) UsageState {
    InProgress: UsageInProgressData,
    InCycle: UsageInCycleData,
    Assumed: RcUsage,
    Known: RcUsage,
    NotKept,
}
pub struct TypeSearchedData { index: u32 }
pub struct TypeMemberData { cycle: u32 }
pub struct TypeInProgressData { depth: u32, assumed: TypeId? }
pub struct TypeInCycleData { found: TypeId, position: u32 }
pub union(enum) TypeState {
    Searched: TypeSearchedData,
    Alone,
    Member: TypeMemberData,
    InProgress: TypeInProgressData,
    InCycle: TypeInCycleData,
    Assumed: TypeId,
    Known: TypeId,
    NotKept,
    fn wasComputed(): bool {
        return switch (_) { .Searched => false, .Alone => false, .Member => false, else => true, };
    }
}
pub struct SubjectSearched {
    subject: Subject,
    index: u32 = 0,
    lowest_index: u32 = 0,
    asks_for: VecBuf<Subject> = VecBuf<Subject>{},
    next: usize = 0,
}
pub struct EnteredSubject { depth: usize = 0, revisited_earlier: usize? = null, }
pub struct SubjectStack {
    depth: usize = 0,
    outermost_revisited: usize? = null,
    fn enter(*_): EnteredSubject {
        const entered = EnteredSubject{ depth: _.depth, revisited_earlier: _.outermost_revisited, };
        _.outermost_revisited = null;
        _.depth += 1;
        return entered;
    }
    fn revisit(*_, depth: usize) {
        if (other := _.outermost_revisited) {
            _.outermost_revisited = if (other < depth) other else depth;
        } else { _.outermost_revisited = depth; }
    }
    fn leave(*_, entered: EnteredSubject): bool {
        _.depth = entered.depth;
        let outer: usize? = null;
        if (d := _.outermost_revisited) {
            if (d < entered.depth) { outer = d; }
        }
        _.outermost_revisited = entered.revisited_earlier;
        if (d := outer) { _.revisit(d); return true; }
        return false;
    }
}
pub struct CycleSlot {
    present: bool = false,
    members: VecBuf<Subject> = VecBuf<Subject>{},
}
pub struct TypesInProgress {
    subjects: SubjectStack = SubjectStack{},
    remaining_types: u64 = 0,
    in_cycles: VecBuf<Subject> = VecBuf<Subject>{},
    first_in_cycle: VecBuf<usize> = VecBuf<usize>{},
    out_of_reach: VecBuf<Subject> = VecBuf<Subject>{},
    is_computing_again: bool = false,
    subjects_not_kept: u64 = 0,
    next_usage_index: usize = 0,
    cycles: VecBuf<CycleSlot> = VecBuf<CycleSlot>{},
    fn enter(*_): EnteredSubject { _.first_in_cycle.push(_.in_cycles.len); return _.subjects.enter(); }
    fn leave(*_, entered: EnteredSubject): bool { * = _.first_in_cycle.pop(); return _.subjects.leave(entered); }
    fn revisitInCycle(*_, position: u32) {
        const pos = position as usize;
        const slice = _.first_in_cycle.slice();
        let lo: usize = 0;
        let hi: usize = slice.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (slice[mid] <= pos) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        const depth = if (lo > 0) lo - 1 else 0;
        _.subjects.revisit(depth);
    }
}
pub struct SymbolExprPair { symbol: SymbolId, expr: ExprId, }
pub struct FnExprPair { function: FnId, expr: ExprId, }
pub struct ReferenceIndex {
    has_bindings: bool = false,
    to_bindings: VecBuf<SymbolExprPair> = VecBuf<SymbolExprPair>{},
    has_this: bool = false,
    to_this: VecBuf<FnExprPair> = VecBuf<FnExprPair>{},
}
pub fn referencesToSymbol(refs: []const SymbolExprPair, subject: SymbolId): []const SymbolExprPair {
    let lo: usize = 0;
    let hi: usize = refs.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (refs[mid].symbol < subject) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    const start = lo;
    lo = start;
    hi = refs.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (refs[mid].symbol == subject) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return refs[start..lo];
}
pub fn referencesToFn(refs: []const FnExprPair, subject: FnId): []const FnExprPair {
    let lo: usize = 0;
    let hi: usize = refs.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (refs[mid].function < subject) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    const start = lo;
    lo = start;
    hi = refs.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (refs[mid].function == subject) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return refs[start..lo];
}
pub fn groupedBySymbol(refs: []const SymbolExprPair): VecBuf<SymbolExprPair> {
    let max_count: usize = 0;
    for (r of refs) { const needed = (r.symbol as usize) + 1; if (needed > max_count) max_count = needed; }
    let next_places = VecBuf<u32>{};
    next_places.reserve(max_count);
    let i: usize = 0;
    while (i < max_count) : (i += 1) { next_places.push(0); }
    for (r of refs) {
        const idx = r.symbol as usize;
        const cur = next_places.get(idx) ?? 0;
        next_places.set(idx, cur + 1);
    }
    let first_place: u32 = 0;
    i = 0;
    while (i < max_count) : (i += 1) {
        const count = next_places.get(i) ?? 0;
        next_places.set(i, first_place);
        first_place += count;
    }
    let grouped = VecBuf<SymbolExprPair>{};
    grouped.reserve(refs.len);
    for (r of refs) { grouped.push(r); }
    for (r of refs) {
        const idx = r.symbol as usize;
        const place = next_places.get(idx) ?? 0;
        grouped.set(place as usize, r);
        next_places.set(idx, place + 1);
    }
    return grouped;
}
// Facts Bitflags, First-Bytes Ordering, Presence
pub const FACT_EMPTY: u16 = 0; pub const FACT_NUMBER: u16 = 1 << 0; pub const FACT_INT32: u16 = 1 << 1;
pub const FACT_KEY: u16 = 1 << 2; pub const FACT_STRING: u16 = 1 << 3; pub const FACT_FUNCTION: u16 = 1 << 4;
pub const FACT_OBJECT: u16 = 1 << 5; pub const FACT_STORED: u16 = 1 << 6; pub const FACT_REQUIRED: u16 = 1 << 7;
pub const FACT_INCOMPLETE: u16 = 1 << 8; pub const FACT_NUMBER_AT_EVERY_VALUE: u16 = (1 << 9) | FACT_NUMBER;
pub const FACT_OBJECT_LITERAL_STORED: u16 = 1 << 10; pub const FACT_UINT32_STORED: u16 = 1 << 11;
pub struct Facts {
    bits: u16 = 0,
    static fn empty(): Facts {
        return Facts{ bits: 0 };
    }
    static fn of(b: u16): Facts {
        return Facts{ bits: b };
    }
    fn isEmpty(): bool { return _.bits == 0; }
    fn contains(other: Facts): bool { return (_.bits & other.bits) == other.bits; }
    fn containsBits(b: u16): bool { return (_.bits & b) == b; }
    fn intersectsBits(b: u16): bool { return (_.bits & b) != 0; }
    fn orWith(*_, other: Facts) { _.bits |= other.bits; }
    fn orBits(*_, b: u16) { _.bits |= b; }
    fn removeBits(*_, b: u16) { _.bits &= ~b; }
    fn eql(other: Facts): bool { return _.bits == other.bits; }
}
pub fn firstBytesOf(name: []const u8): u64 {
    let first: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    const count = if (name.len < 8) name.len else 8;
    let i: usize = 0;
    while (i < count) : (i += 1) { first[i] = name[i]; }
    let acc: u64 = 0;
    i = 0;
    while (i < 8) : (i += 1) { acc = (acc << 8) | (first[i] as u64); }
    return acc;
}
/// Whether a use fails if the value lacks what it reads.
pub enum Presence: u8 { Optional, Required, }
pub fn requiredIf(presence: Presence): Facts {
    return switch (presence) { .Required => Facts.of(FACT_REQUIRED), .Optional => Facts.empty(), };
}
// Persistent OrderOfNames DAG (Iterative Drop) & MembersByName Patricia Trie
pub union(enum) PieceOfOrder { Name: Atom, All: RcOrderOfNames, }
pub struct OrderOfNames {
    pieces: VecBuf<PieceOfOrder> = VecBuf<PieceOfOrder>{},
    weight: u64 = 0,
    static fn fromSlice(names: []const Atom): OrderOfNames {
        let pieces = VecBuf<PieceOfOrder>{};
        pieces.reserve(names.len);
        for (n of names) {
            pieces.push(PieceOfOrder{ Name: n });
        }
        return OrderOfNames{ pieces: pieces, weight: names.len as u64, };
    }
    fn push(*_, piece: PieceOfOrder) {
        const w: u64 = switch (piece) { .Name => 1, .All sub => sub.get().weight +| 1, };
        _.weight = _.weight +| w;
        _.pieces.push(piece);
    }
    fn isListOfNames(): bool { return _.weight == (_.pieces.len as u64); }
    fn hasThePiecesOf(other: *const OrderOfNames): bool {
        if (_.weight != other.weight) return false;
        let open = VecBuf<OrderIterPair>{};
        open.push(OrderIterPair{
            own_ptr: unsafe { &_.pieces },
            own_idx: 0,
            other_ptr: unsafe { &other.pieces },
            other_idx: 0,
        });
        while (open.len > 0) {
            const top = open.lastPtr().?;
            const own_pieces = unsafe { top.own_ptr.slice() };
            const other_pieces = unsafe { top.other_ptr.slice() };
            const own_has = top.own_idx < own_pieces.len;
            const other_has = top.other_idx < other_pieces.len;
            if (!own_has && !other_has) { * = open.pop(); continue; }
            if (!own_has || !other_has) { return false; }
            const a = own_pieces[top.own_idx];
            const b = other_pieces[top.other_idx];
            top.own_idx += 1;
            top.other_idx += 1;
            switch (a) {
                .Name na => switch (b) {
                    .Name nb => { if (na != nb) return false; },
                    .All => return false,
                },
                .All ra => switch (b) {
                    .All rb => {
                        if (ra.ptrEq(rb)) continue;
                        const oa = ra.get();
                        const ob = rb.get();
                        if (oa.weight != ob.weight) return false;
                        open.push(OrderIterPair{
                            own_ptr: unsafe { &oa.pieces },
                            own_idx: 0,
                            other_ptr: unsafe { &ob.pieces },
                            other_idx: 0,
                        });
                    },
                    .Name => return false,
                },
            }
        }
        return true;
    }
    fn releaseAllPieces(*_) {
        // Iterative drop matching Rust `impl Drop for OrderOfNames` to prevent stack overflow.
        let pending = VecBuf<PieceOfOrder>{};
        let i: usize = 0;
        while (i < _.pieces.len) : (i += 1) { pending.push(_.pieces.get(i).?); }
        _.pieces.clear();
        while (piece := pending.pop()) {
            switch (piece) {
                .Name => {},
                .All rc => {
                    if (rc.decRefIsLast()) {
                        const cell = rc.cell.?;
                        const inner_len = unsafe { cell.value.pieces.len };
                        let j: usize = 0;
                        while (j < inner_len) : (j += 1) {
                            pending.push(unsafe { cell.value.pieces.get(j).? });
                        }
                        unsafe {
                            cell.value.pieces.clear();
                            cell.value.pieces.~init();
                            std.heap.c_allocator.destroy(cell);
                        }
                    }
                },
            }
        }
    }
}
pub type PieceOrderVec = VecBuf<PieceOfOrder>;
pub struct OrderIterPair {
    own_ptr: *const PieceOrderVec!,
    own_idx: usize,
    other_ptr: *const PieceOrderVec!,
    other_idx: usize,
}
pub struct OrderOfNamesCell {
    ref_count: u32 = 1,
    value: OrderOfNames = OrderOfNames{},
}
pub struct RcOrderOfNames {
    cell: (*OrderOfNamesCell!)? = null,
    static fn create(val: OrderOfNames): RcOrderOfNames {
        unsafe {
            const c = std.heap.c_allocator.create(OrderOfNamesCell) catch @panic("OOM");
            c.* = OrderOfNamesCell{ ref_count: 1, value: val };
            return RcOrderOfNames{ cell: c };
        }
    }
    fn clone(): RcOrderOfNames {
        if (c := _.cell) {
            unsafe { c.ref_count += 1; }
        }
        return RcOrderOfNames{ cell: _.cell };
    }
    fn ptrEq(other: RcOrderOfNames): bool { return _.cell == other.cell; }
    fn get(): *const OrderOfNames! {
        return unsafe { &_.cell.?.value };
    }
    fn getMutIfUnique(): (*OrderOfNames!)? {
        if (c := _.cell) {
            if (unsafe { c.ref_count == 1 }) {
                return unsafe { &c.value };
            }
        }
        return null;
    }
    fn decRefIsLast(): bool {
        if (c := _.cell) {
            unsafe {
                if (c.ref_count > 1) { c.ref_count -= 1; return false; }
                c.ref_count = 0;
            }
            return true;
        }
        return false;
    }
    fn release(*_) {
        if (_.decRefIsLast()) {
            const c = _.cell.?;
            unsafe {
                c.value.releaseAllPieces();
                c.value.pieces.~init();
                std.heap.c_allocator.destroy(c);
            }
        }
        _.cell = null;
    }
}
pub struct Member {
    name: Atom = 0,
    usage: RcUsage = RcUsage{},
    fn isCalled(): bool { return _.usage.get().facts.containsBits(FACT_FUNCTION); }
    fn clone(): Member {
        return Member{ name: _.name, usage: _.usage.clone(), };
    }
    fn eql(other: Member): bool { return _.name == other.name && _.usage.get().eql(other.usage.get()); }
}
pub struct PlacePair {
    bit: u32,
    prefix: u32,
    fn eql(other: PlacePair): bool { return _.bit == other.bit && _.prefix == other.prefix; }
}
pub fn bitsAbove(bit: u32, name: u32): u32 { return name & ~(bit | (bit - 1)); }
pub struct MembersOneNode { member: Member, nodes: u64, }
pub struct MembersBothNode {
    bit: u32,
    prefix: u32,
    without_bit: RcMembersByName,
    with_bit: RcMembersByName,
    count: u32,
    nodes: u64,
}
pub union(enum) MembersByName { One: MembersOneNode, Both: MembersBothNode, }
pub struct MembersByNameCell { ref_count: u32 = 1, value: MembersByName, }
pub struct RcMembersByName {
    cell: (*MembersByNameCell!)? = null,
    static fn one(member: Member): RcMembersByName {
        unsafe {
            const c = std.heap.c_allocator.create(MembersByNameCell) catch @panic("OOM");
            c.* = MembersByNameCell{
                ref_count: 1,
                value: MembersByName{ One: MembersOneNode{ member: member, nodes: 0 } },
            };
            return RcMembersByName{ cell: c };
        }
    }
    static fn both(pos: PlacePair, without_bit: RcMembersByName, with_bit: RcMembersByName): RcMembersByName {
        const total = without_bit.count() + with_bit.count();
        unsafe {
            const c = std.heap.c_allocator.create(MembersByNameCell) catch @panic("OOM");
            c.* = MembersByNameCell{
                ref_count: 1,
                value: MembersByName{
                    Both: MembersBothNode{
                        bit: pos.bit,
                        prefix: pos.prefix,
                        without_bit: without_bit,
                        with_bit: with_bit,
                        count: total,
                        nodes: 0,
                    },
                },
            };
            return RcMembersByName{ cell: c };
        }
    }
    static fn beside(name: u32, members: RcMembersByName, other_name: u32, others: RcMembersByName): RcMembersByName {
        const diff = name ^ other_name;
        const lz: u5 = @intCast(@clz(diff));
        const bit: u32 = (@as(u32, 1) << 31) >> lz;
        const pos = PlacePair{ bit: bit, prefix: bitsAbove(bit, name) };
        if ((name & bit) == 0) { return RcMembersByName.both(pos, members, others); }
        return RcMembersByName.both(pos, others, members);
    }
    fn clone(): RcMembersByName {
        if (c := _.cell) {
            unsafe { c.ref_count += 1; }
        }
        return RcMembersByName{ cell: _.cell };
    }
    fn ptrEq(other: RcMembersByName): bool { return _.cell == other.cell; }
    fn addrKey(): usize {
        if (c := _.cell) return unsafe { @intFromPtr(c) };
        return 0;
    }
    fn get(): *const MembersByName! {
        return unsafe { &_.cell.?.value };
    }
    fn getMut(*_): *MembersByName! {
        const c = _.cell.?;
        if (unsafe { c.ref_count > 1 }) {
            const cloned_val = cloneMembersByName(unsafe { &c.value });
            unsafe { c.ref_count -= 1; }
            unsafe {
                const nc = std.heap.c_allocator.create(MembersByNameCell) catch @panic("OOM");
                nc.* = MembersByNameCell{ ref_count: 1, value: cloned_val };
                _.cell = nc;
            }
        }
        return unsafe { &_.cell.?.value };
    }
    fn count(): u32 {
        return switch (unsafe { _.cell.?.value }) { .One => 1, .Both b => b.count, };
    }
    fn place(): PlacePair {
        return switch (unsafe { _.cell.?.value }) {
            .One o => PlacePair{ bit: 0, prefix: o.member.name },
            .Both b => PlacePair{ bit: b.bit, prefix: b.prefix },
        };
    }
    fn countNodes(): u64 {
        const c = _.cell.?;
        switch (unsafe { c.value }) {
            .One o => {
                if (o.nodes == 0) {
                    const n = o.member.usage.get().countNodes(std.math.maxInt(u64)) ?? std.math.maxInt(u64);
                    unsafe { c.value.One.nodes = n; }
                    return n;
                }
                return o.nodes;
            },
            .Both b => {
                if (b.nodes == 0) {
                    const n = b.without_bit.countNodes() +| b.with_bit.countNodes();
                    unsafe { c.value.Both.nodes = n; }
                    return n;
                }
                return b.nodes;
            },
        }
    }
    fn findMember(name: Atom): (*const Member!)? {
        let cur = _;
        while (true) {
            const c = cur.cell.?;
            switch (unsafe { c.value }) {
                .One o => {
                    if (o.member.name == name) {
                        return unsafe { &c.value.One.member };
                    }
                    return null;
                },
                .Both b => {
                    if ((name & b.bit) == 0) {
                        cur = b.without_bit;
                    } else { cur = b.with_bit; }
                },
            }
        }
        return null;
    }
    fn memberMut(*_, name: Atom): *Member! {
        let at: *RcMembersByName! = unsafe { _ };
        while (true) {
            const m = unsafe { at.getMut() };
            switch (unsafe { m.* }) {
                .One => {
                    unsafe { m.One.nodes = 0; return &m.One.member; }
                },
                .Both => {
                    unsafe {
                        m.Both.nodes = 0;
                        if ((name & m.Both.bit) == 0) {
                            at = &m.Both.without_bit;
                        } else { at = &m.Both.with_bit; }
                    }
                },
            }
        }
        unreachable;
    }
    fn insert(*_, member: Member) {
        const name = member.name;
        const p = _.place();
        if (p.bit == 0 || bitsAbove(p.bit, name) != p.prefix) {
            const added = RcMembersByName.one(member);
            const old = _.clone();
            _.release();
            _.* = RcMembersByName.beside(p.prefix, old, name, added);
            return;
        }
        const m = _.getMut();
        switch (unsafe { m.* }) {
            .Both => {
                unsafe {
                    m.Both.count += 1;
                    m.Both.nodes = 0;
                    if ((name & m.Both.bit) == 0) {
                        m.Both.without_bit.insert(member);
                    } else { m.Both.with_bit.insert(member); }
                }
            },
            .One => {},
        }
    }
    fn anyCalled(): bool {
        return switch (unsafe { _.cell.?.value }) {
            .One o => o.member.isCalled(),
            .Both b => b.without_bit.anyCalled() || b.with_bit.anyCalled(),
        };
    }
    fn anyStored(): bool {
        return switch (unsafe { _.cell.?.value }) {
            .One o => o.member.usage.get().facts.containsBits(FACT_STORED),
            .Both b => b.without_bit.anyStored() || b.with_bit.anyStored(),
        };
    }
    fn release(*_) {
        if (c := _.cell) {
            unsafe {
                if (c.ref_count > 1) {
                    c.ref_count -= 1;
                    _.cell = null;
                    return;
                }
                c.ref_count = 0;
                switch (c.value) {
                    .One => { c.value.One.member.usage.release(); },
                    .Both => { c.value.Both.without_bit.release(); c.value.Both.with_bit.release(); },
                }
                std.heap.c_allocator.destroy(c);
            }
            _.cell = null;
        }
    }
    static fn hasTheMembersOf(lhs: RcMembersByName, other: RcMembersByName): bool {
        if (lhs.ptrEq(other)) return true;
        const a = unsafe { lhs.cell.?.value };
        const b = unsafe { other.cell.?.value };
        return switch (a) {
            .One oa => switch (b) { .One ob => oa.member.eql(ob.member), .Both => false, },
            .Both ba => switch (b) {
                .Both bb => ba.count == bb.count
                    && lhs.place().eql(other.place())
                    && RcMembersByName.hasTheMembersOf(ba.without_bit, bb.without_bit)
                    && RcMembersByName.hasTheMembersOf(ba.with_bit, bb.with_bit),
                .One => false,
            },
        };
    }
}
pub fn cloneMembersByName(src: *const MembersByName!): MembersByName {
    return switch (unsafe { src.* }) {
        .One o => MembersByName{ One: MembersOneNode{ member: o.member.clone(), nodes: o.nodes } },
        .Both b => MembersByName{
            Both: MembersBothNode{
                bit: b.bit,
                prefix: b.prefix,
                without_bit: b.without_bit.clone(),
                with_bit: b.with_bit.clone(),
                count: b.count,
                nodes: b.nodes,
            },
        },
    };
}
// MergeOfMany, ManyMembers, Members, Arms, Usage, RcUsage
pub struct MergeOfMany {
    walk: *Walk!,
    added: u32 = 0,
    fn takeOver(*_, other: RcMembersByName): RcMembersByName {
        const nodes = other.countNodes();
        unsafe { _.walk.remaining_nodes = _.walk.remaining_nodes -| nodes; }
        _.added += other.count();
        return other.clone();
    }
    fn mergeMember(*_, lhs: RcMembersByName, member: Member, other: Member): RcMembersByName {
        let usage = member.usage.clone();
        unsafe { mergePart(&usage, _.walk, other.usage); }
        if (usage.ptrEq(member.usage)) { usage.release(); return lhs.clone(); }
        return RcMembersByName.one(Member{ name: member.name, usage: usage });
    }
    fn merge(*_, lhs: RcMembersByName, other: RcMembersByName): RcMembersByName {
        if (lhs.ptrEq(other) || unsafe { _.walk.isOutOfBudget() }) { return lhs.clone(); }
        const place = lhs.place();
        const other_place = other.place();
        const a = unsafe { lhs.cell.?.value };
        const b = unsafe { other.cell.?.value };
        switch (a) {
            .One oa => switch (b) {
                .One ob => {
                    if (place.eql(other_place)) { return _.mergeMember(lhs, oa.member, ob.member); }
                },
                .Both bb => {
                    if (other_place.bit > place.bit && bitsAbove(other_place.bit, place.prefix) == other_place.prefix) {
                        if ((place.prefix & other_place.bit) == 0) {
                            const merged = _.merge(lhs, bb.without_bit);
                            return RcMembersByName.both(other_place, merged, _.takeOver(bb.with_bit));
                        } else {
                            const taken = _.takeOver(bb.without_bit);
                            return RcMembersByName.both(other_place, taken, _.merge(lhs, bb.with_bit));
                        }
                    }
                },
            },
            .Both ba => switch (b) {
                .Both bb => {
                    if (place.eql(other_place)) {
                        const without = _.merge(ba.without_bit, bb.without_bit);
                        const with = _.merge(ba.with_bit, bb.with_bit);
                        if (without.ptrEq(ba.without_bit) && with.ptrEq(ba.with_bit)) {
                            without.release();
                            with.release();
                            return lhs.clone();
                        }
                        if (without.ptrEq(bb.without_bit) && with.ptrEq(bb.with_bit)) {
                            without.release();
                            with.release();
                            return other.clone();
                        }
                        return RcMembersByName.both(place, without, with);
                    }
                    if (place.bit > other_place.bit && bitsAbove(place.bit, other_place.prefix) == place.prefix) {
                        const is_zero = (other_place.prefix & place.bit) == 0;
                        const half = if (is_zero) ba.without_bit else ba.with_bit;
                        const merged = _.merge(half, other);
                        if (merged.ptrEq(half)) { merged.release(); return lhs.clone(); }
                        if (is_zero) { return RcMembersByName.both(place, merged, ba.with_bit.clone()); }
                        return RcMembersByName.both(place, ba.without_bit.clone(), merged);
                    }
                    if (other_place.bit > place.bit && bitsAbove(other_place.bit, place.prefix) == other_place.prefix) {
                        if ((place.prefix & other_place.bit) == 0) {
                            const merged = _.merge(lhs, bb.without_bit);
                            return RcMembersByName.both(other_place, merged, _.takeOver(bb.with_bit));
                        } else {
                            const taken = _.takeOver(bb.without_bit);
                            return RcMembersByName.both(other_place, taken, _.merge(lhs, bb.with_bit));
                        }
                    }
                },
                .One => {
                    if (place.bit > other_place.bit && bitsAbove(place.bit, other_place.prefix) == place.prefix) {
                        const is_zero = (other_place.prefix & place.bit) == 0;
                        const half = if (is_zero) ba.without_bit else ba.with_bit;
                        const merged = _.merge(half, other);
                        if (merged.ptrEq(half)) { merged.release(); return lhs.clone(); }
                        if (is_zero) { return RcMembersByName.both(place, merged, ba.with_bit.clone()); }
                        return RcMembersByName.both(place, ba.without_bit.clone(), merged);
                    }
                },
            },
        }
        const taken = _.takeOver(other);
        return RcMembersByName.beside(place.prefix, lhs.clone(), other_place.prefix, taken);
    }
}
pub struct OrderWalkFrame { pieces_ptr: *const PieceOrderVec!, idx: usize, }
pub struct ManyMembers {
    by_name: RcMembersByName,
    order: RcOrderOfNames,
    static fn fromFew(few: []const Member): ManyMembers? {
        if (few.len == 0) return null;
        let by_name = RcMembersByName.one(few[0].clone());
        let i: usize = 1;
        while (i < few.len) : (i += 1) { by_name.insert(few[i].clone()); }
        let names = VecBuf<Atom>{};
        names.reserve(few.len);
        for (m of few) { names.push(m.name); }
        const ord = OrderOfNames.fromSlice(names.slice());
        return ManyMembers{ by_name: by_name, order: RcOrderOfNames.create(ord), };
    }
    fn clone(): ManyMembers {
        return ManyMembers{ by_name: _.by_name.clone(), order: _.order.clone(), };
    }
    fn push(*_, member: Member) {
        _.pushToOrder(PieceOfOrder{ Name: member.name });
        _.by_name.insert(member);
    }
    fn pushToOrder(*_, piece: PieceOfOrder) {
        if (ord := _.order.getMutIfUnique()) {
            unsafe { ord.push(piece); }
            return;
        }
        let ord = OrderOfNames{};
        ord.push(PieceOfOrder{ All: _.order.clone() });
        ord.push(piece);
        _.order.release();
        _.order = RcOrderOfNames.create(ord);
    }
    fn pushOrderOf(*_, others: *const ManyMembers) {
        _.pushToOrder(PieceOfOrder{ All: others.order.clone() });
        const limit: u64 = 4 * (_.by_name.count() as u64) + 16;
        if (_.order.get().weight > limit) { _.writeOutOrder(); }
    }
    fn namesInOrder(): VecBuf<Atom> {
        const count = _.by_name.count() as usize;
        let names = VecBuf<Atom>{};
        names.reserve(count);
        const ord = _.order.get();
        if (ord.isListOfNames()) {
            for (piece of unsafe { ord.pieces.slice() }) {
                switch (piece) {
                    .Name n => names.push(n),
                    .All => {},
                }
            }
            return names;
        }
        let names_met = VecBuf<Atom>{};
        names_met.reserve(count);
        let open = VecBuf<OrderWalkFrame>{};
        open.push(OrderWalkFrame{ pieces_ptr: unsafe { &ord.pieces }, idx: 0 });
        while (names.len < count && open.len > 0) {
            const top = open.lastPtr().?;
            const pieces = unsafe { top.pieces_ptr.slice() };
            if (top.idx >= pieces.len) { * = open.pop(); continue; }
            const piece = pieces[top.idx];
            top.idx += 1;
            switch (piece) {
                .Name n => {
                    if (vecPushUniqueU32(&names_met, n)) { names.push(n); }
                },
                .All sub => {
                    open.push(OrderWalkFrame{ pieces_ptr: unsafe { &sub.get().pieces }, idx: 0 });
                },
            }
        }
        return names;
    }
    fn inOrder(): VecBuf<*const Member!> {
        const names = _.namesInOrder();
        let out = VecBuf<*const Member!>{};
        out.reserve(names.len);
        for (n of names.slice()) {
            if (m := _.by_name.findMember(n)) { out.push(m); }
        }
        return out;
    }
    fn writeOutOrder(*_) {
        if (!_.order.get().isListOfNames()) {
            const names = _.namesInOrder();
            const fresh = OrderOfNames.fromSlice(names.slice());
            _.order.release();
            _.order = RcOrderOfNames.create(fresh);
        }
    }
    fn release(*_) { _.by_name.release(); _.order.release(); }
}
pub const MEMBERS_FEW_LIMIT: usize = 64;
pub union(enum) Members {
    Few: VecBuf<Member>,
    Many: ManyMembers,
    static fn empty(): Members {
        return Members{ Few: VecBuf<Member>{} };
    }
    fn isEmpty(): bool {
        return switch (_) { .Few f => f.len == 0, .Many => false, };
    }
    fn len(): usize {
        return switch (_) { .Few f => f.len, .Many m => m.by_name.count() as usize, };
    }
    fn findMember(name: Atom): (*const Member!)? {
        return switch (_) {
            .Few f => {
                let i: usize = 0;
                const s = f.slice();
                while (i < s.len) : (i += 1) {
                    if (s[i].name == name) return unsafe { &s[i] };
                }
                return null;
            },
            .Many m => m.by_name.findMember(name),
        };
    }
    fn memberMut(*_, name: Atom): (*Member!)? {
        switch (_.*) {
            .Few => {
                let i: usize = 0;
                while (i < _.Few.len) : (i += 1) {
                    const p = _.Few.getPtr(i).?;
                    if (unsafe { p.name == name }) return p;
                }
                return null;
            },
            .Many => {
                if (_.Many.by_name.findMember(name) == null) return null;
                return _.Many.by_name.memberMut(name);
            },
        }
    }
    fn push(*_, member: Member) {
        switch (_.*) {
            .Few => {
                if (_.Few.len >= MEMBERS_FEW_LIMIT) {
                    if (many := ManyMembers.fromFew(_.Few.slice())) {
                        let i: usize = 0;
                        while (i < _.Few.len) : (i += 1) {
                            unsafe { _.Few.getPtr(i).?.usage.release(); }
                        }
                        _.Few.~init();
                        _.* = Members{ Many: many };
                    }
                }
            },
            .Many => {},
        }
        switch (_.*) { .Few => _.Few.push(member), .Many => _.Many.push(member), }
    }
    fn inOrder(): VecBuf<*const Member!> {
        return switch (_) {
            .Few f => {
                let out = VecBuf<*const Member!>{};
                out.reserve(f.len);
                const s = f.slice();
                let i: usize = 0;
                while (i < s.len) : (i += 1) {
                    out.push(unsafe { &s[i] });
                }
                return out;
            },
            .Many m => m.inOrder(),
        };
    }
    fn writeOutOrder(*_) {
        switch (_.*) {
            .Many => _.Many.writeOutOrder(),
            .Few => {},
        }
    }
    fn anyCalled(): bool {
        return switch (_) {
            .Few f => {
                for (m of f.slice()) { if (m.isCalled()) return true; }
                return false;
            },
            .Many m => m.by_name.anyCalled(),
        };
    }
    fn anyStored(): bool {
        return switch (_) {
            .Few f => {
                for (m of f.slice()) { if (m.usage.get().facts.containsBits(FACT_STORED)) return true; }
                return false;
            },
            .Many m => m.by_name.anyStored(),
        };
    }
    fn clone(): Members {
        return switch (_) {
            .Few f => {
                let out = VecBuf<Member>{};
                out.reserve(f.len);
                for (m of f.slice()) { out.push(m.clone()); }
                return Members{ Few: out };
            },
            .Many m => Members{ Many: m.clone() },
        };
    }
    fn release(*_) {
        switch (_.*) {
            .Few => {
                let i: usize = 0;
                while (i < _.Few.len) : (i += 1) {
                    unsafe { _.Few.getPtr(i).?.usage.release(); }
                }
                _.Few.~init();
            },
            .Many => _.Many.release(),
        }
        _.* = Members.empty();
    }
    fn eql(other: *const Members): bool {
        const a = _;
        const b = other.*;
        switch (a) {
            .Few fa => switch (b) {
                .Few fb => {
                    if (fa.len != fb.len) return false;
                    const sa = fa.slice();
                    const sb = fb.slice();
                    let i: usize = 0;
                    while (i < sa.len) : (i += 1) { if (!sa[i].eql(sb[i])) return false; }
                    return true;
                },
                .Many => {},
            },
            .Many ma => switch (b) {
                .Many mb => {
                    if (!RcMembersByName.hasTheMembersOf(ma.by_name, mb.by_name)) return false;
                    if (ma.order.ptrEq(mb.order)) return true;
                    if (ma.order.get().hasThePiecesOf(mb.order.get())) return true;
                    const na = ma.namesInOrder();
                    const nb = mb.namesInOrder();
                    if (na.len != nb.len) return false;
                    let i: usize = 0;
                    while (i < na.len) : (i += 1) { if (na.get(i).? != nb.get(i).?) return false; }
                    return true;
                },
                .Few => {},
            },
        }
        if (_.len() != other.len()) return false;
        const oa = _.inOrder();
        const ob = other.inOrder();
        if (oa.len != ob.len) return false;
        let i: usize = 0;
        while (i < oa.len) : (i += 1) {
            if (!unsafe { oa.get(i).?.eql(ob.get(i).?.*) }) return false;
        }
        return true;
    }
    fn mergeMember(*_, walk: *Walk, member: Member): bool {
        switch (_.*) {
            .Few => {
                let i: usize = 0;
                while (i < _.Few.len) : (i += 1) {
                    const lhs = _.Few.getPtr(i).?;
                    if (unsafe { lhs.name == member.name }) {
                        const before = unsafe { lhs.usage.addrKey() };
                        unsafe { mergePart(&lhs.usage, walk, member.usage); }
                        return before != unsafe { lhs.usage.addrKey() };
                    }
                }
            },
            .Many => {
                if (lhs := _.Many.by_name.findMember(member.name)) {
                    let usage = unsafe { lhs.usage.clone() };
                    mergePart(&usage, walk, member.usage);
                    if (usage.ptrEq(unsafe { lhs.usage })) { usage.release(); return false; }
                    const slot = _.Many.by_name.memberMut(member.name);
                    unsafe { slot.usage.release(); slot.usage = usage; }
                    return true;
                }
            },
        }
        if (walk.enterAllNodesOf(member.usage)) { _.push(member.clone()); return true; }
        if (!walk.enterNode()) { return false; }
        let usage = Usage{};
        usage.merge(walk, member.usage.get());
        _.push(Member{ name: member.name, usage: RcUsage.create(usage), });
        return true;
    }
    fn mergedWithMany(walk: *Walk, others: *const ManyMembers): Members? {
        if (!walk.merges_member_by_member) {
            const nodes_before = walk.remaining_nodes;
            const merged = _.mergedAtOnceWithMany(walk, others);
            if (!walk.isOutOfBudget()) { return merged; }
            if (m := merged) { let drop_m = move m; drop_m.release(); }
            walk.remaining_nodes = nodes_before;
        }
        const was_mbm = walk.merges_member_by_member;
        walk.merges_member_by_member = true;
        let merged = _.clone();
        let is_changed = false;
        const ordered = others.inOrder();
        for (mptr of ordered.slice()) {
            if (merged.mergeMember(walk, unsafe { mptr.* })) { is_changed = true; }
        }
        walk.merges_member_by_member = was_mbm;
        if (is_changed) return merged;
        merged.release();
        return null;
    }
    fn mergedAtOnceWithMany(walk: *Walk, others: *const ManyMembers): Members? {
        let own_tmp: ManyMembers? = null;
        let own_ptr: *const ManyMembers! = undefined;
        switch (_) {
            .Many m => {
                own_ptr = unsafe { &m };
            },
            .Few f => {
                if (converted := ManyMembers.fromFew(f.slice())) {
                    own_tmp = converted;
                    own_ptr = unsafe { &own_tmp.? };
                } else {
                    let taker = MergeOfMany{ walk: unsafe { walk }, added: 0 };
                    let taken = taker.takeOver(others.by_name);
                    taken.release();
                    return Members{ Many: others.clone() };
                }
            },
        }
        let merger = MergeOfMany{ walk: unsafe { walk }, added: 0 };
        const by_name = merger.merge(unsafe { own_ptr.by_name }, others.by_name);
        if (by_name.ptrEq(unsafe { own_ptr.by_name })) {
            let rel = by_name; rel.release();
            if (t := own_tmp) { let dt = t; dt.release(); }
            return null;
        }
        const has_more_names = merger.added != 0;
        let merged = ManyMembers{
            by_name: by_name,
            order: unsafe { own_ptr.order.clone() },
        };
        if (has_more_names && !walk.isOutOfBudget()) { merged.pushOrderOf(others); }
        if (t := own_tmp) { let dt = t; dt.release(); }
        return Members{ Many: merged };
    }
}
// Arms & Usage & RcUsage
pub const ARMS_FEW_LIMIT: usize = 16;
pub struct Arms {
    list: VecBuf<TypeId> = VecBuf<TypeId>{},
    fn contains(arm: TypeId): bool { return vecContainsU32(_.list, arm); }
    fn add(*_, arm: TypeId) { if (_.contains(arm)) return; _.list.push(arm); }
    fn clone(): Arms {
        return Arms{ list: _.list.cloneShallow() };
    }
    fn eql(other: *const Arms): bool {
        if (_.list.len != other.list.len) return false;
        const a = _.list.slice();
        const b = other.list.slice();
        let i: usize = 0;
        while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
        return true;
    }
    fn release(*_) { _.list.~init(); }
}
pub struct Usage {
    facts: Facts = Facts.empty(),
    arms: Arms = Arms{},
    members: Members = Members.empty(),
    elements: RcUsage? = null,
    fn clone(): Usage {
        let elem: RcUsage? = null;
        if (e := _.elements) { elem = e.clone(); }
        return Usage{ facts: _.facts, arms: _.arms.clone(), members: _.members.clone(), elements: elem, };
    }
    fn release(*_) {
        _.arms.release();
        _.members.release();
        if (e := _.elements) { let de = e; de.release(); _.elements = null; }
    }
    fn eql(other: *const Usage): bool {
        if (!_.facts.eql(other.facts)) return false;
        if (!_.arms.eql(&other.arms)) return false;
        if (!_.members.eql(&other.members)) return false;
        if (ea := _.elements) {
            if (eb := other.elements) { return ea.ptrEq(eb) || ea.get().eql(eb.get()); }
            return false;
        }
        return other.elements == null;
    }
    fn memberMut(*_, name: Atom): *Usage! {
        if (_.members.findMember(name) == null) {
            _.members.push(Member{
                name: name,
                usage: RcUsage.create(Usage{}),
            });
        }
        const m = _.members.memberMut(name).?;
        return unsafe { m.usage.makeMut() };
    }
    fn elementsMut(*_): *Usage! {
        if (_.elements == null) {
            _.elements = RcUsage.create(Usage{});
        }
        return unsafe { _.elements.?.makeMut() };
    }
    fn countNodes(most: u64): u64? {
        if (_.members.isEmpty() && _.elements == null) { if (most != 0) return 1; return null; }
        return _.countNodesOfParts(most);
    }
    fn countNodesOfParts(most: u64): u64? {
        let count: u64 = 1;
        switch (_.members) {
            .Few f => {
                for (m of f.slice()) {
                    if (most < count) return null;
                    const rem = most - count;
                    const sub = m.usage.get().countNodes(rem);
                    if (s := sub) {
                        count += s;
                    } else { return null; }
                }
            },
            .Many m => { count = count +| m.by_name.countNodes(); },
        }
        if (elem := _.elements) {
            if (most < count) return null;
            const rem = most - count;
            const sub = elem.get().countNodes(rem);
            if (s := sub) {
                count += s;
            } else { return null; }
        }
        if (count <= most) return count;
        return null;
    }
    fn addArm(*_, arm: TypeId) { _.arms.add(arm); }
    fn merge(*_, walk: *Walk, other: *const Usage) {
        if (walk.isOutOfBudget() && !walk.looksAtEveryUseOf(_)) { return; }
        _.facts.orWith(other.facts);
        for (arm of other.arms.list.slice()) { _.addArm(arm); }
        if (walk.isOutOfBudget()) { return; }
        switch (other.members) {
            .Few others => {
                for (m of others.slice()) { * = _.members.mergeMember(walk, m); }
            },
            .Many others => {
                if (merged := _.members.mergedWithMany(walk, &others)) { _.members.release(); _.members = merged; }
            },
        }
        if (other_elem := other.elements) {
            if (_.elements != null) {
                unsafe { mergePart(&_.elements.?, walk, other_elem); }
            } else if (walk.enterAllNodesOf(other_elem)) {
                _.elements = other_elem.clone();
            } else if (walk.enterNode()) {
                unsafe { _.elementsMut().merge(walk, other_elem.get()); }
            }
        }
    }
    fn isIncomplete(): bool { return _.facts.containsBits(FACT_INCOMPLETE); }
    fn forgetParts(*_) {
        _.members.release();
        _.members = Members.empty();
        if (e := _.elements) { let de = e; de.release(); _.elements = null; }
    }
    fn isNumber(): bool { return _.facts.containsBits(FACT_NUMBER) || _.arms.contains(TYPE_ID_NUMBER); }
    fn hasStoredPart(): bool {
        if (e := _.elements) { if (e.get().facts.containsBits(FACT_STORED)) return true; }
        return _.members.anyStored();
    }
}
pub struct UsageCell {
    ref_count: u32 = 1,
    value: Usage = Usage{},
}
pub struct RcUsage {
    cell: (*UsageCell!)? = null,
    static fn create(val: Usage): RcUsage {
        unsafe {
            const c = std.heap.c_allocator.create(UsageCell) catch @panic("OOM");
            c.* = UsageCell{ ref_count: 1, value: val };
            return RcUsage{ cell: c };
        }
    }
    fn isValid(): bool { return _.cell != null; }
    fn clone(): RcUsage {
        if (c := _.cell) {
            unsafe { c.ref_count += 1; }
        }
        return RcUsage{ cell: _.cell };
    }
    fn ptrEq(other: RcUsage): bool { return _.cell == other.cell; }
    fn addrKey(): usize {
        if (c := _.cell) return unsafe { @intFromPtr(c) };
        return 0;
    }
    fn get(): *const Usage! {
        return unsafe { &_.cell.?.value };
    }
    fn makeMut(*_): *Usage! {
        const c = _.cell.?;
        if (unsafe { c.ref_count > 1 }) {
            const cloned = unsafe { c.value.clone() };
            unsafe { c.ref_count -= 1; }
            unsafe {
                const nc = std.heap.c_allocator.create(UsageCell) catch @panic("OOM");
                nc.* = UsageCell{ ref_count: 1, value: cloned };
                _.cell = nc;
            }
        }
        return unsafe { &_.cell.?.value };
    }
    fn release(*_) {
        if (c := _.cell) {
            unsafe {
                if (c.ref_count > 1) {
                    c.ref_count -= 1;
                    _.cell = null;
                    return;
                }
                c.ref_count = 0;
                c.value.release();
                std.heap.c_allocator.destroy(c);
            }
            _.cell = null;
        }
    }
}
pub fn mergePart(lhs: *RcUsage, walk: *Walk, other: RcUsage) {
    if (lhs.ptrEq(other) || (walk.isOutOfBudget() && !walk.looksAtEveryUseOf(lhs.get()))) { return; }
    walk.levels_of_parts_entered += 1;
    if (!walk.mergesByWhatIsRemembered(lhs, other)) { mergePartByPart(lhs, walk, other); }
    walk.levels_of_parts_entered -= 1;
}
pub fn mergePartByPart(lhs: *RcUsage, walk: *Walk, other: RcUsage) {
    const other_u = other.get();
    let needs_basic = !lhs.get().facts.contains(other_u.facts);
    if (!needs_basic) {
        for (arm of other_u.arms.list.slice()) {
            if (!lhs.get().arms.contains(arm)) { needs_basic = true; break; }
        }
    }
    if (needs_basic) {
        const own_m = lhs.makeMut();
        unsafe {
            own_m.facts.orWith(other_u.facts);
            for (arm of other_u.arms.list.slice()) { own_m.addArm(arm); }
        }
    }
    if (walk.isOutOfBudget()) { return; }
    switch (other_u.members) {
        .Few others => {
            for (member of others.slice()) {
                if (found := lhs.get().members.findMember(member.name)) {
                    let part = found.usage.clone();
                    mergePart(&part, walk, member.usage);
                    if (!part.ptrEq(found.usage)) {
                        const own_m = lhs.makeMut();
                        if (slot := unsafe { own_m.members.memberMut(member.name) }) {
                            unsafe { slot.usage.release(); slot.usage = part; }
                        } else { part.release(); }
                    } else { part.release(); }
                } else if (walk.enterAllNodesOf(member.usage)) {
                    const own_m = lhs.makeMut();
                    unsafe { own_m.members.push(member.clone()); }
                } else if (walk.enterNode()) {
                    const own_m = lhs.makeMut();
                    unsafe { own_m.memberMut(member.name).merge(walk, member.usage.get()); }
                }
            }
        },
        .Many others => {
            if (merged := lhs.get().members.mergedWithMany(walk, &others)) {
                const own_m = lhs.makeMut();
                unsafe { own_m.members.release(); own_m.members = merged; }
            }
        },
    }
    if (other_elem := other_u.elements) {
        if (own_elem := lhs.get().elements) {
            let part = own_elem.clone();
            mergePart(&part, walk, other_elem);
            if (!part.ptrEq(own_elem)) {
                const own_m = lhs.makeMut();
                unsafe {
                    if (old := own_m.elements) { let d = old; d.release(); }
                    own_m.elements = part;
                }
            } else { part.release(); }
        } else if (walk.enterAllNodesOf(other_elem)) {
            const own_m = lhs.makeMut();
            unsafe { own_m.elements = other_elem.clone(); }
        } else if (walk.enterNode()) {
            const own_m = lhs.makeMut();
            unsafe { own_m.elementsMut().merge(walk, other_elem.get()); }
        }
    }
}
// Walk, PartsRemembered, PassedOn, SubjectInProgress
pub struct CountCacheEntry { key: usize, usage: RcUsage, count: u64, }
pub struct CompareCacheKey {
    whole: usize,
    part: usize,
    in_its_order: bool,
    fn eql(other: CompareCacheKey): bool {
        return _.whole == other.whole && _.part == other.part && _.in_its_order == other.in_its_order;
    }
}
pub struct CompareCacheEntry { key: CompareCacheKey, whole: RcUsage, part: RcUsage, holds: bool, }
pub struct PartsRemembered {
    counts: VecBuf<CountCacheEntry> = VecBuf<CountCacheEntry>{},
    compared: VecBuf<CompareCacheEntry> = VecBuf<CompareCacheEntry>{},
    fn getCount(key: usize): u64? {
        for (entry of _.counts.slice()) { if (entry.key == key) return entry.count; }
        return null;
    }
    fn insertCount(*_, key: usize, usage: RcUsage, count: u64) {
        let i: usize = 0;
        while (i < _.counts.len) : (i += 1) {
            const p = _.counts.getPtr(i).?;
            if (unsafe { p.key == key }) {
                unsafe {
                    p.usage.release();
                    p.usage = usage;
                    p.count = count;
                }
                return;
            }
        }
        _.counts.push(CountCacheEntry{ key: key, usage: usage, count: count });
    }
    fn getCompared(key: CompareCacheKey): bool? {
        for (entry of _.compared.slice()) { if (entry.key.eql(key)) return entry.holds; }
        return null;
    }
    fn insertCompared(*_, key: CompareCacheKey, whole: RcUsage, part: RcUsage, holds: bool) {
        let i: usize = 0;
        while (i < _.compared.len) : (i += 1) {
            const p = _.compared.getPtr(i).?;
            if (unsafe { p.key.eql(key) }) {
                unsafe {
                    p.whole.release();
                    p.part.release();
                    p.whole = whole;
                    p.part = part;
                    p.holds = holds;
                }
                return;
            }
        }
        _.compared.push(CompareCacheEntry{ key: key, whole: whole, part: part, holds: holds });
    }
    fn release(*_) {
        let i: usize = 0;
        while (i < _.counts.len) : (i += 1) {
            unsafe { _.counts.getPtr(i).?.usage.release(); }
        }
        _.counts.clear();
        i = 0;
        while (i < _.compared.len) : (i += 1) {
            unsafe { _.compared.getPtr(i).?.whole.release(); _.compared.getPtr(i).?.part.release(); }
        }
        _.compared.clear();
    }
}
pub struct PartsRememberedCell {
    ref_count: u32 = 1,
    value: PartsRemembered = PartsRemembered{},
}
pub struct RcPartsRemembered {
    cell: (*PartsRememberedCell!)? = null,
    static fn create(): RcPartsRemembered {
        unsafe {
            const c = std.heap.c_allocator.create(PartsRememberedCell) catch @panic("OOM");
            c.* = PartsRememberedCell{ ref_count: 1, value: PartsRemembered{} };
            return RcPartsRemembered{ cell: c };
        }
    }
    fn clone(): RcPartsRemembered {
        if (c := _.cell) {
            unsafe { c.ref_count += 1; }
        }
        return RcPartsRemembered{ cell: _.cell };
    }
    fn getMut(): *PartsRemembered! {
        return unsafe { &_.cell.?.value };
    }
    fn release(*_) {
        if (c := _.cell) {
            unsafe {
                if (c.ref_count > 1) {
                    c.ref_count -= 1;
                    _.cell = null;
                    return;
                }
                c.ref_count = 0;
                c.value.release();
                c.value.counts.~init();
                c.value.compared.~init();
                std.heap.c_allocator.destroy(c);
            }
            _.cell = null;
        }
    }
}
pub union(enum) StepToPart {
    Member: Atom,
    Elements,
    fn eql(other: StepToPart): bool {
        return switch (_) {
            .Member a => switch (other) { .Member b => a == b, .Elements => false },
            .Elements => switch (other) { .Elements => true, .Member => false },
        };
    }
}
pub struct FollowedEntry {
    part: u32,
    outer: ExprId,
    holds_number: bool,
    fn eql(other: FollowedEntry): bool {
        return _.part == other.part && _.outer == other.outer && _.holds_number == other.holds_number;
    }
}
pub struct PartNumberEntry { whole: u32, step: StepToPart, number: u32, }
pub struct PassedOn {
    followed: VecBuf<FollowedEntry> = VecBuf<FollowedEntry>{},
    numbers_of_parts: VecBuf<PartNumberEntry> = VecBuf<PartNumberEntry>{},
    part_entered: (*const Usage!)? = null,
    number_of_part_entered: u32 = 0,
    fn numberOf(usage: *const Usage!): u32? {
        if (p := _.part_entered) { if (p == usage) return _.number_of_part_entered; }
        return null;
    }
    fn isFollowedAnew(*_, outer: ExprId, usage: *const Usage!): bool {
        const holds_number = unsafe { usage.facts.containsBits(FACT_NUMBER_AT_EVERY_VALUE) };
        if (part := _.numberOf(usage)) {
            const entry = FollowedEntry{ part: part, outer: outer, holds_number: holds_number };
            for (existing of _.followed.slice()) { if (existing.eql(entry)) return false; }
            _.followed.push(entry);
            return true;
        }
        return true;
    }
    fn numberOfPart(*_, whole: *const Usage!, step: StepToPart): u32? {
        const _w_opt = _.numberOf(whole); if (_w_opt == null) return null; const w = _w_opt.?;
        for (existing of _.numbers_of_parts.slice()) {
            if (existing.whole == w && existing.step.eql(step)) { return existing.number; }
        }
        const next: u32 = (_.numbers_of_parts.len as u32) + 1;
        _.numbers_of_parts.push(PartNumberEntry{ whole: w, step: step, number: next });
        return next;
    }
}
pub struct SubjectInProgress {
    subject: Subject,
    is_outermost: bool = false,
    unstable_answers: u64 = 0,
    assumed: RcUsage? = null,
    index: usize = 0,
    first_in_cycle: usize = 0,
    first_in_round: usize = 0,
    lowest_index: usize = 0,
    found_something_new: bool = false,
    outer_lowest: usize = 0,
    outer_nodes: u64 = 0,
    outer_root: (*const Usage!)? = null,
    outer_found_something_new: bool = false,
}
pub const WALK_LEVELS_MERGED_WITHOUT_MEMORY: u32 = 8; pub const WALK_NODES_COUNTED_WITHOUT_MEMORY: u64 = 32;
pub struct Walk {
    max_nodes: u64 = 0,
    remaining_nodes: u64 = 0,
    lowest_index: usize = std.math.maxInt(usize),
    in_cycles: VecBuf<Subject> = VecBuf<Subject>{},
    found_something_new: bool = false,
    root: (*const Usage!)? = null,
    subjects_not_kept: u64 = 0,
    unstable_answers_at_start: u64 = 0,
    shares_budget: bool = false,
    subjects_on_stack: usize = 0,
    is_freeing_stack: bool = false,
    set_aside: VecBuf<SubjectInProgress> = VecBuf<SubjectInProgress>{},
    has_numbers_listed: bool = false,
    numbers_listed: VecBuf<Subject> = VecBuf<Subject>{},
    merges_member_by_member: bool = false,
    passed_on: PassedOn = PassedOn{},
    levels_of_parts_entered: u32 = 0,
    remembered: RcPartsRemembered = RcPartsRemembered{},
    static fn create(max_nodes: u64): Walk {
        return Walk{
            max_nodes: max_nodes,
            remaining_nodes: max_nodes,
            lowest_index: std.math.maxInt(usize),
            remembered: RcPartsRemembered.create(),
        };
    }
    static fn createWithRemembered(max_nodes: u64, rem: RcPartsRemembered): Walk {
        return Walk{
            max_nodes: max_nodes,
            remaining_nodes: max_nodes,
            lowest_index: std.math.maxInt(usize),
            remembered: rem.clone(),
        };
    }
    fn release(*_) { _.remembered.release(); }
    fn enterNode(*_): bool {
        const has_budget = _.remaining_nodes > 0 && !_.is_freeing_stack;
        _.remaining_nodes = _.remaining_nodes -| 1;
        return has_budget;
    }
    fn enterAllNodesOf(*_, usage: RcUsage): bool {
        const count = _.countNodesOf(usage);
        if (count > _.remaining_nodes) return false;
        _.remaining_nodes -= count;
        return true;
    }
    fn countNodesOf(*_, part: RcUsage): u64 {
        if (cnt := part.get().countNodes(WALK_NODES_COUNTED_WITHOUT_MEMORY)) { return cnt; }
        const ptr_key = part.addrKey();
        const rem = _.remembered.getMut();
        if (cached := unsafe { rem.getCount(ptr_key) }) { return cached; }
        let count: u64 = 1;
        switch (part.get().members) {
            .Few members => {
                for (m of members.slice()) { count = count +| _.countNodesOf(m.usage); }
            },
            .Many members => { count = count +| members.by_name.countNodes(); },
        }
        if (elem := part.get().elements) { count = count +| _.countNodesOf(elem); }
        unsafe { rem.insertCount(ptr_key, part.clone(), count); }
        return count;
    }
    fn mergesByWhatIsRemembered(*_, lhs: *RcUsage, other: RcUsage): bool {
        if (_.levels_of_parts_entered <= WALK_LEVELS_MERGED_WITHOUT_MEMORY || _.isOutOfBudget()) { return false; }
        if (_.holdsAllOf(lhs.*, other, false)) { return true; }
        if (_.holdsAllOf(other, lhs.*, true)) {
            const added = _.countNodesOf(other) -| _.countNodesOf(lhs.*);
            if (added < _.remaining_nodes) {
                _.remaining_nodes -= added;
                lhs.release();
                lhs.* = other.clone();
                return true;
            }
        }
        return false;
    }
    fn holdsAllOf(*_, whole: RcUsage, part: RcUsage, in_its_order: bool): bool {
        if (whole.ptrEq(part)) return true;
        const key = CompareCacheKey{ whole: whole.addrKey(), part: part.addrKey(), in_its_order: in_its_order, };
        const rem = _.remembered.getMut();
        if (cached := unsafe { rem.getCompared(key) }) { return cached; }
        const holds = _.holdsEachOf(whole, part, in_its_order);
        unsafe { rem.insertCompared(key, whole.clone(), part.clone(), holds); }
        return holds;
    }
    fn holdsEachOf(*_, whole: RcUsage, part: RcUsage, in_its_order: bool): bool {
        const wu = whole.get();
        const pu = part.get();
        if (!wu.facts.contains(pu.facts)) return false;
        const all_slice: []const Member = switch (wu.members) { .Few f => f.slice(), .Many => return false, };
        const some_slice: []const Member = switch (pu.members) { .Few f => f.slice(), .Many => return false, };
        let holds_arms_and_names = true;
        if (in_its_order) {
            const w_arms = wu.arms.list.slice();
            const p_arms = pu.arms.list.slice();
            if (w_arms.len < p_arms.len || all_slice.len < some_slice.len) {
                holds_arms_and_names = false;
            } else {
                let i: usize = 0;
                while (i < p_arms.len) : (i += 1) {
                    if (w_arms[i] != p_arms[i]) { holds_arms_and_names = false; break; }
                }
                if (holds_arms_and_names) {
                    i = 0;
                    while (i < some_slice.len) : (i += 1) {
                        if (all_slice[i].name != some_slice[i].name) { holds_arms_and_names = false; break; }
                    }
                }
            }
        } else {
            for (arm of pu.arms.list.slice()) {
                if (!wu.arms.contains(arm)) { holds_arms_and_names = false; break; }
            }
        }
        if (!holds_arms_and_names) return false;
        for (member of some_slice) {
            let found_member: Member? = null;
            for (held of all_slice) {
                if (held.name == member.name) { found_member = held; break; }
            }
            if (held := found_member) {
                if (!_.holdsAllOf(held.usage, member.usage, in_its_order)) { return false; }
            } else { return false; }
        }
        if (p_elem := pu.elements) {
            if (w_elem := wu.elements) { return _.holdsAllOf(w_elem, p_elem, in_its_order); }
            return false;
        }
        return true;
    }
    fn isOutOfBudget(): bool { return _.remaining_nodes == 0; }
    fn looksAtEveryUseOf(usage: *const Usage!): bool {
        if (r := _.root) { return r == usage && !_.shares_budget && !_.is_freeing_stack; }
        return false;
    }
    fn looksAtUsesOf(usage: *const Usage!): bool {
        return (!_.isOutOfBudget() && !_.is_freeing_stack) || _.looksAtEveryUseOf(usage);
    }
}
// Use Classification & HIR/Bound Helpers
pub struct UseMemberData { access: ExprId, name: Atom, presence: Presence }
pub struct UseKeyedData { access: ExprId, key: ExprId, presence: Presence }
pub struct UseKeyData { object: ExprId }
pub struct UseCalledData { presence: Presence }
pub struct UseArgumentData { call: ExprId, index: usize }
pub struct UseObjectData { presence: Presence }
pub struct UseStoredData { op: BinOp?, value: ExprId }
pub union(enum) Use {
    Nothing,
    PassedOn: ExprId,
    Initializes: PatId,
    Destructured: ExprId,
    Member: UseMemberData,
    Keyed: UseKeyedData,
    Key: UseKeyData,
    Called: UseCalledData,
    Argument: UseArgumentData,
    Iterated: PatId?,
    Object: UseObjectData,
    Number,
    Int32,
    Updated,
    AddedTo: ExprId,
    ComparedWith: ExprId,
    Stored: UseStoredData,
}
pub enum Side: u8 { Left, Right, }
pub fn findUse(hir: *const HirFile, bound: *const BoundFile, value: ExprId): Use {
    return switch (bound.parentOfExpr(value)) {
        .Expr parent => if (p := idSome(parent)) findUseInExpression(hir, bound, p, value) else Use.Nothing,
        .Stmt statement => if (s := idSome(statement)) findUseInStatement(hir, s) else Use.Nothing,
        .VarInit declaration => Use{ Initializes: hir.varDeclAt(declaration).pat },
        .Prop property => findUseInProperty(hir, bound, property, value),
        .None => Use.Nothing,
        .File => Use.Nothing,
        .Other => Use.Nothing,
    };
}
pub fn findUseInExpression(hir: *const HirFile, bound: *const BoundFile, parent: ExprId, value: ExprId): Use {
    const node = hir.exprAt(parent);
    return switch (node.kind) {
        .Dot => findUseInAccess(hir, parent, value),
        .PrivateDot => findUseInAccess(hir, parent, value),
        .Index => findUseInAccess(hir, parent, value),
        .Call site => findUseInCall(hir, parent, site, value),
        .New site => findUseInCall(hir, parent, site, value),
        .TaggedTemplate site => {
            if (hir.callAt(site).callee == value) {
                return Use{ Called: UseCalledData{ presence: Presence.Required } };
            }
            return Use.Nothing;
        },
        .Spread => {
            if (bound.getAssignmentTarget(hir, value) == null) {
                return Use{ Iterated: null };
            }
            return Use.Nothing;
        },
        .Unary u => findUseAsUnaryOperand(u.op),
        .Binary b => {
            if (b.left == value) { return findUseAsBinaryOperand(b.op, parent, Side.Left, b.right); }
            return findUseAsBinaryOperand(b.op, parent, Side.Right, b.left);
        },
        .Assign a => {
            if (a.target == value) {
                return Use{ Stored: UseStoredData{ op: a.op, value: a.value } };
            }
            if (op := a.op) {
                if (op != BinOp.And && op != BinOp.Or && op != BinOp.Nullish) {
                    return findUseAsBinaryOperand(op, parent, Side.Right, a.target);
                }
                return Use.Nothing;
            }
            return switch (hir.exprAt(a.target).kind) {
                .Array => Use{ Iterated: null },
                .Object => Use{ Destructured: a.target },
                else => Use.Nothing,
            };
        },
        .Cond c => {
            if (c.test_expr != value) return Use{ PassedOn: parent };
            return Use.Nothing;
        },
        .As => Use{ PassedOn: parent },
        .Satisfies => Use{ PassedOn: parent },
        .AsConst => Use{ PassedOn: parent },
        .NonNull => Use{ PassedOn: parent },
        .Instantiation => Use{ PassedOn: parent },
        else => Use.Nothing,
    };
}
pub fn findUseInAccess(hir: *const HirFile, access: ExprId, value: ExprId): Use {
    const _mk_opt = hir.memberKey(access); if (_mk_opt == null) return Use.Nothing; const mk = _mk_opt.?;
    if (mk.object != value) {
        return Use{ Key: UseKeyData{ object: mk.object } };
    }
    const presence = if ((hir.exprFlags(access) & EXPR_FLAG_OPTIONAL_CHAIN_LINK) != 0)
        Presence.Optional
    else
        Presence.Required;
    return switch (mk.key) {
        .Name name => Use{ Member: UseMemberData{ access: access, name: name, presence: presence } },
        .PrivateName => Use{ Object: UseObjectData{ presence: presence } },
        .Computed key => Use{ Keyed: UseKeyedData{ access: access, key: key, presence: presence } },
    };
}
pub fn findUseInCall(hir: *const HirFile, call: ExprId, site: CallId, value: ExprId): Use {
    const node = hir.callAt(site);
    if (node.callee == value) {
        const presence = switch (node.chain) {
            .Start => Presence.Optional,
            .No => Presence.Required,
            .Continue => Presence.Required,
        };
        return Use{ Called: UseCalledData{ presence: presence } };
    }
    let idx: usize = 0;
    const argc = node.args.count();
    while (idx < argc) : (idx += 1) {
        const arg = hir.idAt(node.args, idx);
        if (arg == value) {
            return Use{ Argument: UseArgumentData{ call: call, index: idx } };
        }
        switch (hir.exprAt(arg).kind) {
            .Spread => break,
            else => {},
        }
    }
    return Use.Nothing;
}
pub fn findUseAsUnaryOperand(op: UnOp): Use {
    return switch (op) {
        .Plus => Use.Number,
        .Minus => Use.Number,
        .BitNot => Use.Int32,
        .PreInc => Use.Updated,
        .PreDec => Use.Updated,
        .PostInc => Use.Updated,
        .PostDec => Use.Updated,
        .Not => Use.Nothing,
        .Typeof => Use.Nothing,
        .Void => Use.Nothing,
        .Delete => Use.Nothing,
    };
}
pub fn findUseAsBinaryOperand(op: BinOp, whole: ExprId, side: Side, other: ExprId): Use {
    return switch (op) {
        .Add => Use{ AddedTo: other },
        .Sub => Use.Number,
        .Mul => Use.Number,
        .Div => Use.Number,
        .Rem => Use.Number,
        .Pow => Use.Number,
        .Shl => Use.Int32,
        .Shr => Use.Int32,
        .UShr => Use.Int32,
        .BitAnd => Use.Int32,
        .BitOr => Use.Int32,
        .BitXor => Use.Int32,
        .Lt => Use{ ComparedWith: other },
        .Le => Use{ ComparedWith: other },
        .Gt => Use{ ComparedWith: other },
        .Ge => Use{ ComparedWith: other },
        .And => Use{ PassedOn: whole },
        .Or => Use{ PassedOn: whole },
        .Nullish => Use{ PassedOn: whole },
        .Comma => if (side == Side.Right) Use{ PassedOn: whole } else Use.Nothing,
        .In => if (side == Side.Right) Use{ Object: UseObjectData{ presence: Presence.Required } } else Use.Nothing,
        .EqEq => Use.Nothing,
        .NotEq => Use.Nothing,
        .EqEqEq => Use.Nothing,
        .NotEqEq => Use.Nothing,
        .Instanceof => Use.Nothing,
    };
}
pub fn findUseInProperty(hir: *const HirFile, bound: *const BoundFile, property: PropId, value: ExprId): Use {
    return switch (hir.propAt(property).kind) {
        .Spread => {
            if (bound.getAssignmentTarget(hir, value) == null) {
                return Use{ Object: UseObjectData{ presence: Presence.Optional } };
            }
            return Use.Nothing;
        },
        else => Use.Nothing,
    };
}
pub fn findUseInStatement(hir: *const HirFile, statement: StmtId): Use {
    return switch (hir.stmtAt(statement).kind) {
        .ForOf fo => {
            if (!fo.is_await) {
                return Use{ Iterated: findDeclaredPattern(hir, fo.left) };
            }
            return Use.Nothing;
        },
        .ForIn => Use{ Object: UseObjectData{ presence: Presence.Optional } },
        else => Use.Nothing,
    };
}
pub fn findDeclaredPattern(hir: *const HirFile, loop_head: StmtId): PatId? {
    return switch (hir.stmtAt(loop_head).kind) {
        .Var decls => { if (decls.isEmpty()) return null; return hir.varDeclAt(decls.at(0)).pat; },
        else => null,
    };
}
pub fn findInitializedSymbol(bound: *const BoundFile, name: PatId): SymbolId? {
    return switch (bound.initializedBinding(name)) { .Symbol sym => sym, else => null, };
}
pub fn hasWrittenType(hir: *const HirFile, bound: *const BoundFile, name: PatId): bool {
    * = bound;
    return hir.patAt(name).has_type_ann;
}
pub fn isVariableOrParameter(bound: *const BoundFile, symbol: SymbolId): bool {
    const decls = bound.symbolDecls(symbol);
    if (decls.len == 0) return false;
    for (d of decls) {
        const ok = switch (d) { .Var => true, .Param => true, else => false, };
        if (!ok) return false;
    }
    return true;
}
pub fn isUntypedVariable(hir: *const HirFile, bound: *const BoundFile, symbol: SymbolId): bool {
    const decls = bound.symbolDecls(symbol);
    if (decls.len == 0) return false;
    for (d of decls) {
        const ok = switch (d) {
            .Var name => !hasWrittenType(hir, bound, name),
            .Param name => !hasWrittenType(hir, bound, name),
            else => false,
        };
        if (!ok) return false;
    }
    return true;
}
pub fn findAlternatives(hir: *const HirFile, expression: ExprId): VecBuf<ExprId> {
    let alts = VecBuf<ExprId>{};
    switch (hir.exprAt(expression).kind) {
        .Cond c => {
            const br = hir.branchesAt(c.branches);
            alts.push(br.yes);
            alts.push(br.no);
        },
        .Binary b => {
            switch (findUseAsBinaryOperand(b.op, expression, Side.Left, b.right)) {
                .PassedOn => alts.push(b.left),
                else => {},
            }
            switch (findUseAsBinaryOperand(b.op, expression, Side.Right, b.left)) {
                .PassedOn => alts.push(b.right),
                else => {},
            }
        },
        else => {},
    }
    return alts;
}
pub fn hasEmptyDefault(hir: *const HirFile, parameter: ParamId): bool {
    const def = hir.paramAt(parameter).default_expr;
    if (idIsNone(def)) return false;
    return switch (hir.exprAt(def).kind) { .Object members => members.isEmpty(), else => false, };
}
pub struct ExprBoolEntry { expr: ExprId, val: bool, }
pub fn exprBoolGet(map: *const VecBuf<ExprBoolEntry>, expr: ExprId): bool? {
    for (e of map.slice()) { if (e.expr == expr) return e.val; }
    return null;
}
pub fn exprBoolInsert(map: *VecBuf<ExprBoolEntry>, expr: ExprId, val: bool) {
    let i: usize = 0;
    while (i < map.len) : (i += 1) {
        const p = map.getPtr(i).?;
        if (unsafe { p.expr == expr }) {
            unsafe { p.val = val; }
            return;
        }
    }
    map.push(ExprBoolEntry{ expr: expr, val: val });
}
pub fn isEvaluatedForSomeValuesOnly(
    hir: *const HirFile,
    bound: *const BoundFile,
    expression: ExprId,
    answers: *VecBuf<ExprBoolEntry>,
): bool {
    let climbed = VecBuf<ExprId>{};
    let inner = expression;
    let answer = false;
    while (true) {
        if (known := exprBoolGet(answers, inner)) { answer = known; break; }
        climbed.push(inner);
        const parent_opt: ExprId? = switch (bound.parentOfExpr(inner)) { .Expr p => idSome(p), else => null, };
        const _parent_opt = parent_opt; if (_parent_opt == null) break; const parent = _parent_opt.?;
        switch (hir.exprAt(parent).kind) {
            .Binary b => {
                if ((b.op == BinOp.And || b.op == BinOp.Or || b.op == BinOp.Nullish) && b.right == inner) {
                    answer = true;
                    break;
                }
                inner = parent;
            },
            .Cond c => {
                if (c.test_expr != inner) { answer = true; break; }
                inner = parent;
            },
            else => { inner = parent; },
        }
    }
    for (expr of climbed.slice()) { exprBoolInsert(answers, expr, answer); }
    return answer;
}
pub fn isInt32Value(value: f64): bool {
    if (std.math.isNan(value) || std.math.isInf(value)) return false;
    const is_neg_zero = value == 0.0 && std.math.signbit(value);
    if (is_neg_zero) return false;
    if (value < -2147483648.0 || value > 2147483647.0) return false;
    const trunc_v = @trunc(value);
    return value == trunc_v;
}
pub fn yieldsInt32(op: BinOp): bool {
    return switch (op) { .Shl => true, .Shr => true, .BitAnd => true, .BitOr => true, .BitXor => true, else => false, };
}
pub fn isInt32Literal(hir: *const HirFile, value: ExprId): bool {
    return switch (hir.exprAt(value).kind) {
        .Number idx => {
            const _number_opt = hir.numbers.get(idx as usize); if (_number_opt == null) return false;
            const number = _number_opt.?;
            return isInt32Value(number);
        },
        else => false,
    };
}
pub struct TermsRead { most: u64 = 0, ran_out: bool = false, }
pub fn isSumWithProduct(hir: *const HirFile, value: ExprId, read: *TermsRead): bool {
    let terms = VecBuf<ExprId>{};
    terms.push(value);
    let step: u64 = 0;
    while (step < read.most) : (step += 1) {
        const _term_opt = terms.pop(); if (_term_opt == null) return false; const term = _term_opt.?;
        switch (hir.exprAt(term).kind) {
            .Binary b => {
                if (b.op == BinOp.Mul || b.op == BinOp.Div || b.op == BinOp.Pow) { return true; }
                if (b.op == BinOp.Add || b.op == BinOp.Sub) { terms.push(b.left); terms.push(b.right); }
            },
            else => {},
        }
    }
    if (!terms.isEmpty()) { read.ran_out = true; }
    return false;
}
pub fn isGivenProduct(hir: *const HirFile, bound: *const BoundFile, symbol: SymbolId, read: *TermsRead): bool {
    for (decl of bound.symbolDecls(symbol)) {
        switch (decl) {
            .Var name => {
                switch (bound.patParent(name)) {
                    .Var variable => {
                        if (init_e := idSome(hir.varDeclAt(variable).init_expr)) {
                            if (isSumWithProduct(hir, init_e, read)) return true;
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
    }
    for (store of bound.storesTo(symbol)) {
        switch (findUse(hir, bound, store.target)) {
            .Stored s => {
                if (op := s.op) {
                    if (op == BinOp.Mul || op == BinOp.Div || op == BinOp.Pow) return true;
                } else { if (isSumWithProduct(hir, s.value, read)) return true; }
            },
            else => {},
        }
    }
    return false;
}
pub fn findEnclosingSum(hir: *const HirFile, bound: *const BoundFile, operand: ExprId): ExprId? {
    const parent: ExprId = switch (bound.parentOfExpr(operand)) {
        .Expr p => if (idIsSome(p)) p else return null,
        else => return null,
    };
    return switch (hir.exprAt(parent).kind) {
        .Binary b => if (b.op == BinOp.Add || b.op == BinOp.Sub) parent else null,
        else => null,
    };
}
/// `list[i] | 0` and `~~list[i]` cut a number of any kind. They do not say that the list holds whole numbers.
pub fn isTruncatedElement(hir: *const HirFile, bound: *const BoundFile, value: ExprId): bool {
    const is_index = switch (hir.exprAt(value).kind) { .Index => true, else => false, };
    if (!is_index) return false;
    const parent: ExprId = switch (bound.parentOfExpr(value)) {
        .Expr p => if (idIsSome(p)) p else return false,
        else => return false,
    };
    return switch (hir.exprAt(parent).kind) {
        .Binary b => {
            if ((b.op == BinOp.BitOr || b.op == BinOp.Shr) && b.left == value) {
                return switch (hir.exprAt(b.right).kind) {
                    .Number idx => (hir.numbers.get(idx as usize) ?? 1.0) == 0.0,
                    else => false,
                };
            }
            return false;
        },
        .Unary u => {
            if (u.op != UnOp.BitNot) return false;
            const outer: ExprId = switch (bound.parentOfExpr(parent)) {
                .Expr p => if (idIsSome(p)) p else return false,
                else => return false,
            };
            return switch (hir.exprAt(outer).kind) { .Unary ou => ou.op == UnOp.BitNot, else => false, };
        },
        else => false,
    };
}
pub fn isUsedAsInt32(hir: *const HirFile, bound: *const BoundFile, number: ExprId, answers: *VecBuf<ExprBoolEntry>): bool {
    let walked = VecBuf<ExprId>{};
    let value = number;
    let answer = false;
    while (true) {
        switch (findUse(hir, bound, value)) {
            .Int32 => { answer = true; break; },
            .Key => { answer = true; break; },
            .Stored s => {
                if (op := s.op) {
                    answer = yieldsInt32(op) || op == BinOp.UShr;
                } else { answer = false; }
                break;
            },
            .AddedTo => {
                if (sum := findEnclosingSum(hir, bound, value)) {
                    if (known := exprBoolGet(answers, sum)) { answer = known; break; }
                    walked.push(sum);
                    value = sum;
                } else { answer = false; break; }
            },
            .Number => {
                if (sum := findEnclosingSum(hir, bound, value)) {
                    if (known := exprBoolGet(answers, sum)) { answer = known; break; }
                    walked.push(sum);
                    value = sum;
                } else { answer = false; break; }
            },
            else => { answer = false; break; },
        }
    }
    for (sum of walked.slice()) { exprBoolInsert(answers, sum, answer); }
    return answer;
}
pub fn findNameOfFunction(hir: *const HirFile, bound: *const BoundFile, function: FnId): SymbolId? {
    return switch (bound.fnInfo(function).owner) {
        .Stmt => idSome(bound.fnSymbol(function)),
        .Expr expression => switch (bound.parentOfExpr(expression)) {
            .VarInit decl => findInitializedSymbol(bound, hir.varDeclAt(decl).pat),
            else => null,
        },
        else => null,
    };
}
pub union(enum) NameInLiteral { OfPrototype: Atom, OfObject: Atom, }
/// `key` of `{ key: expression }`.
pub fn findNameInLiteral(hir: *const HirFile, bound: *const BoundFile, expression: ExprId): NameInLiteral? {
    const property: PropId = switch (bound.parentOfExpr(expression)) { .Prop p => p, else => return null, };
    const prop = hir.propAt(property);
    if (prop.kind != PropKind.Method && prop.kind != PropKind.Init) return null;
    const name: Atom = switch (prop.key) { .Name n => n, else => return null, };
    const literal = bound.propOwner(property);
    if (stored_name := findNameStoredUnder(hir, bound, literal)) {
        if (stored_name == ATOM_PROTOTYPE) {
            return NameInLiteral{ OfPrototype: name };
        }
    }
    return NameInLiteral{ OfObject: name };
}
/// `key` of `object.key = expression`.
pub fn findNameStoredUnder(hir: *const HirFile, bound: *const BoundFile, expression: ExprId): Atom? {
    const store: ExprId = switch (bound.parentOfExpr(expression)) {
        .Expr s => if (idIsSome(s)) s else return null,
        else => return null,
    };
    return switch (hir.exprAt(store).kind) {
        .Assign a => {
            if (a.op != null || a.value != expression) return null;
            const _mk_opt = hir.memberKey(a.target); if (_mk_opt == null) return null; const mk = _mk_opt.?;
            return switch (mk.key) { .Name n => n, else => null, };
        },
        else => null,
    };
}
pub struct ExprU32Entry { expr: ExprId, val: u32, }
pub fn findArgumentOfCall(
    hir: *const HirFile,
    bound: *const BoundFile,
    first_spread_arguments: *VecBuf<ExprU32Entry>,
    callee: ExprId,
    index: usize,
): ExprId? {
    const call: ExprId = switch (bound.parentOfExpr(callee)) {
        .Expr c => if (idIsSome(c)) c else return null,
        else => return null,
    };
    if (mk := hir.memberKey(call)) {
        if (mk.object == callee) {
            switch (mk.key) {
                .Name n => {
                    if (n == ATOM_CALL) {
                        return findArgumentOfCall(hir, bound, first_spread_arguments, call, index + 1);
                    }
                },
                else => {},
            }
        }
    }
    const site: CallId = switch (hir.exprAt(call).kind) { .Call s => s, else => return null, };
    const node = hir.callAt(site);
    if (node.callee != callee) return null;
    let first_spread: u32 = std.math.maxInt(u32);
    let found_cached = false;
    for (entry of first_spread_arguments.slice()) {
        if (entry.expr == call) {
            first_spread = entry.val;
            found_cached = true;
            break;
        }
    }
    if (!found_cached) {
        let i: usize = 0;
        const argc = node.args.count();
        while (i < argc) : (i += 1) {
            const arg = hir.idAt(node.args, i);
            const is_spread = switch (hir.exprAt(arg).kind) { .Spread => true, else => false, };
            if (is_spread) { first_spread = i as u32; break; }
        }
        first_spread_arguments.push(ExprU32Entry{ expr: call, val: first_spread });
    }
    if ((first_spread as usize) <= index) return null;
    if (index < node.args.count()) { return hir.idAt(node.args, index); }
    return NONE_ID;
}
pub fn findParameter(parameters: []const SigParam, index: usize): SigParam? {
    if (index >= parameters.len) return null;
    const p = parameters[index];
    if (p.isRest()) return null;
    return p;
}
pub struct CallWithReceiver { signature: SigId, takes_argument_list: bool, }
// MethodsByName, BearersOfName, ArgumentsGiven, ClassesWithMember, MembersOfClasses
pub struct BearerLengthEntry { length: usize, bearer: FnId?, }
pub struct BearersOfName {
    only: FnId? = null,
    are_several: bool = false,
    by_length: VecBuf<BearerLengthEntry> = VecBuf<BearerLengthEntry>{},
    fn add(*_, function: FnId, length: usize) {
        if (_.only != null) _.are_several = true;
        _.only = function;
        let i: usize = 0;
        while (i < _.by_length.len) : (i += 1) {
            const p = _.by_length.getPtr(i).?;
            if (unsafe { p.length == length }) {
                unsafe { p.bearer = null; }
                return;
            }
        }
        _.by_length.push(BearerLengthEntry{ length: length, bearer: function });
    }
    fn find(length: usize): FnId? {
        if (!_.are_several) return _.only;
        for (entry of _.by_length.slice()) { if (entry.length == length) return entry.bearer; }
        return null;
    }
}
pub struct AtomBearersEntry { name: Atom, bearers: BearersOfName, }
pub struct ScopeBearersEntry { name: Atom, scope: FnId, bearers: BearersOfName, }
pub struct FnAtomEntry { function: FnId, name: Atom, }
pub struct FnExprsEntry { function: FnId, exprs: VecBuf<ExprId>, }
pub struct AtomExprsEntry { name: Atom, exprs: VecBuf<ExprId>, }
pub struct MethodsByName {
    functions: VecBuf<AtomBearersEntry> = VecBuf<AtomBearersEntry>{},
    functions_within: VecBuf<ScopeBearersEntry> = VecBuf<ScopeBearersEntry>{},
    names: VecBuf<FnAtomEntry> = VecBuf<FnAtomEntry>{},
    callees: VecBuf<FnExprsEntry> = VecBuf<FnExprsEntry>{},
    names_in_literals: VecBuf<FnAtomEntry> = VecBuf<FnAtomEntry>{},
    callees_by_name: VecBuf<AtomExprsEntry> = VecBuf<AtomExprsEntry>{},
    fn getFunctions(name: Atom): (*const BearersOfName!)? {
        const s = _.functions.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].name == name) return unsafe { &s[i].bearers };
        }
        return null;
    }
    fn getOrAddFunctions(*_, name: Atom): *BearersOfName! {
        let i: usize = 0;
        while (i < _.functions.len) : (i += 1) {
            const p = _.functions.getPtr(i).?;
            if (unsafe { p.name == name }) return unsafe { &p.bearers };
        }
        _.functions.push(AtomBearersEntry{ name: name, bearers: BearersOfName{} });
        return unsafe { &_.functions.lastPtr().?.bearers };
    }
    fn getWithin(name: Atom, scope: FnId): (*const BearersOfName!)? {
        const s = _.functions_within.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].name == name && s[i].scope == scope) return unsafe { &s[i].bearers };
        }
        return null;
    }
    fn getOrAddWithin(*_, name: Atom, scope: FnId): *BearersOfName! {
        let i: usize = 0;
        while (i < _.functions_within.len) : (i += 1) {
            const p = _.functions_within.getPtr(i).?;
            if (unsafe { p.name == name && p.scope == scope }) return unsafe { &p.bearers };
        }
        _.functions_within.push(ScopeBearersEntry{ name: name, scope: scope, bearers: BearersOfName{} });
        return unsafe { &_.functions_within.lastPtr().?.bearers };
    }
    fn getCallees(function: FnId): ([]const ExprId)? {
        for (e of _.callees.slice()) { if (e.function == function) return e.exprs.slice(); }
        return null;
    }
    fn pushCallee(*_, function: FnId, callee: ExprId) {
        let i: usize = 0;
        while (i < _.callees.len) : (i += 1) {
            const p = _.callees.getPtr(i).?;
            if (unsafe { p.function == function }) {
                unsafe { p.exprs.push(callee); }
                return;
            }
        }
        let v = VecBuf<ExprId>{};
        v.push(callee);
        _.callees.push(FnExprsEntry{ function: function, exprs: v });
    }
    fn getNameInLiteral(function: FnId): Atom? {
        for (e of _.names_in_literals.slice()) { if (e.function == function) return e.name; }
        return null;
    }
    fn getCalleesByName(name: Atom): ([]const ExprId)? {
        for (e of _.callees_by_name.slice()) { if (e.name == name) return e.exprs.slice(); }
        return null;
    }
    fn ensureCalleesByName(*_, name: Atom) {
        for (e of _.callees_by_name.slice()) { if (e.name == name) return; }
        _.callees_by_name.push(AtomExprsEntry{ name: name, exprs: VecBuf<ExprId>{} });
    }
    fn pushCalleeByNameIfPresent(*_, name: Atom, callee: ExprId) {
        let i: usize = 0;
        while (i < _.callees_by_name.len) : (i += 1) {
            const p = _.callees_by_name.getPtr(i).?;
            if (unsafe { p.name == name }) {
                unsafe { p.exprs.push(callee); }
                return;
            }
        }
    }
    fn findNearest(bound: *const BoundFile, name: Atom, length: usize, around: FnId?): FnId? {
        const _scope_opt = around; if (_scope_opt == null) return null; let scope = _scope_opt.?;
        while (scope != NONE_ID) {
            if (nearest := _.getWithin(name, scope)) {
                return unsafe { nearest.find(length) };
            }
            scope = bound.fnInfo(scope).enclosing;
        }
        if (top := _.getFunctions(name)) {
            return unsafe { top.find(length) };
        }
        return null;
    }
}
pub struct ArgumentsGiven {
    written: VecBuf<ExprId> = VecBuf<ExprId>{},
    others_may_call: bool = false,
    are_calls_by_name: bool = false,
}
pub struct PrototypeMemberEntry { cls: ClassDeclaration, is_method: bool, }
pub struct ClassesWithMember {
    on_prototype: VecBuf<PrototypeMemberEntry> = VecBuf<PrototypeMemberEntry>{},
    in_instances: VecBuf<ClassDeclaration> = VecBuf<ClassDeclaration>{},
    is_builtin_name: bool? = null,
    fn count(): usize { return _.on_prototype.len + _.in_instances.len; }
    fn findOnPrototype(cls: ClassDeclaration): usize? {
        const key = cls.sortKey();
        const s = _.on_prototype.slice();
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const mk = s[mid].cls.sortKey();
            if (mk == key) return mid;
            if (mk < key) lo = mid + 1 else hi = mid;
        }
        return null;
    }
    fn hasInInstances(cls: ClassDeclaration): bool {
        const key = cls.sortKey();
        const s = _.in_instances.slice();
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const mk = s[mid].sortKey();
            if (mk == key) return true;
            if (mk < key) lo = mid + 1 else hi = mid;
        }
        return false;
    }
    fn mayBeDeclaredBy(cls: ClassDeclaration, member: Member): bool {
        if (at := _.findOnPrototype(cls)) {
            if (_.on_prototype.get(at).?.is_method == member.isCalled()) { return true; }
        }
        return _.hasInInstances(cls);
    }
    fn sortAndDedup(*_) {
        let ps = _.on_prototype.sliceMut();
        if (ps.len >= 2) {
            let i: usize = 1;
            while (i < ps.len) : (i += 1) {
                const cur = ps[i];
                const ck = cur.cls.sortKey();
                let j = i;
                while (j > 0 && ps[j - 1].cls.sortKey() > ck) : (j -= 1) { ps[j] = ps[j - 1]; }
                ps[j] = cur;
            }
            let write: usize = 1;
            let read: usize = 1;
            while (read < _.on_prototype.len) : (read += 1) {
                const cur = _.on_prototype.get(read).?;
                const prev = _.on_prototype.get(write - 1).?;
                if (!cur.cls.eql(prev.cls)) { _.on_prototype.set(write, cur); write += 1; }
            }
            _.on_prototype.truncate(write);
        }
        let is = _.in_instances.sliceMut();
        if (is.len >= 2) {
            let i: usize = 1;
            while (i < is.len) : (i += 1) {
                const cur = is[i];
                const ck = cur.sortKey();
                let j = i;
                while (j > 0 && is[j - 1].sortKey() > ck) : (j -= 1) { is[j] = is[j - 1]; }
                is[j] = cur;
            }
            let write: usize = 1;
            let read: usize = 1;
            while (read < _.in_instances.len) : (read += 1) {
                const cur = _.in_instances.get(read).?;
                const prev = _.in_instances.get(write - 1).?;
                if (!cur.eql(prev)) { _.in_instances.set(write, cur); write += 1; }
            }
            _.in_instances.truncate(write);
        }
    }
}
pub struct AtomClassesEntry { name: Atom, classes: ClassesWithMember, }
pub struct MembersOfClasses {
    by_name: VecBuf<AtomClassesEntry> = VecBuf<AtomClassesEntry>{},
    literals_computed: bool = false,
    literals: VecBuf<AtomExprsEntry> = VecBuf<AtomExprsEntry>{},
    fn getClasses(name: Atom): (*ClassesWithMember!)? {
        const s = _.by_name.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].name == name) return unsafe { @constCast(&s[i].classes) };
        }
        return null;
    }
    fn getOrAdd(*_, name: Atom): *ClassesWithMember! {
        let i: usize = 0;
        while (i < _.by_name.len) : (i += 1) {
            const p = _.by_name.getPtr(i).?;
            if (unsafe { p.name == name }) return unsafe { &p.classes };
        }
        _.by_name.push(AtomClassesEntry{ name: name, classes: ClassesWithMember{} });
        return unsafe { &_.by_name.lastPtr().?.classes };
    }
    fn addToPrototype(*_, name: Atom, cls: ClassDeclaration, is_method: bool) {
        const entry = _.getOrAdd(name);
        unsafe {
            if (last := entry.on_prototype.lastPtr()) {
                if (last.cls.eql(cls)) { last.is_method = last.is_method || is_method; return; }
            }
            entry.on_prototype.push(PrototypeMemberEntry{ cls: cls, is_method: is_method });
        }
    }
    fn addToInstances(*_, name: Atom, cls: ClassDeclaration) {
        const entry = _.getOrAdd(name);
        unsafe { entry.in_instances.push(cls); }
    }
    fn getLiterals(name: Atom): ([]const ExprId)? {
        for (e of _.literals.slice()) { if (e.name == name) return e.exprs.slice(); }
        return null;
    }
    fn pushLiteral(*_, name: Atom, literal: ExprId) {
        let i: usize = 0;
        while (i < _.literals.len) : (i += 1) {
            const p = _.literals.getPtr(i).?;
            if (unsafe { p.name == name }) {
                unsafe { p.exprs.push(literal); }
                return;
            }
        }
        let v = VecBuf<ExprId>{};
        v.push(literal);
        _.literals.push(AtomExprsEntry{ name: name, exprs: v });
    }
}
pub union(enum) BaseClass { None, InFile: ClassDeclaration, Elsewhere, }
pub struct LiteralPropSummary {
    name: Atom,
    flags: u16,
    ty: TypeId,
    fn eql(other: LiteralPropSummary): bool {
        return _.name == other.name && _.flags == other.flags && _.ty == other.ty;
    }
}
pub struct ContentsOfLiteral {
    file: FileId,
    props: VecBuf<LiteralPropSummary> = VecBuf<LiteralPropSummary>{},
    fn eql(other: *const ContentsOfLiteral): bool {
        if (_.file != other.file || _.props.len != other.props.len) return false;
        const a = _.props.slice();
        const b = other.props.slice();
        let i: usize = 0;
        while (i < a.len) : (i += 1) { if (!a[i].eql(b[i])) return false; }
        return true;
    }
}
pub struct ReturnedExpr { expr: ExprId, checked: TypeId, }
pub struct ValuesByNameEntry { name: Atom, values: VecBuf<ExprId>, }
pub struct ValuesByName {
    entries: VecBuf<ValuesByNameEntry> = VecBuf<ValuesByNameEntry>{},
    fn get(name: Atom): []const ExprId {
        for (e of _.entries.slice()) { if (e.name == name) return e.values.slice(); }
        let empty: [0]ExprId = undefined;
        return empty[0..0];
    }
    fn push(*_, name: Atom, value: ExprId) {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            const p = _.entries.getPtr(i).?;
            if (unsafe { p.name == name }) {
                unsafe { p.values.push(value); }
                return;
            }
        }
        let v = VecBuf<ExprId>{};
        v.push(value);
        _.entries.push(ValuesByNameEntry{ name: name, values: v });
    }
}
// Standalone Checker Host, StoreIndex, SharedIndexes, QueryMemo, and Queries
pub struct StoreIndex {
    binding_stores: VecBuf<BindingStore> = VecBuf<BindingStore>{},
    this_stores: VecBuf<ThisStore> = VecBuf<ThisStore>{},
    fn allBindingStores(): []const BindingStore { return _.binding_stores.slice(); }
    fn allThisStores(): []const ThisStore { return _.this_stores.slice(); }
    fn bindingStoresOf(sym: SymbolId): VecBuf<BindingStore> {
        let out = VecBuf<BindingStore>{};
        for (s of _.binding_stores.slice()) { if (s.symbol == sym) out.push(s); }
        return out;
    }
    fn thisStoresOf(owner: ThisOwner): VecBuf<ThisStore> {
        let out = VecBuf<ThisStore>{};
        for (s of _.this_stores.slice()) {
            const matches = switch (owner) {
                .Instance a => switch (s.owner) { .Instance b => a == b, else => false },
                .Function a => switch (s.owner) { .Function b => a == b, else => false },
                .Static a => switch (s.owner) { .Static b => a == b, else => false },
            };
            if (matches) out.push(s);
        }
        return out;
    }
}
pub struct FieldReadEntry { cls: ClassId, field: Atom, accesses: VecBuf<ExprId>, }
pub struct ReadsOfFields {
    entries: VecBuf<FieldReadEntry> = VecBuf<FieldReadEntry>{},
    fn get(cls: ClassId, field: Atom): ([]const ExprId)? {
        for (e of _.entries.slice()) { if (e.cls == cls && e.field == field) return e.accesses.slice(); }
        return null;
    }
    fn push(*_, cls: ClassId, field: Atom, access: ExprId) {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            const p = _.entries.getPtr(i).?;
            if (unsafe { p.cls == cls && p.field == field }) {
                unsafe { p.accesses.push(access); }
                return;
            }
        }
        let v = VecBuf<ExprId>{};
        v.push(access);
        _.entries.push(FieldReadEntry{ cls: cls, field: field, accesses: v });
    }
}
pub struct SubjectTypePair { subject: Subject, ty: TypeId, }
pub struct SharedIndexes {
    has_inferred_types: bool = false,
    inferred_types: VecBuf<SubjectTypePair> = VecBuf<SubjectTypePair>{},
    has_references_to_bindings: bool = false,
    references_to_bindings: VecBuf<SymbolExprPair> = VecBuf<SymbolExprPair>{},
    has_references_to_this: bool = false,
    references_to_this: VecBuf<FnExprPair> = VecBuf<FnExprPair>{},
    has_reads_of_fields: bool = false,
    reads_of_fields_off_this: ReadsOfFields = ReadsOfFields{},
}
pub struct GrowthInfo { origin: TypeId, }
pub struct IndexInfo { key: TypeId = TYPE_ID_NUMBER, value: TypeId = TYPE_ID_ANY, }
pub struct TypeMembersView {
    props: VecBuf<Prop> = VecBuf<Prop>{},
    index_infos: VecBuf<IndexInfo> = VecBuf<IndexInfo>{},
    has_signatures: bool = false,
    mapper: MapperId = MAPPER_IDENTITY,
}
pub struct TypeRecord {
    id: TypeId = TYPE_ID_ANY,
    flags: u64 = 0,
    is_union: bool = false,
    union_members: VecBuf<TypeId> = VecBuf<TypeId>{},
    array_element: TypeId? = null,
    is_number_lit: bool = false,
    number_lit_val: f64 = 0.0,
    is_closed_object_literal: bool = false,
    is_empty_object: bool = false,
    is_empty_anon_object: bool = false,
    pattern_pos_file: FileId = NONE_ID,
    pattern_pos: u32 = 0,
    has_pattern_pos: bool = false,
    members: TypeMembersView = TypeMembersView{},
    growth_from: TypeId? = null,
    has_named_unions: bool = false,
    prop_name_atom: Atom? = null,
    shape_kind: ShapeKind = ShapeKind.Other,
    origin: ObjectOrigin = ObjectOrigin.None,
    call_sigs: VecBuf<SigId> = VecBuf<SigId>{},
}
pub struct SigRecord {
    id: SigId = 0,
    params: VecBuf<SigParam> = VecBuf<SigParam>{},
    ret: TypeId = TYPE_ID_ANY,
    decl_file: FileId = NONE_ID,
    decl_fn: FnId = NONE_ID,
}
pub struct AtomBytesEntry { atom: Atom, bytes: []const u8, }
pub struct CheckerHost {
    types: VecBuf<TypeRecord> = VecBuf<TypeRecord>{},
    sigs: VecBuf<SigRecord> = VecBuf<SigRecord>{},
    atom_bytes_table: VecBuf<AtomBytesEntry> = VecBuf<AtomBytesEntry>{},
    int32_alias_sym: Sym? = null,
    int32_type_id: TypeId = TYPE_ID_NUMBER,
    next_synth_type_id: TypeId = 1000,
    stack_low: bool = false,
    half_stack_in_use: bool = false,
    times_cut_short: u64 = 0,
    fn findType(ty: TypeId): (*const TypeRecord!)? {
        const s = _.types.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].id == ty) return unsafe { &s[i] };
        }
        return null;
    }
    fn isAny(ty: TypeId): bool { return ty == TYPE_ID_ANY; }
    fn isNullish(ty: TypeId): bool { return ty == TYPE_ID_NULL || ty == TYPE_ID_UNDEFINED || ty == TYPE_ID_VOID; }
    fn isUnion(ty: TypeId): bool {
        if (rec := _.findType(ty)) return unsafe { rec.is_union };
        return false;
    }
    fn isArray(ty: TypeId): bool {
        if (rec := _.findType(ty)) return unsafe { rec.array_element != null };
        return false;
    }
    fn isNumberLike(ty: TypeId): bool {
        if (ty == TYPE_ID_NUMBER || ty == _.int32_type_id) return true;
        if (rec := _.findType(ty)) return unsafe { (rec.flags & TF_NUMBER_LIKE) != 0 || rec.is_number_lit };
        return false;
    }
    fn isStringLike(ty: TypeId): bool {
        if (ty == TYPE_ID_STRING) return true;
        if (rec := _.findType(ty)) return unsafe { (rec.flags & TF_STRING_LIKE) != 0 };
        return false;
    }
    fn isArrayOrTuple(ty: TypeId): bool {
        if (rec := _.findType(ty)) return unsafe { rec.array_element != null || (rec.flags & TF_ARRAY_OR_TUPLE) != 0 };
        return false;
    }
    fn isEmptyObjectType(ty: TypeId): bool {
        if (rec := _.findType(ty)) return unsafe { rec.is_empty_object };
        return false;
    }
    fn isEmptyAnonymousObjectType(ty: TypeId): bool {
        if (rec := _.findType(ty)) return unsafe { rec.is_empty_anon_object };
        return false;
    }
    fn isClosedObjectLiteralType(ty: TypeId): bool {
        if (rec := _.findType(ty)) return unsafe { rec.is_closed_object_literal };
        return false;
    }
    fn typeFlags(ty: TypeId): u64 {
        if (ty == TYPE_ID_OBJECT) return TF_OBJECT;
        if (rec := _.findType(ty)) return unsafe { rec.flags };
        return 0;
    }
    fn arrayElement(ty: TypeId): TypeId? {
        if (rec := _.findType(ty)) return unsafe { rec.array_element };
        return null;
    }
    fn arrayOf(*_, elem: TypeId): TypeId {
        for (rec of _.types.slice()) {
            if (ae := rec.array_element) { if (ae == elem) return rec.id; }
        }
        const id = _.next_synth_type_id;
        _.next_synth_type_id += 1;
        _.types.push(TypeRecord{ id: id, flags: TF_OBJECT | TF_ARRAY_OR_TUPLE, array_element: elem, });
        return id;
    }
    fn unionTypes(*_, parts: []const TypeId): TypeId {
        if (parts.len == 0) return TYPE_ID_NEVER;
        if (parts.len == 1) return parts[0];
        let dedup = VecBuf<TypeId>{};
        for (p of parts) { * = vecPushUniqueU32(&dedup, p); }
        if (dedup.len == 1) return dedup.get(0).?;
        const id = _.next_synth_type_id;
        _.next_synth_type_id += 1;
        _.types.push(TypeRecord{ id: id, is_union: true, union_members: dedup, });
        return id;
    }
    fn partsOf(ty: TypeId): VecBuf<TypeId> {
        let out = VecBuf<TypeId>{};
        if (rec := _.findType(ty)) {
            if (unsafe { rec.is_union }) {
                for (m of unsafe { rec.union_members.slice() }) { out.push(m); }
                return out;
            }
        }
        out.push(ty);
        return out;
    }
    fn baseOfLiteral(ty: TypeId): TypeId {
        if (rec := _.findType(ty)) {
            if (unsafe { rec.is_number_lit }) return TYPE_ID_NUMBER;
        }
        return ty;
    }
    fn widened(ty: TypeId): TypeId { return _.baseOfLiteral(ty); }
    fn widenedMemberByMember(ty: TypeId): TypeId { return _.baseOfLiteral(ty); }
    fn globalRef(*_, name: Atom, args: []const TypeId): TypeId { * = args; return 500 + name; }
    fn declaredType(sym: Sym): TypeId {
        if (s := _.int32_alias_sym) { if (s == sym) return _.int32_type_id; }
        return 2000 + sym;
    }
    fn getPropertyOfType(ty: TypeId, name: Atom): Prop? {
        if (rec := _.findType(ty)) {
            for (p of unsafe { rec.members.props.slice() }) { if (p.name == name) return p; }
        }
        return null;
    }
    fn typeOfProperty(ty: TypeId, name: Atom): TypeId? {
        if (prop := _.getPropertyOfType(ty, name)) {
            return switch (prop.source) { .Type t => t, .Decl => TYPE_ID_ANY, };
        }
        return null;
    }
    fn signatures(ty: TypeId, kind: SignatureKind): []const SigId {
        * = kind;
        if (rec := _.findType(ty)) {
            return unsafe { rec.call_sigs.slice() };
        }
        let empty: [0]SigId = undefined;
        return empty[0..0];
    }
    fn findSig(sig: SigId): (*const SigRecord!)? {
        const s = _.sigs.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].id == sig) return unsafe { &s[i] };
        }
        return null;
    }
    fn sigParams(sig: SigId): []const SigParam {
        if (r := _.findSig(sig)) return unsafe { r.params.slice() };
        let empty: [0]SigParam = undefined;
        return empty[0..0];
    }
    fn sigReturn(sig: SigId): TypeId {
        if (r := _.findSig(sig)) return unsafe { r.ret };
        return TYPE_ID_ANY;
    }
    fn sigDecl(sig: SigId): FunctionRef? {
        if (r := _.findSig(sig)) {
            if (unsafe { r.decl_file != NONE_ID && r.decl_fn != NONE_ID }) {
                return FunctionRef{ file: unsafe { r.decl_file }, function: unsafe { r.decl_fn } };
            }
        }
        return null;
    }
    fn hasTypeVariables(ty: TypeId): bool { * = ty; return false; }
    fn propertyNameOfType(ty: TypeId): Atom? {
        if (rec := _.findType(ty)) return unsafe { rec.prop_name_atom };
        return null;
    }
    fn growthOf(ty: TypeId): GrowthInfo? {
        if (rec := _.findType(ty)) {
            if (orig := unsafe { rec.growth_from }) {
                return GrowthInfo{ origin: orig };
            }
        }
        return null;
    }
    fn hasNamedUnions(ty: TypeId): bool {
        if (rec := _.findType(ty)) return unsafe { rec.has_named_unions };
        return false;
    }
    fn isStackLow(): bool { return _.stack_low; }
    fn isHalfOfStackInUse(): bool { return _.half_stack_in_use; }
    fn atomBytes(name: Atom): []const u8 {
        for (e of _.atom_bytes_table.slice()) { if (e.atom == name) return e.bytes; }
        return "";
    }
    fn synthObject(*_, props: VecBuf<Prop>): TypeId {
        const id = _.next_synth_type_id;
        _.next_synth_type_id += 1;
        const is_empty = props.len == 0;
        _.types.push(TypeRecord{
            id: id,
            flags: TF_OBJECT,
            is_empty_object: is_empty,
            members: TypeMembersView{ props: props },
        });
        return id;
    }
}
pub struct FieldQuestionEntry { position: u32, cls: ClassId, field: Atom, }
pub struct ClassValuesEntry { cls: ClassDeclaration, values: ValuesByName, }
pub struct AtomOptTypeEntry { name: Atom, ty: TypeId?, }
pub struct SubjectTypeStateEntry { subject: Subject, state: TypeState, }
pub struct SubjectUsageStateEntry { subject: Subject, state: UsageState, }
pub struct ParamElementsKey {
    method: Atom,
    index: usize,
    given: usize,
    fn eql(other: ParamElementsKey): bool {
        return _.method == other.method && _.index == other.index && _.given == other.given;
    }
}
pub struct ParamElementsEntry { key: ParamElementsKey, mask: u8, }
pub struct SymbolGivenProductEntry { symbol: SymbolId, given: GivenProduct, }
pub struct PartTypeEntry { key: usize, usage: RcUsage, ty: TypeId, }
pub struct MembersFoundEntry { receiver: TypeId, members_key: usize, members: RcMembersByName, has_all: bool, }
pub struct QueryMemo {
    types_in_progress: TypesInProgress = TypesInProgress{},
    inferred_types: VecBuf<SubjectTypeStateEntry> = VecBuf<SubjectTypeStateEntry>{},
    usages: VecBuf<SubjectUsageStateEntry> = VecBuf<SubjectUsageStateEntry>{},
    usages_that_lacked_stack: VecBuf<Subject> = VecBuf<Subject>{},
    reference_index: ReferenceIndex = ReferenceIndex{},
    first_spread_arguments: VecBuf<ExprU32Entry> = VecBuf<ExprU32Entry>{},
    names_of_fields_asked_about: VecBuf<FieldQuestionEntry> = VecBuf<FieldQuestionEntry>{},
    values_stored_by_name: VecBuf<ClassValuesEntry> = VecBuf<ClassValuesEntry>{},
    has_typed_arrays_in_fields: bool = false,
    typed_arrays_in_fields: VecBuf<AtomOptTypeEntry> = VecBuf<AtomOptTypeEntry>{},
    has_functions_inferred: bool = false,
    functions_inferred: VecBuf<FnId> = VecBuf<FnId>{},
    has_methods_by_name: bool = false,
    methods_by_name: MethodsByName = MethodsByName{},
    has_exported_symbols: bool = false,
    exported_symbols: VecBuf<Sym> = VecBuf<Sym>{},
    sums_used_as_int32: VecBuf<ExprBoolEntry> = VecBuf<ExprBoolEntry>{},
    parts_remembered: RcPartsRemembered = RcPartsRemembered{},
    has_reads_of_fields: bool = false,
    reads_of_fields_off_this: ReadsOfFields = ReadsOfFields{},
    parameters_taking_elements: VecBuf<ParamElementsEntry> = VecBuf<ParamElementsEntry>{},
    symbols_given_products: VecBuf<SymbolGivenProductEntry> = VecBuf<SymbolGivenProductEntry>{},
    evaluated_for_some_values_only: VecBuf<ExprBoolEntry> = VecBuf<ExprBoolEntry>{},
    types_of_parts: VecBuf<PartTypeEntry> = VecBuf<PartTypeEntry>{},
    has_members_of_classes: bool = false,
    members_of_classes: MembersOfClasses = MembersOfClasses{},
    members_found: VecBuf<MembersFoundEntry> = VecBuf<MembersFoundEntry>{},
    fn getInferredType(subject: Subject): TypeState? {
        for (e of _.inferred_types.slice()) { if (e.subject.eql(subject)) return e.state; }
        return null;
    }
    fn setInferredType(*_, subject: Subject, state: TypeState) {
        let i: usize = 0;
        while (i < _.inferred_types.len) : (i += 1) {
            const p = _.inferred_types.getPtr(i).?;
            if (unsafe { p.subject.eql(subject) }) {
                unsafe { p.state = state; }
                return;
            }
        }
        _.inferred_types.push(SubjectTypeStateEntry{ subject: subject, state: state });
    }
    fn getUsageState(subject: Subject): UsageState? {
        for (e of _.usages.slice()) { if (e.subject.eql(subject)) return e.state; }
        return null;
    }
    fn setUsageState(*_, subject: Subject, state: UsageState) {
        let i: usize = 0;
        while (i < _.usages.len) : (i += 1) {
            const p = _.usages.getPtr(i).?;
            if (unsafe { p.subject.eql(subject) }) {
                unsafe { p.state = state; }
                return;
            }
        }
        _.usages.push(SubjectUsageStateEntry{ subject: subject, state: state });
    }
    fn removeUsageState(*_, subject: Subject) {
        let i: usize = 0;
        while (i < _.usages.len) : (i += 1) {
            const p = _.usages.getPtr(i).?;
            if (unsafe { p.subject.eql(subject) }) {
                const last = _.usages.len - 1;
                if (i != last) { _.usages.set(i, _.usages.get(last).?); }
                _.usages.truncate(last);
                return;
            }
        }
    }
}
pub struct QueryInputs { max_inference_nodes: u64 = 4096, terms_read_limit: u64 = 256, }
pub struct QueryStatistics { types_inferred: u64 = 0, usages_walked: u64 = 0, limits_hit: u64 = 0, }
pub struct ExprTypeEntry { expr: ExprId, ty: TypeId, }
pub struct PatTypeEntry { pat: PatId, ty: TypeId, }
pub struct FnRetTypeEntry { function: FnId, ty: TypeId, }
pub struct ExprResolvedCallEntry { call: ExprId, resolved: ResolvedCall, }
pub struct ExprNamedValueEntry { expr: ExprId, value: NamedValue, }
pub struct FnClassEntry { function: FnId, cls: ClassId, }
pub struct ExprFnEntry { expr: ExprId, function: FnId, }
pub struct ClassShapeEntry { cls: ClassDeclaration, shape: ClassShape, }
// Queries: Full AOT Type Inference Engine (Part 1: L2230 - L3245)
pub struct Queries {
    file: FileId = 0,
    file_role: FileRole = FileRole.Inferred,
    hir_file: HirFile = HirFile{},
    bound_file: BoundFile = BoundFile{},
    store_idx: StoreIndex = StoreIndex{},
    host: CheckerHost = CheckerHost{},
    memo: QueryMemo = QueryMemo{},
    inputs: QueryInputs = QueryInputs{},
    statistics: QueryStatistics = QueryStatistics{},
    answers_nothing: bool = false,
    lacks_stack: bool = false,
    unstable_answers: u64 = 0,
    expr_types: VecBuf<ExprTypeEntry> = VecBuf<ExprTypeEntry>{},
    pat_types: VecBuf<PatTypeEntry> = VecBuf<PatTypeEntry>{},
    fn_ret_types: VecBuf<FnRetTypeEntry> = VecBuf<FnRetTypeEntry>{},
    resolved_calls: VecBuf<ExprResolvedCallEntry> = VecBuf<ExprResolvedCallEntry>{},
    named_values: VecBuf<ExprNamedValueEntry> = VecBuf<ExprNamedValueEntry>{},
    member_fn_classes: VecBuf<FnClassEntry> = VecBuf<FnClassEntry>{},
    this_containers: VecBuf<ExprFnEntry> = VecBuf<ExprFnEntry>{},
    enclosing_fns: VecBuf<ExprFnEntry> = VecBuf<ExprFnEntry>{},
    class_shapes: VecBuf<ClassShapeEntry> = VecBuf<ClassShapeEntry>{},
    ident_exprs: VecBuf<ExprId> = VecBuf<ExprId>{},
    this_exprs: VecBuf<ExprId> = VecBuf<ExprId>{},
    call_exprs: VecBuf<ExprId> = VecBuf<ExprId>{},
    exported_syms_source: VecBuf<Sym> = VecBuf<Sym>{},
    static fn create(file: FileId, file_role: FileRole): Queries {
        let q = Queries{ file: file, file_role: file_role };
        q.memo.parts_remembered = RcPartsRemembered.create();
        return q;
    }
    fn release(*_) { _.memo.parts_remembered.release(); }
    fn role(file_of: FileId): FileRole { * = file_of; return _.file_role; }
    fn arePositionsOnlyExpected(file_of: FileId): bool {
        return switch (_.role(file_of)) { .Inferred => true, .Checked => false, .TypesOnly => false, };
    }
    fn countUnstableAnswers(): u64 { return _.unstable_answers; }
    fn limit(kind: QueryLimit): u64 {
        return switch (kind) {
            .TermsReadForProduct => _.inputs.terms_read_limit,
            .InferenceNodes => _.inputs.max_inference_nodes,
        };
    }
    fn noteWalkEndedBy(*_, kind: QueryLimit) { * = kind; _.statistics.limits_hit += 1; }
    fn expressionType(expr: ExprId): CheckedTypeResult {
        for (e of _.expr_types.slice()) { if (e.expr == expr) return CheckedTypeResult.fromOk(e.ty); }
        return CheckedTypeResult.fromOk(TYPE_ID_ANY);
    }
    fn predictedExpressionType(*_, expr: ExprId): CheckedTypeResult {
        const res = _.expressionType(expr);
        if (ty := res.ok) { return CheckedTypeResult.fromOk(_.inferExpressionType(expr, ty)); }
        return res;
    }
    fn bindingType(*_, pat: PatId): CheckedTypeResult {
        for (e of _.pat_types.slice()) {
            if (e.pat == pat) return CheckedTypeResult.fromOk(_.inferBindingType(pat, e.ty));
        }
        return CheckedTypeResult.fromOk(TYPE_ID_ANY);
    }
    fn checkedBindingType(pat: PatId): CheckedTypeResult {
        for (e of _.pat_types.slice()) { if (e.pat == pat) return CheckedTypeResult.fromOk(e.ty); }
        return CheckedTypeResult.fromOk(TYPE_ID_ANY);
    }
    fn returnTypeOfFn(function: FnId): CheckedTypeResult {
        for (e of _.fn_ret_types.slice()) { if (e.function == function) return CheckedTypeResult.fromOk(e.ty); }
        return CheckedTypeResult.fromOk(TYPE_ID_ANY);
    }
    fn resolvedCall(call: ExprId): ResolvedCall? {
        for (e of _.resolved_calls.slice()) { if (e.call == call) return e.resolved; }
        return null;
    }
    fn findNamedValue(expr: ExprId): NamedValue? {
        for (e of _.named_values.slice()) { if (e.expr == expr) return e.value; }
        return null;
    }
    fn classOfMemberFn(function: FnId): ClassId? {
        for (e of _.member_fn_classes.slice()) { if (e.function == function) return e.cls; }
        return null;
    }
    fn thisContainer(expr: ExprId): FnId? {
        for (e of _.this_containers.slice()) { if (e.expr == expr) return e.function; }
        return null;
    }
    fn enclosingFnOfExpr(expr: ExprId): FnId? {
        for (e of _.enclosing_fns.slice()) { if (e.expr == expr) return e.function; }
        return null;
    }
    fn typeShape(ty: TypeId): TypeShape? {
        if (rec := _.host.findType(ty)) {
            return TypeShape{ kind: unsafe { rec.shape_kind } };
        }
        return null;
    }
    fn nearestClassJoinedIn(ty: TypeId): ClassRef? {
        const parts = _.host.partsOf(ty);
        let found: ClassRef? = null;
        for (p of parts.slice()) {
            if (sh := _.typeShape(p)) {
                switch (sh.kind) {
                    .ClassConstructor c => {
                        if (prev := found) {
                            if (!prev.eql(c)) return null;
                        } else { found = c; }
                    },
                    else => {},
                }
            }
        }
        return found;
    }
    fn isTypeOfBuiltin(ty: TypeId, cls: BuiltinClassIndex): BoolOrGaveUp {
        let _e: [0]TypeId = undefined;
        const builtin_ty = _.host.globalRef(cls, _e[0..0]);
        return BoolOrGaveUp.fromOk(ty == builtin_ty);
    }
    fn isTypeOfEveryObject(ty: TypeId): BoolOrGaveUp {
        return BoolOrGaveUp.fromOk(ty == TYPE_ID_ANY || ty == TYPE_ID_OBJECT || ty == TYPE_ID_UNKNOWN);
    }
    fn withoutNullish(*_, ty: TypeId): CheckedTypeResult {
        if (_.host.isNullish(ty)) return CheckedTypeResult.fromOk(TYPE_ID_NEVER);
        if (!_.host.isUnion(ty)) return CheckedTypeResult.fromOk(ty);
        const parts = _.host.partsOf(ty);
        let kept = VecBuf<TypeId>{};
        for (p of parts.slice()) { if (!_.host.isNullish(p)) kept.push(p); }
        return CheckedTypeResult.fromOk(_.host.unionTypes(kept.slice()));
    }
    fn unionOf(*_, parts: []const TypeId): CheckedTypeResult {
        return CheckedTypeResult.fromOk(_.host.unionTypes(parts));
    }
    fn computeObjectOrigin(ty: TypeId): ObjectOrigin {
        if (rec := _.host.findType(ty)) return unsafe { rec.origin };
        return ObjectOrigin.None;
    }
    fn findMember(receiver: TypeId, name: Atom): MemberLookup {
        if (prop := _.host.getPropertyOfType(receiver, name)) {
            const ty = switch (prop.source) { .Type t => t, .Decl => TYPE_ID_ANY, };
            return MemberLookup{ kind: 1, checked: ty };
        }
        return MemberLookup{ kind: 0, checked: null };
    }
    fn findDeclaredParameterType(name: PatId): TypeId {
        const res = _.checkedBindingType(name);
        return res.ok ?? TYPE_ID_ANY;
    }
    fn requireLiveExpression(expr: ExprId): bool { * = expr; return true; }
    fn shapeOf(cls: ClassDeclaration): (*const ClassShape!)? {
        const s = _.class_shapes.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].cls.eql(cls)) return unsafe { &s[i].shape };
        }
        return null;
    }
    fn isNullOrUndefinedAlone(ty: TypeId): bool {
        if (_.host.isUnion(ty)) {
            const parts = _.host.partsOf(ty);
            for (m of parts.slice()) { if (!_.host.isNullish(m)) return false; }
            return true;
        }
        return _.host.isNullish(ty);
    }
    fn saysNothingOfWhatIsStoredLater(checked: TypeId): bool {
        return _.host.isAny(checked)
            || (_.arePositionsOnlyExpected(_.file) && _.isNullOrUndefinedAlone(checked));
    }
    fn saysNothingOfWhatIsHanded(checked: TypeId): bool {
        return _.saysNothingOfWhatIsStoredLater(checked)
            || (_.arePositionsOnlyExpected(_.file) && _.host.isEmptyAnonymousObjectType(checked));
    }
    fn inferParameterType(*_, file_of: FileId, parameter: ParamId, checked: TypeId): TypeId {
        if (subject := _.findParameterSubject(file_of, parameter, checked)) {
            if (_.arePositionsOnlyExpected(file_of)) { return _.inferredArgumentTypeOr(subject, checked); }
        }
        return checked;
    }
    fn isReadUnderNumbersAlone(*_, pattern: PatId): bool {
        const _symbol_opt = findInitializedSymbol(&_.bound_file, pattern); if (_symbol_opt == null) return false;
        const symbol = _symbol_opt.?;
        let keys = VecBuf<ExprId>{};
        const refs = referencesToSymbol(_.referencesToBindings(), symbol);
        for (ref_pair of refs) {
            let value = ref_pair.expr;
            let found: Use = .Nothing;
            while (true) {
                const u = findUse(&_.hir_file, &_.bound_file, value);
                switch (u) {
                    .PassedOn whole => { value = whole; },
                    else => { found = u; break; },
                }
            }
            switch (found) {
                .Keyed k => keys.push(k.key),
                else => {},
            }
        }
        if (keys.isEmpty()) return false;
        for (key of keys.slice()) {
            const _key_type_opt = _.typeForEvidence(key); if (_key_type_opt == null) return false;
            const key_type = _key_type_opt.?;
            if (!_.isNumberType(key_type)) return false;
        }
        return true;
    }
    fn inferBindingType(*_, pattern: PatId, checked: TypeId): TypeId {
        const is_ident = switch (_.hir_file.patAt(pattern).kind) { .Ident => true, else => false, };
        const is_untyped_name = is_ident
            && (_.host.isAny(checked) || !hasWrittenType(&_.hir_file, &_.bound_file, pattern))
            && _.arePositionsOnlyExpected(_.file);
        if (!is_untyped_name) return checked;
        const _symbol_opt = findInitializedSymbol(&_.bound_file, pattern); if (_symbol_opt == null) return checked;
        const symbol = _symbol_opt.?;
        if (checked == TYPE_ID_NUMBER) {
            return _.inferredTypeOr(Subject{ Number: symbol }, checked);
        }
        const parent = _.bound_file.patParent(pattern);
        const says_nothing = switch (parent) {
            .Param parameter => if (hasEmptyDefault(&_.hir_file, parameter))
                _.saysNothingOfWhatIsHanded(checked)
            else
                _.saysNothingOfWhatIsStoredLater(checked),
            else => _.saysNothingOfWhatIsStoredLater(checked),
        };
        if (!says_nothing) return checked;
        return switch (parent) {
            .Param => _.inferredArgumentTypeOr(Subject{ Binding: symbol }, checked),
            else => _.inferredTypeOr(Subject{ Binding: symbol }, checked),
        };
    }
    fn isBindingOfBuiltin(*_, pattern: PatId, cls: BuiltinClassIndex): BoolOrGaveUp {
        const checked = _.checkedBindingType(pattern);
        if (g := checked.gave_up) {
            if (g != GaveUp.ErrorType) return BoolOrGaveUp.fromErr(g);
        } else if (ty := checked.ok) {
            const b1 = _.isTypeOfBuiltin(ty, cls);
            if (g := b1.gave_up) return BoolOrGaveUp.fromErr(g);
            if (b1.ok ?? false) return BoolOrGaveUp.fromOk(true);
            const b2 = _.isTypeOfEveryObject(ty);
            if (g := b2.gave_up) return BoolOrGaveUp.fromErr(g);
            if (!(b2.ok ?? false)) return BoolOrGaveUp.fromOk(false);
        }
        const _symbol_opt = findInitializedSymbol(&_.bound_file, pattern);
        if (_symbol_opt == null) return BoolOrGaveUp.fromOk(false);
        const symbol = _symbol_opt.?;
        let stored = VecBuf<ExprId>{};
        switch (_.bound_file.patParent(pattern)) {
            .Var variable => {
                if (init_e := idSome(_.hir_file.varDeclAt(variable).init_expr)) { stored.push(init_e); }
            },
            .Param parameter => {
                const args = _.findArgumentsInSight(parameter);
                for (a of args.slice()) stored.push(a);
            },
            else => {},
        }
        for (ref_pair of referencesToSymbol(_.referencesToBindings(), symbol)) {
            let value = ref_pair.expr;
            let found: Use = .Nothing;
            while (true) {
                const u = findUse(&_.hir_file, &_.bound_file, value);
                switch (u) {
                    .PassedOn whole => value = whole,
                    else => { found = u; break; },
                }
            }
            switch (found) {
                .Stored s => { if (s.op == null) stored.push(s.value); },
                else => {},
            }
        }
        for (value of stored.slice()) {
            const ty_res = _.expressionType(value);
            if (g := ty_res.gave_up) {
                if (g == GaveUp.UnreachedNode || g == GaveUp.ErrorType) continue;
                return BoolOrGaveUp.fromErr(g);
            }
            const ty = ty_res.ok ?? TYPE_ID_ANY;
            const b = _.isTypeOfBuiltin(ty, cls);
            if (g := b.gave_up) return BoolOrGaveUp.fromErr(g);
            if (b.ok ?? false) return BoolOrGaveUp.fromOk(true);
        }
        return BoolOrGaveUp.fromOk(false);
    }
    fn classesHandedToMixin(*_, heritage: ExprId, most: usize): VecBuf<ClassRef> {
        let classes = VecBuf<ClassRef>{};
        const is_ident = switch (_.hir_file.exprAt(heritage).kind) { .Ident => true, else => false, };
        if (!is_ident) return classes;
        const symbol: SymbolId = switch (_.bound_file.binding(heritage)) { .Symbol s => s, else => return classes, };
        const decls = _.bound_file.symbolDecls(symbol);
        if (decls.len != 1) return classes;
        const name: PatId = switch (decls[0]) { .Param p => p, else => return classes, };
        const parameter: ParamId = switch (_.bound_file.patParent(name)) { .Param p => p, else => return classes, };
        const args = _.findArgumentsInSight(parameter);
        for (argument of args.slice()) {
            const _ty_opt = _.expressionType(argument).ok; if (_ty_opt == null) continue; const ty = _ty_opt.?;
            let cls_opt: ClassRef? = null;
            if (sh := _.typeShape(ty)) {
                switch (sh.kind) { .ClassConstructor c => cls_opt = c, else => cls_opt = _.nearestClassJoinedIn(ty), }
            } else { cls_opt = _.nearestClassJoinedIn(ty); }
            if (c := cls_opt) {
                let exists = false;
                for (existing of classes.slice()) {
                    if (existing.eql(c)) { exists = true; break; }
                }
                if (!exists) classes.push(c);
            }
            if (classes.len > most) { classes.clear(); return classes; }
        }
        return classes;
    }
    fn classesStoredInVariable(*_, heritage: ExprId, most: usize): VecBuf<ClassRef> {
        let classes = VecBuf<ClassRef>{};
        const _symbol_opt = _.findVariableThroughConstants(heritage); if (_symbol_opt == null) return classes;
        const symbol = _symbol_opt.?;
        const stored = _.findStoredValues(symbol);
        for (value of stored.slice()) {
            const _ty_opt = _.expressionType(value).ok; if (_ty_opt == null) continue; const ty = _ty_opt.?;
            if (sh := _.typeShape(ty)) {
                switch (sh.kind) {
                    .ClassConstructor c => {
                        let exists = false;
                        for (existing of classes.slice()) {
                            if (existing.eql(c)) { exists = true; break; }
                        }
                        if (!exists) classes.push(c);
                    },
                    else => {},
                }
            }
            if (classes.len > most) { classes.clear(); return classes; }
        }
        return classes;
    }
    fn onlyClassStoredInVariable(*_, heritage: ExprId): ClassRef? {
        const _symbol_opt = _.findVariableThroughConstants(heritage); if (_symbol_opt == null) return null;
        const symbol = _symbol_opt.?;
        let only: ClassRef? = null;
        const stored = _.findStoredValues(symbol);
        for (value of stored.slice()) {
            switch (_.hir_file.exprAt(value).kind) {
                .Object => continue,
                .Null => continue,
                else => {},
            }
            const _ty_opt = _.expressionType(value).ok; if (_ty_opt == null) return null; const ty = _ty_opt.?;
            const _sh_opt = _.typeShape(ty); if (_sh_opt == null) return null; const sh = _sh_opt.?;
            const cls: ClassRef = switch (sh.kind) { .ClassConstructor c => c, else => return null, };
            if (prev := only) { if (!prev.eql(cls)) return null; }
            only = cls;
        }
        return only;
    }
    fn findVariableThroughConstants(name_expr: ExprId): SymbolId? {
        let followed = VecBuf<SymbolId>{};
        let cur = name_expr;
        while (true) {
            const is_ident = switch (_.hir_file.exprAt(cur).kind) { .Ident => true, else => false, };
            if (!is_ident) return null;
            const symbol: SymbolId = switch (_.bound_file.binding(cur)) { .Symbol s => s, else => return null, };
            if (vecContainsU32(followed, symbol) || !isUntypedVariable(&_.hir_file, &_.bound_file, symbol)) {
                return null;
            }
            followed.push(symbol);
            if (init_e := _.findInitializerOfConstant(symbol)) {
                const init_is_ident = switch (_.hir_file.exprAt(init_e).kind) { .Ident => true, else => false, };
                if (init_is_ident) { cur = init_e; continue; }
            }
            return symbol;
        }
        return null;
    }
    fn findStoredValues(*_, symbol: SymbolId): VecBuf<ExprId> {
        let stored = VecBuf<ExprId>{};
        for (decl of _.bound_file.symbolDecls(symbol)) {
            switch (decl) {
                .Var pat => switch (_.bound_file.patParent(pat)) {
                    .Var variable => {
                        if (init_e := idSome(_.hir_file.varDeclAt(variable).init_expr)) { stored.push(init_e); }
                    },
                    else => {},
                },
                else => {},
            }
        }
        for (ref_pair of referencesToSymbol(_.referencesToBindings(), symbol)) {
            switch (findUse(&_.hir_file, &_.bound_file, ref_pair.expr)) {
                .Stored s => { if (s.op == null) stored.push(s.value); },
                else => {},
            }
        }
        return stored;
    }
    fn findArgumentsInSight(*_, parameter: ParamId): VecBuf<ExprId> {
        let arguments = VecBuf<ExprId>{};
        const function = _.bound_file.paramFn(parameter);
        if (function == NONE_ID || (_.hir_file.paramAt(parameter).flags & FLAG_REST) != 0) { return arguments; }
        const _index_opt = _.hir_file.fnAt(function).params.positionOf(parameter); if (_index_opt == null) return arguments;
        const index = _index_opt.?;
        let callees = VecBuf<ExprId>{};
        switch (_.bound_file.fnInfo(function).owner) {
            .Expr expression => callees.push(expression),
            else => {},
        }
        if (name := findNameOfFunction(&_.hir_file, &_.bound_file, function)) {
            for (ref_pair of referencesToSymbol(_.referencesToBindings(), name)) { callees.push(ref_pair.expr); }
        }
        for (callee of callees.slice()) {
            if (arg := findArgumentOfCall(&_.hir_file, &_.bound_file, &_.memo.first_spread_arguments, callee, index)) {
                if (actual := idSome(arg)) { arguments.push(actual); }
            }
        }
        return arguments;
    }
    fn areNamesAloneReadOffField(*_, cls: ClassRef, field: Atom): bool {
        const reads = _.readsOfFieldOffThis(cls.cls, field);
        for (access of reads.slice()) {
            const ok = switch (findUse(&_.hir_file, &_.bound_file, access)) {
                .Member => true,
                .Stored => true,
                .Nothing => true,
                else => false,
            };
            if (!ok) return false;
        }
        return true;
    }
    fn inferFieldType(*_, cls: ClassRef, field: Atom, position: u32): TypeId {
        if (cls.file != _.file || !_.arePositionsOnlyExpected(cls.file)) { return TYPE_ID_ANY; }
        let updated = false;
        let i: usize = 0;
        while (i < _.memo.names_of_fields_asked_about.len) : (i += 1) {
            const p = _.memo.names_of_fields_asked_about.getPtr(i).?;
            if (unsafe { p.position == position }) {
                unsafe { p.cls = cls.cls; p.field = field; }
                updated = true;
                break;
            }
        }
        if (!updated) {
            _.memo.names_of_fields_asked_about.push(FieldQuestionEntry{ position: position, cls: cls.cls, field: field, });
        }
        return _.inferredType(Subject{ Field: position });
    }
    fn findTypeStoredLater(*_, cls: ClassDeclaration, field: Atom): CheckedTypeResult {
        if (!_.arePositionsOnlyExpected(_.file)) { return CheckedTypeResult.fromOk(TYPE_ID_ANY); }
        const by_name = _.valuesStoredByName(cls);
        const values = unsafe { by_name.get(field) };
        let found = VecBuf<TypeId>{};
        for (value of values) {
            const _ty_opt = _.expressionType(value).ok; if (_ty_opt == null) continue; const ty = _ty_opt.?;
            if (!_.host.isAny(ty) && !_.isNullOrUndefinedAlone(ty)) { * = vecPushUniqueU32(&found, ty); }
        }
        if (found.isEmpty()) return CheckedTypeResult.fromOk(TYPE_ID_ANY);
        return _.unionOf(found.slice());
    }
    fn valuesStoredByName(*_, cls: ClassDeclaration): *const ValuesByName! {
        let i: usize = 0;
        while (i < _.memo.values_stored_by_name.len) : (i += 1) {
            const p = _.memo.values_stored_by_name.getPtr(i).?;
            if (unsafe { p.cls.eql(cls) }) return unsafe { &p.values };
        }
        let owners = VecBuf<ThisOwner>{};
        switch (cls) {
            .Class c => owners.push(ThisOwner{ Instance: c.cls }),
            .Function f => {
                owners.push(ThisOwner{ Function: f.function });
                if (sym := idSome(_.bound_file.declaredSymbolOfFn(f.function))) {
                    const stores = _.store_idx.bindingStoresOf(sym);
                    for (store of stores.slice()) {
                        switch (store.kind) {
                            .Prototype => {
                                if (method := _.findStoredFunction(store.value)) {
                                    owners.push(ThisOwner{ Function: method });
                                }
                            },
                            else => {},
                        }
                    }
                }
            },
        }
        let by_name = ValuesByName{};
        for (owner of owners.slice()) {
            const stores = _.store_idx.thisStoresOf(owner);
            for (store of stores.slice()) {
                if (store.form == StoreForm.Plain) {
                    if (val := idSome(store.value)) { by_name.push(store.name, val); }
                }
            }
        }
        _.memo.values_stored_by_name.push(ClassValuesEntry{ cls: cls, values: by_name });
        return unsafe { &_.memo.values_stored_by_name.lastPtr().?.values };
    }
    fn findStoredFunction(expr: ExprId): FnId? {
        return switch (_.hir_file.exprAt(expr).kind) { .Fn f => f, else => null, };
    }
    /// Whether the elements of an object of the type are numbers or bigints, as those of typed arrays are.
    fn holdsNumericElements(ty: TypeId): bool {
        const _rec_opt = _.host.findType(ty); if (_rec_opt == null) return false; const rec = _rec_opt.?;
        for (idx of unsafe { rec.members.index_infos.slice() }) {
            if (idx.key == TYPE_ID_NUMBER) { return idx.value == TYPE_ID_NUMBER || idx.value == TYPE_ID_BIGINT; }
        }
        return false;
    }
    /// By the name of a field: the one typed array that is stored into it, none if they differ.
    fn typedArraysInFields(*_): []const AtomOptTypeEntry {
        if (_.memo.has_typed_arrays_in_fields) { return _.memo.typed_arrays_in_fields.slice(); }
        if (_.arePositionsOnlyExpected(_.file)) {
            for (store of _.store_idx.allThisStores()) {
                if (store.form != StoreForm.Plain) continue;
                const _value_opt = idSome(store.value); if (_value_opt == null) continue; const value = _value_opt.?;
                const is_new = switch (_.hir_file.exprAt(value).kind) { .New => true, else => false, };
                if (!is_new) continue;
                const _ty_opt = _.expressionType(value).ok; if (_ty_opt == null) continue; const ty = _ty_opt.?;
                if (!_.holdsNumericElements(ty)) continue;
                let found_idx: usize? = null;
                let i: usize = 0;
                while (i < _.memo.typed_arrays_in_fields.len) : (i += 1) {
                    if (_.memo.typed_arrays_in_fields.get(i).?.name == store.name) { found_idx = i; break; }
                }
                if (idx := found_idx) {
                    const p = _.memo.typed_arrays_in_fields.getPtr(idx).?;
                    if (prev := unsafe { p.ty }) {
                        if (prev != ty) unsafe { p.ty = null; }
                    }
                } else {
                    _.memo.typed_arrays_in_fields.push(AtomOptTypeEntry{ name: store.name, ty: ty });
                }
            }
        }
        _.memo.has_typed_arrays_in_fields = true;
        return _.memo.typed_arrays_in_fields.slice();
    }
    fn inferThisType(*_, file_of: FileId, function: FnId): TypeId {
        if (subject := _.findThisSubject(file_of, function)) { return _.inferredType(subject); }
        return TYPE_ID_ANY;
    }
    fn inferResultType(*_, file_of: FileId, function: FnId, checked: TypeId): TypeId {
        const is_untyped = _.host.isAny(checked) && _.arePositionsOnlyExpected(file_of);
        if (is_untyped) {
            if (subject := _.findResultSubject(file_of, function)) { return _.inferredTypeOr(subject, checked); }
        }
        return checked;
    }
    fn inferExpressionType(*_, expression: ExprId, checked: TypeId): TypeId {
        if (subject := _.findSubjectOfExpression(expression, checked)) { return _.inferredTypeOr(subject, checked); }
        return checked;
    }
    fn findSubjectOfExpression(*_, expression: ExprId, checked: TypeId): Subject? {
        if (_.host.isAny(checked)) {
            return Subject{ Expression: expression };
        }
        return _.findNumberSubject(expression, checked);
    }
    fn inferredArgumentTypeOr(*_, subject: Subject, checked: TypeId): TypeId {
        const inferred = _.inferredTypeOr(subject, checked);
        if (inferred == TYPE_ID_NUMBER) return checked;
        return inferred;
    }
    fn inferredTypeOr(*_, subject: Subject, checked: TypeId): TypeId {
        const inferred = _.inferredType(subject);
        if (_.host.isAny(inferred)) return checked;
        if (_.isNullOrUndefinedAlone(checked)) {
            const pair: [2]TypeId = [checked, inferred];
            return _.host.unionTypes(pair[0..2]);
        }
        return inferred;
    }
    fn findParameterSubject(*_, file_of: FileId, parameter: ParamId, checked: TypeId): Subject? {
        if (file_of != _.file) return null;
        const node = _.hir_file.paramAt(parameter);
        if (idIsSome(node.ty) && !_.host.isAny(checked)) return null;
        return switch (_.hir_file.patAt(node.pat).kind) {
            .Ident => {
                const says_nothing = if (hasEmptyDefault(&_.hir_file, parameter))
                    _.saysNothingOfWhatIsHanded(checked)
                else
                    _.saysNothingOfWhatIsStoredLater(checked);
                if (!says_nothing) return null;
                if (sym := findInitializedSymbol(&_.bound_file, node.pat)) {
                    return Subject{ Binding: sym };
                }
                return null;
            },
            .Object => {
                if (_.isImpliedByPattern(checked, node.pat)) {
                    return Subject{ Pattern: node.pat };
                }
                return null;
            },
            else => null,
        };
    }
    fn isImpliedByPattern(ty: TypeId, pattern: PatId): bool {
        const pos = _.hir_file.patAt(pattern).pos;
        if (rec := _.host.findType(ty)) {
            return unsafe { rec.has_pattern_pos && rec.pattern_pos_file == _.file && rec.pattern_pos == pos };
        }
        return false;
    }
    fn findThisSubject(file_of: FileId, function: FnId): Subject? {
        if (file_of != _.file) return null;
        const node = _.hir_file.fnAt(function);
        const has_own_this = switch (node.kind) {
            .Decl => true,
            .Expr => true,
            .Method => true,
            .Getter => true,
            .Setter => true,
            else => false,
        };
        const is_untyped = idIsNone(node.this_param) && _.classOfMemberFn(function) == null;
        if (has_own_this && is_untyped) return Subject{ This: function };
        return null;
    }
    fn isVariableWrittenAsAny(symbol: SymbolId): bool {
        if (!isVariableOrParameter(&_.bound_file, symbol) || !_.arePositionsOnlyExpected(_.file)) { return false; }
        for (decl of _.bound_file.symbolDecls(symbol)) {
            const ok = switch (decl) {
                .Var name => {
                    const checked = _.checkedBindingType(name);
                    if (ty := checked.ok) _.host.isAny(ty) else false
                },
                .Param name => {
                    const checked = _.checkedBindingType(name);
                    if (ty := checked.ok) _.host.isAny(ty) else false
                },
                else => false,
            };
            if (!ok) return false;
        }
        return true;
    }
    fn isResultWrittenAsAny(function: FnId): bool {
        const written = _.returnTypeOfFn(function);
        if (!_.arePositionsOnlyExpected(_.file)) return false;
        if (ty := written.ok) return _.host.isAny(ty);
        return false;
    }
    fn findResultSubject(file_of: FileId, function: FnId): Subject? {
        if (file_of != _.file) return null;
        const node = _.hir_file.fnAt(function);
        const returns_a_value = switch (node.kind) {
            .Decl => true,
            .Expr => true,
            .Arrow => true,
            .Method => true,
            .Getter => true,
            else => false,
        };
        const wraps_the_value = (node.flags & (FLAG_ASYNC | FLAG_GENERATOR)) != 0;
        if (returns_a_value && !wraps_the_value && (idIsNone(node.ret) || _.isResultWrittenAsAny(function))) {
            return Subject{ Result: function };
        }
        return null;
    }
    fn findResultSubjectOfCall(call: ExprId): Subject? {
        const is_call = switch (_.hir_file.exprAt(call).kind) { .Call => true, else => false, };
        if (!is_call) return null;
        const _resolved_opt = _.resolvedCall(call); if (_resolved_opt == null) return null; const resolved = _resolved_opt.?;
        const _decl_opt = resolved.declaration; if (_decl_opt == null) return null; const decl = _decl_opt.?;
        return _.findResultSubject(decl.file, decl.function);
    }
    fn findNamedCallResultSubject(*_, call: ExprId): Subject? {
        const site: CallId = switch (_.hir_file.exprAt(call).kind) { .Call s => s, else => return null, };
        const _method_opt = _.findMethodByName(_.hir_file.callAt(site).callee); if (_method_opt == null) return null;
        const method = _method_opt.?;
        return _.findResultSubject(_.file, method);
    }
    fn findReferencedSubject(expression: ExprId): Subject? {
        switch (_.hir_file.exprAt(expression).kind) {
            .This => {
                if (function := _.thisContainer(expression)) { return _.findThisSubject(_.file, function); }
                return null;
            },
            .Ident => {},
            else => return null,
        }
        return switch (_.bound_file.binding(expression)) {
            .Symbol sym => {
                if (isUntypedVariable(&_.hir_file, &_.bound_file, sym) || _.isVariableWrittenAsAny(sym)) {
                    return Subject{ Binding: sym };
                }
                return null;
            },
            else => null,
        };
    }
    fn findNumberSubject(expression: ExprId, checked: TypeId): Subject? {
        if (checked != TYPE_ID_NUMBER) return null;
        if (subj := _.findReferencedSubject(expression)) {
            return switch (subj) {
                .Binding sym => Subject{ Number: sym },
                else => null,
            };
        }
        return null;
    }
    fn inferredType(*_, subject: Subject): TypeId {
        if (_.memo.types_in_progress.subjects.depth != 0) { return _.inferredTypeWithinAllowance(subject); }
        if (st := _.memo.getInferredType(subject)) {
            switch (st) {
                .Known known => return known,
                else => {},
            }
        }
        if (_.inputs.max_inference_nodes == 0) return TYPE_ID_ANY;
        const question = _.memo.types_in_progress.enter();
        const first_answer = _.inferredTypeWithNewAllowance(subject);
        if (!_.memo.types_in_progress.in_cycles.isEmpty() || !_.memo.types_in_progress.out_of_reach.isEmpty()) {
            _.inferTypesOutOfReach();
        }
        * = _.memo.types_in_progress.leave(question);
        if (st := _.memo.getInferredType(subject)) {
            switch (st) {
                .Known known => return known,
                else => {},
            }
        }
        return first_answer;
    }
    fn noteFunctionsInferred(*_) { _.memo.has_functions_inferred = true; _.memo.functions_inferred.clear(); }
    fn takeFunctionsInferred(*_): VecBuf<FnId> {
        let out = VecBuf<FnId>{};
        if (_.memo.has_functions_inferred) {
            out = _.memo.functions_inferred.cloneShallow();
            _.memo.functions_inferred.clear();
        }
        return out;
    }
    fn forgetFunctionsInferred(*_) { _.memo.has_functions_inferred = false; _.memo.functions_inferred.clear(); }
    fn noteFunctionInferred(*_, subject: Subject) {
        let fn_opt: FnId? = null;
        switch (subject) {
            .Result f => fn_opt = f,
            .This f => fn_opt = f,
            .Binding sym => {
                const decls = _.bound_file.symbolDecls(sym);
                if (decls.len == 1) {
                    switch (decls[0]) {
                        .Param => {
                            if (scope := idSome(_.bound_file.symbolScope(sym))) {
                                switch (_.bound_file.codeUnit(scope)) {
                                    .Function f => fn_opt = f,
                                    else => {},
                                }
                            }
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
        if (_.memo.has_functions_inferred) {
            if (f := fn_opt) { _.memo.functions_inferred.push(f); }
        }
    }
    fn shareInferredTypes(indexes: *SharedIndexes) {
        if (indexes.has_inferred_types) return;
        indexes.inferred_types.clear();
        for (e of _.memo.inferred_types.slice()) {
            switch (e.state) {
                .Known known => indexes.inferred_types.push(SubjectTypePair{ subject: e.subject, ty: known }),
                else => {},
            }
        }
        indexes.has_inferred_types = true;
    }
    fn takeOverInferredTypes(*_, indexes: *const SharedIndexes) {
        if (!indexes.has_inferred_types) return;
        for (pair of indexes.inferred_types.slice()) {
            _.memo.setInferredType(pair.subject, TypeState{ Known: pair.ty });
        }
    }
    fn inferredTypeWithNewAllowance(*_, subject: Subject): TypeId {
        _.memo.types_in_progress.remaining_types = _.inputs.max_inference_nodes;
        return _.inferredTypeWithinAllowance(subject);
    }
    fn inferTypesOutOfReach(*_) {
        while (true) {
            let walks = VecBuf<usize>{};
            walks.push(0);
            while (next := _.memo.types_in_progress.out_of_reach.pop()) {
                let was_comp = false;
                if (st := _.memo.getInferredType(next)) { was_comp = st.wasComputed(); }
                if (!was_comp) {
                    walks.push(_.memo.types_in_progress.in_cycles.len);
                    * = _.inferredTypeWithNewAllowance(next);
                }
            }
            const unsettled = _.memo.types_in_progress.in_cycles.cloneShallow();
            _.memo.types_in_progress.in_cycles.clear();
            if (unsettled.isEmpty()) return;
            _.assumeTypesFound(unsettled.slice());
            _.memo.types_in_progress.is_computing_again = true;
            let end = unsettled.len;
            let wi = walks.len;
            while (wi > 0) {
                wi -= 1;
                const start = walks.get(wi).?;
                let idx = start;
                while (idx < end) : (idx += 1) { * = _.inferredTypeWithNewAllowance(unsettled.get(idx).?); }
                end = start;
            }
            _.memo.types_in_progress.is_computing_again = false;
        }
    }
    fn assumeTypesFound(*_, in_cycle: []const Subject) {
        for (other of in_cycle) {
            if (st := _.memo.getInferredType(other)) {
                switch (st) {
                    .InCycle ic => _.memo.setInferredType(other, TypeState{ Assumed: ic.found }),
                    else => {},
                }
            }
        }
    }
    fn inferTypesOfCycleAgain(*_, first_in_cycle: usize) {
        let in_cycle = VecBuf<Subject>{};
        let i = first_in_cycle;
        while (i < _.memo.types_in_progress.in_cycles.len) : (i += 1) {
            in_cycle.push(_.memo.types_in_progress.in_cycles.get(i).?);
        }
        _.memo.types_in_progress.in_cycles.truncate(first_in_cycle);
        _.assumeTypesFound(in_cycle.slice());
        for (other of in_cycle.slice()) { * = _.inferredTypeWithinAllowance(other); }
        if (_.memo.types_in_progress.remaining_types != 0) return;
        for (other of in_cycle.slice()) {
            if (st := _.memo.getInferredType(other)) {
                switch (st) {
                    .Assumed found => _.leaveTypeInCycle(other, found),
                    else => {},
                }
            }
        }
    }
    fn leaveTypeInCycle(*_, subject: Subject, found: TypeId) {
        const position = _.memo.types_in_progress.in_cycles.len as u32;
        _.memo.types_in_progress.in_cycles.push(subject);
        _.memo.setInferredType(subject, TypeState{ InCycle: TypeInCycleData{ found: found, position: position } });
    }
    fn countAnswersNotKept(): u64 { return _.countUnstableAnswers() + _.memo.types_in_progress.subjects_not_kept; }
    fn inferredTypeWithinAllowance(*_, subject: Subject): TypeId {
        if (_.answers_nothing) return TYPE_ID_ANY;
        const state_opt = _.memo.getInferredType(subject);
        let assumed: TypeId? = null;
        if (st := state_opt) {
            switch (st) {
                .Known known => return known,
                .InProgress ip => {
                    if (a := ip.assumed) return a;
                    _.memo.types_in_progress.subjects.revisit(ip.depth as usize);
                    return TYPE_ID_ANY;
                },
                .InCycle ic => { _.memo.types_in_progress.revisitInCycle(ic.position); return ic.found; },
                .Assumed found => assumed = found,
                else => {},
            }
        }
        const was_computed = if (st := state_opt) st.wasComputed() else false;
        if (_.memo.types_in_progress.subjects.depth > 1 && _.host.isHalfOfStackInUse()) {
            _.memo.types_in_progress.remaining_types = 0;
        }
        if (_.memo.types_in_progress.remaining_types == 0) {
            if (found := assumed) {
                if (!_.memo.types_in_progress.is_computing_again) { _.memo.types_in_progress.subjects.revisit(0); }
                return found;
            }
            if (!was_computed) {
                if (!_.memo.types_in_progress.is_computing_again) { _.memo.types_in_progress.subjects.revisit(0); }
                _.memo.types_in_progress.out_of_reach.push(subject);
            } else { _.memo.types_in_progress.subjects_not_kept += 1; }
            return TYPE_ID_ANY;
        }
        const is_alone = if (st := state_opt) switch (st) { .Alone => true, else => false } else false;
        const may_be_in_cycle = !was_computed && !is_alone;
        if (may_be_in_cycle && _.inferTypesOfCycleAround(subject)) { return _.inferredTypeWithinAllowance(subject); }
        _.memo.types_in_progress.remaining_types -= 1;
        _.statistics.types_inferred += 1;
        const first_in_cycle = _.memo.types_in_progress.in_cycles.len;
        const entered = _.memo.types_in_progress.enter();
        _.memo.setInferredType(subject, TypeState{
            InProgress: TypeInProgressData{ depth: entered.depth as u32, assumed: assumed },
        });
        const answers_not_kept = _.countAnswersNotKept();
        const inferred: TypeId = switch (subject) {
            .Expression expr => _.computeExpressionType(expr),
            .Result function => _.computeResultType(function),
            .Number sym => _.computeNumberType(sym),
            .Binding sym => _.computeBindingType(sym),
            .Pattern => _.computeTypeFromUses(subject),
            .This => _.computeTypeFromUses(subject),
            .Field => _.computeTypeFromUses(subject),
        };
        const leads_back = _.memo.types_in_progress.leave(entered);
        if (_.countAnswersNotKept() != answers_not_kept) {
            let i = first_in_cycle;
            while (i < _.memo.types_in_progress.in_cycles.len) : (i += 1) {
                _.memo.setInferredType(_.memo.types_in_progress.in_cycles.get(i).?, TypeState.NotKept);
            }
            _.memo.types_in_progress.in_cycles.truncate(first_in_cycle);
            _.memo.setInferredType(subject, TypeState.NotKept);
        } else if (leads_back) {
            _.leaveTypeInCycle(subject, inferred);
        } else {
            _.memo.setInferredType(subject, TypeState{ Known: inferred });
            if (_.memo.has_functions_inferred) { _.noteFunctionInferred(subject); }
            if (_.memo.types_in_progress.in_cycles.len > first_in_cycle
                && _.memo.types_in_progress.remaining_types != 0)
            { _.inferTypesOfCycleAgain(first_in_cycle); }
        }
        return inferred;
    }
    fn inferTypesOfCycleAround(*_, subject: Subject): bool {
        const _cycle_opt = _.takeCycleOf(subject); if (_cycle_opt == null) return false; const cycle = _cycle_opt.?;
        for (member of cycle.slice()) { * = _.inferredTypeWithinAllowance(member); }
        return true;
    }
    fn takeCycleOf(*_, subject: Subject): VecBuf<Subject>? {
        switch (subject) {
            .Pattern => return null,
            .This => return null,
            .Field => return null,
            else => {},
        }
        let state = _.memo.getInferredType(subject);
        if (state == null) { _.findCyclesFrom(subject); state = _.memo.getInferredType(subject); }
        if (st := state) {
            switch (st) {
                .Member m => {
                    const idx = m.cycle as usize;
                    if (slot := _.memo.types_in_progress.cycles.getPtr(idx)) {
                        if (unsafe { slot.present }) {
                            unsafe { slot.present = false; }
                            const out = unsafe { slot.members.cloneShallow() };
                            unsafe { slot.members.clear(); }
                            return out;
                        }
                    }
                },
                else => {},
            }
        }
        return null;
    }
    fn findCyclesFrom(*_, start: Subject) {
        let path = VecBuf<SubjectSearched>{};
        let open = VecBuf<Subject>{};
        let next: Subject? = start;
        let count: u32 = 0;
        while (true) {
            if (subject := next) {
                next = null;
                const asks_for = _.findSubjectsAskedFor(subject);
                let leads_on = false;
                for (asked_for of asks_for.slice()) {
                    const st = _.memo.getInferredType(asked_for);
                    const can_lead = if (s := st) switch (s) {
                        .Searched => !asked_for.eql(subject),
                        else => false,
                    } else !asked_for.eql(subject);
                    if (can_lead) { leads_on = true; break; }
                }
                if (leads_on) {
                    const index = count;
                    count += 1;
                    _.memo.setInferredType(subject, TypeState{ Searched: TypeSearchedData{ index: index } });
                    open.push(subject);
                    path.push(SubjectSearched{
                        subject: subject,
                        index: index,
                        lowest_index: index,
                        asks_for: asks_for,
                        next: 0,
                    });
                } else { _.memo.setInferredType(subject, TypeState.Alone); }
            }
            const _searched_opt = path.lastPtr(); if (_searched_opt == null) return; const searched = _searched_opt.?;
            const next_idx = unsafe { searched.next };
            if (asked_for := unsafe { searched.asks_for.get(next_idx) }) {
                unsafe { searched.next = next_idx + 1; }
                if (st := _.memo.getInferredType(asked_for)) {
                    switch (st) {
                        .Searched s => {
                            if (s.index < unsafe { searched.lowest_index }) {
                                unsafe { searched.lowest_index = s.index; }
                            }
                        },
                        else => {},
                    }
                } else { next = asked_for; }
                continue;
            }
            const subject = unsafe { searched.subject };
            const index = unsafe { searched.index };
            const lowest_index = unsafe { searched.lowest_index };
            * = path.pop();
            if (asked_for_it := path.lastPtr()) {
                if (lowest_index < unsafe { asked_for_it.lowest_index }) {
                    unsafe { asked_for_it.lowest_index = lowest_index; }
                }
            }
            if (lowest_index != index) continue;
            if (last_open := open.last()) {
                if (last_open.eql(subject)) {
                    * = open.pop();
                    _.memo.setInferredType(subject, TypeState.Alone);
                    continue;
                }
            }
            let first: usize = 0;
            let k = open.len;
            while (k > 0) {
                k -= 1;
                if (open.get(k).?.eql(subject)) { first = k; break; }
            }
            let members = VecBuf<Subject>{};
            let idx = first;
            while (idx < open.len) : (idx += 1) { members.push(open.get(idx).?); }
            open.truncate(first);
            sortSubjects(members.sliceMut());
            const cycle_id = _.memo.types_in_progress.cycles.len as u32;
            for (member of members.slice()) {
                _.memo.setInferredType(member, TypeState{ Member: TypeMemberData{ cycle: cycle_id } });
            }
            _.memo.types_in_progress.cycles.push(CycleSlot{ present: true, members: members });
        }
    }
    // Queries Part 2: Binding / Arguments / Methods / Result / Number / Expr
    fn findSubjectsAskedFor(*_, subject: Subject): VecBuf<Subject> {
        let asked_for = VecBuf<Subject>{};
        switch (subject) {
            .Binding symbol => { _.addSubjectsABindingAsksFor(symbol, &asked_for); },
            .Expression expression => {
                if (referenced := _.findReferencedSubject(expression)) {
                    const is_this = switch (referenced) { .This => true, else => false };
                    if (!is_this) asked_for.push(referenced);
                    return asked_for;
                }
                if (receiver := _.findUntypedReceiver(expression)) {
                    asked_for.push(Subject{ Expression: receiver });
                }
                if (receiver2 := _.findUntypedReceiverOfMethodCall(expression)) {
                    asked_for.push(Subject{ Expression: receiver2 });
                }
                if (res_call := _.findResultSubjectOfCall(expression)) { asked_for.push(res_call); }
                if (res_named := _.findNamedCallResultSubject(expression)) { asked_for.push(res_named); }
            },
            .Result function => {
                const returned_list = _.findReturnedExpressions(function);
                for (item of returned_list.slice()) {
                    if (s := _.findSubjectOfExpression(item.expr, item.checked)) { asked_for.push(s); }
                }
            },
            .Number symbol => {
                let walk = _.newWalk();
                walk.has_numbers_listed = true;
                * = _.holdsIntegers(&walk, symbol);
                const listed = walk.numbers_listed.cloneShallow();
                walk.release();
                return listed;
            },
            .Pattern => {},
            .This => {},
            .Field => {},
        }
        return asked_for;
    }
    fn addSubjectsABindingAsksFor(*_, symbol: SymbolId, asked_for: *VecBuf<Subject>) {
        const decls = _.bound_file.symbolDecls(symbol);
        if (decls.len != 1) {
            if (init_e := _.findInitializerOfConstant(symbol)) {
                if (receiver := _.findUntypedReceiverOfMethodCall(init_e)) {
                    asked_for.push(Subject{ Expression: receiver });
                }
                if (res_named := _.findNamedCallResultSubject(init_e)) { asked_for.push(res_named); }
            }
            return;
        }
        const name: PatId = switch (decls[0]) {
            .Param p => p,
            else => {
                if (init_e := _.findInitializerOfConstant(symbol)) {
                    if (receiver := _.findUntypedReceiverOfMethodCall(init_e)) {
                        asked_for.push(Subject{ Expression: receiver });
                    }
                    if (res_named := _.findNamedCallResultSubject(init_e)) { asked_for.push(res_named); }
                }
                return;
            },
        };
        const declared = _.findDeclaredParameterType(name);
        if (!_.host.isAny(declared)) return;
        let walk = _.newWalk();
        if (usage := _.usageOf(&walk, Subject{ Binding: symbol })) {
            const u = usage.get();
            if (u.members.isEmpty() && !u.isIncomplete()) {
                const used_as = _.typeOfUsage(u);
                if (!_.host.isAny(used_as) && used_as != TYPE_ID_OBJECT) {
                    let rel = usage; rel.release();
                    walk.release();
                    return;
                }
            }
            let rel = usage; rel.release();
        }
        walk.release();
        if (given := _.findArgumentsGiven(name)) {
            for (argument of given.written.slice()) {
                if (arg_id := idSome(argument)) {
                    if (checked := _.expressionType(arg_id).ok) {
                        if (s := _.findSubjectOfExpression(arg_id, checked)) { asked_for.push(s); }
                    }
                }
            }
        }
    }
    fn computeBindingType(*_, symbol: SymbolId): TypeId {
        const decls = _.bound_file.symbolDecls(symbol);
        if (decls.len != 1) {
            if (made := _.findTypeAConstantIsMadeWith(symbol)) return made;
            return _.computeTypeFromUses(Subject{ Binding: symbol });
        }
        const name: PatId = switch (decls[0]) {
            .Param p => p,
            else => {
                if (made := _.findTypeAConstantIsMadeWith(symbol)) return made;
                return _.computeTypeFromUses(Subject{ Binding: symbol });
            },
        };
        const declared = _.findDeclaredParameterType(name);
        if (!_.host.isAny(declared)) return declared;
        let walk = _.newWalk();
        const usage_opt = _.usageOf(&walk, Subject{ Binding: symbol });
        walk.release();
        const _usage_opt = usage_opt; if (_usage_opt == null) return _.computeTypeFromArguments(name).ty;
        const usage = _usage_opt.?;
        const u = usage.get();
        if (u.members.isEmpty() && !u.isIncomplete()) {
            const used_as = _.typeOfUsage(u);
            if (!_.host.isAny(used_as) && used_as != TYPE_ID_OBJECT) { let rel = usage; rel.release(); return used_as; }
            const arg_res = _.computeTypeFromArguments(name);
            const given = arg_res.ty;
            let all_object = true;
            const gparts = _.host.partsOf(given);
            for (part of gparts.slice()) {
                if ((_.host.typeFlags(part) & TF_OBJECT) == 0) { all_object = false; break; }
            }
            const says_more = used_as != TYPE_ID_OBJECT || all_object;
            let rel = usage; rel.release();
            if (!_.host.isAny(given) && says_more) return given;
            return used_as;
        }
        const arg_res = _.computeTypeFromArguments(name);
        const given = arg_res.ty;
        const others_may_call = arg_res.others_may_call;
        if (!_.host.isAny(given) && _.isPassedOnlyByName(name)) { let rel = usage; rel.release(); return given; }
        let is_named_whole = false;
        if (others_may_call) {
            if (rec := _.host.findType(given)) {
                if (unsafe { rec.members.props.len } == u.members.len()) { is_named_whole = true; }
            }
        }
        if (!_.host.isAny(given) && !is_named_whole && _.hasEveryMember(given, &u.members)) {
            let rel = usage; rel.release();
            return given;
        }
        const used_as = _.typeOfUsage(u);
        let rel = usage; rel.release();
        if (_.host.isAny(used_as)) return given;
        return used_as;
    }
    fn isPassedOnlyByName(*_, name: PatId): bool {
        if (given := _.findArgumentsGiven(name)) { return given.are_calls_by_name; }
        return false;
    }
    fn findTypeAConstantIsMadeWith(*_, symbol: SymbolId): TypeId? {
        const _initializer_opt = _.findInitializerOfConstant(symbol); if (_initializer_opt == null) return null;
        const initializer = _initializer_opt.?;
        const _made_opt = _.findResultOfInferredMethod(initializer); if (_made_opt == null) return null;
        const made = _made_opt.?;
        if (elem := _.host.arrayElement(made)) { if (_.host.isAny(elem)) return null; }
        return made;
    }
    fn findInitializerOfConstant(symbol: SymbolId): ExprId? {
        const decls = _.bound_file.symbolDecls(symbol);
        if (decls.len != 1) return null;
        const name: PatId = switch (decls[0]) { .Var n => n, else => return null, };
        const variable: VarDeclId = switch (_.bound_file.patParent(name)) { .Var v => v, else => return null, };
        const vnode = _.hir_file.varDeclAt(variable);
        const holds_init_alone = vnode.kind == VarKind.Const || _.bound_file.isStableBinding(symbol);
        if (!holds_init_alone) return null;
        return idSome(vnode.init_expr);
    }
    fn findArgumentsGiven(*_, name: PatId): ArgumentsGiven? {
        const parameter: ParamId = switch (_.bound_file.patParent(name)) { .Param p => p, else => return null, };
        const function = _.bound_file.paramFn(parameter);
        if (function == NONE_ID || (_.hir_file.paramAt(parameter).flags & FLAG_REST) != 0) { return null; }
        const _index_opt = _.hir_file.fnAt(function).params.positionOf(parameter); if (_index_opt == null) return null;
        const index = _index_opt.?;
        const _callee_opt = findNameOfFunction(&_.hir_file, &_.bound_file, function);
        if (_callee_opt == null) return _.findArgumentsGivenByName(function, index);
        const callee = _callee_opt.?;
        const refs = referencesToSymbol(_.referencesToBindings(), callee);
        const is_exp = _.isExported(callee);
        let written = VecBuf<ExprId>{};
        for (ref_pair of refs) {
            if (arg := findArgumentOfCall(&_.hir_file, &_.bound_file, &_.memo.first_spread_arguments, ref_pair.expr, index)) {
                written.push(arg);
            }
        }
        if (written.isEmpty()) return null;
        const others_may_call = is_exp || written.len < refs.len;
        return ArgumentsGiven{ written: written, others_may_call: others_may_call, are_calls_by_name: false, };
    }
    fn findArgumentsGivenByName(*_, function: FnId, index: usize): ArgumentsGiven? {
        if (!_.arePositionsOnlyExpected(_.file)) return null;
        _.ensureMethodsByName();
        if (callees := _.memo.methods_by_name.getCallees(function)) {
            let written = VecBuf<ExprId>{};
            for (callee of callees) {
                if (arg := findArgumentOfCall(&_.hir_file, &_.bound_file, &_.memo.first_spread_arguments, callee, index)) {
                    written.push(arg);
                }
            }
            if (written.isEmpty()) return null;
            return ArgumentsGiven{ written: written, others_may_call: true, are_calls_by_name: true, };
        }
        const _made_opt = _.findInstanceHandedByName(function, index); if (_made_opt == null) return null;
        const made = _made_opt.?;
        let written = VecBuf<ExprId>{};
        written.push(made);
        return ArgumentsGiven{ written: written, others_may_call: true, are_calls_by_name: true, };
    }
    fn findInstanceHandedByName(*_, function: FnId, index: usize): ExprId? {
        const _name_opt = _.memo.methods_by_name.getNameInLiteral(function); if (_name_opt == null) return null;
        const name = _name_opt.?;
        const _callees_opt = _.memo.methods_by_name.getCalleesByName(name); if (_callees_opt == null) return null;
        const callees = _callees_opt.?;
        const here = _.hir_file.fnAt(function).start;
        let class_name: Atom? = null;
        let has_nearest = false;
        let nearest_dist: u32 = std.math.maxInt(u32);
        let nearest_arg: ExprId = NONE_ID;
        for (callee of callees) {
            const arg_opt = findArgumentOfCall(&_.hir_file, &_.bound_file, &_.memo.first_spread_arguments, callee, index);
            const _arg_raw_opt = arg_opt; if (_arg_raw_opt == null) continue; const arg_raw = _arg_raw_opt.?;
            const _argument_opt = idSome(arg_raw); if (_argument_opt == null) continue; const argument = _argument_opt.?;
            const site: CallId = switch (_.hir_file.exprAt(argument).kind) { .New s => s, else => continue, };
            const constructor: Atom = switch (_.hir_file.exprAt(_.hir_file.callAt(site).callee).kind) {
                .Ident c => c,
                else => continue,
            };
            if (prev := class_name) { if (prev != constructor) return null; }
            class_name = constructor;
            const pos = _.hir_file.exprAt(argument).pos;
            const dist: u32 = if (pos >= here) pos - here else here - pos;
            if (!has_nearest || dist < nearest_dist) {
                has_nearest = true;
                nearest_dist = dist;
                nearest_arg = argument;
            }
        }
        if (has_nearest) return nearest_arg;
        return null;
    }
    fn ensureMethodsByName(*_) {
        if (_.memo.has_methods_by_name) return;
        let methods = MethodsByName{};
        let number: usize = 0;
        while (number < _.bound_file.fns.len) : (number += 1) {
            const function: FnId = number as u32;
            const fnode = _.hir_file.fnAt(function);
            let name_opt: Atom? = null;
            switch (_.bound_file.fnInfo(function).owner) {
                .Member member => {
                    if (fnode.kind == FnKind.Method) {
                        switch (_.hir_file.classMemberAt(member).key) {
                            .Name n => name_opt = n,
                            else => {},
                        }
                    }
                },
                .Expr expression => {
                    if (lit := findNameInLiteral(&_.hir_file, &_.bound_file, expression)) {
                        switch (lit) {
                            .OfPrototype n => name_opt = n,
                            .OfObject n => {
                                methods.names_in_literals.push(FnAtomEntry{ function: function, name: n });
                            },
                        }
                    } else { name_opt = findNameStoredUnder(&_.hir_file, &_.bound_file, expression); }
                },
                else => {},
            }
            if (name := name_opt) {
                methods.names.push(FnAtomEntry{ function: function, name: name });
                const length = fnode.params.count();
                const bearers = methods.getOrAddFunctions(name);
                unsafe { bearers.add(function, length); }
            }
        }
        for (entry of methods.names.slice()) {
            const _bearers_opt = methods.getFunctions(entry.name); if (_bearers_opt == null) continue;
            const bearers = _bearers_opt.?;
            if (!unsafe { bearers.are_several }) continue;
            const length = _.hir_file.fnAt(entry.function).params.count();
            let scope = _.bound_file.fnInfo(entry.function).enclosing;
            while (scope != NONE_ID) {
                const within = methods.getOrAddWithin(entry.name, scope);
                unsafe { within.add(entry.function, length); }
                scope = _.bound_file.fnInfo(scope).enclosing;
            }
        }
        for (entry of methods.names_in_literals.slice()) { methods.ensureCalleesByName(entry.name); }
        for (call of _.call_exprs.slice()) {
            const site: CallId = switch (_.hir_file.exprAt(call).kind) { .Call s => s, else => continue, };
            const cnode = _.hir_file.callAt(site);
            const callee = cnode.callee;
            const _mk_opt = _.hir_file.memberKey(callee); if (_mk_opt == null) continue; const mk = _mk_opt.?;
            const name: Atom = switch (mk.key) { .Name n => n, else => continue, };
            methods.pushCalleeByNameIfPresent(name, callee);
            let bearer: FnId? = null;
            if (bearers := methods.getFunctions(name)) {
                if (!unsafe { bearers.are_several }) {
                    bearer = unsafe { bearers.only };
                } else {
                    const around = _.enclosingFnOfExpr(call);
                    bearer = methods.findNearest(&_.bound_file, name, cnode.args.count(), around);
                }
            }
            if (b := bearer) { methods.pushCallee(b, callee); }
        }
        _.memo.methods_by_name = methods;
        _.memo.has_methods_by_name = true;
    }
    fn findNamedMethodResult(*_, callee: ExprId): TypeId? {
        const _method_opt = _.findMethodByName(callee); if (_method_opt == null) return null; const method = _method_opt.?;
        const _subject_opt = _.findResultSubject(_.file, method); if (_subject_opt == null) return null;
        const subject = _subject_opt.?;
        const result = _.inferredType(subject);
        const is_named = _.isInstanceOfClass(result) || _.host.arrayElement(result) != null;
        if (is_named) return result;
        return null;
    }
    fn findMethodByName(*_, callee: ExprId): FnId? {
        if (!_.arePositionsOnlyExpected(_.file)) return null;
        const _mk_opt = _.hir_file.memberKey(callee); if (_mk_opt == null) return null; const mk = _mk_opt.?;
        const name: Atom = switch (mk.key) { .Name n => n, else => return null, };
        if (_.findUntypedReceiver(callee) == null) return null;
        _.ensureMethodsByName();
        const _bearers_opt = _.memo.methods_by_name.getFunctions(name); if (_bearers_opt == null) return null;
        const bearers = _bearers_opt.?;
        if (!unsafe { bearers.are_several }) return unsafe { bearers.only };
        const call: ExprId = switch (_.bound_file.parentOfExpr(callee)) {
            .Expr c => if (idIsSome(c)) c else return null,
            else => return null,
        };
        const length: usize = switch (_.hir_file.exprAt(call).kind) {
            .Call site => _.hir_file.callAt(site).args.count(),
            else => return null,
        };
        const around = _.enclosingFnOfExpr(callee);
        return _.memo.methods_by_name.findNearest(&_.bound_file, name, length, around);
    }
    fn findClassPassedByName(*_, arguments: []const ExprId): TypeId {
        let only: TypeId = TYPE_ID_ANY;
        for (raw_arg of arguments) {
            const _argument_opt = idSome(raw_arg); if (_argument_opt == null) continue; const argument = _argument_opt.?;
            const _given_opt = _.predictedExpressionType(argument).ok; if (_given_opt == null) continue;
            const given = _given_opt.?;
            if (_.host.isAny(given) || _.isNullOrUndefinedAlone(given)) continue;
            if (_.isInstanceOfClass(given)) {
                if (only != TYPE_ID_ANY && only != given) return TYPE_ID_ANY;
                only = given;
            } else if ((_.host.typeFlags(given) & TF_OBJECT) == 0) { return TYPE_ID_ANY; }
        }
        return only;
    }
    fn isInstanceOfClass(ty: TypeId): bool {
        if (sh := _.typeShape(ty)) {
            return switch (sh.kind) { .Class => true, .ConstructorFunctionInstance => true, else => false, };
        }
        return false;
    }
    fn isHandedInstance(*_, parameter: ParamId): bool {
        const name = _.hir_file.paramAt(parameter).pat;
        if (!_.arePositionsOnlyExpected(_.file)) return false;
        const _expected_opt = _.bindingType(name).ok; if (_expected_opt == null) return false;
        const expected = _expected_opt.?;
        if (!_.isInstanceOfClass(expected)) return false;
        const handed = _.computeTypeFromArguments(name).ty;
        return handed == expected;
    }
    fn isGivenByWrittenCallsAlone(*_, name: PatId): bool {
        if (given := _.findArgumentsGiven(name)) { return !given.others_may_call; }
        return false;
    }
    fn computeTypeFromArguments(*_, name: PatId): ArgTypeOutcome {
        const _given_opt = _.findArgumentsGiven(name);
        if (_given_opt == null) return ArgTypeOutcome{ ty: TYPE_ID_ANY, others_may_call: true };
        const given = _given_opt.?;
        const others_may_call = given.others_may_call;
        if (given.are_calls_by_name) {
            return ArgTypeOutcome{ ty: _.findClassPassedByName(given.written.slice()), others_may_call: true };
        }
        if (given.written.len > 1 && _.arePositionsOnlyExpected(_.file)) {
            const cls = _.findClassPassedByName(given.written.slice());
            if (cls != TYPE_ID_ANY) {
                return ArgTypeOutcome{ ty: cls, others_may_call: true };
            }
        }
        const handed = _.computeTypeOfArguments(given.written.slice());
        if (others_may_call && _.host.isUnion(handed)) {
            return ArgTypeOutcome{ ty: TYPE_ID_ANY, others_may_call: true };
        }
        return ArgTypeOutcome{ ty: handed, others_may_call: others_may_call };
    }
    fn computeTypeOfArguments(*_, arguments: []const ExprId): TypeId {
        const is_called_once = arguments.len == 1;
        let parts = VecBuf<TypeId>{};
        let literals_listed = VecBuf<LiteralListedEntry>{};
        let all_given = VecBuf<TypeId>{};
        for (raw_arg of arguments) {
            const given_res = if (arg := idSome(raw_arg))
                _.predictedExpressionType(arg)
            else
                CheckedTypeResult.fromOk(TYPE_ID_UNDEFINED);
            const _given_opt = given_res.ok; if (_given_opt == null) return TYPE_ID_ANY; const given = _given_opt.?;
            if (_.host.isAny(given)) return TYPE_ID_ANY;
            if (vecPushUniqueU32(&all_given, given)) {
                const base = _.host.baseOfLiteral(given);
                _.addPartsThatDiffer(base, &parts, &literals_listed);
            }
        }
        if (parts.isEmpty()) return TYPE_ID_ANY;
        if (parts.len == 1 && parts.get(0).? == TYPE_ID_UNDEFINED && is_called_once) { return TYPE_ID_ANY; }
        return _.host.unionTypes(parts.slice());
    }
    fn addPartsThatDiffer(*_, given: TypeId, parts: *VecBuf<TypeId>, literals_listed: *VecBuf<LiteralListedEntry>) {
        const members = _.host.partsOf(given);
        for (member of members.slice()) {
            if (contents := _.findContentsOfLiteral(member)) {
                let found_idx: usize? = null;
                for (entry of literals_listed.slice()) {
                    if (entry.contents.eql(&contents)) { found_idx = entry.index; break; }
                }
                if (first := found_idx) {
                    if (first < parts.len) {
                        const cur_orig = _.computeObjectOrigin(member).sortKey();
                        const prev_orig = _.computeObjectOrigin(parts.get(first).?).sortKey();
                        if (cur_orig < prev_orig) { parts.set(first, member); }
                    } else { parts.push(member); }
                } else {
                    literals_listed.push(LiteralListedEntry{ contents: contents, index: parts.len });
                    parts.push(member);
                }
            } else { parts.push(member); }
        }
    }
    fn findContentsOfLiteral(ty: TypeId): ContentsOfLiteral? {
        if (!_.host.isClosedObjectLiteralType(ty)) return null;
        const file: FileId = switch (_.computeObjectOrigin(ty)) { .ObjectLiteral o => o.file, else => return null, };
        const _rec_opt = _.host.findType(ty); if (_rec_opt == null) return null; const rec = _rec_opt.?;
        const props = unsafe { rec.members.props.slice() };
        if (props.len == 0 || unsafe { rec.members.has_signatures } || unsafe { !rec.members.index_infos.isEmpty() }) {
            return null;
        }
        let contents = VecBuf<LiteralPropSummary>{};
        for (prop of props) {
            const bytes = _.host.atomBytes(prop.name);
            if (!isListedInLayoutName(bytes)) return null;
            const holds: TypeId = switch (prop.source) { .Type t => t, .Decl => TYPE_ID_ANY, };
            contents.push(LiteralPropSummary{ name: prop.name, flags: prop.flags, ty: holds });
        }
        return ContentsOfLiteral{ file: file, props: contents };
    }
    fn isExported(*_, symbol: SymbolId): bool {
        if (!_.memo.has_exported_symbols) {
            _.memo.exported_symbols = _.exported_syms_source.cloneShallow();
            _.memo.has_exported_symbols = true;
        }
        return vecContainsU32(_.memo.exported_symbols, symbol);
    }
    fn computeResultType(*_, function: FnId): TypeId {
        let result = Usage{};
        const returned_list = _.findReturnedExpressions(function);
        for (item of returned_list.slice()) {
            const expected = _.inferExpressionType(item.expr, item.checked);
            const widened = _.host.widenedMemberByMember(expected);
            _.addArm(&result, widened);
        }
        const ty = _.typeOfUsage(&result);
        result.release();
        return ty;
    }
    fn findReturnedExpressions(*_, function: FnId): VecBuf<ReturnedExpr> {
        let found = VecBuf<ReturnedExpr>{};
        switch (_.hir_file.fnAt(function).body) {
            .None => {},
            .Expr returned => _.addReturnedExpressions(returned, &found),
            .Block => {
                const returns = _.bound_file.fnInfo(function).returns;
                let i: usize = 0;
                const cnt = returns.count();
                while (i < cnt) : (i += 1) {
                    const stmt = _.bound_file.idAt(returns, i);
                    switch (_.hir_file.stmtAt(stmt).kind) {
                        .Return returned => {
                            if (idIsSome(returned)) { _.addReturnedExpressions(returned, &found); }
                        },
                        else => {},
                    }
                }
            },
        }
        return found;
    }
    fn typeForEvidence(expression: ExprId): TypeId? { return _.expressionType(expression).ok; }
    fn addReturnedExpressions(*_, returned: ExprId, found: *VecBuf<ReturnedExpr>) {
        if (_.host.isStackLow()) return;
        const _checked_opt = _.typeForEvidence(returned); if (_checked_opt == null) return; const checked = _checked_opt.?;
        const alternatives = findAlternatives(&_.hir_file, returned);
        if (_.host.isAny(checked) && !alternatives.isEmpty()) {
            for (alt of alternatives.slice()) { _.addReturnedExpressions(alt, found); }
            return;
        }
        found.push(ReturnedExpr{ expr: returned, checked: checked });
    }
    fn computeNumberType(*_, symbol: SymbolId): TypeId {
        let walk = _.newWalk();
        const ok = _.holdsIntegers(&walk, symbol);
        walk.release();
        if (ok) {
            if (int32_sym := _.host.int32_alias_sym) { return _.host.declaredType(int32_sym); }
        }
        return TYPE_ID_ANY;
    }
    fn holdsIntegers(*_, walk: *Walk, symbol: SymbolId): bool {
        const refs = referencesToSymbol(_.referencesToBindings(), symbol);
        let has_int32_use = false;
        for (ref_pair of refs) {
            if (isUsedAsInt32(&_.hir_file, &_.bound_file, ref_pair.expr, &_.memo.sums_used_as_int32)) {
                has_int32_use = true;
                break;
            }
        }
        return has_int32_use && _.startsAsInteger(walk, symbol) && _.getsOnlyIntegers(walk, symbol);
    }
    fn startsAsInteger(*_, walk: *Walk, symbol: SymbolId): bool {
        let has_initializer = false;
        for (decl of _.bound_file.symbolDecls(symbol)) {
            const name: PatId = switch (decl) { .Var n => n, else => return false, };
            const variable: VarDeclId = switch (_.bound_file.patParent(name)) { .Var v => v, else => return false, };
            if (init_e := idSome(_.hir_file.varDeclAt(variable).init_expr)) {
                if (!_.isInteger(walk, init_e)) return false;
                has_initializer = true;
            }
        }
        return has_initializer;
    }
    fn getsOnlyIntegers(*_, walk: *Walk, symbol: SymbolId): bool {
        for (store of _.bound_file.storesTo(symbol)) {
            const ok = switch (store.kind) {
                .Update => true,
                .Assign => switch (findUse(&_.hir_file, &_.bound_file, store.target)) {
                    .Stored s => _.storesInteger(walk, s.op, s.value),
                    else => false,
                },
                .CompoundAssign => switch (findUse(&_.hir_file, &_.bound_file, store.target)) {
                    .Stored s => _.storesInteger(walk, s.op, s.value),
                    else => false,
                },
                .Destructure => false,
                .ForIn => false,
                .ForOf => false,
            };
            if (!ok) return false;
        }
        return true;
    }
    fn storesInteger(*_, walk: *Walk, op: BinOp?, value: ExprId): bool {
        if (o := op) {
            if (o != BinOp.Add && o != BinOp.Sub && o != BinOp.And && o != BinOp.Or && o != BinOp.Nullish) {
                return yieldsInt32(o);
            }
        }
        const checked = _.expressionType(value);
        if (ty := checked.ok) { if (_.host.isAny(ty)) return true; }
        return _.isInteger(walk, value);
    }
    fn isInteger(*_, walk: *Walk, expression: ExprId): bool {
        if (_.host.isStackLow() || !walk.enterNode()) return false;
        const _checked_opt = _.expressionType(expression).ok; if (_checked_opt == null) return false;
        const checked = _checked_opt.?;
        if (_.isInt32Type(checked)) return true;
        if (subject := _.findNumberSubject(expression, checked)) {
            if (walk.has_numbers_listed) { walk.numbers_listed.push(subject); return true; }
            return _.isExpectedInt32(subject);
        }
        if (mk := _.hir_file.memberKey(expression)) {
            switch (mk.key) {
                .Name n => return n == ATOM_LENGTH && _.isList(mk.object),
                else => {},
            }
        }
        return switch (_.hir_file.exprAt(expression).kind) {
            .Unary u => u.op == UnOp.BitNot,
            .Binary b => {
                if (yieldsInt32(b.op)) return true;
                const is_sum = b.op == BinOp.Add || b.op == BinOp.Sub;
                return is_sum && _.isInteger(walk, b.left) && _.isInteger(walk, b.right);
            },
            else => false,
        };
    }
    fn isInt32Type(ty: TypeId): bool {
        const int32_ty: TypeId? = if (sym := _.host.int32_alias_sym) _.host.declaredType(sym) else null;
        const parts = _.host.partsOf(ty);
        for (part of parts.slice()) {
            let is_lit = false;
            if (rec := _.host.findType(part)) {
                if (unsafe { rec.is_number_lit }) {
                    is_lit = isInt32Value(unsafe { rec.number_lit_val });
                }
            }
            let is_alias = false;
            if (it := int32_ty) { is_alias = part == it; }
            if (!is_lit && !is_alias) return false;
        }
        return true;
    }
    fn isExpectedInt32(*_, number: Subject): bool {
        if (st := _.memo.getInferredType(number)) {
            switch (st) {
                .InProgress ip => {
                    if (ip.assumed == null) {
                        _.memo.types_in_progress.subjects.revisit(ip.depth as usize);
                        return true;
                    }
                },
                else => {},
            }
        }
        const inferred = _.inferredType(number);
        return !_.host.isAny(inferred);
    }
    fn computeExpressionType(*_, expression: ExprId): TypeId {
        if (_.host.isStackLow()) return TYPE_ID_ANY;
        if (subject := _.findReferencedSubject(expression)) { return _.inferredType(subject); }
        if (found := _.findTypeInInferredReceiver(expression)) { if (!_.host.isAny(found)) return found; }
        if (result := _.findResultOfInferredMethod(expression)) { return result; }
        if (subject := _.findResultSubjectOfCall(expression)) {
            const result = _.inferredType(subject);
            if (!_.host.isAny(result)) return result;
        }
        return _.computeTypeFromUses(Subject{ Expression: expression });
    }
    fn findUntypedReceiver(access: ExprId): ExprId? {
        const _mk_opt = _.hir_file.memberKey(access); if (_mk_opt == null) return null; const mk = _mk_opt.?;
        const _checked_opt = _.expressionType(mk.object).ok; if (_checked_opt == null) return null;
        const checked = _checked_opt.?;
        if (_.host.isAny(checked)) return mk.object;
        return null;
    }
    fn findUntypedReceiverOfMethodCall(call: ExprId): ExprId? {
        return switch (_.hir_file.exprAt(call).kind) {
            .Call site => _.findUntypedReceiver(_.hir_file.callAt(site).callee),
            else => null,
        };
    }
    fn findTypeInInferredReceiver(*_, access: ExprId): TypeId? {
        const _mk_opt = _.hir_file.memberKey(access); if (_mk_opt == null) return null; const mk = _mk_opt.?;
        const _object_opt = _.findUntypedReceiver(access); if (_object_opt == null) return null;
        const object = _object_opt.?;
        const receiver = _.inferredType(Subject{ Expression: object });
        if (_.host.isAny(receiver)) return null;
        const name: Atom = switch (mk.key) {
            .Name n => n,
            .PrivateName => return null,
            .Computed key => {
                const _key_type_opt = _.expressionType(key).ok; if (_key_type_opt == null) return null;
                const key_type = _key_type_opt.?;
                if (_.isNumberType(key_type)) { return _.findElementType(receiver); }
                const _pn = _.host.propertyNameOfType(key_type);
                if (_pn == null) return null;
                _pn.?
            },
        };
        const lookup = _.findMember(receiver, name);
        if (lookup.kind == 1 || lookup.kind == 2) return lookup.checked;
        return null;
    }
    fn findResultOfInferredMethod(*_, call: ExprId): TypeId? {
        const site: CallId = switch (_.hir_file.exprAt(call).kind) { .Call s => s, else => return null, };
        const callee = _.hir_file.callAt(site).callee;
        if (_.hir_file.memberKey(callee) == null) return null;
        if (found := _.findInferredReceiverMethodResult(callee)) return found;
        return _.findNamedMethodResult(callee);
    }
    fn findInferredReceiverMethodResult(*_, callee: ExprId): TypeId? {
        const _method_opt = _.findTypeInInferredReceiver(callee); if (_method_opt == null) return null;
        const method = _method_opt.?;
        let result: TypeId? = null;
        for (sig of _.host.signatures(method, SignatureKind.Call)) {
            const returned = _.host.sigReturn(sig);
            if (_.host.hasTypeVariables(returned)) continue;
            if (prev := result) { if (prev != returned) return null; }
            result = returned;
        }
        if (r := result) { if (!_.host.isAny(r)) return r; }
        return null;
    }
    fn findElementType(*_, list: TypeId): TypeId? {
        let elements = VecBuf<TypeId>{};
        const parts = _.host.partsOf(list);
        for (part of parts.slice()) {
            if (_.host.isStringLike(part)) {
                elements.push(TYPE_ID_STRING);
            } else {
                const _elem_opt = _.host.arrayElement(part); if (_elem_opt == null) return null; const elem = _elem_opt.?;
                elements.push(elem);
            }
        }
        return _.host.unionTypes(elements.slice());
    }
    // Queries Part 3: Usage Walking, Evidence Collection, Callbacks & Receivers
    fn newWalk(): Walk { return Walk.createWithRemembered(_.inputs.max_inference_nodes, _.memo.parts_remembered); }
    fn computeTypeFromUses(*_, subject: Subject): TypeId {
        let walk = _.newWalk();
        const usage_opt = _.usageOf(&walk, subject);
        walk.release();
        if (usage := usage_opt) {
            const ty = _.typeOfUsage(usage.get());
            let rel = usage; rel.release();
            return ty;
        }
        return TYPE_ID_ANY;
    }
    fn referencesOfBinding(*_, symbol: SymbolId): []const SymbolExprPair {
        return referencesToSymbol(_.referencesToBindings(), symbol);
    }
    fn referencesToBindings(*_): []const SymbolExprPair {
        if (_.memo.reference_index.has_bindings) { return _.memo.reference_index.to_bindings.slice(); }
        _.memo.reference_index.to_bindings = _.computeReferencesToBindings();
        _.memo.reference_index.has_bindings = true;
        return _.memo.reference_index.to_bindings.slice();
    }
    fn addUsesOfField(*_, walk: *Walk, position: u32, usage: *Usage) {
        let found_cls: ClassId = NONE_ID;
        let found_field: Atom = 0;
        let found = false;
        for (e of _.memo.names_of_fields_asked_about.slice()) {
            if (e.position == position) {
                found_cls = e.cls;
                found_field = e.field;
                found = true;
                break;
            }
        }
        if (!found) return;
        const reads = _.readsOfFieldOffThis(found_cls, found_field);
        for (access of reads.slice()) { _.addEvidence(walk, access, usage); }
    }
    fn readsOfFieldOffThis(*_, cls: ClassId, field: Atom): VecBuf<ExprId> {
        _.findThisFieldReads();
        let out = VecBuf<ExprId>{};
        if (reads := _.memo.reads_of_fields_off_this.get(cls, field)) { for (r of reads) out.push(r); }
        return out;
    }
    fn findThisFieldReads(*_) {
        if (!_.memo.has_reads_of_fields) {
            _.memo.reads_of_fields_off_this = _.computeReadsOfFields();
            _.memo.has_reads_of_fields = true;
        }
    }
    fn computeReadsOfFields(*_): ReadsOfFields {
        let reads = ReadsOfFields{};
        for (pair of _.referencesToThis()) {
            const member: MemberId = switch (_.bound_file.fnInfo(pair.function).owner) { .Member m => m, else => continue, };
            if ((_.hir_file.classMemberAt(member).flags & FLAG_STATIC) != 0) continue;
            const _owner_opt = _.classOfMemberFn(pair.function); if (_owner_opt == null) continue;
            const owner = _owner_opt.?;
            switch (findUse(&_.hir_file, &_.bound_file, pair.expr)) {
                .Member m => reads.push(owner, m.name, m.access),
                else => {},
            }
        }
        return reads;
    }
    fn namesUsedOffInstances(*_, cls: ClassDeclaration): VecBuf<Atom> {
        let names = VecBuf<Atom>{};
        const _shape_opt = _.shapeOf(cls); if (_shape_opt == null) return names; const shape = _shape_opt.?;
        let methods = VecBuf<FnId>{};
        switch (cls) {
            .Function constructor => {
                methods.push(constructor.function);
                for (member of unsafe { shape.members.slice() }) {
                    if (member.side != ClassSide.Instance) continue;
                    if (member.source.is_prototype_store) {
                        const store = member.source.store_expr;
                        const val: ExprId = switch (_.hir_file.exprAt(store).kind) { .Assign a => a.value, else => store, };
                        if (f := _.findStoredFunction(val)) { methods.push(f); }
                    }
                }
            },
            .Class => {},
        }
        for (pair of _.referencesToThis()) {
            const is_of_cls = switch (cls) {
                .Function => vecContainsU32(methods, pair.function),
                .Class c => switch (_.bound_file.fnInfo(pair.function).owner) {
                    .Member member => {
                        if ((_.hir_file.classMemberAt(member).flags & FLAG_STATIC) != 0) {
                            false
                        } else if (owner := _.classOfMemberFn(pair.function)) {
                            owner == c.cls
                        } else { false }
                    },
                    else => false,
                },
            };
            if (!is_of_cls) continue;
            switch (findUse(&_.hir_file, &_.bound_file, pair.expr)) {
                .Member m => {
                    const is_only_called = switch (_.bound_file.parentOfExpr(m.access)) {
                        .Expr parent => if (idIsSome(parent)) switch (_.hir_file.exprAt(parent).kind) {
                            .Call site => _.hir_file.callAt(site).callee == m.access,
                            else => false,
                        } else false,
                        else => false,
                    };
                    if (is_only_called) continue;
                    const mname = MemberName{ String: m.name };
                    let is_own = false;
                    for (sm of unsafe { shape.members.slice() }) {
                        if (sm.side == ClassSide.Instance && sm.name.eql(mname)) { is_own = true; break; }
                    }
                    if (!is_own) {
                        for (pn of unsafe { shape.names_stored_in_prototype.slice() }) {
                            if (pn.eql(mname)) { is_own = true; break; }
                        }
                    }
                    if (!is_own) names.push(m.name);
                },
                else => {},
            }
        }
        sortU32Slice(names.sliceMut());
        dedupU32Vec(&names);
        return names;
    }
    fn referencesToThis(*_): []const FnExprPair {
        if (_.memo.reference_index.has_this) { return _.memo.reference_index.to_this.slice(); }
        _.memo.reference_index.to_this = _.computeReferencesToThis();
        _.memo.reference_index.has_this = true;
        return _.memo.reference_index.to_this.slice();
    }
    fn computeReferencesToBindings(*_): VecBuf<SymbolExprPair> {
        let to_bindings = VecBuf<SymbolExprPair>{};
        to_bindings.reserve(_.ident_exprs.len);
        for (reference of _.ident_exprs.slice()) {
            const is_eval = _.bound_file.isEvaluatedIdent(reference) && _.requireLiveExpression(reference);
            if (!is_eval) continue;
            switch (_.bound_file.binding(reference)) {
                .Symbol sym => to_bindings.push(SymbolExprPair{ symbol: sym, expr: reference }),
                else => {},
            }
        }
        let grouped = groupedBySymbol(to_bindings.slice());
        // Ensure sorted by (symbol, expr.pos).
        let s = grouped.sliceMut();
        if (s.len >= 2) {
            let is_sorted = true;
            let i: usize = 1;
            while (i < s.len) : (i += 1) {
                const prev_k = numberOfPair(s[i - 1].symbol, _.hir_file.exprAt(s[i - 1].expr).pos);
                const cur_k = numberOfPair(s[i].symbol, _.hir_file.exprAt(s[i].expr).pos);
                if (prev_k > cur_k) { is_sorted = false; break; }
            }
            if (!is_sorted) {
                i = 1;
                while (i < s.len) : (i += 1) {
                    const cur = s[i];
                    const ck = numberOfPair(cur.symbol, _.hir_file.exprAt(cur.expr).pos);
                    let j = i;
                    while (j > 0 && numberOfPair(s[j - 1].symbol, _.hir_file.exprAt(s[j - 1].expr).pos) > ck) : (j -= 1) {
                        s[j] = s[j - 1];
                    }
                    s[j] = cur;
                }
            }
        }
        return grouped;
    }
    fn computeReferencesToThis(*_): VecBuf<FnExprPair> {
        let to_this = VecBuf<FnExprPair>{};
        for (reference of _.this_exprs.slice()) {
            if (!_.requireLiveExpression(reference)) continue;
            if (function := _.thisContainer(reference)) {
                to_this.push(FnExprPair{ function: function, expr: reference });
            }
        }
        let s = to_this.sliceMut();
        if (s.len >= 2) {
            let i: usize = 1;
            while (i < s.len) : (i += 1) {
                const cur = s[i];
                const ck = numberOfPair(cur.function, _.hir_file.exprAt(cur.expr).pos);
                let j = i;
                while (j > 0 && numberOfPair(s[j - 1].function, _.hir_file.exprAt(s[j - 1].expr).pos) > ck) : (j -= 1) {
                    s[j] = s[j - 1];
                }
                s[j] = cur;
            }
        }
        return to_this;
    }
    fn usageOf(*_, walk: *Walk, subject: Subject): RcUsage? {
        const is_outermost = walk.lowest_index == std.math.maxInt(usize);
        const usage = _.usageWithinReach(walk, subject);
        if (is_outermost && walk.is_freeing_stack) {
            if (u := usage) { let d = u; d.release(); }
            return _.walkSubjectsSetAside(walk);
        }
        return usage;
    }
    fn walkSubjectsSetAside(*_, walk: *Walk): RcUsage? {
        let first_set_aside: usize = 0;
        while (true) {
            walk.set_aside.reverseRange(first_set_aside);
            walk.is_freeing_stack = false;
            let usage: RcUsage? = null;
            while (!walk.is_freeing_stack) {
                const _innermost_opt = walk.set_aside.pop(); if (_innermost_opt == null) return usage;
                const innermost = _innermost_opt.?;
                if (prev := usage) { let d = prev; d.release(); }
                first_set_aside = walk.set_aside.len;
                usage = _.walkSubject(walk, innermost, true);
                if (!walk.is_freeing_stack) {
                    if (asked := walk.set_aside.lastPtr()) {
                        unsafe {
                            asked.lowest_index = walk.lowest_index;
                            asked.found_something_new = walk.found_something_new;
                        }
                    }
                }
            }
        }
        return null;
    }
    fn usageWithinReach(*_, walk: *Walk, subject: Subject): RcUsage? {
        if (walk.is_freeing_stack) return null;
        const unstable = _.countUnstableAnswers() + walk.subjects_not_kept;
        const is_outermost = walk.lowest_index == std.math.maxInt(usize);
        if (is_outermost) { walk.unstable_answers_at_start = unstable; walk.shares_budget = false; }
        let assumed: RcUsage? = null;
        if (st := _.memo.getUsageState(subject)) {
            switch (st) {
                .Known u => return u.clone(),
                .InProgress ip => {
                    if (ip.index < walk.lowest_index) walk.lowest_index = ip.index;
                    if (a := ip.assumed) return a.clone();
                    return null;
                },
                .InCycle ic => {
                    if (ic.index < walk.lowest_index) walk.lowest_index = ic.index;
                    return ic.found.clone();
                },
                .Assumed u => assumed = u.clone(),
                .NotKept => walk.shares_budget = true,
            }
        }
        if (walk.subjects_on_stack > 1 && _.host.isHalfOfStackInUse()) {
            if (a := assumed) { let d = a; d.release(); }
            walk.is_freeing_stack = true;
            return null;
        }
        if (unstable != walk.unstable_answers_at_start) { walk.shares_budget = true; }
        const outer_found_new = walk.found_something_new;
        walk.found_something_new = false;
        const entered = SubjectInProgress{
            subject: subject,
            is_outermost: is_outermost,
            unstable_answers: unstable,
            assumed: assumed,
            index: 0,
            first_in_cycle: walk.in_cycles.len,
            first_in_round: 0,
            lowest_index: 0,
            found_something_new: false,
            outer_lowest: walk.lowest_index,
            outer_nodes: walk.remaining_nodes,
            outer_root: walk.root,
            outer_found_something_new: outer_found_new,
        };
        return _.walkSubject(walk, entered, false);
    }
    fn walkSubject(*_, walk: *Walk, entered_in: SubjectInProgress, was_set_aside_in: bool): RcUsage? {
        let entered = entered_in;
        let was_set_aside = was_set_aside_in;
        const subject = entered.subject;
        const is_outermost = entered.is_outermost;
        const can_be_merged = switch (subject) {
            .Binding => true,
            .Pattern => true,
            .This => true,
            .Field => true,
            .Result => false,
            .Expression => false,
            .Number => false,
        };
        let usage: RcUsage? = null;
        let is_stable = false;
        let is_entry_of_cycle = false;
        while (true) {
            if (was_set_aside) {
                walk.lowest_index = entered.lowest_index;
                walk.found_something_new = entered.found_something_new;
                was_set_aside = false;
            } else {
                entered.index = _.memo.types_in_progress.next_usage_index;
                _.memo.types_in_progress.next_usage_index += 1;
                const assumed_clone: RcUsage? = if (a := entered.assumed) a.clone() else null;
                _.memo.setUsageState(subject, UsageState{
                    InProgress: UsageInProgressData{ index: entered.index, assumed: assumed_clone },
                });
                walk.lowest_index = entered.index;
                entered.first_in_round = walk.in_cycles.len;
            }
            if (is_outermost || !walk.shares_budget) { walk.remaining_nodes = walk.max_nodes; }
            _.statistics.usages_walked += 1;
            walk.subjects_on_stack += 1;
            let found = _.computeUsage(walk, subject);
            walk.subjects_on_stack -= 1;
            if (walk.is_freeing_stack) {
                found.release();
                entered.lowest_index = walk.lowest_index;
                entered.found_something_new = walk.found_something_new;
                walk.lowest_index = entered.outer_lowest;
                walk.found_something_new = entered.outer_found_something_new;
                walk.root = entered.outer_root;
                walk.set_aside.push(entered);
                return null;
            }
            let is_as_assumed = false;
            let cur_rc = RcUsage{};
            if (assumed_rc := entered.assumed) {
                found.members.writeOutOrder();
                is_as_assumed = found.eql(assumed_rc.get());
                if (!is_as_assumed) {
                    let merged_round = assumed_rc.get().clone();
                    let unlimited = Walk.create(std.math.maxInt(u64));
                    merged_round.merge(&unlimited, &found);
                    unlimited.release();
                    found.release();
                    if (merged_round.isIncomplete()) { merged_round.forgetParts(); }
                    merged_round.members.writeOutOrder();
                    cur_rc = RcUsage.create(merged_round);
                } else { cur_rc = RcUsage.create(found); }
            } else { cur_rc = RcUsage.create(found); }
            let differed_from_assumed = true;
            if (assumed_rc := entered.assumed) { differed_from_assumed = !cur_rc.get().eql(assumed_rc.get()); }
            if (!is_as_assumed && differed_from_assumed) { walk.found_something_new = true; }
            is_stable = _.countUnstableAnswers() + walk.subjects_not_kept == entered.unstable_answers;
            if (!is_stable) walk.shares_budget = true;
            is_entry_of_cycle = walk.lowest_index == entered.index && walk.in_cycles.len > entered.first_in_round;
            if (!is_entry_of_cycle || !walk.found_something_new || walk.shares_budget) { usage = cur_rc; break; }
            let ci = entered.first_in_round;
            while (ci < walk.in_cycles.len) : (ci += 1) {
                const other = walk.in_cycles.get(ci).?;
                if (st := _.memo.getUsageState(other)) {
                    switch (st) {
                        .InCycle ic => _.memo.setUsageState(other, UsageState{ Assumed: ic.found.clone() }),
                        else => {},
                    }
                }
            }
            if (old_a := entered.assumed) { let d = old_a; d.release(); }
            entered.assumed = cur_rc;
            walk.found_something_new = false;
        }
        if (old_a := entered.assumed) { let d = old_a; d.release(); entered.assumed = null; }
        const index = entered.index;
        const first_in_cycle = entered.first_in_cycle;
        const leads_back = walk.lowest_index < index;
        const has_settled = !walk.found_something_new || !is_entry_of_cycle;
        const is_cut_short = walk.shares_budget && walk.isOutOfBudget();
        const found_something_new = walk.found_something_new;
        walk.found_something_new = entered.outer_found_something_new;
        walk.root = entered.outer_root;
        if (walk.shares_budget && !is_outermost) {
            if (entered.outer_nodes < walk.remaining_nodes) { walk.remaining_nodes = entered.outer_nodes; }
        } else { walk.remaining_nodes = entered.outer_nodes; }
        if (leads_back && !is_outermost) {
            if (entered.outer_lowest < walk.lowest_index) { walk.lowest_index = entered.outer_lowest; }
            if (found_something_new) walk.found_something_new = true;
            walk.in_cycles.push(subject);
            const found_rc = if (u := usage) u.clone() else RcUsage.create(Usage{});
            _.memo.setUsageState(subject, UsageState{ InCycle: UsageInCycleData{ index: index, found: found_rc } });
            return usage;
        }
        walk.lowest_index = entered.outer_lowest;
        const is_kept = can_be_merged && is_stable && has_settled && !leads_back && !is_cut_short;
        let di = first_in_cycle;
        while (di < walk.in_cycles.len) : (di += 1) {
            const other = walk.in_cycles.get(di).?;
            const _st_opt = _.memo.getUsageState(other); if (_st_opt == null) continue; const st = _st_opt.?;
            switch (st) {
                .InCycle ic => {
                    if (is_kept) {
                        _.memo.setUsageState(other, UsageState{ Known: ic.found.clone() });
                    } else {
                        _.memo.setUsageState(other, UsageState.NotKept);
                        if (_.lacks_stack) { _.memo.usages_that_lacked_stack.push(other); }
                    }
                },
                .Assumed => { _.memo.removeUsageState(other); },
                else => {},
            }
        }
        walk.in_cycles.truncate(first_in_cycle);
        if (u := usage) {
            if (is_kept) {
                _.memo.setUsageState(subject, UsageState{ Known: u.clone() });
                return usage;
            }
        }
        walk.subjects_not_kept += 1;
        if (can_be_merged) {
            _.memo.setUsageState(subject, UsageState.NotKept);
            if (_.lacks_stack) { _.memo.usages_that_lacked_stack.push(subject); }
        } else { _.memo.removeUsageState(subject); }
        return usage;
    }
    fn forgetUsagesThatLackedStack(*_) {
        if (_.memo.usages_that_lacked_stack.isEmpty()) return;
        for (subject of _.memo.usages_that_lacked_stack.slice()) {
            if (st := _.memo.getUsageState(subject)) {
                switch (st) {
                    .NotKept => _.memo.removeUsageState(subject),
                    else => {},
                }
            }
        }
        _.memo.usages_that_lacked_stack.clear();
    }
    fn computeUsage(*_, walk: *Walk, subject: Subject): Usage {
        let usage = Usage{};
        walk.root = unsafe { &usage };
        const passed_on_around = walk.passed_on;
        walk.passed_on = PassedOn{};
        walk.passed_on.part_entered = unsafe { &usage };
        switch (subject) {
            .Binding symbol => {
                for (ref_pair of referencesToSymbol(_.referencesToBindings(), symbol)) {
                    _.addEvidence(walk, ref_pair.expr, &usage);
                }
            },
            .This function => {
                for (ref_pair of referencesToFn(_.referencesToThis(), function)) {
                    if (checked := _.expressionType(ref_pair.expr).ok) {
                        if (_.host.isAny(checked)) { _.addEvidence(walk, ref_pair.expr, &usage); }
                    }
                }
            },
            .Field position => _.addUsesOfField(walk, position, &usage),
            .Pattern pattern => _.addUsesOfPattern(walk, pattern, &usage),
            .Expression expression => _.addEvidence(walk, expression, &usage),
            .Result => {},
            .Number => {},
        }
        walk.passed_on = passed_on_around;
        if (walk.isOutOfBudget()) { usage.facts.orBits(FACT_INCOMPLETE); }
        if (usage.isIncomplete()) { usage.forgetParts(); }
        return usage;
    }
    fn addUsesOfSubject(*_, walk: *Walk, subject: Subject, usage: *Usage) {
        let is_part = true;
        if (r := walk.root) {
            is_part = r != unsafe { usage };
        }
        const _found_opt = _.usageOf(walk, subject); if (_found_opt == null) return; const found = _found_opt.?;
        let is_kept = false;
        if (st := _.memo.getUsageState(subject)) {
            switch (st) {
                .Known => is_kept = true,
                else => {},
            }
        }
        if (is_part && !is_kept) { let d = found; d.release(); return; }
        const own_stores: u16 = FACT_STORED | FACT_OBJECT_LITERAL_STORED | FACT_UINT32_STORED;
        const saved_stores: u16 = usage.facts.bits & own_stores;
        const keep_own_arms = found.get().facts.containsBits(FACT_STORED);
        let saved_arms = if (keep_own_arms) usage.arms.clone() else Arms{};
        usage.merge(walk, found.get());
        if (keep_own_arms) {
            usage.arms.release();
            usage.arms = saved_arms;
        } else { saved_arms.release(); }
        usage.facts.bits = (usage.facts.bits & ~own_stores) | saved_stores;
        let d = found; d.release();
    }
    fn callsItsObject(access: ExprId): bool {
        if (named := _.findNamedValue(access)) {
            return switch (named) {
                .PrototypeOperation op => switch (op) { .CallFunction => true, .Other => false, },
                .Other => false,
            };
        }
        return false;
    }
    fn addEvidence(*_, walk: *Walk, value: ExprId, usage: *Usage) {
        if (_.host.isStackLow() || !walk.looksAtUsesOf(unsafe { usage })) return;
        const _checked_opt = _.typeForEvidence(value); if (_checked_opt == null) return; const checked = _checked_opt.?;
        if (!_.host.isAny(checked)) {
            const says_nothing = _.saysNothingOfWhatIsHanded(checked);
            if (!says_nothing || _.isNullOrUndefinedAlone(checked)) { _.addArm(usage, checked); }
            if (checked != TYPE_ID_NEVER && !says_nothing) return;
        }
        switch (findUse(&_.hir_file, &_.bound_file, value)) {
            .Nothing => {},
            .PassedOn outer => {
                if (walk.passed_on.isFollowedAnew(outer, unsafe { usage })) { _.addEvidence(walk, outer, usage); }
            },
            .Initializes pattern => _.addUsesOfPattern(walk, pattern, usage),
            .Destructured pattern => _.addMembersOfAssignmentPattern(pattern, usage),
            .Member m => {
                usage.facts.orWith(requiredIf(m.presence));
                if (_.callsItsObject(m.access)) {
                    usage.facts.orBits(FACT_FUNCTION);
                } else if (!walk.isOutOfBudget()) {
                    _.addEvidenceOfPart(walk, m.access, usage, StepToPart{ Member: m.name });
                    _.addUsesOfElementsInCallbacks(walk, m.access, m.name, usage);
                }
            },
            .Keyed k => { usage.facts.orWith(requiredIf(k.presence)); _.addKeyedAccess(walk, k.access, k.key, usage); },
            .Key k => {
                if (_.isList(k.object) || _.findsWhatIsReadByNumber(value)) {
                    usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE | FACT_INT32);
                } else { usage.facts.orBits(FACT_KEY); }
            },
            .Called c => { usage.facts.orBits(FACT_FUNCTION); usage.facts.orWith(requiredIf(c.presence)); },
            .Argument a => _.addUsesOfArgument(walk, a.call, a.index, usage),
            .Iterated pat_opt => {
                usage.facts.orBits(FACT_REQUIRED);
                const elements = usage.elementsMut();
                if (pattern := pat_opt) {
                    unsafe { _.addUsesOfPattern(walk, pattern, elements); }
                }
            },
            .Object o => { usage.facts.orBits(FACT_OBJECT); usage.facts.orWith(requiredIf(o.presence)); },
            .Number => {
                if (!_.isCombinedIntoWhatIsNoNumber(value)) { usage.facts.orWith(_.numberFactOfOperand(value)); }
            },
            .Int32 => {
                if (!_.isCombinedIntoWhatIsNoNumber(value)) {
                    usage.facts.orWith(_.numberFactOfOperand(value));
                    const given = _.findProductGivenTo(value);
                    if (!given.is_given && !isTruncatedElement(&_.hir_file, &_.bound_file, value)) {
                        usage.facts.orBits(FACT_INT32);
                    }
                    if (given.ran_out_of_terms) { _.noteWalkEndedBy(QueryLimit.TermsReadForProduct); }
                }
            },
            .Updated => {
                usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE | FACT_STORED);
                _.addUseOfUpdate(value, usage);
            },
            .AddedTo other => _.addAddition(other, usage),
            .ComparedWith other => _.addComparison(other, usage),
            .Stored s => _.addStore(s.op, s.value, usage),
        }
    }
    fn addUsesOfElementsInCallbacks(*_, walk: *Walk, access: ExprId, method: Atom, usage: *Usage) {
        let call_opt: ExprId? = null;
        switch (_.bound_file.parentOfExpr(access)) {
            .Expr c => call_opt = idSome(c),
            else => {},
        }
        if (call_opt == null) return;
        const call = call_opt.?;
        let site_opt: CallId? = null;
        switch (_.hir_file.exprAt(call).kind) {
            .Call s => site_opt = s,
            else => {},
        }
        if (site_opt == null) return;
        const site = site_opt.?;
        const cnode = _.hir_file.callAt(site);
        if (cnode.callee != access) return;
        const given = cnode.args.count();
        let index: usize = 0;
        while (index < given) : (index += 1) {
            const argument = _.hir_file.idAt(cnode.args, index);
            const callback: FnId = switch (_.hir_file.exprAt(argument).kind) {
                .Fn cb => cb,
                .Spread => break,
                else => continue,
            };
            const taking_elements = _.findParametersTakingElements(method, index, given);
            const params = _.hir_file.fnAt(callback).params;
            const limit_p = if (params.count() < 8) params.count() else 8;
            let pos: usize = 0;
            while (pos < limit_p) : (pos += 1) {
                const bit: u8 = (@as(u8, 1)) << @intCast(pos);
                if ((taking_elements & bit) == 0) continue;
                const parameter = params.at(pos);
                const _checked_opt = _.checkedBindingType(_.hir_file.paramAt(parameter).pat).ok;
                if (_checked_opt == null) continue;
                const checked = _checked_opt.?;
                const _subject_opt = _.findParameterSubject(_.file, parameter, checked); if (_subject_opt == null) continue;
                const subject = _subject_opt.?;
                let found = Usage{};
                _.addUsesOfSubject(walk, subject, &found);
                if (!found.facts.containsBits(FACT_NUMBER_AT_EVERY_VALUE)) {
                    found.facts.removeBits(FACT_NUMBER | FACT_INT32);
                }
                const says = _.typeOfUsage(&found);
                if (_.isNumberType(says) || _.isStringType(says)) {
                    unsafe { usage.elementsMut().merge(walk, &found); }
                }
                found.release();
            }
        }
    }
    fn findParametersTakingElements(*_, method: Atom, index: usize, given: usize): u8 {
        const key = ParamElementsKey{ method: method, index: index, given: given };
        for (e of _.memo.parameters_taking_elements.slice()) { if (e.key.eql(key)) return e.mask; }
        const list = _.host.arrayOf(TYPE_ID_NEVER);
        let has_taking = false;
        let taking_elements: u8 = 0;
        if (method_ty := _.host.typeOfProperty(list, method)) {
            for (sig of _.host.signatures(method_ty, SignatureKind.Call)) {
                const parameters = _.host.sigParams(sig);
                const _callback_opt = findParameter(parameters, index); if (_callback_opt == null) continue;
                const callback = _callback_opt.?;
                let last_req: usize? = null;
                let pi = parameters.len;
                while (pi > 0) {
                    pi -= 1;
                    if (!parameters[pi].optional && !parameters[pi].isRest()) { last_req = pi; break; }
                }
                if (lr := last_req) { if (lr >= given) continue; }
                let taking_here: u8 = 0;
                const cb_ty = _.withoutNullish(callback.ty).ok ?? callback.ty;
                for (cb_sig of _.host.signatures(cb_ty, SignatureKind.Call)) {
                    const cb_params = _.host.sigParams(cb_sig);
                    const lim = if (cb_params.len < 8) cb_params.len else 8;
                    let pos: usize = 0;
                    while (pos < lim) : (pos += 1) {
                        if (cb_params[pos].ty == TYPE_ID_NEVER && !cb_params[pos].isRest()) {
                            taking_here |= (@as(u8, 1)) << @intCast(pos);
                        }
                    }
                }
                if (!has_taking) {
                    taking_elements = taking_here;
                    has_taking = true;
                } else { taking_elements &= taking_here; }
            }
        }
        _.memo.parameters_taking_elements.push(ParamElementsEntry{ key: key, mask: taking_elements });
        return taking_elements;
    }
    fn isCombinedIntoWhatIsNoNumber(value: ExprId): bool {
        const parent: ExprId = switch (_.bound_file.parentOfExpr(value)) {
            .Expr p => if (idIsSome(p)) p else return false,
            else => return false,
        };
        return switch (_.hir_file.exprAt(parent).kind) {
            .Assign a => {
                if (a.op == null || a.value != value) return false;
                const _ty_opt = _.expressionType(a.target).ok; if (_ty_opt == null) return false; const ty = _ty_opt.?;
                if (_.host.isAny(ty)) return false;
                const parts = _.host.partsOf(ty);
                for (p of parts.slice()) { if (_.host.isNumberLike(p)) return false; }
                return true;
            },
            else => false,
        };
    }
    fn findProductGivenTo(*_, reference: ExprId): GivenProduct {
        const is_ident = switch (_.hir_file.exprAt(reference).kind) { .Ident => true, else => false, };
        if (!is_ident) return GivenProduct{};
        const symbol: SymbolId = switch (_.bound_file.binding(reference)) {
            .Symbol s => s,
            else => return GivenProduct{},
        };
        for (e of _.memo.symbols_given_products.slice()) { if (e.symbol == symbol) return e.given; }
        let read = TermsRead{ most: _.limit(QueryLimit.TermsReadForProduct), ran_out: false };
        const given = GivenProduct{
            is_given: isGivenProduct(&_.hir_file, &_.bound_file, symbol, &read),
            ran_out_of_terms: read.ran_out,
        };
        _.memo.symbols_given_products.push(SymbolGivenProductEntry{ symbol: symbol, given: given });
        return given;
    }
    fn numberFactOfOperand(*_, operand: ExprId): Facts {
        if (isEvaluatedForSomeValuesOnly(&_.hir_file, &_.bound_file, operand, &_.memo.evaluated_for_some_values_only)) {
            return Facts.of(FACT_NUMBER);
        }
        return Facts.of(FACT_NUMBER_AT_EVERY_VALUE);
    }
    fn addArm(*_, usage: *Usage, ty_in: TypeId) {
        const res = _.withoutNullish(ty_in);
        const _ty_opt = res.ok; if (_ty_opt == null) return; let ty = _ty_opt.?;
        if (elem := _.host.arrayElement(ty)) {
            if (typeIsNever(elem)) { ty = _.host.arrayOf(TYPE_ID_ANY); }
        }
        const says_nothing = _.host.isAny(ty)
            || ty == TYPE_ID_UNKNOWN
            || typeIsNever(ty)
            || (ty != TYPE_ID_OBJECT && _.host.isEmptyObjectType(ty));
        if (!says_nothing) { usage.addArm(ty); }
    }
    fn isNumberType(ty: TypeId): bool {
        const parts = _.host.partsOf(ty);
        for (p of parts.slice()) { if (!_.host.isNumberLike(p)) return false; }
        return true;
    }
    fn isStringType(ty: TypeId): bool {
        const parts = _.host.partsOf(ty);
        for (p of parts.slice()) { if (!_.host.isStringLike(p)) return false; }
        return true;
    }
    fn findsWhatIsReadByNumber(key: ExprId): bool {
        const access: ExprId = switch (_.bound_file.parentOfExpr(key)) {
            .Expr p => if (idIsSome(p)) p else return false,
            else => return false,
        };
        return switch (findUse(&_.hir_file, &_.bound_file, access)) {
            .Keyed k => {
                const _inner_opt = _.typeForEvidence(k.key); if (_inner_opt == null) return false;
                const inner = _inner_opt.?;
                return _.isNumberType(inner);
            },
            else => false,
        };
    }
    fn isList(object: ExprId): bool {
        const _ty_opt = _.expressionType(object).ok; if (_ty_opt == null) return false; const ty = _ty_opt.?;
        const parts = _.host.partsOf(ty);
        for (p of parts.slice()) { if (!_.host.isArrayOrTuple(p) && !_.host.isStringLike(p)) return false; }
        return true;
    }
    fn addUseOfUpdate(updated: ExprId, usage: *Usage) {
        let update_opt: ExprId? = null;
        switch (_.bound_file.parentOfExpr(updated)) {
            .Expr p => update_opt = idSome(p),
            else => {},
        }
        if (update_opt == null) return;
        const update = update_opt.?;
        switch (findUse(&_.hir_file, &_.bound_file, update)) {
            .Key k => {
                if (_.isList(k.object)) {
                    usage.facts.orBits(FACT_INT32);
                } else { usage.facts.orBits(FACT_KEY); }
            },
            .ComparedWith other => {
                if (isInt32Literal(&_.hir_file, other)) { usage.facts.orBits(FACT_INT32); }
            },
            else => {},
        }
    }
    fn addAddition(other: ExprId, usage: *Usage) {
        if (ty := _.expressionType(other).ok) {
            if (_.isNumberType(ty)) { usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE); }
        }
    }
    fn addComparison(other: ExprId, usage: *Usage) {
        const _ty_opt = _.typeForEvidence(other); if (_ty_opt == null) return; const ty = _ty_opt.?;
        if (_.isNumberType(ty)) {
            usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE);
        } else if (_.isStringType(ty)) { usage.facts.orBits(FACT_STRING); }
    }
    fn addStore(*_, op_opt: BinOp?, value: ExprId, usage: *Usage) {
        usage.facts.orBits(FACT_STORED);
        if (op := op_opt) {
            switch (op) {
                .And => {},
                .Or => {},
                .Nullish => {},
                .Add => { _.addAddition(value, usage); return; },
                .Sub => { usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE); return; },
                .Mul => { usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE); return; },
                .Div => { usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE); return; },
                .Rem => { usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE); return; },
                .Pow => { usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE); return; },
                .UShr => { usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE | FACT_UINT32_STORED); return; },
                .Shl => { usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE | FACT_INT32); return; },
                .Shr => { usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE | FACT_INT32); return; },
                .BitAnd => { usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE | FACT_INT32); return; },
                .BitOr => { usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE | FACT_INT32); return; },
                .BitXor => { usage.facts.orBits(FACT_NUMBER_AT_EVERY_VALUE | FACT_INT32); return; },
                else => { return; },
            }
        }
        switch (_.hir_file.exprAt(value).kind) {
            .Object => usage.facts.orBits(FACT_OBJECT_LITERAL_STORED),
            else => {},
        }
        if (ty := _.expressionType(value).ok) { const w = _.host.widened(ty); _.addArm(usage, w); }
    }
    fn addEvidenceOfPart(*_, walk: *Walk, access: ExprId, usage: *Usage, step: StepToPart) {
        const number = walk.passed_on.numberOfPart(unsafe { usage }, step);
        const saved_part = walk.passed_on.part_entered;
        const saved_num = walk.passed_on.number_of_part_entered;
        const part: *Usage! = switch (step) { .Member name => usage.memberMut(name), .Elements => usage.elementsMut(), };
        walk.passed_on.part_entered = if (number != null) part else null;
        walk.passed_on.number_of_part_entered = number ?? 0;
        unsafe { _.addEvidence(walk, access, part); }
        walk.passed_on.part_entered = saved_part;
        walk.passed_on.number_of_part_entered = saved_num;
    }
    fn addKeyedAccess(*_, walk: *Walk, access: ExprId, key: ExprId, usage: *Usage) {
        const _key_type_opt = _.typeForEvidence(key); if (_key_type_opt == null) return; const key_type = _key_type_opt.?;
        const is_index = _.isNumberType(key_type)
            || (_.host.isAny(key_type) && _.isUsedAsNumber(walk, key));
        if (is_index) {
            _.addEvidenceOfPart(walk, access, usage, StepToPart.Elements);
        } else if (name := _.host.propertyNameOfType(key_type)) {
            if (!walk.isOutOfBudget()) {
                _.addEvidenceOfPart(walk, access, usage, StepToPart{ Member: name });
            }
        } else { usage.facts.orBits(FACT_OBJECT); }
    }
    fn isUsedAsNumber(*_, walk: *Walk, expression: ExprId): bool {
        const _subject_opt = _.findReferencedSubject(expression); if (_subject_opt == null) return false;
        const subject = _subject_opt.?;
        const _usage_opt = _.usageOf(walk, subject); if (_usage_opt == null) return false; const usage = _usage_opt.?;
        const res = usage.get().isNumber();
        let d = usage; d.release();
        return res;
    }
    fn addUsesOfPattern(*_, walk: *Walk, pattern: PatId, usage: *Usage) {
        if (_.host.isStackLow() || !walk.looksAtUsesOf(unsafe { usage })) return;
        switch (_.hir_file.patAt(pattern).kind) {
            .Missing => {},
            .Ident => _.addUsesOfName(walk, pattern, usage),
            .Object properties => {
                usage.facts.orBits(FACT_REQUIRED);
                let i: usize = 0;
                const cnt = properties.count();
                while (i < cnt) : (i += 1) {
                    const prop_id = properties.at(i);
                    const pnode = _.hir_file.patPropAt(prop_id);
                    if (pnode.is_rest) continue;
                    switch (_.hir_file.runtimeBindingKey(prop_id)) {
                        .Name name => {
                            const member = usage.memberMut(name);
                            unsafe { _.addUsesOfPattern(walk, pnode.value, member); }
                        },
                        .Computed => usage.facts.orBits(FACT_OBJECT),
                        else => {},
                    }
                }
            },
            .Array elements => {
                usage.facts.orBits(FACT_REQUIRED);
                const contents = usage.elementsMut();
                let i: usize = 0;
                const cnt = elements.count();
                while (i < cnt) : (i += 1) {
                    const elem_id = elements.at(i);
                    const enode = _.hir_file.patElemAt(elem_id);
                    if (enode.is_rest) continue;
                    unsafe { _.addUsesOfPattern(walk, enode.pat, contents); }
                }
            },
        }
    }
    fn addUsesOfName(*_, walk: *Walk, name: PatId, usage: *Usage) {
        const _checked_opt = _.checkedBindingType(name).ok; if (_checked_opt == null) return; const checked = _checked_opt.?;
        if (!_.host.isAny(checked)) { _.addArm(usage, checked); return; }
        const _symbol_opt = findInitializedSymbol(&_.bound_file, name); if (_symbol_opt == null) return;
        const symbol = _symbol_opt.?;
        if (_.bound_file.storesTo(symbol).len == 0 && _.bound_file.symbolDecls(symbol).len == 1) {
            _.addUsesOfSubject(walk, Subject{ Binding: symbol }, usage);
        }
    }
    fn addMembersOfAssignmentPattern(pattern: ExprId, usage: *Usage) {
        let props_opt: IdRange? = null;
        switch (_.hir_file.exprAt(pattern).kind) {
            .Object p => props_opt = p,
            else => {},
        }
        if (props_opt == null) return;
        const properties = props_opt.?;
        usage.facts.orBits(FACT_REQUIRED);
        let i: usize = 0;
        const cnt = properties.count();
        while (i < cnt) : (i += 1) {
            const prop_id = properties.at(i);
            switch (_.hir_file.runtimePropertyKey(prop_id)) {
                .Name name => { * = usage.memberMut(name); },
                .Computed => usage.facts.orBits(FACT_OBJECT),
                else => {},
            }
        }
    }
    fn addUsesOfArgument(*_, walk: *Walk, call: ExprId, index_in: usize, usage: *Usage) {
        let signature: SigId = NONE_ID;
        let index = index_in;
        if (indirect := _.findCallWithReceiver(call)) {
            if (index == 0) { _.addUsesOfReceiver(walk, indirect.signature, usage); return; }
            if (indirect.takes_argument_list) return;
            signature = indirect.signature;
            index = index - 1;
        } else if (target := _.resolvedCall(call)) {
            signature = target.signature;
        } else { return; }
        if (index == 0 && _.isLoopHelper(signature)) {
            usage.facts.orBits(FACT_REQUIRED);
            * = usage.elementsMut();
            return;
        }
        const parameters = _.host.sigParams(signature);
        const _parameter_opt = findParameter(parameters, index); if (_parameter_opt == null) return;
        const parameter = _parameter_opt.?;
        let subject_opt: Subject? = null;
        if (parameter.hasDeclaration()) {
            subject_opt = _.findParameterSubject(parameter.decl_file, parameter.decl_param, parameter.ty);
        }
        if (subject_opt == null) { _.addArm(usage, parameter.ty); return; }
        const subject = subject_opt.?;
        const number_facts: u16 = FACT_NUMBER | FACT_INT32;
        const known_here: u16 = usage.facts.bits & number_facts;
        _.addUsesOfSubject(walk, subject, usage);
        if (!usage.facts.containsBits(FACT_NUMBER_AT_EVERY_VALUE)) {
            usage.facts.bits = (usage.facts.bits & ~number_facts) | known_here;
        }
    }
    fn isLoopHelper(signature: SigId): bool {
        const _decl_opt = _.host.sigDecl(signature); if (_decl_opt == null) return false; const decl = _decl_opt.?;
        return _.readsIteratorFirst(decl.function);
    }
    fn readsIteratorFirst(function: FnId): bool {
        const statements: IdRange = switch (_.hir_file.fnAt(function).body) { .Block s => s, else => return false, };
        if (statements.isEmpty()) return false;
        const first_stmt = _.hir_file.idAt(statements, 0);
        const decls: IdRange = switch (_.hir_file.stmtAt(first_stmt).kind) { .Var d => d, else => return false, };
        if (decls.isEmpty()) return false;
        const _init_e_opt = idSome(_.hir_file.varDeclAt(decls.at(0)).init_expr); if (_init_e_opt == null) return false;
        const init_e = _init_e_opt.?;
        const left: ExprId = switch (_.hir_file.exprAt(init_e).kind) {
            .Binary b => if (b.op == BinOp.Or) b.left else return false,
            else => return false,
        };
        const read: ExprId = switch (_.hir_file.exprAt(left).kind) {
            .Binary b => if (b.op == BinOp.And) b.right else return false,
            else => return false,
        };
        const _mk1_opt = _.hir_file.memberKey(read); if (_mk1_opt == null) return false; const mk1 = _mk1_opt.?;
        const key: ExprId = switch (mk1.key) { .Computed k => k, else => return false, };
        const _mk2_opt = _.hir_file.memberKey(key); if (_mk2_opt == null) return false; const mk2 = _mk2_opt.?;
        const name: Atom = switch (mk2.key) { .Name n => n, else => return false, };
        const fparams = _.hir_file.fnAt(function).params;
        if (fparams.isEmpty()) return false;
        const param_pat = _.hir_file.paramAt(fparams.at(0)).pat;
        const param_atom: Atom = switch (_.hir_file.patAt(param_pat).kind) { .Ident a => a, else => return false, };
        const list_atom: Atom = switch (_.hir_file.exprAt(mk1.object).kind) { .Ident a => a, else => return false, };
        const holder_atom: Atom = switch (_.hir_file.exprAt(mk2.object).kind) { .Ident a => a, else => return false, };
        const holder_bytes = _.host.atomBytes(holder_atom);
        const name_bytes = _.host.atomBytes(name);
        const is_iterator = std.mem.eql(u8, holder_bytes, "Symbol")
            && std.mem.eql(u8, name_bytes, "iterator");
        return list_atom == param_atom && is_iterator;
    }
    fn addUsesOfReceiver(*_, walk: *Walk, signature: SigId, usage: *Usage) {
        if (decl := _.host.sigDecl(signature)) {
            if (subject := _.findThisSubject(decl.file, decl.function)) { _.addUsesOfSubject(walk, subject, usage); }
        }
    }
    fn findCallWithReceiver(*_, call: ExprId): CallWithReceiver? {
        const site: CallId = switch (_.hir_file.exprAt(call).kind) { .Call s => s, else => return null, };
        const _mk_opt = _.hir_file.memberKey(_.hir_file.callAt(site).callee); if (_mk_opt == null) return null;
        const mk = _mk_opt.?;
        const name: Atom = switch (mk.key) { .Name n => n, else => return null, };
        const _fn_ty_opt = _.expressionType(mk.object).ok; if (_fn_ty_opt == null) return null; const fn_ty = _fn_ty_opt.?;
        const sigs = _.host.signatures(fn_ty, SignatureKind.Call);
        if (sigs.len != 1) return null;
        const _method_opt = _.host.getPropertyOfType(fn_ty, name); if (_method_opt == null) return null;
        const method = _method_opt.?;
        if (_.isFunctionMethod(method, ATOM_CALL)) {
            return CallWithReceiver{ signature: sigs[0], takes_argument_list: false };
        }
        if (_.isFunctionMethod(method, ATOM_APPLY)) {
            return CallWithReceiver{ signature: sigs[0], takes_argument_list: true };
        }
        return null;
    }
    fn isFunctionMethod(*_, method: Prop, name: Atom): bool {
        const ifaces: [2]Atom = [ATOM_CALLABLE_FUNCTION, ATOM_FUNCTION];
        let empty: [0]TypeId = undefined;
        for (iface of ifaces) {
            const functions = _.host.globalRef(iface, empty[0..0]);
            if (declared := _.host.getPropertyOfType(functions, name)) {
                if (declared.source.eql(method.source)) return true;
            }
        }
        return false;
    }
    // Queries Part 4: Type Reconstruction, Class/Member Matching, Object Synth
    fn typeOfUsage(*_, usage: *const Usage): TypeId {
        if (_.host.isStackLow()) return TYPE_ID_ANY;
        let parts = usage.arms.list.cloneShallow();
        _.dropArmsThatOthersHaveGrownFrom(&parts);
        if (usage.facts.containsBits(FACT_NUMBER)) { parts.push(_.numberType(usage.facts)); }
        if (usage.facts.containsBits(FACT_STRING)) { parts.push(TYPE_ID_STRING); }
        if (usage.facts.containsBits(FACT_FUNCTION)) {
            let empty: [0]TypeId = undefined;
            parts.push(_.host.globalRef(ATOM_FUNCTION, empty[0..0]));
        } else if (!usage.facts.containsBits(FACT_INCOMPLETE)) { _.addObjectParts(usage, &parts); }
        if (parts.isEmpty()) return TYPE_ID_ANY;
        if (parts.len == 1) return parts.get(0).?;
        return _.host.unionTypes(parts.slice());
    }
    fn dropArmsThatOthersHaveGrownFrom(arms: *VecBuf<TypeId>) {
        if (arms.len <= ARMS_FEW_LIMIT) return;
        let grown_from = VecBuf<TypeId>{};
        for (arm of arms.slice()) {
            let cur = arm;
            while (growth := _.host.growthOf(cur)) {
                if (_.host.hasNamedUnions(growth.origin)) break;
                if (!vecPushUniqueU32(&grown_from, growth.origin)) break;
                cur = growth.origin;
            }
        }
        let write: usize = 0;
        let read: usize = 0;
        while (read < arms.len) : (read += 1) {
            const cur = arms.get(read).?;
            if (!vecContainsU32(grown_from, cur)) { arms.set(write, cur); write += 1; }
        }
        arms.truncate(write);
    }
    fn typeOfPart(*_, part: RcUsage): TypeId {
        const pu = part.get();
        if (pu.members.isEmpty() && pu.elements == null) { return _.typeOfUsage(pu); }
        const ptr_key = part.addrKey();
        for (e of _.memo.types_of_parts.slice()) { if (e.key == ptr_key) return e.ty; }
        const not_kept_before = _.countAnswersNotKept();
        const cut_before = _.host.times_cut_short;
        const ty = _.typeOfUsage(pu);
        if (not_kept_before == _.countAnswersNotKept() && cut_before == _.host.times_cut_short) {
            _.memo.types_of_parts.push(PartTypeEntry{ key: ptr_key, usage: part.clone(), ty: ty });
        }
        return ty;
    }
    fn numberType(facts: Facts): TypeId {
        if (int32_sym := _.host.int32_alias_sym) {
            if (facts.intersectsBits(FACT_INT32 | FACT_KEY) && !facts.containsBits(FACT_UINT32_STORED)) {
                return _.host.declaredType(int32_sym);
            }
        }
        return TYPE_ID_NUMBER;
    }
    fn addObjectParts(*_, usage: *const Usage, parts: *VecBuf<TypeId>) {
        const has_elements = usage.elements != null;
        if (usage.facts.containsBits(FACT_OBJECT) && !has_elements) { parts.push(TYPE_ID_OBJECT); return; }
        const stores_object = usage.facts.containsBits(FACT_OBJECT_LITERAL_STORED);
        if (usage.members.isEmpty() && (!has_elements || stores_object)) { return; }
        const element_type: TypeId = if (elems := usage.elements) _.typeOfPart(elems) else TYPE_ID_ANY;
        const array = _.host.arrayOf(element_type);
        const can_be_array = !stores_object && _.hasEveryMemberBesideElements(array, usage);
        const can_be_string = !stores_object
            && !usage.hasStoredPart()
            && (element_type == TYPE_ID_ANY || element_type == TYPE_ID_STRING)
            && _.hasEveryMemberBesideElements(TYPE_ID_STRING, usage);
        const any_array = _.host.arrayOf(TYPE_ID_ANY);
        if (can_be_array) {
            let at_opt: usize? = null;
            let i: usize = 0;
            while (i < parts.len) : (i += 1) {
                if (parts.get(i).? == any_array) { at_opt = i; break; }
            }
            if (at := at_opt) {
                parts.set(at, array);
                if (can_be_string && has_elements && !vecContainsU32(parts.*, TYPE_ID_STRING)) {
                    parts.push(TYPE_ID_STRING);
                }
                return;
            }
        }
        let fitting = VecBuf<TypeId>{};
        if (can_be_array && has_elements) fitting.push(array);
        if (can_be_string && has_elements) fitting.push(TYPE_ID_STRING);
        let is_decided = false;
        for (part of parts.slice()) {
            if (vecContainsU32(fitting, part) || _.host.isArray(part)) { is_decided = true; break; }
        }
        let empty: [0]TypeId = undefined;
        const function_ty = _.host.globalRef(ATOM_FUNCTION, empty[0..0]);
        const can_be_function = usage.members.anyCalled() && _.hasEveryMember(function_ty, &usage.members);
        const can_be_builtin = can_be_array || can_be_string || can_be_function;
        if (fitting.isEmpty()) {
            if (can_be_builtin) {
                let has_non_nullish = false;
                for (part of parts.slice()) {
                    if (!_.host.isNullish(part)) { has_non_nullish = true; break; }
                }
                const is_fn_at_times = can_be_function && !can_be_array && !can_be_string && has_non_nullish;
                if (is_fn_at_times) {
                    const known_parts = parts.cloneShallow();
                    let any_has_all = false;
                    for (kp of known_parts.slice()) {
                        if (_.hasEveryMember(kp, &usage.members)) { any_has_all = true; break; }
                    }
                    if (!any_has_all) parts.push(function_ty);
                }
            } else {
                const known_parts = parts.cloneShallow();
                let any_has_all = false;
                for (kp of known_parts.slice()) {
                    if (_.hasEveryMember(kp, &usage.members)) { any_has_all = true; break; }
                }
                if (!any_has_all) {
                    if (instance := _.findClassWithEveryMember(&usage.members)) {
                        parts.push(instance);
                    } else { parts.push(_.objectTypeOf(&usage.members)); }
                }
            }
        } else if (fitting.len == 1) {
            parts.push(fitting.get(0).?);
        } else if (!is_decided) { for (f of fitting.slice()) parts.push(f); }
    }
    fn ensureMembersOfClasses(*_) {
        if (_.memo.has_members_of_classes) return;
        _.memo.members_of_classes = _.collectMembersOfClasses();
        _.memo.has_members_of_classes = true;
    }
    fn collectMembersOfClasses(*_): MembersOfClasses {
        let classes = MembersOfClasses{};
        let properties = VecBuf<AtomClassPair>{};
        let ci: usize = 0;
        while (ci < _.hir_file.classes.len) : (ci += 1) {
            const cls_id: ClassId = ci as u32;
            const declared = ClassDeclaration{ Class: ClassRef{ file: _.file, cls: cls_id } };
            const members_range = _.hir_file.classAt(cls_id).members;
            let mi: usize = 0;
            const mcnt = members_range.count();
            while (mi < mcnt) : (mi += 1) {
                const mnode = _.hir_file.classMemberAt(members_range.at(mi));
                const name: Atom = switch (mnode.key) { .Name n => n, else => continue, };
                if ((mnode.flags & FLAG_STATIC) != 0) continue;
                switch (mnode.kind) {
                    .Method => classes.addToPrototype(name, declared, true),
                    .Getter => classes.addToPrototype(name, declared, false),
                    .Setter => classes.addToPrototype(name, declared, false),
                    .Property => properties.push(AtomClassPair{ name: name, cls: declared }),
                    else => {},
                }
            }
        }
        let constructors_of_methods = VecBuf<FnConstructorsEntry>{};
        if (_.bound_file.runtime_computed) {
            for (store of _.store_idx.allBindingStores()) {
                const kind: ObjectMemberKind = switch (store.kind) { .Prototype k => k, else => continue, };
                let function_opt: FnId? = null;
                switch (_.bound_file.bindingInitializer(&_.hir_file, store.symbol)) {
                    .Function f => function_opt = f,
                    .Expression val => switch (_.hir_file.exprAt(val).kind) {
                        .Fn f => function_opt = f,
                        else => {},
                    },
                    .Class cls_id => {
                        const declared = ClassDeclaration{ Class: ClassRef{ file: _.file, cls: cls_id } };
                        properties.push(AtomClassPair{ name: store.name, cls: declared });
                        continue;
                    },
                    .None => {},
                }
                const _function_opt = function_opt; if (_function_opt == null) continue; const function = _function_opt.?;
                if (_.bound_file.isStableBesideEvals(store.symbol)) {
                    const declared = ClassDeclaration{ Function: FunctionRef{ file: _.file, function: function } };
                    const is_method = kind == ObjectMemberKind.Method;
                    classes.addToPrototype(store.name, declared, is_method);
                    if (method := _.findStoredFunction(store.value)) {
                        let added = false;
                        let k: usize = 0;
                        while (k < constructors_of_methods.len) : (k += 1) {
                            const p = constructors_of_methods.getPtr(k).?;
                            if (unsafe { p.method == method }) {
                                const last_fn = unsafe { p.constructors.last() };
                                if (last_fn == null || last_fn.? != function) {
                                    unsafe { p.constructors.push(function); }
                                }
                                added = true;
                                break;
                            }
                        }
                        if (!added) {
                            let v = VecBuf<FnId>{};
                            v.push(function);
                            constructors_of_methods.push(FnConstructorsEntry{ method: method, constructors: v });
                        }
                    }
                }
            }
        }
        if (classes.by_name.isEmpty()) return classes;
        for (pair of properties.slice()) { classes.addToInstances(pair.name, pair.cls); }
        for (store of _.store_idx.allThisStores()) {
            switch (store.owner) {
                .Instance cls_id => {
                    const declared = ClassDeclaration{ Class: ClassRef{ file: _.file, cls: cls_id } };
                    classes.addToInstances(store.name, declared);
                },
                .Function function => {
                    let found_ctors = false;
                    for (entry of constructors_of_methods.slice()) {
                        if (entry.method == function) {
                            for (ctor of entry.constructors.slice()) {
                                const declared = ClassDeclaration{ Function: FunctionRef{ file: _.file, function: ctor } };
                                classes.addToInstances(store.name, declared);
                            }
                            found_ctors = true;
                            break;
                        }
                    }
                    if (!found_ctors) {
                        const declared = ClassDeclaration{ Function: FunctionRef{ file: _.file, function: function } };
                        classes.addToInstances(store.name, declared);
                    }
                },
                .Static => {},
            }
        }
        let bi: usize = 0;
        while (bi < classes.by_name.len) : (bi += 1) {
            unsafe { classes.by_name.getPtr(bi).?.classes.sortAndDedup(); }
        }
        return classes;
    }
    fn isNameOfBuiltin(*_, name: Atom, listed: *ClassesWithMember!): bool {
        if (known := unsafe { listed.is_builtin_name }) return known;
        const array = _.host.arrayOf(TYPE_ID_ANY);
        let types = VecBuf<TypeId>{};
        types.push(array);
        types.push(TYPE_ID_STRING);
        types.push(TYPE_ID_NUMBER);
        const any2: [2]TypeId = [TYPE_ID_ANY, TYPE_ID_ANY];
        types.push(_.host.globalRef(ATOM_OBJECT, any2[0..0]));
        types.push(_.host.globalRef(ATOM_FUNCTION, any2[0..0]));
        types.push(_.host.globalRef(ATOM_MAP, any2[0..2]));
        types.push(_.host.globalRef(ATOM_SET, any2[0..1]));
        types.push(_.host.globalRef(ATOM_WEAK_MAP, any2[0..2]));
        types.push(_.host.globalRef(ATOM_PROMISE, any2[0..1]));
        types.push(_.host.globalRef(ATOM_REGEXP, any2[0..0]));
        types.push(_.host.globalRef(ATOM_ERROR, any2[0..0]));
        let is_builtin = false;
        for (it of types.slice()) {
            if (_.host.getPropertyOfType(it, name) != null) { is_builtin = true; break; }
        }
        unsafe { listed.is_builtin_name = is_builtin; }
        return is_builtin;
    }
    fn baseInFile(cls: ClassDeclaration): BaseClass {
        const cref: ClassRef = switch (cls) { .Class c => c, .Function => return BaseClass.None, };
        const _heritage_opt = idSome(_.hir_file.classAt(cref.cls).extends_expr);
        if (_heritage_opt == null) return BaseClass.None;
        const heritage = _heritage_opt.?;
        const is_ident = switch (_.hir_file.exprAt(heritage).kind) { .Ident => true, else => false, };
        if (!is_ident) return BaseClass.Elsewhere;
        return switch (_.bound_file.binding(heritage)) {
            .Symbol sym => switch (_.bound_file.bindingInitializer(&_.hir_file, sym)) {
                .Class c => BaseClass{ InFile: ClassDeclaration{ Class: ClassRef{ file: cref.file, cls: c } } },
                .Expression val => switch (_.hir_file.exprAt(val).kind) {
                    .Class c => BaseClass{ InFile: ClassDeclaration{ Class: ClassRef{ file: cref.file, cls: c } } },
                    else => BaseClass.Elsewhere,
                },
                else => BaseClass.Elsewhere,
            },
            else => BaseClass.Elsewhere,
        };
    }
    fn extendsInFile(below: ClassDeclaration, above: ClassDeclaration): bool {
        let current = below;
        let step: usize = 0;
        while (step < _.hir_file.classes.len) : (step += 1) {
            switch (_.baseInFile(current)) {
                .InFile base => { if (base.eql(above)) return true; current = base; },
                .None => return false,
                .Elsewhere => return false,
            }
        }
        return false;
    }
    fn mayHaveEveryMember(*_, cls: ClassDeclaration, members: *const Members): bool {
        let chain = VecBuf<ClassDeclaration>{};
        chain.push(cls);
        let ends_in_file = false;
        while (true) {
            const top = chain.last().?;
            switch (_.baseInFile(top)) {
                .None => { ends_in_file = true; break; },
                .InFile above => {
                    if (chain.len <= _.hir_file.classes.len) {
                        chain.push(above);
                    } else { ends_in_file = false; break; }
                },
                .Elsewhere => { ends_in_file = false; break; },
            }
        }
        const ordered = members.inOrder();
        let empty: [0]TypeId = undefined;
        const object_ty = _.host.globalRef(ATOM_OBJECT, empty[0..0]);
        for (mptr of ordered.slice()) {
            const member = unsafe { mptr.* };
            let is_declared = false;
            if (listed := _.memo.members_of_classes.getClasses(member.name)) {
                for (c of chain.slice()) {
                    if (unsafe { listed.mayBeDeclaredBy(c, member) }) { is_declared = true; break; }
                }
            }
            if (!is_declared && ends_in_file && _.host.getPropertyOfType(object_ty, member.name) == null) {
                return false;
            }
        }
        return true;
    }
    fn ensureLiteralsByName(*_) {
        if (_.memo.members_of_classes.literals_computed) return;
        let pi: usize = 0;
        while (pi < _.hir_file.props.len) : (pi += 1) {
            const prop_id: PropId = pi as u32;
            const literal = _.bound_file.propOwner(prop_id);
            if (idIsNone(literal)) continue;
            const is_obj = switch (_.hir_file.exprAt(literal).kind) { .Object => true, else => false, };
            if (!is_obj) continue;
            const name: Atom = switch (_.hir_file.propAt(prop_id).key) { .Name n => n, else => continue, };
            if (listed := _.memo.members_of_classes.getClasses(name)) {
                if (!unsafe { listed.on_prototype.isEmpty() }) { _.memo.members_of_classes.pushLiteral(name, literal); }
            }
        }
        _.memo.members_of_classes.literals_computed = true;
    }
    fn findClassWithEveryMember(*_, members: *const Members): TypeId? {
        if (!_.arePositionsOnlyExpected(_.file)) return null;
        _.ensureMembersOfClasses();
        if (_.memo.members_of_classes.by_name.isEmpty()) return null;
        let has_rarest = false;
        let rarest: Atom = 0;
        let rarest_count: usize = std.math.maxInt(usize);
        const ordered = members.inOrder();
        for (mptr of ordered.slice()) {
            const member = unsafe { mptr.* };
            if (listed := _.memo.members_of_classes.getClasses(member.name)) {
                if (!unsafe { listed.on_prototype.isEmpty() }) {
                    const cnt = unsafe { listed.count() };
                    if ((!has_rarest || cnt < rarest_count) && !_.isNameOfBuiltin(member.name, listed)) {
                        has_rarest = true;
                        rarest = member.name;
                        rarest_count = cnt;
                    }
                }
            }
        }
        if (!has_rarest) return null;
        const _fewest_opt = _.memo.members_of_classes.getClasses(rarest); if (_fewest_opt == null) return null;
        const fewest = _fewest_opt.?;
        let all_candidates = VecBuf<ClassDeclaration>{};
        for (entry of unsafe { fewest.on_prototype.slice() }) { all_candidates.push(entry.cls); }
        for (cls of unsafe { fewest.in_instances.slice() }) {
            if (unsafe { fewest.findOnPrototype(cls) == null }) { all_candidates.push(cls); }
        }
        let candidates = VecBuf<ClassDeclaration>{};
        let tops: usize = 0;
        for (cls of all_candidates.slice()) {
            if (!_.mayHaveEveryMember(cls, members)) continue;
            candidates.push(cls);
            const is_top = switch (_.baseInFile(cls)) { .None => true, else => false };
            if (is_top) tops += 1;
            if (tops > 1) return null;
        }
        if (candidates.isEmpty()) return null;
        // Sort candidates by sortKey.
        let cs = candidates.sliceMut();
        if (cs.len >= 2) {
            let i: usize = 1;
            while (i < cs.len) : (i += 1) {
                const cur = cs[i];
                const ck = cur.sortKey();
                let j = i;
                while (j > 0 && cs[j - 1].sortKey() > ck) : (j -= 1) { cs[j] = cs[j - 1]; }
                cs[j] = cur;
            }
        }
        _.ensureLiteralsByName();
        if (lits := _.memo.members_of_classes.getLiterals(rarest)) {
            for (literal of lits) {
                switch (_.hir_file.exprAt(literal).kind) {
                    .Object props => {
                        let has_all = true;
                        for (mptr of ordered.slice()) {
                            const mname = unsafe { mptr.name };
                            let found_key = false;
                            let pi: usize = 0;
                            const pcnt = props.count();
                            while (pi < pcnt) : (pi += 1) {
                                if (_.hir_file.propAt(props.at(pi)).key.eql(PropKey{ Name: mname })) {
                                    found_key = true;
                                    break;
                                }
                            }
                            if (!found_key) { has_all = false; break; }
                        }
                        if (has_all) return null;
                    },
                    else => {},
                }
            }
        }
        let has_topmost = false;
        let topmost_cls = ClassDeclaration{ Class: ClassRef{} };
        let topmost_ty: TypeId = TYPE_ID_ANY;
        for (cls of candidates.slice()) {
            const inst_opt: TypeId? = switch (cls) {
                .Class c => if (sym := idSome(_.bound_file.classSymbol(c.cls))) _.host.declaredType(sym) else null,
                .Function f => _.host.declaredType(f.function + 10000),
            };
            const _instance_opt = inst_opt; if (_instance_opt == null) continue; const instance = _instance_opt.?;
            if (!_.hasEveryMember(instance, members)) continue;
            if (!has_topmost) {
                has_topmost = true;
                topmost_cls = cls;
                topmost_ty = instance;
            } else if (topmost_ty == instance || _.extendsInFile(cls, topmost_cls)) {
                // keep topmost
            } else if (_.extendsInFile(topmost_cls, cls)) {
                topmost_cls = cls;
                topmost_ty = instance;
            } else { return null; }
        }
        if (has_topmost) return topmost_ty;
        return null;
    }
    fn hasEveryMember(*_, receiver: TypeId, members: *const Members): bool {
        return switch (members.*) {
            .Few list => {
                for (m of list.slice()) { if (!_.hasMember(receiver, m, false)) return false; }
                return true;
            },
            .Many many => _.hasAllOfMany(receiver, many.by_name),
        };
    }
    fn hasEveryMemberBesideElements(*_, receiver: TypeId, usage: *const Usage): bool {
        if (usage.elements != null) {
            switch (usage.members) {
                .Few list => {
                    for (m of list.slice()) { if (!_.hasMember(receiver, m, true)) return false; }
                    return true;
                },
                .Many => {},
            }
        }
        return _.hasEveryMember(receiver, &usage.members);
    }
    fn hasMember(receiver: TypeId, member: Member, methods_may_be_read: bool): bool {
        const _prop_opt = _.host.getPropertyOfType(receiver, member.name); if (_prop_opt == null) return false;
        const prop = _prop_opt.?;
        const is_method = (prop.flags & PROP_FLAG_METHOD) != 0;
        return is_method == member.isCalled() || (is_method && methods_may_be_read);
    }
    fn hasAllOfMany(*_, receiver: TypeId, members: RcMembersByName): bool {
        const val = unsafe { members.cell.?.value };
        const without_bit: RcMembersByName = switch (val) {
            .One o => return _.hasMember(receiver, o.member, false),
            .Both b => b.without_bit,
        };
        const with_bit: RcMembersByName = switch (val) { .One => return false, .Both b => b.with_bit, };
        const mkey = members.addrKey();
        for (e of _.memo.members_found.slice()) {
            if (e.receiver == receiver && e.members_key == mkey) return e.has_all;
        }
        const not_kept_before = _.countAnswersNotKept();
        const cut_before = _.host.times_cut_short;
        const has_all = _.hasAllOfMany(receiver, without_bit) && _.hasAllOfMany(receiver, with_bit);
        if (not_kept_before == _.countAnswersNotKept() && cut_before == _.host.times_cut_short) {
            _.memo.members_found.push(MembersFoundEntry{
                receiver: receiver,
                members_key: mkey,
                members: members.clone(),
                has_all: has_all,
            });
        }
        return has_all;
    }
    fn objectTypeOf(*_, members: *const Members): TypeId {
        const ordered = members.inOrder();
        let items = VecBuf<SortPropItem>{};
        items.reserve(ordered.len);
        for (mptr of ordered.slice()) {
            const member = unsafe { mptr.* };
            let flags: u16 = if (member.usage.get().facts.containsBits(FACT_REQUIRED))
                PROP_FLAG_NONE
            else
                PROP_FLAG_OPTIONAL;
            if (member.isCalled()) { flags |= PROP_FLAG_METHOD; }
            const prop = Prop{
                name: member.name,
                flags: flags,
                source: PropSource{ Type: _.typeOfPart(member.usage) },
                mapper: MAPPER_IDENTITY,
                name_type: TYPE_ID_UNRESOLVED,
            };
            const key_bytes = _.host.atomBytes(prop.name);
            items.push(SortPropItem{ first_bytes: firstBytesOf(key_bytes), prop: prop });
        }
        // Sort by (first_bytes, full atom bytes).
        let s = items.sliceMut();
        if (s.len >= 2) {
            let i: usize = 1;
            while (i < s.len) : (i += 1) {
                const cur = s[i];
                let j = i;
                while (j > 0 && propItemGreater(&_.host, s[j - 1], cur)) : (j -= 1) { s[j] = s[j - 1]; }
                s[j] = cur;
            }
        }
        let props = VecBuf<Prop>{};
        props.reserve(items.len);
        for (it of items.slice()) { props.push(it.prop); }
        return _.host.synthObject(props);
    }
}
// Supporting Helper Structs & Functions
pub struct ArgTypeOutcome { ty: TypeId, others_may_call: bool, }
pub struct LiteralListedEntry { contents: ContentsOfLiteral, index: usize, }
pub struct AtomClassPair { name: Atom, cls: ClassDeclaration, }
pub struct FnConstructorsEntry { method: FnId, constructors: VecBuf<FnId>, }
pub struct SortPropItem { first_bytes: u64, prop: Prop, }
pub fn propItemGreater(host: *const CheckerHost, a: SortPropItem, b: SortPropItem): bool {
    if (a.first_bytes != b.first_bytes) return a.first_bytes > b.first_bytes;
    const ba = host.atomBytes(a.prop.name);
    const bb = host.atomBytes(b.prop.name);
    return std.mem.order(u8, ba, bb) == .gt;
}
pub fn isListedInLayoutName(bytes: []const u8): bool {
    if (bytes.len == 0) return false;
    if (std.mem.eql(u8, bytes, "__proto__")) return false;
    if (std.mem.eql(u8, bytes, "Infinity")) return false;
    if (std.mem.eql(u8, bytes, "NaN")) return false;
    const first = bytes[0];
    return (first >= 'a' && first <= 'z')
        || (first >= 'A' && first <= 'Z')
        || first == '_'
        || first == '$';
}
// Standalone Unit Test Suite (Mirrors Rust `mod tests` L5770 - L6224)
pub fn usageMemberNames(usage: *const Usage): VecBuf<Atom> {
    const ordered = usage.members.inOrder();
    let out = VecBuf<Atom>{};
    out.reserve(ordered.len);
    for (mptr of ordered.slice()) {
        out.push(unsafe { mptr.name });
    }
    return out;
}
pub fn testReferencesToOneSubject(): bool {
    const refs: [4]SymbolExprPair = [
        SymbolExprPair{ symbol: 1, expr: 4 },
        SymbolExprPair{ symbol: 3, expr: 2 },
        SymbolExprPair{ symbol: 3, expr: 9 },
        SymbolExprPair{ symbol: 7, expr: 1 },
    ];
    const found = referencesToSymbol(refs[0..4], 3);
    if (found.len != 2 || found[0].expr != 2 || found[1].expr != 9) return false;
    if (referencesToSymbol(refs[0..4], 2).len != 0) return false;
    if (referencesToSymbol(refs[0..4], 8).len != 0) return false;
    return true;
}
pub fn testOnlyEarlierSubjectTaints(): bool {
    let subjects = SubjectStack{};
    const outer = subjects.enter();
    const inner1 = subjects.enter();
    subjects.revisit(inner1.depth);
    if (subjects.leave(inner1)) return false;
    const inner2 = subjects.enter();
    const innermost = subjects.enter();
    subjects.revisit(outer.depth);
    if (!subjects.leave(innermost)) return false;
    if (!subjects.leave(inner2)) return false;
    if (subjects.leave(outer)) return false;
    return subjects.depth == 0;
}
pub fn testLaterSubjectDoesNotInheritRevisit(): bool {
    let subjects = SubjectStack{};
    const outer = subjects.enter();
    const middle = subjects.enter();
    subjects.revisit(outer.depth);
    const clean = subjects.enter();
    if (subjects.leave(clean)) return false;
    if (!subjects.leave(middle)) return false;
    if (subjects.leave(outer)) return false;
    return true;
}
pub fn testWalkEndsWithBudget(): bool {
    let walk = Walk.create(2);
    if (!walk.enterNode()) { walk.release(); return false; }
    if (walk.isOutOfBudget()) { walk.release(); return false; }
    if (!walk.enterNode()) { walk.release(); return false; }
    if (!walk.isOutOfBudget()) { walk.release(); return false; }
    const ok = !walk.enterNode();
    walk.release();
    return ok;
}
pub fn testMergeKeepsOrderOfFirstUse(): bool {
    let usage = Usage{};
    unsafe { usage.memberMut(ATOM_LENGTH).facts.orBits(FACT_NUMBER); }
    let other = Usage{};
    unsafe {
        other.memberMut(ATOM_CALL).facts.orBits(FACT_FUNCTION);
        other.memberMut(ATOM_LENGTH).facts.orBits(FACT_REQUIRED);
        other.elementsMut().addArm(TYPE_ID_STRING);
    }
    let walk = Walk.create(16);
    usage.merge(&walk, &other);
    walk.release();
    const names = usageMemberNames(&usage);
    const ok_names = names.len == 2 && names.get(0).? == ATOM_LENGTH && names.get(1).? == ATOM_CALL;
    const ordered = usage.members.inOrder();
    const ok_facts = ordered.len == 2
        && unsafe { ordered.get(0).?.usage.get().facts.bits == (FACT_NUMBER | FACT_REQUIRED) };
    const elem_arms = unsafe { usage.elementsMut().arms.list.slice() };
    const ok_elem = elem_arms.len == 1 && elem_arms[0] == TYPE_ID_STRING;
    usage.release();
    other.release();
    return ok_names && ok_facts && ok_elem;
}
pub fn testLongListsMergeAsShortOnesDo(): bool {
    let usage = Usage{};
    let other = Usage{};
    let idx: u32 = 0;
    while (idx < 40) : (idx += 1) {
        unsafe {
            usage.memberMut(idx).facts.orBits(FACT_NUMBER);
            other.memberMut(60 - idx).facts.orBits(FACT_REQUIRED);
        }
    }
    let walk = Walk.create(1000);
    usage.merge(&walk, &other);
    walk.release();
    const names = usageMemberNames(&usage);
    let ok = names.len == 61;
    if (ok) {
        let i: u32 = 0;
        while (i < 40) : (i += 1) { if (names.get(i as usize).? != i) ok = false; }
        let k: u32 = 0;
        while (k <= 20) : (k += 1) { if (names.get((40 + k) as usize).? != 60 - k) ok = false; }
    }
    usage.release();
    other.release();
    return ok;
}
pub fn testFirstBytesOrder(): bool {
    const samples: [10][]const u8 = [
        "",
        "\x00",
        "a",
        "a\x00",
        "a\x00b",
        "ab",
        "abcdefgh",
        "abcdefgh\x00",
        "abcdefghi",
        "b",
    ];
    let i: usize = 1;
    while (i < samples.len) : (i += 1) { if (firstBytesOf(samples[i - 1]) > firstBytesOf(samples[i])) return false; }
    if (!(firstBytesOf("a") < firstBytesOf("ab"))) return false;
    if (!(firstBytesOf("f10") < firstBytesOf("f2"))) return false;
    return true;
}
pub fn testMergeStopsWithoutBudget(): bool {
    let other = Usage{};
    * = other.memberMut(ATOM_LENGTH);
    * = other.memberMut(ATOM_CALL);
    let usage = Usage{};
    let walk = Walk.create(2);
    usage.merge(&walk, &other);
    walk.release();
    const names = usageMemberNames(&usage);
    const ok1 = names.len == 2 && names.get(0).? == ATOM_LENGTH && names.get(1).? == ATOM_CALL;
    let walk0 = Walk.create(0);
    let untouched = Usage{};
    untouched.merge(&walk0, &other);
    walk0.release();
    const ok2 = untouched.members.isEmpty();
    usage.release();
    other.release();
    untouched.release();
    return ok1 && ok2;
}
pub fn testInAndCommaRightSide(): bool {
    const whole: ExprId = 1;
    const other: ExprId = 2;
    const in_l = switch (findUseAsBinaryOperand(BinOp.In, whole, Side.Left, other)) { .Nothing => true, else => false, };
    const in_r = switch (findUseAsBinaryOperand(BinOp.In, whole, Side.Right, other)) {
        .Object o => o.presence == Presence.Required,
        else => false,
    };
    const comma_l = switch (findUseAsBinaryOperand(BinOp.Comma, whole, Side.Left, other)) {
        .Nothing => true,
        else => false,
    };
    const comma_r = switch (findUseAsBinaryOperand(BinOp.Comma, whole, Side.Right, other)) {
        .PassedOn e => e == whole,
        else => false,
    };
    return in_l && in_r && comma_l && comma_r;
}
pub fn testInt32Values(): bool {
    const good: [5]f64 = [0.0, -1.0, 7.0, 2147483647.0, -2147483648.0];
    for (v of good) { if (!isInt32Value(v)) return false; }
    const bad: [6]f64 = [0.5, -0.0, 2147483648.0, -2147483649.0, std.math.nan(f64), std.math.inf(f64)];
    for (v of bad) { if (isInt32Value(v)) return false; }
    return true;
}
pub fn testUnsignedShiftAndSumLeaveInt32(): bool {
    const yes_ops: [5]BinOp = [BinOp.Shl, BinOp.Shr, BinOp.BitAnd, BinOp.BitOr, BinOp.BitXor];
    for (op of yes_ops) { if (!yieldsInt32(op)) return false; }
    const no_ops: [5]BinOp = [BinOp.UShr, BinOp.Add, BinOp.Sub, BinOp.Mul, BinOp.Rem];
    for (op of no_ops) { if (yieldsInt32(op)) return false; }
    return true;
}
pub fn testStoredPartIsElementOrMember(): bool {
    let usage = Usage{};
    * = usage.memberMut(ATOM_LENGTH);
    if (usage.hasStoredPart()) { usage.release(); return false; }
    usage.facts.orBits(FACT_STORED);
    if (usage.hasStoredPart()) { usage.release(); return false; }
    unsafe { usage.elementsMut().facts.orBits(FACT_STORED); }
    const ok = usage.hasStoredPart();
    usage.release();
    return ok;
}
pub fn runAllSelfTests(): bool {
    return testReferencesToOneSubject()
        && testOnlyEarlierSubjectTaints()
        && testLaterSubjectDoesNotInheritRevisit()
        && testWalkEndsWithBudget()
        && testMergeKeepsOrderOfFirstUse()
        && testLongListsMergeAsShortOnesDo()
        && testFirstBytesOrder()
        && testMergeStopsWithoutBudget()
        && testInAndCommaRightSide()
        && testInt32Values()
        && testUnsignedShiftAndSumLeaveInt32()
        && testStoredPartIsElementOrMember();
}
