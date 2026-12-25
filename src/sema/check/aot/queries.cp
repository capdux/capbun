// Source: bun-v1.5.0 src/sema/check/aot/queries.rs | Eco: standalone
//! AOT type-checker query engine: memoization, kept answers, stack/work-trap guards,
//! contextual/JSX/member/call/signature queries, class hierarchy walks, and growth detection.
pub const MAX_RELATION_ENTRIES: i32 = 20_000;
pub const WORK_TRAP_DISARMED: u32 = 0;
pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const TYPE_ID_ANY: u32 = 1;
pub const TYPE_ID_NEVER: u32 = 2;
pub const TYPE_ID_UNKNOWN: u32 = 3;
pub const TYPE_ID_UNRESOLVED: u32 = 0xFFFF_FFFE;
pub const TF_INSTANTIABLE: u64 = 1 << 0;
pub const TF_PRIMITIVE: u64 = 1 << 1;
pub const TF_OBJECT: u64 = 1 << 2;
pub const TF_NULLABLE: u64 = 1 << 3;
pub const TF_STRING_LIKE: u64 = 1 << 4;
pub const HIR_FLAG_AMBIENT: u16 = 1 << 0;
pub const HIR_FLAG_ABSTRACT: u16 = 1 << 1;
pub const KNOWN_ELEMENT_ATTRIBUTES_PROPERTY: u32 = 1;
pub type Atom = u32; pub type FileId = u32; pub type Sym = u32; pub type SymbolId = u32;
pub type ExprId = u32; pub type TypeNodeId = u32; pub type FnId = u32; pub type ClassId = u32;
pub type EnumMemberId = u32; pub type ParamId = u32; pub type PatId = u32; pub type PropId = u32;
pub type MemberId = u32; pub type InterfaceId = u32; pub type AliasId = u32; pub type SigId = u32;
pub type TypeId = u32; pub type RecursionId = u32; pub type TypeRow = u32; pub type ObjectRow = u32;
pub struct VecBuf<T> {
    ptr: ([*]T!)? = null, len: usize = 0, cap: usize = 0,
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
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap = mem.len;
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
    fn clear(*_) { _.len = 0; }
    fn get(idx: usize): T? { if (idx >= _.len) return null; return unsafe { _.ptr.?[idx] }; }
    fn set(*_, idx: usize, val: T) { if (idx < _.len) unsafe { _.ptr.?[idx] = val; } }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
}
pub enum FileRole: u8 { Checked, Inferred, TypesOnly }
pub enum ClassSide: u8 { Instance, Static }
pub enum Relation: u8 { Assignable, Comparable }
pub enum Requested: u8 { All, Types, Syntactic, EarlyErrors, Declaration }
pub enum BindingKind: u8 { Var, Let, Const, Function, Class, Interface, Alias, Other }
pub enum JsxReferenceKind: u8 { Component, Function, Mixed }
pub enum GaveUp: u8 {
    Unresolved = 0,
    ErrorType = 1,
    FlowAnalysisDisabled = 2,
    UnreachedNode = 3,
    OutOfStack = 4,
    fn idx(): usize {
        return switch (_) { .Unresolved => 0, .ErrorType => 1, .FlowAnalysisDisabled => 2, .UnreachedNode => 3, .OutOfStack => 4, };
    }
    fn isFunctionOfKey(): bool {
        return switch (_) {
            .Unresolved => false, .OutOfStack => false,
            .ErrorType => true, .FlowAnalysisDisabled => true, .UnreachedNode => true,
        };
    }
}
pub enum ObjectMemberKind: u8 { Field, Method, Getter, Setter, GetterAndSetter, }
fn isAccessor(kind: ObjectMemberKind): bool { return kind == .Getter || kind == .Setter || kind == .GetterAndSetter; }
pub enum QueryLimit: u8 {
    InferenceNodes = 0,
    MemberWalk = 1,
    CallWalk = 2,
    ClassWalk = 3,
    fn idx(): usize { return switch (_) { .InferenceNodes => 0, .MemberWalk => 1, .CallWalk => 2, .ClassWalk => 3 }; }
}
pub struct QueryLimits {
    values: [4]u64 = [ 1000, 1000, 1000, 1000 ],
    fn get(limit: QueryLimit): u64 { return _.values[limit.idx()]; }
}
pub struct QueryStatistics {
    asked: u64 = 0, closed_cycles: u32 = 0, union_members_compared: u64 = 0, gave_up: [5]u64 = [ 0, 0, 0, 0, 0 ],
    members_gave_up: [5]u64 = [ 0, 0, 0, 0, 0 ], limit_hits: [4]u64 = [ 0, 0, 0, 0 ],
    fn add(*_, other: QueryStatistics) {
        _.asked += other.asked;
        _.closed_cycles +%= other.closed_cycles;
        _.union_members_compared += other.union_members_compared;
        let i: usize = 0;
        while (i < 5) : (i += 1) { _.gave_up[i] += other.gave_up[i]; _.members_gave_up[i] += other.members_gave_up[i]; }
        let j: usize = 0;
        while (j < 4) : (j += 1) { _.limit_hits[j] +|= other.limit_hits[j]; }
    }
}
pub struct ClassRef { file: FileId = 0, cls: ClassId = 0 }
pub struct FunctionRef { file: FileId = 0, function: FnId = 0 }
pub union(enum) ClassDeclaration {
    Class: ClassRef, Function: FunctionRef,
    fn fileId(): FileId { return switch (_) { .Class c => c.file, .Function f => f.file }; }
    fn eql(other: ClassDeclaration): bool {
        return switch (_) {
            .Class a => switch (other) { .Class b => a.file == b.file && a.cls == b.cls, else => false },
            .Function a => switch (other) { .Function b => a.file == b.file && a.function == b.function, else => false },
        };
    }
}
pub union(enum) ClassParent { Declared: ClassDeclaration, Library: u32 }
pub union(enum) MemberName {
    String: Atom, Symbol: Sym, Number: u64,
    fn eql(other: MemberName): bool {
        return switch (_) {
            .String a => switch (other) { .String b => a == b, else => false },
            .Symbol a => switch (other) { .Symbol b => a == b, else => false },
            .Number a => switch (other) { .Number b => a == b, else => false },
        };
    }
}
pub union(enum) ClassMemberSource { ThisStore: ExprId, Member: MemberId, ParameterProperty: ParamId, PrototypeStore: ExprId, StaticStore: ExprId, }
pub struct MemberForm {
    tag: u8 = 0, ty: TypeId = 0,
    fn isDefault(): bool { return _.tag == 0 && _.ty == 0; }
    fn eql(other: MemberForm): bool { return _.tag == other.tag && _.ty == other.ty; }
}
pub union(enum) WrittenType {
    Written: TypeId,
    Unwritten,
    GaveUp: GaveUp,
    fn isGaveUp(): bool { return switch (_) { .GaveUp => true, else => false }; }
}
pub union(enum) CheckedType {
    Ok: TypeId, Err: GaveUp,
    fn isOk(): bool { return switch (_) { .Ok => true, .Err => false }; }
}
pub union(enum) BoolResult { Ok: bool, Err: GaveUp }
pub union(enum) OptTypeResult { Ok: TypeId?, Err: GaveUp }
pub union(enum) MemberLookupResult { Ok: MemberLookup, Err: GaveUp }
pub union(enum) CallTargetResult { Ok: CallTarget?, Err: GaveUp }
pub union(enum) FunctionRefResult { Ok: FunctionRef?, Err: GaveUp }
pub union(enum) EnumValueResult { Ok: EnumValue?, Err: GaveUp }
pub union(enum) EnumMemberResult { Ok: EnumMemberId?, Err: GaveUp }
pub union(enum) EnumConstResult { Ok: EnumConstant?, Err: GaveUp }
pub union(enum) TypeShapeResult { Ok: TypeShape, Err: GaveUp }
pub union(enum) PrimitiveKindsResult { Ok: PrimitiveKinds, Err: GaveUp }
pub union(enum) OptTypeShapeResult { Ok: TypeShape?, Err: GaveUp }
pub union(enum) BuiltinSliceResult { Ok: []const BuiltinShape, Err: GaveUp }
pub union(enum) ClassRefSliceResult { Ok: []const ClassRef, Err: GaveUp }
pub union(enum) ObjectMemberSliceResult { Ok: []const ObjectMember, Err: GaveUp }
pub union(enum) ListedMemberSliceResult { Ok: []const ListedMember, Err: GaveUp }
pub union(enum) IndexSigSliceResult { Ok: []const IndexSignature, Err: GaveUp }
pub union(enum) TypeIdentityResult { Ok: TypeIdentity, Err: GaveUp }
pub union(enum) OptCheckedMemberResult { Ok: CheckedMember?, Err: GaveUp }
pub struct PositionTypes { written: WrittenType = .Unwritten, checked: CheckedType = CheckedType{ Ok: TYPE_ID_ANY }, }
pub struct ClassMember {
    name: MemberName = MemberName{ String: 0 },
    side: ClassSide = .Instance, kind: ObjectMemberKind = .Field,
    source: ClassMemberSource = ClassMemberSource{ Member: NONE_ID },
    form: MemberForm = MemberForm{},
    types: PositionTypes = PositionTypes{},
    is_made_at_birth: bool = false,
}
pub struct ClassShape {
    declaration: ClassDeclaration = ClassDeclaration{ Class: ClassRef{} },
    members: []const ClassMember = [], has_computed_instance_name: bool = false, names_stored_in_prototype: []const MemberName = [],
    fn hasProtoStoreName(name: MemberName): bool {
        let i: usize = 0;
        while (i < _.names_stored_in_prototype.len) : (i += 1) { if (_.names_stored_in_prototype[i].eql(name)) return true; }
        return false;
    }
}
pub struct ObjectMember {
    name: MemberName = MemberName{ String: 0 },
    kind: ObjectMemberKind = .Field,
    types: PositionTypes = PositionTypes{},
}
pub struct CheckedMember {
    name: MemberName = MemberName{ String: 0 },
    kind: ObjectMemberKind = .Field,
    checked: CheckedType = CheckedType{ Ok: TYPE_ID_ANY },
}
pub struct ListedMember {
    index: u32 = 0,
    name: MemberName = MemberName{ String: 0 },
    kind: ObjectMemberKind = .Field,
}
pub struct IndexSignature { key_type: TypeId = 0, value_type: TypeId = 0, readonly: bool = false, }
pub struct MemberLookup { found: bool = false, ty: TypeId = TYPE_ID_ANY, kind: ObjectMemberKind = .Field, }
pub struct CallTarget { sig: SigId = NONE_ID, ret: TypeId = TYPE_ID_ANY, function: FunctionRef? = null, }
pub struct WrittenParameter { name: Atom = 0, written: WrittenType = .Unwritten, optional: bool = false, rest: bool = false, }
pub struct SignatureShape { params: []const PositionTypes = [], result: PositionTypes = PositionTypes{}, }
pub struct EnumValue { is_string: bool = false, num_val: f64 = 0.0, atom_val: Atom = 0 }
pub struct EnumConstant { value: EnumValue = EnumValue{}, member: EnumMemberId = NONE_ID }
pub struct BuiltinShape { tag: u8 = 0, sym: Sym = 0 }
pub struct PrimitiveKinds { bits: u16 = 0 }
pub struct TypeIdentity { hash: u64 = 0 }
pub struct TypeShape { kind: u8 = 0, sym: Sym = 0, class_ref: ClassRef = ClassRef{} }
pub struct MemberTypedOtherwise {
    kind_in_base: ObjectMemberKind = .Field, checked: TypeId = 0, in_base: TypeId = 0, is_method_above: bool = false,
}
pub struct MethodsAbove { class_sym: Sym = 0, count: u32 = 0 }
pub struct MembersTypedOtherwiseResult {
    ok: bool = false, gave_up: GaveUp = .Unresolved,
    found: VecBuf<MemberTypedOtherwise> = VecBuf<MemberTypedOtherwise>{},
    methods: MethodsAbove? = null,
    ~init() { _.found.~init(); }
}
pub struct CheckedMembersBatch {
    ok: bool = false, gave_up: GaveUp = .Unresolved,
    members: VecBuf<CheckedMember> = VecBuf<CheckedMember>{},
    is_kept: bool = false,
    ~init() { _.members.~init(); }
}
pub union(enum) ObjectOrigin {
    Symbol: Sym, TypeLiteral: TypeNodeId, MappedType: TypeNodeId, ObjectLiteral: ExprId,
    Computed,
}
pub union(enum) JsxName { Missing, Empty, Name: Atom }
pub union(enum) Decl {
    Interface: InterfaceId, Alias: AliasId, Class: ClassId,
    Other,
}
pub struct DeclSite { file: FileId = 0, decl: Decl = .Other }
pub struct FilePos { file: FileId = 0, pos: u32 = 0 }
pub union(enum) Parent { Expr: ExprId, Prop: PropId, None }
pub union(enum) ExprKind { Object, Array, Jsx: ExprId, Other }
pub struct PlaceInRow { depth: u32 = 0, has_form: bool = false }
pub struct HighestPlaces { made_at_birth: u32 = 0xFFFF_FFFF, any: u32 = 0xFFFF_FFFF, has_form: bool = false }
pub struct GivenProduct { is_given: bool = false, ran_out_of_terms: bool = false }
pub union(enum) AliasForm { InProgress, Computed: CheckedType }
pub enum AliasScan: u8 { InProgress, MentionsUntrustedAlias, MentionsNone }
pub enum TypeQuestion: u8 {
    Shape = 0, Primitives = 1, BuiltinBase = 2, AcceptedBuiltins = 3,
    AcceptedClassConstructors = 4, ListedMembers = 5, IndexSignatures = 6,
    Awaited = 7, Identity = 8,
}
pub enum KeptFact: u8 { HasInstance = 0, IsPlainObject = 1, IsCallable = 2, IsConstructable = 3, }
pub struct GaveUpKey { ty: TypeId = 0, question: TypeQuestion = .Shape }
pub struct GaveUpEntry { key: GaveUpKey = GaveUpKey{}, reason: GaveUp = .Unresolved }
pub struct TypeAnswers { ty: TypeId = 0, shape: TypeShape? = null, awaited: TypeId? = null, identity: TypeIdentity? = null, facts: u8 = 0, }
pub struct KeptMemberTypeEntry { member_index: u32 = 0, types: PositionTypes = PositionTypes{}, }
pub struct ObjectAnswers {
    ty: TypeId = 0, primitives: PrimitiveKinds? = null, builtin_base: TypeShape? = null, has_builtin_base: bool = false,
    accepted_builtins: ([]const BuiltinShape)? = null, accepted_class_constructors: ([]const ClassRef)? = null,
    members: ([]const ObjectMember)? = null, listed_members: ([]const ListedMember)? = null,
    index_signatures: ([]const IndexSignature)? = null, member_types_cap: u32 = 0,
    member_types: VecBuf<KeptMemberTypeEntry> = VecBuf<KeptMemberTypeEntry>{},
    ~init() { _.member_types.~init(); }
}
pub struct KeptVarEntry { symbol: Sym = 0, written: WrittenType = .Unwritten }
pub struct KeptSigEntry { sig: SigId = 0, shape: SignatureShape = SignatureShape{} }
pub struct KeptFnSigEntry { func: FunctionRef = FunctionRef{}, shape: SignatureShape = SignatureShape{} }
pub struct KeptSigResultEntry { sig: SigId = 0, ty: TypeId = 0 }
pub struct KeptMemo {
    types: VecBuf<TypeAnswers> = VecBuf<TypeAnswers>{},
    objects: VecBuf<ObjectAnswers> = VecBuf<ObjectAnswers>{},
    variables: VecBuf<KeptVarEntry> = VecBuf<KeptVarEntry>{},
    signatures: VecBuf<KeptSigEntry> = VecBuf<KeptSigEntry>{},
    function_signatures: VecBuf<KeptFnSigEntry> = VecBuf<KeptFnSigEntry>{},
    signature_results: VecBuf<KeptSigResultEntry> = VecBuf<KeptSigResultEntry>{},
    fn typeRow(*_, ty: TypeId): TypeRow {
        const sl = _.types.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].ty == ty) return i as u32; }
        const row = _.types.len as u32;
        _.types.push(TypeAnswers{ ty: ty });
        return row;
    }
    fn findType(ty: TypeId): TypeAnswers? {
        const sl = _.types.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].ty == ty) return sl[i]; }
        return null;
    }
    fn objectRow(*_, ty: TypeId): ObjectRow {
        const sl = _.objects.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].ty == ty) return i as u32; }
        const row = _.objects.len as u32;
        _.objects.push(ObjectAnswers{ ty: ty });
        return row;
    }
    fn findMemberTypes(row: ObjectRow, member: ListedMember): PositionTypes? {
        if (row >= _.objects.len) return null;
        const sl = _.objects.slice()[row].member_types.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].member_index == member.index) return sl[i].types; }
        return null;
    }
    fn hasRoomForMemberTypes(row: ObjectRow): bool {
        if (row >= _.objects.len) return false;
        return _.objects.slice()[row].member_types_cap > 0;
    }
    fn makeRoomForMemberTypes(*_, row: ObjectRow, count: u32) {
        if (row >= _.objects.len) return;
        let sl = _.objects.sliceMut();
        sl[row].member_types_cap = if (count == 0) 1 else count;
        sl[row].member_types.reserve(count);
    }
    fn keepMemberTypes(*_, row: ObjectRow, member: ListedMember, types: PositionTypes) {
        if (row >= _.objects.len) return;
        let sl = _.objects.sliceMut();
        const msl = sl[row].member_types.sliceMut();
        let i: usize = 0;
        while (i < msl.len) : (i += 1) { if (msl[i].member_index == member.index) { msl[i].types = types; return; } }
        sl[row].member_types.push(KeptMemberTypeEntry{ member_index: member.index, types: types });
    }
    fn getVar(sym: Sym): WrittenType? {
        const sl = _.variables.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].symbol == sym) return sl[i].written; }
        return null;
    }
    fn putVar(*_, sym: Sym, w: WrittenType) {
        let sl = _.variables.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].symbol == sym) { sl[i].written = w; return; } }
        _.variables.push(KeptVarEntry{ symbol: sym, written: w });
    }
    fn getSig(sig: SigId): SignatureShape? {
        const sl = _.signatures.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].sig == sig) return sl[i].shape; }
        return null;
    }
    fn putSig(*_, sig: SigId, shape: SignatureShape) {
        let sl = _.signatures.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].sig == sig) { sl[i].shape = shape; return; } }
        _.signatures.push(KeptSigEntry{ sig: sig, shape: shape });
    }
    fn getFnSig(func: FunctionRef): SignatureShape? {
        const sl = _.function_signatures.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].func.file == func.file && sl[i].func.function == func.function) return sl[i].shape; }
        return null;
    }
    fn putFnSig(*_, func: FunctionRef, shape: SignatureShape) {
        let sl = _.function_signatures.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].func.file == func.file && sl[i].func.function == func.function) { sl[i].shape = shape; return; }
        }
        _.function_signatures.push(KeptFnSigEntry{ func: func, shape: shape });
    }
    fn getSigResult(sig: SigId): TypeId? {
        const sl = _.signature_results.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].sig == sig) return sl[i].ty; }
        return null;
    }
    fn putSigResult(*_, sig: SigId, ty: TypeId) {
        let sl = _.signature_results.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].sig == sig) { sl[i].ty = ty; return; } }
        _.signature_results.push(KeptSigResultEntry{ sig: sig, ty: ty });
    }
    ~init() {
        let sl = _.objects.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { sl[i].~init(); }
        _.types.~init();
        _.objects.~init();
        _.variables.~init();
        _.signatures.~init();
        _.function_signatures.~init();
        _.signature_results.~init();
    }
}
pub struct NestingSizeEntry { ty: TypeId = 0, size: usize = 0 }
pub struct MembersMemoEntry { ty: TypeId = 0, res: ObjectMemberSliceResult = ObjectMemberSliceResult{ Err: .Unresolved } }
pub struct RecentCheckedSlot { valid: bool = false, ty: TypeId = 0, members: VecBuf<CheckedMember> = VecBuf<CheckedMember>{}, ~init() { _.members.~init(); } }
pub struct SigResultMemoEntry { sig: SigId = 0, res: CheckedType = CheckedType{ Err: .Unresolved } }
pub struct ClassShapeMemoEntry { decl: ClassDeclaration = ClassDeclaration{ Class: ClassRef{} }, shape: (*const ClassShape!)? = null }
pub struct ClassAccMemoEntry { decl: ClassDeclaration = ClassDeclaration{ Class: ClassRef{} }, has_acc: bool = false }
pub struct InheritedAccEntry { decl: ClassDeclaration = ClassDeclaration{ Class: ClassRef{} }, name: MemberName = MemberName{ String: 0 }, found: bool = false }
pub struct PlaceEntry { decl: ClassDeclaration = ClassDeclaration{ Class: ClassRef{} }, place: PlaceInRow = PlaceInRow{} }
pub struct HighestPlaceEntry { name: MemberName = MemberName{ String: 0 }, highest: HighestPlaces = HighestPlaces{} }
pub struct NearestFieldVal { decl: ClassDeclaration = ClassDeclaration{ Class: ClassRef{} }, types: PositionTypes = PositionTypes{} }
pub struct NearestFieldEntry { decl: ClassDeclaration = ClassDeclaration{ Class: ClassRef{} }, name: MemberName = MemberName{ String: 0 }, val: NearestFieldVal? = null }
pub struct FormAboveEntry { decl: ClassDeclaration = ClassDeclaration{ Class: ClassRef{} }, name: MemberName = MemberName{ String: 0 }, form: MemberForm? = null }
pub struct OwnCtorShapeEntry { func: FunctionRef = FunctionRef{}, shape: (*const ClassShape!)? = null }
pub struct MemberAccessMemoEntry { expr: ExprId = 0, res: MemberLookupResult = MemberLookupResult{ Err: .Unresolved } }
pub struct ResolvedCallMemoEntry { expr: ExprId = 0, res: CallTargetResult = CallTargetResult{ Err: .Unresolved } }
pub struct OnlyDeclCalledMemoEntry { expr: ExprId = 0, res: FunctionRefResult = FunctionRefResult{ Err: .Unresolved } }
pub struct WrittenParamsMemoEntry { func: FunctionRef = FunctionRef{}, params: []const WrittenParameter = [] }
pub struct WrittenResultMemoEntry { func: FunctionRef = FunctionRef{}, written: WrittenType = .Unwritten }
pub struct ContextTypeMemoEntry { expr: ExprId = 0, res: OptTypeResult = OptTypeResult{ Err: .Unresolved } }
pub struct LiteralCtxMemoEntry { expr: ExprId = 0, expected: TypeId? = null }
pub struct UnionNoNullMemoEntry { ty: TypeId = 0, filtered: TypeId = 0 }
pub struct TypedArrayFieldEntry { field: Atom = 0, ty: TypeId? = null }
pub struct FlowDisabledFrame { depth: u32 = 0, files: VecBuf<FileId> = VecBuf<FileId>{}, ~init() { _.files.~init(); } }
pub struct Memo {
    gave_up: VecBuf<GaveUpEntry> = VecBuf<GaveUpEntry>{},
    nesting_sizes: VecBuf<NestingSizeEntry> = VecBuf<NestingSizeEntry>{},
    members: VecBuf<MembersMemoEntry> = VecBuf<MembersMemoEntry>{},
    recent0: RecentCheckedSlot = RecentCheckedSlot{},
    recent1: RecentCheckedSlot = RecentCheckedSlot{},
    classes_compared_with_an_heir: VecBuf<Sym> = VecBuf<Sym>{},
    signature_results: VecBuf<SigResultMemoEntry> = VecBuf<SigResultMemoEntry>{},
    signatures: VecBuf<KeptSigEntry> = VecBuf<KeptSigEntry>{},
    function_signatures: VecBuf<KeptFnSigEntry> = VecBuf<KeptFnSigEntry>{},
    classes: VecBuf<ClassShapeMemoEntry> = VecBuf<ClassShapeMemoEntry>{},
    classes_with_accessor_at_or_above: VecBuf<ClassAccMemoEntry> = VecBuf<ClassAccMemoEntry>{},
    names_of_accessors: VecBuf<MemberName> = VecBuf<MemberName>{},
    typed_arrays_in_fields: VecBuf<TypedArrayFieldEntry> = VecBuf<TypedArrayFieldEntry>{},
    has_typed_arrays_in_fields: bool = false,
    inherited_accessors: VecBuf<InheritedAccEntry> = VecBuf<InheritedAccEntry>{},
    places_of_classes: VecBuf<PlaceEntry> = VecBuf<PlaceEntry>{},
    highest_places_of_fields: VecBuf<HighestPlaceEntry> = VecBuf<HighestPlaceEntry>{},
    nearest_fields_above: VecBuf<NearestFieldEntry> = VecBuf<NearestFieldEntry>{},
    forms_given_at_or_above: VecBuf<FormAboveEntry> = VecBuf<FormAboveEntry>{},
    own_constructor_function_shapes: VecBuf<OwnCtorShapeEntry> = VecBuf<OwnCtorShapeEntry>{},
    variables: VecBuf<KeptVarEntry> = VecBuf<KeptVarEntry>{},
    member_accesses: VecBuf<MemberAccessMemoEntry> = VecBuf<MemberAccessMemoEntry>{},
    resolved_calls: VecBuf<ResolvedCallMemoEntry> = VecBuf<ResolvedCallMemoEntry>{},
    only_declarations_called: VecBuf<OnlyDeclCalledMemoEntry> = VecBuf<OnlyDeclCalledMemoEntry>{},
    written_parameters: VecBuf<WrittenParamsMemoEntry> = VecBuf<WrittenParamsMemoEntry>{},
    written_results: VecBuf<WrittenResultMemoEntry> = VecBuf<WrittenResultMemoEntry>{},
    contextual_types: VecBuf<ContextTypeMemoEntry> = VecBuf<ContextTypeMemoEntry>{},
    literal_contexts: VecBuf<LiteralCtxMemoEntry> = VecBuf<LiteralCtxMemoEntry>{},
    unions_without_nullish: VecBuf<UnionNoNullMemoEntry> = VecBuf<UnionNoNullMemoEntry>{},
    fn findGaveUp(ty: TypeId, q: TypeQuestion): GaveUp? {
        const sl = _.gave_up.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].key.ty == ty && sl[i].key.question == q) return sl[i].reason; }
        return null;
    }
    fn insertGaveUp(*_, ty: TypeId, q: TypeQuestion, reason: GaveUp) {
        let sl = _.gave_up.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].key.ty == ty && sl[i].key.question == q) { sl[i].reason = reason; return; } }
        _.gave_up.push(GaveUpEntry{ key: GaveUpKey{ ty: ty, question: q }, reason: reason });
    }
    fn getVar(sym: Sym): WrittenType? {
        const sl = _.variables.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].symbol == sym) return sl[i].written; }
        return null;
    }
    fn putVar(*_, sym: Sym, w: WrittenType) {
        let sl = _.variables.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].symbol == sym) { sl[i].written = w; return; } }
        _.variables.push(KeptVarEntry{ symbol: sym, written: w });
    }
    fn removeVar(*_, sym: Sym): bool {
        let sl = _.variables.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].symbol == sym) {
                sl[i] = sl[sl.len - 1];
                _.variables.len -= 1;
                return true;
            }
        }
        return false;
    }
    fn getSig(sig: SigId): SignatureShape? {
        const sl = _.signatures.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].sig == sig) return sl[i].shape; }
        return null;
    }
    fn putSig(*_, sig: SigId, shape: SignatureShape) {
        let sl = _.signatures.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].sig == sig) { sl[i].shape = shape; return; } }
        _.signatures.push(KeptSigEntry{ sig: sig, shape: shape });
    }
    fn removeSig(*_, sig: SigId): bool {
        let sl = _.signatures.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].sig == sig) { sl[i] = sl[sl.len - 1]; _.signatures.len -= 1; return true; } }
        return false;
    }
    fn getFnSig(func: FunctionRef): SignatureShape? {
        const sl = _.function_signatures.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].func.file == func.file && sl[i].func.function == func.function) return sl[i].shape; }
        return null;
    }
    fn putFnSig(*_, func: FunctionRef, shape: SignatureShape) {
        let sl = _.function_signatures.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].func.file == func.file && sl[i].func.function == func.function) { sl[i].shape = shape; return; }
        }
        _.function_signatures.push(KeptFnSigEntry{ func: func, shape: shape });
    }
    fn removeFnSig(*_, func: FunctionRef): bool {
        let sl = _.function_signatures.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].func.file == func.file && sl[i].func.function == func.function) {
                sl[i] = sl[sl.len - 1]; _.function_signatures.len -= 1; return true;
            }
        }
        return false;
    }
    fn hasAccessorName(name: MemberName): bool {
        const sl = _.names_of_accessors.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].eql(name)) return true; }
        return false;
    }
    fn insertAccessorName(*_, name: MemberName) { if (!_.hasAccessorName(name)) _.names_of_accessors.push(name); }
    fn insertHeirClass(*_, sym: Sym) {
        const sl = _.classes_compared_with_an_heir.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i] == sym) return; }
        _.classes_compared_with_an_heir.push(sym);
    }
    ~init() {
        _.gave_up.~init(); _.nesting_sizes.~init(); _.members.~init();
        _.recent0.~init(); _.recent1.~init(); _.classes_compared_with_an_heir.~init();
        _.signature_results.~init(); _.signatures.~init(); _.function_signatures.~init();
        _.classes.~init(); _.classes_with_accessor_at_or_above.~init(); _.names_of_accessors.~init();
        _.typed_arrays_in_fields.~init(); _.inherited_accessors.~init(); _.places_of_classes.~init();
        _.highest_places_of_fields.~init(); _.nearest_fields_above.~init(); _.forms_given_at_or_above.~init();
        _.own_constructor_function_shapes.~init(); _.variables.~init(); _.member_accesses.~init();
        _.resolved_calls.~init(); _.only_declarations_called.~init(); _.written_parameters.~init();
        _.written_results.~init(); _.contextual_types.~init(); _.literal_contexts.~init();
        _.unions_without_nullish.~init();
    }
}
pub struct QueryInputs {
    roles: []const FileRole = [], checked_elsewhere: []const FileId = [], max_inference_nodes: u64 = 10_000,
    limits: QueryLimits = QueryLimits{},
}
pub struct GrowthInfo { from_ty: TypeId = 0, added: TypeId = 0 }
pub struct ResolvedSig { sig: SigId? = null, ret: TypeId = TYPE_ID_ANY }
pub struct CheckerHooks {
    ctx: *!? = null, was_discarded_fn: (*const fn(*!?): bool)? = null, idle_between_statements_fn: (*const fn(*!?))? = null,
    forget_rejected_fn: (*const fn(*!?))? = null, begin_stack_fn: (*const fn(*!?): usize)? = null,
    end_stack_fn: (*const fn(*!?, usize))? = null, is_stack_low_fn: (*const fn(*!?): bool)? = null,
    closed_cycle_count_fn: (*const fn(*!?): u32)? = null, union_members_compared_fn: (*const fn(*!?): u64)? = null,
    cuts_fn: (*const fn(*!?): u64)? = null, reports_semantic_errors_fn: (*const fn(*!?, FileId): bool)? = null,
    check_source_file_silently_fn: (*const fn(*!?, FileId))? = null, end_sharing_indexes_fn: (*const fn(*!?))? = null,
    discard_until_recheck_fn: (*const fn(*!?))? = null, make_shared_index_fn: (*const fn(*!?, FileId, usize))? = null,
    canonical_symbol_fn: (*const fn(*!?, FileId, SymbolId): Sym)? = null,
    class_of_binding_fn: (*const fn(*!?, Sym): ClassRef?)? = null,
    type_left_by_check_fn: (*const fn(*!?, FileId, ExprId): TypeId?)? = null,
    type_of_expr_fn: (*const fn(*!?, FileId, ExprId): TypeId)? = null,
    infer_expr_type_fn: (*const fn(*!?, ExprId, TypeId): TypeId)? = null, begin_recheck_fn: (*const fn(*!?): u32)? = null,
    end_recheck_fn: (*const fn(*!?, u32))? = null, contextual_type_fn: (*const fn(*!?, FileId, ExprId, bool): TypeId?)? = null,
    apparent_contextual_fn: (*const fn(*!?, FileId, ExprId): TypeId?)? = null,
    push_contextual_fn: (*const fn(*!?, FileId, ExprId, TypeId?))? = null, pop_contextual_fn: (*const fn(*!?))? = null,
    awaited_fn: (*const fn(*!?, TypeId): TypeId)? = null, flags_fn: (*const fn(*!?, TypeId): u64)? = null,
    is_union_fn: (*const fn(*!?, TypeId): bool)? = null, is_nullish_fn: (*const fn(*!?, TypeId): bool)? = null,
    is_any_fn: (*const fn(*!?, TypeId): bool)? = null, is_array_fn: (*const fn(*!?, TypeId): bool)? = null,
    is_number_like_fn: (*const fn(*!?, TypeId): bool)? = null, is_error_type_fn: (*const fn(*!?, TypeId): bool)? = null,
    array_element_fn: (*const fn(*!?, TypeId): TypeId?)? = null, type_parts_fn: (*const fn(*!?, TypeId): []const TypeId)? = null,
    growth_of_fn: (*const fn(*!?, TypeId): GrowthInfo?)? = null,
    filter_grown_union_fn: (*const fn(*!?, TypeId, GrowthInfo, TypeId, bool): TypeId?)? = null,
    filter_non_nullish_fn: (*const fn(*!?, TypeId): TypeId)? = null, union_of_fn: (*const fn(*!?, []const TypeId): TypeId)? = null,
    try_related_fn: (*const fn(*!?, TypeId, TypeId, Relation): BoolResult)? = null,
    parent_of_expr_fn: (*const fn(*!?, FileId, ExprId): Parent)? = null,
    prop_owner_fn: (*const fn(*!?, FileId, PropId): ExprId)? = null, expr_kind_fn: (*const fn(*!?, FileId, ExprId): ExprKind)? = null,
    is_dead_expr_fn: (*const fn(*!?, FileId, ExprId): bool)? = null,
    jsx_intrinsic_attr_fn: (*const fn(*!?, FileId, ExprId, ExprId): TypeId?)? = null,
    jsx_is_intrinsic_fn: (*const fn(*!?, FileId, ExprId): bool)? = null,
    resolved_sig_fn: (*const fn(*!?, FileId, ExprId): ResolvedSig)? = null,
    jsx_ref_kind_fn: (*const fn(*!?, FileId, ExprId): JsxReferenceKind)? = null,
    jsx_name_from_container_fn: (*const fn(*!?, FileId, ExprId, u32): JsxName)? = null,
    first_param_type_fn: (*const fn(*!?, SigId, TypeId): TypeId)? = null, sig_return_fn: (*const fn(*!?, SigId): TypeId)? = null,
    jsx_props_from_member_fn: (*const fn(*!?, SigId, Atom): TypeId?)? = null,
    compute_member_access_fn: (*const fn(*!?, ExprId): MemberLookupResult)? = null,
    compute_resolved_call_fn: (*const fn(*!?, ExprId): CallTargetResult)? = null,
    compute_only_decl_called_fn: (*const fn(*!?, ExprId): FunctionRef?)? = null, is_int32_written_fn: (*const fn(*!?): bool)? = null,
    int32_type_fn: (*const fn(*!?): TypeId?)? = null,
    compute_written_params_fn: (*const fn(*!?, FunctionRef): []const WrittenParameter)? = null,
    fn_ret_annotation_fn: (*const fn(*!?, FunctionRef): TypeNodeId)? = null,
    compute_written_type_fn: (*const fn(*!?, FileId, TypeNodeId): WrittenType)? = null,
    compute_const_enum_access_fn: (*const fn(*!?, ExprId): EnumValue?)? = null,
    compute_accessed_enum_member_fn: (*const fn(*!?, ExprId): EnumMemberId?)? = null,
    compute_enum_const_fn: (*const fn(*!?, FileId, EnumMemberId): EnumConstant?)? = null,
    param_type_fn: (*const fn(*!?, FileId, ParamId): TypeId)? = null,
    infer_param_type_fn: (*const fn(*!?, FileId, ParamId, TypeId): TypeId)? = null,
    pat_type_fn: (*const fn(*!?, FileId, PatId): TypeId)? = null,
    infer_binding_type_fn: (*const fn(*!?, PatId, TypeId): TypeId)? = null,
    has_binding_refs_fn: (*const fn(*!?, FileId, PatId): bool)? = null,
    infer_field_type_fn: (*const fn(*!?, ClassRef, Atom, u32): TypeId)? = null,
    are_names_alone_read_off_field_fn: (*const fn(*!?, ClassRef, Atom): bool)? = null,
    find_type_stored_later_fn: (*const fn(*!?, ClassDeclaration, Atom): CheckedType)? = null,
    compute_typed_arrays_in_fields_fn: (*const fn(*!?, *VecBuf<TypedArrayFieldEntry>))? = null,
    member_pos_fn: (*const fn(*!?, FileId, ClassMemberSource): u32?)? = null,
    member_flags_fn: (*const fn(*!?, FileId, MemberId): u16)? = null,
    is_read_under_numbers_alone_fn: (*const fn(*!?, PatId): bool)? = null,
    lists_of_lists_known_fn: (*const fn(*!?, FileId, PatId): bool?)? = null,
    return_type_of_fn_fn: (*const fn(*!?, FileId, FnId): TypeId)? = null,
    infer_result_type_fn: (*const fn(*!?, FileId, FnId, TypeId): TypeId)? = null,
    compute_written_var_type_fn: (*const fn(*!?, Sym): WrittenType)? = null,
    compute_fn_sig_fn: (*const fn(*!?, FunctionRef): SignatureShape)? = null,
    compute_fn_result_fn: (*const fn(*!?, FunctionRef): CheckedType)? = null,
    compute_sig_fn: (*const fn(*!?, SigId): SignatureShape)? = null,
    compute_sig_result_fn: (*const fn(*!?, SigId): CheckedType)? = null,
    find_file_of_sig_fn: (*const fn(*!?, SigId): FileId?)? = null, class_parent_fn: (*const fn(*!?, ClassRef): ClassParent?)? = null,
    ctor_fn_parent_fn: (*const fn(*!?, FunctionRef): ClassParent?)? = null,
    compute_class_shape_fn: (*const fn(*!?, ClassRef): (*const ClassShape!)?)? = null,
    complete_ctor_fn_shape_fn: (*const fn(*!?, FunctionRef): (*const ClassShape!)?)? = null,
    compute_ctor_fn_shape_fn: (*const fn(*!?, FunctionRef): (*const ClassShape!)?)? = null,
    passes_this_on_fn: (*const fn(*!?, FunctionRef, ClassMemberSource): bool)? = null,
    compute_type_shape_fn: (*const fn(*!?, TypeId): TypeShapeResult)? = null,
    compute_accepted_primitives_fn: (*const fn(*!?, TypeId): PrimitiveKindsResult)? = null,
    compute_builtin_base_fn: (*const fn(*!?, TypeId): OptTypeShapeResult)? = null,
    compute_accepted_builtins_fn: (*const fn(*!?, TypeId): BuiltinSliceResult)? = null,
    compute_accepted_class_ctors_fn: (*const fn(*!?, TypeId): ClassRefSliceResult)? = null,
    compute_object_members_fn: (*const fn(*!?, TypeId): ObjectMemberSliceResult)? = null,
    compute_members_typed_otherwise_fn: (*const fn(*!?, TypeId, TypeId, *VecBuf<MemberTypedOtherwise>, *MethodsAbove?): bool)? = null,
    compute_checked_members_fn: (*const fn(*!?, TypeId, *VecBuf<CheckedMember>): GaveUp?)? = null,
    compute_find_checked_member_fn: (*const fn(*!?, TypeId, Atom): OptCheckedMemberResult)? = null,
    compute_listed_members_fn: (*const fn(*!?, TypeId): ListedMemberSliceResult)? = null,
    compute_creation_places_fn: (*const fn(*!?, TypeId, *VecBuf<u32>))? = null,
    compute_listed_member_types_fn: (*const fn(*!?, TypeId, ListedMember): PositionTypes)? = null,
    object_member_count_fn: (*const fn(*!?, TypeId): u32)? = null,
    compute_index_sigs_fn: (*const fn(*!?, TypeId): IndexSigSliceResult)? = null,
    compute_find_member_fn: (*const fn(*!?, TypeId, Atom): MemberLookupResult)? = null,
    compute_type_identity_fn: (*const fn(*!?, TypeId): TypeIdentityResult)? = null,
    has_other_opt_members_fn: (*const fn(*!?, TypeId): bool)? = null,
    compute_object_origin_fn: (*const fn(*!?, TypeId): ObjectOrigin)? = null,
    is_intersection_fn: (*const fn(*!?, TypeId): bool)? = null,
    intersection_sides_fn: (*const fn(*!?, TypeId): []const TypeId)? = null,
    recursion_identity_fn: (*const fn(*!?, TypeId): RecursionId)? = null, nesting_size_fn: (*const fn(*!?, TypeId): usize)? = null,
    nesting_order_fn: (*const fn(*!?, TypeId, TypeId): i8)? = null,
    member_hangs_on_type_args_fn: (*const fn(*!?, TypeId, ListedMember): bool)? = null,
    type_to_utf8_fn: (*const fn(*!?, TypeId, *VecBuf<u8>))? = null, decls_of_sym_fn: (*const fn(*!?, Sym): []const DeclSite)? = null,
    decl_name_pos_fn: (*const fn(*!?, FileId, Decl): u32?)? = null, atom_bytes_fn: (*const fn(*!?, Atom): []const u8)? = null,
}
pub struct CheckerState {
    is_type_checked: bool = true, reads_types_alone: bool = false, answers_lowering: bool = false,
    class_members_by_name_on: bool = false, leaves_depth_limit_unreported: bool = false, instantiation_limit_hits: u64 = 0,
    ran_out_of_stack: bool = false, work_trap: u32 = WORK_TRAP_DISARMED, relation_entries_for_query: i32? = null,
    expected: Requested = .All,
    flow_analysis_disabled: VecBuf<FileId> = VecBuf<FileId>{},
    hooks: CheckerHooks = CheckerHooks{},
    fn countLimitsHit(): u64 {
        const c = if (_.hooks.cuts_fn != null) _.hooks.cuts_fn.?(_.hooks.ctx) else 0;
        return c + _.instantiation_limit_hits;
    }
    fn hasCheckedSourceFile(file: FileId): bool {
        return switch (_.expected) {
            .All => if (_.hooks.reports_semantic_errors_fn != null) _.hooks.reports_semantic_errors_fn.?(_.hooks.ctx, file) else false,
            .Types => if (_.hooks.reports_semantic_errors_fn != null) _.hooks.reports_semantic_errors_fn.?(_.hooks.ctx, file) else false,
            else => false,
        };
    }
    fn closedCycleCount(): u32 { return if (_.hooks.closed_cycle_count_fn != null) _.hooks.closed_cycle_count_fn.?(_.hooks.ctx) else 0; }
    fn unionMembersCompared(): u64 {
        return if (_.hooks.union_members_compared_fn != null) _.hooks.union_members_compared_fn.?(_.hooks.ctx) else 0;
    }
    fn wasDiscarded(): bool { return if (_.hooks.was_discarded_fn != null) _.hooks.was_discarded_fn.?(_.hooks.ctx) else false; }
    fn isStackLow(): bool { return if (_.hooks.is_stack_low_fn != null) _.hooks.is_stack_low_fn.?(_.hooks.ctx) else false; }
    fn flagsOf(ty: TypeId): u64 { return if (_.hooks.flags_fn != null) _.hooks.flags_fn.?(_.hooks.ctx, ty) else 0; }
    fn isUnion(ty: TypeId): bool { return if (_.hooks.is_union_fn != null) _.hooks.is_union_fn.?(_.hooks.ctx, ty) else false; }
    fn isNullish(ty: TypeId): bool { return if (_.hooks.is_nullish_fn != null) _.hooks.is_nullish_fn.?(_.hooks.ctx, ty) else false; }
    fn isAny(ty: TypeId): bool { return if (_.hooks.is_any_fn != null) _.hooks.is_any_fn.?(_.hooks.ctx, ty) else false; }
    fn isArray(ty: TypeId): bool { return if (_.hooks.is_array_fn != null) _.hooks.is_array_fn.?(_.hooks.ctx, ty) else false; }
    fn isNumberLike(ty: TypeId): bool { return if (_.hooks.is_number_like_fn != null) _.hooks.is_number_like_fn.?(_.hooks.ctx, ty) else false; }
    fn isErrorType(ty: TypeId): bool { return if (_.hooks.is_error_type_fn != null) _.hooks.is_error_type_fn.?(_.hooks.ctx, ty) else false; }
    fn arrayElement(ty: TypeId): TypeId? { return if (_.hooks.array_element_fn != null) _.hooks.array_element_fn.?(_.hooks.ctx, ty) else null; }
    fn parts(ty: TypeId): []const TypeId {
        if (f := _.hooks.type_parts_fn) return f(_.hooks.ctx, ty);
        let empty: [0]TypeId = undefined;
        return empty[0..0];
    }
    fn awaited(ty: TypeId): TypeId { return if (_.hooks.awaited_fn != null) _.hooks.awaited_fn.?(_.hooks.ctx, ty) else ty; }
    ~init() { _.flow_analysis_disabled.~init(); }
}
pub struct QuestionToken { limit_hits: u64 = 0, had_run_out_of_stack: bool = false, }
pub struct Queries {
    c: *CheckerState!, file: FileId = 0,
    inputs: QueryInputs = QueryInputs{},
    memo: Memo = Memo{},
    kept: KeptMemo = KeptMemo{},
    stats: QueryStatistics = QueryStatistics{},
    closed_cycles_before: u32 = 0, union_members_compared_before: u64 = 0, depth: u32 = 0, stack_base_of_task: usize = 0,
    flow_analysis_disabled_around: VecBuf<FlowDisabledFrame> = VecBuf<FlowDisabledFrame>{},
    unstable_answers: u64 = 0, has_met_inferred_member: bool = false,
    flow_analysis_was_disabled: VecBuf<FileId> = VecBuf<FileId>{},
    had_run_out_of_stack: bool = false, answers_nothing: bool = false, lacks_stack: bool = false,
    prev_reads_types_alone: bool = false, prev_answers_lowering: bool = false,
    static fn open(checker: *CheckerState!, file: FileId, inputs: QueryInputs, move kept_in: KeptMemo): Queries {
        const prev_reads = unsafe { checker.reads_types_alone };
        const prev_ans = unsafe { checker.answers_lowering };
        unsafe { checker.reads_types_alone = true; checker.class_members_by_name_on = true; checker.answers_lowering = true; }
        const closed_before = unsafe { checker.closedCycleCount() };
        const union_before = unsafe { checker.unionMembersCompared() };
        let saved_flow = VecBuf<FileId>{};
        unsafe {
            const sl = checker.flow_analysis_disabled.slice();
            let i: usize = 0;
            while (i < sl.len) : (i += 1) { saved_flow.push(sl[i]); }
            checker.flow_analysis_disabled.clear();
        }
        const had_oos = unsafe { checker.ran_out_of_stack };
        return Queries{
            c: checker,
            file: file,
            inputs: inputs,
            memo: Memo{},
            kept: move kept_in,
            stats: QueryStatistics{},
            closed_cycles_before: closed_before,
            union_members_compared_before: union_before,
            flow_analysis_was_disabled: move saved_flow,
            had_run_out_of_stack: had_oos,
            prev_reads_types_alone: prev_reads,
            prev_answers_lowering: prev_ans,
        };
    }
    ~init() {
        unsafe {
            _.c.class_members_by_name_on = false;
            _.c.flow_analysis_disabled.clear();
            const sl = _.flow_analysis_was_disabled.slice();
            let i: usize = 0;
            while (i < sl.len) : (i += 1) { _.c.flow_analysis_disabled.push(sl[i]); }
            _.c.ran_out_of_stack = _.had_run_out_of_stack;
            if (_.c.hooks.forget_rejected_fn != null) _.c.hooks.forget_rejected_fn.?(_.c.hooks.ctx);
            _.c.work_trap = WORK_TRAP_DISARMED;
            _.c.answers_lowering = _.prev_answers_lowering;
            _.c.reads_types_alone = _.prev_reads_types_alone;
        }
        let frames = _.flow_analysis_disabled_around.sliceMut();
        let fi: usize = 0;
        while (fi < frames.len) : (fi += 1) { frames[fi].~init(); }
        _.flow_analysis_disabled_around.~init();
        _.flow_analysis_was_disabled.~init();
        _.memo.~init();
        _.kept.~init();
    }
    fn isDiscarded(): bool { return unsafe { _.c.wasDiscarded() }; }
    fn noteIdle(*_) {
        _.lacks_stack = false;
        unsafe { if (_.c.hooks.idle_between_statements_fn != null) _.c.hooks.idle_between_statements_fn.?(_.c.hooks.ctx); }
    }
    fn noteIdleBetweenStatements(*_) {
        unsafe { if (_.c.hooks.idle_between_statements_fn != null) _.c.hooks.idle_between_statements_fn.?(_.c.hooks.ctx); }
        if (_.isDiscarded()) _.answerNothingFromNowOn();
    }
    fn answerNothingFromNowOn(*_) { _.answers_nothing = true; }
    fn answersOnlyWhatIsKnown(): bool { return _.answers_nothing || _.lacks_stack; }
    fn forgetWhatAQuestionLeaves(*_): bool {
        const is_trapped = unsafe { _.c.work_trap != WORK_TRAP_DISARMED };
        return is_trapped && _.disarmUnlessDiscarded();
    }
    fn disarmUnlessDiscarded(*_): bool {
        unsafe { if (_.c.hooks.forget_rejected_fn != null) _.c.hooks.forget_rejected_fn.?(_.c.hooks.ctx); }
        if (_.isDiscarded()) { _.answerNothingFromNowOn(); return true; }
        unsafe { _.c.work_trap = WORK_TRAP_DISARMED; }
        return false;
    }
    fn beginQuestion(*_): QuestionToken {
        * = _.forgetWhatAQuestionLeaves();
        if (unsafe { !_.c.flow_analysis_disabled.isEmpty() }) _.setFlowAnalysisDisabledAside();
        if (_.depth == 0) { _.stack_base_of_task = 0; unsafe { if (f := _.c.hooks.begin_stack_fn) _.stack_base_of_task = f(_.c.hooks.ctx); } }
        _.depth += 1;
        const limit_hits = unsafe { _.c.instantiation_limit_hits };
        const had_oos = unsafe { _.c.ran_out_of_stack };
        unsafe { _.c.ran_out_of_stack = false; }
        return QuestionToken{ limit_hits: limit_hits, had_run_out_of_stack: had_oos };
    }
    fn setFlowAnalysisDisabledAside(*_) {
        let frame = FlowDisabledFrame{ depth: _.depth };
        unsafe {
            const sl = _.c.flow_analysis_disabled.slice();
            let i: usize = 0;
            while (i < sl.len) : (i += 1) { frame.files.push(sl[i]); }
            _.c.flow_analysis_disabled.clear();
        }
        _.flow_analysis_disabled_around.push(move frame);
    }
    fn endQuestion(*_, tok: QuestionToken): GaveUp? {
        _.depth -= 1;
        if (_.depth == 0) {
            unsafe { if (_.c.hooks.end_stack_fn != null) _.c.hooks.end_stack_fn.?(_.c.hooks.ctx, _.stack_base_of_task); }
            _.stats.asked += 1;
        }
        if (unsafe { _.c.leaves_depth_limit_unreported && _.c.instantiation_limit_hits != tok.limit_hits }) { _.unstable_answers += 1; }
        const ends_visit = _.forgetWhatAQuestionLeaves();
        const ran_out = unsafe { _.c.ran_out_of_stack };
        unsafe { _.c.ran_out_of_stack = tok.had_run_out_of_stack; }
        if (ran_out) _.lacks_stack = true;
        const is_flow_disabled = unsafe { !_.c.flow_analysis_disabled.isEmpty() };
        if (is_flow_disabled || !_.flow_analysis_disabled_around.isEmpty()) { _.putFlowAnalysisDisabledBack(); }
        if (ends_visit) return .Unresolved;
        if (ran_out) return .OutOfStack;
        if (is_flow_disabled) return .FlowAnalysisDisabled;
        return null;
    }
    fn putFlowAnalysisDisabledBack(*_) {
        unsafe { _.c.flow_analysis_disabled.clear(); }
        const n = _.flow_analysis_disabled_around.len;
        if (n > 0) {
            let frames = _.flow_analysis_disabled_around.sliceMut();
            if (frames[n - 1].depth == _.depth) {
                const sl = frames[n - 1].files.slice();
                let i: usize = 0;
                while (i < sl.len) : (i += 1) { unsafe { _.c.flow_analysis_disabled.push(sl[i]); } }
                frames[n - 1].~init();
                _.flow_analysis_disabled_around.len -= 1;
            }
        }
    }
    fn refuseQuestion(*_): GaveUp {
        const reason: GaveUp = if (_.answers_nothing) .Unresolved else .OutOfStack;
        _.noteGaveUp(reason, _.depth == 0);
        return reason;
    }
    fn noteGaveUp(*_, reason: GaveUp, is_outermost: bool) {
        if (!reason.isFunctionOfKey()) _.unstable_answers += 1;
        if (is_outermost) {
            _.stats.gave_up[reason.idx()] += 1;
        } else { _.stats.members_gave_up[reason.idx()] += 1; }
    }
    fn noteAnswerIsKnown(*_) {
        if (_.depth == 0) {
            _.stats.asked += 1;
        } else { * = _.forgetWhatAQuestionLeaves(); }
    }
    fn giveUpAsKnown(*_, reason: GaveUp): GaveUp {
        if (_.answers_nothing || _.lacks_stack) return _.refuseQuestion();
        const tok = _.beginQuestion();
        const ended = _.endQuestion(tok);
        const final_reason = if (ended != null) ended.? else reason;
        _.noteGaveUp(final_reason, _.depth == 0);
        return final_reason;
    }
    fn noteInferredMember(*_) { _.has_met_inferred_member = true; }
    fn findGaveUp(ty: TypeId, question: TypeQuestion): GaveUp? {
        if (_.memo.gave_up.isEmpty()) return null;
        return _.memo.findGaveUp(ty, question);
    }
    fn findKnownIdentity(ty: TypeId): TypeIdentity? { if (ta := _.kept.findType(ty)) return ta.identity; return null; }
    fn rememberIdentity(*_, ty: TypeId, identity: TypeIdentity, unstable_before: u64) {
        if (_.unstable_answers == unstable_before) {
            const row = _.kept.typeRow(ty);
            let sl = _.kept.types.sliceMut();
            sl[row].identity = identity;
        }
    }
    fn countUnstableAnswers(): u64 { return _.unstable_answers; }
    fn findKeptFact(ty: TypeId, fact: KeptFact): bool? {
        const ta = _.kept.findType(ty);
        if (ta == null) return null;
        const shift: u3 = switch (fact) { .HasInstance => 0, .IsPlainObject => 2, .IsCallable => 4, .IsConstructable => 6 };
        const bits = ta.?.facts >> shift;
        if ((bits & 1) == 0) return null;
        return (bits & 2) != 0;
    }
    fn keepFact(*_, ty: TypeId, fact: KeptFact, holds: bool, unstable_before: u64): bool {
        if (_.unstable_answers != unstable_before) return false;
        const row = _.kept.typeRow(ty);
        const shift: u3 = switch (fact) { .HasInstance => 0, .IsPlainObject => 2, .IsCallable => 4, .IsConstructable => 6 };
        const mask: u8 = (1 | (if (holds) (@as(u8, 2)) else (@as(u8, 0)))) << shift;
        let sl = _.kept.types.sliceMut();
        sl[row].facts |= mask;
        return true;
    }
    fn fileId(): FileId { return _.file; }
    fn atomBytes(atom: Atom): []const u8 {
        unsafe { if (f := _.c.hooks.atom_bytes_fn) return f(_.c.hooks.ctx, atom); }
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }
    fn role(file: FileId): FileRole { if (file < _.inputs.roles.len) return _.inputs.roles[file]; return .TypesOnly; }
    fn isStackLow(): bool { return unsafe { _.c.isStackLow() }; }
    fn limit(lim: QueryLimit): u64 { return _.inputs.limits.get(lim); }
    fn noteWalkEndedBy(*_, lim: QueryLimit) { _.stats.limit_hits[lim.idx()] +|= 1; }
    fn statistics(): QueryStatistics {
        let out = _.stats;
        const cur_cycles = unsafe { _.c.closedCycleCount() };
        const cur_unions = unsafe { _.c.unionMembersCompared() };
        out.closed_cycles = (cur_cycles -% _.closed_cycles_before) +% _.stats.closed_cycles;
        out.union_members_compared = (cur_unions - _.union_members_compared_before) + _.stats.union_members_compared;
        return out;
    }
    fn addStatisticsOfPart(*_, of_part: QueryStatistics) { _.stats.add(of_part); }
    fn makeSharedIndex(*_, number: usize) {
        unsafe { if (_.c.hooks.make_shared_index_fn != null) _.c.hooks.make_shared_index_fn.?(_.c.hooks.ctx, _.file, number); }
    }
    fn endSharingIndexes(*_) { unsafe { if (_.c.hooks.end_sharing_indexes_fn != null) _.c.hooks.end_sharing_indexes_fn.?(_.c.hooks.ctx); } }
    fn discard(*_) { unsafe { if (_.c.hooks.discard_until_recheck_fn != null) _.c.hooks.discard_until_recheck_fn.?(_.c.hooks.ctx); } }
    fn canonicalSymbol(file: FileId, symbol: SymbolId): Sym {
        unsafe { if (f := _.c.hooks.canonical_symbol_fn) return f(_.c.hooks.ctx, file, symbol); }
        return symbol;
    }
    fn classOfBinding(symbol: Sym): ClassRef? {
        unsafe { if (f := _.c.hooks.class_of_binding_fn) return f(_.c.hooks.ctx, symbol); }
        return null;
    }
    fn resolved(ty: TypeId): CheckedType {
        if (ty == TYPE_ID_UNRESOLVED) return CheckedType{ Err: .Unresolved };
        if (unsafe { _.c.isErrorType(ty) }) return CheckedType{ Err: .ErrorType };
        return CheckedType{ Ok: ty };
    }
    fn requireLiveExpression(expression: ExprId): GaveUp? {
        let parent = Parent.None; unsafe { if (f := _.c.hooks.parent_of_expr_fn) parent = f(_.c.hooks.ctx, _.file, expression); }
        const is_unreached = switch (parent) { .None => true, else => false };
        let is_dead = false; unsafe { if (f := _.c.hooks.is_dead_expr_fn) is_dead = f(_.c.hooks.ctx, _.file, expression); }
        if (is_unreached || is_dead) return .UnreachedNode;
        return null;
    }
    fn expressionType(*_, expression: ExprId): CheckedType {
        if (_.depth == 0 && !_.answers_nothing && !_.lacks_stack) {
            if (g := _.requireLiveExpression(expression)) return CheckedType{ Err: g };
            let left_ty: TypeId? = null; unsafe { if (f := _.c.hooks.type_left_by_check_fn) left_ty = f(_.c.hooks.ctx, _.file, expression); }
            if (ty := left_ty) return _.resolved(ty);
        }
        if (_.answers_nothing || _.lacks_stack) return CheckedType{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed: CheckedType = CheckedType{ Err: .UnreachedNode };
        if (_.requireLiveExpression(expression) == null) {
            let raw: TypeId = TYPE_ID_ANY; unsafe { if (f := _.c.hooks.type_of_expr_fn) raw = f(_.c.hooks.ctx, _.file, expression); }
            computed = _.resolved(raw);
        }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) CheckedType{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn predictedExpressionType(*_, expression: ExprId): CheckedType {
        const checked_res = _.expressionType(expression);
        let checked: TypeId = TYPE_ID_ANY;
        switch (checked_res) { .Ok t => { checked = t; } .Err g => return CheckedType{ Err: g } }
        if (_.answers_nothing || _.lacks_stack) return CheckedType{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let inferred: TypeId = checked; unsafe { if (f := _.c.hooks.infer_expr_type_fn) inferred = f(_.c.hooks.ctx, expression, checked); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) CheckedType{ Err: ended.? } else CheckedType{ Ok: inferred };
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn contextualType(*_, expression: ExprId): OptTypeResult {
        const sl = _.memo.contextual_types.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].expr == expression) {
                return switch (sl[i].res) {
                    .Ok v => { _.noteAnswerIsKnown(); return OptTypeResult{ Ok: v }; }
                    .Err r => OptTypeResult{ Err: _.giveUpAsKnown(r) },
                };
            }
        }
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) return OptTypeResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed = OptTypeResult{ Err: .UnreachedNode };
        if (_.requireLiveExpression(expression) == null) { computed = _.computeContextualType(expression, false); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) OptTypeResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) { _.memo.contextual_types.push(ContextTypeMemoEntry{ expr: expression, res: ans }); }
        return ans;
    }
    fn contextualTypeOfSettledValue(*_, expression: ExprId): OptTypeResult {
        if (_.answers_nothing || _.lacks_stack) return OptTypeResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed = OptTypeResult{ Err: .UnreachedNode };
        if (_.requireLiveExpression(expression) == null) { computed = _.computeContextualType(expression, true); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) OptTypeResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn isWrittenUnderTypeVariable(*_, expression: ExprId): BoolResult {
        if (_.answers_nothing || _.lacks_stack) return BoolResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed = BoolResult{ Err: .UnreachedNode };
        if (_.requireLiveExpression(expression) == null) {
            let outer: u32 = 0; unsafe { if (f := _.c.hooks.begin_recheck_fn) outer = f(_.c.hooks.ctx); }
            const is_pushed = _.pushEnclosingLiteralContext(expression);
            let plain_opt: TypeId? = null; unsafe { if (f := _.c.hooks.contextual_type_fn) plain_opt = f(_.c.hooks.ctx, _.file, expression, false); }
            if (is_pushed) { unsafe { if (_.c.hooks.pop_contextual_fn != null) _.c.hooks.pop_contextual_fn.?(_.c.hooks.ctx); } }
            unsafe { if (_.c.hooks.end_recheck_fn != null) _.c.hooks.end_recheck_fn.?(_.c.hooks.ctx, outer); }
            if (plain := plain_opt) {
                switch (_.withoutNullish(plain)) {
                    .Ok p => { computed = BoolResult{ Ok: (unsafe { _.c.flagsOf(p) } & TF_INSTANTIABLE) != 0 }; }
                    .Err g => { computed = BoolResult{ Err: g }; }
                }
            } else { computed = BoolResult{ Ok: false }; }
        }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) BoolResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn computeContextualType(*_, expression: ExprId, is_settled: bool): OptTypeResult {
        let outer: u32 = 0; unsafe { if (f := _.c.hooks.begin_recheck_fn) outer = f(_.c.hooks.ctx); }
        const is_pushed = _.pushEnclosingLiteralContext(expression);
        let plain_opt: TypeId? = null; unsafe { if (f := _.c.hooks.contextual_type_fn) plain_opt = f(_.c.hooks.ctx, _.file, expression, false); }
        let apparent_opt: TypeId? = null;
        if (p := plain_opt) {
            if (is_pushed) { unsafe { if (_.c.hooks.push_contextual_fn != null) _.c.hooks.push_contextual_fn.?(_.c.hooks.ctx, _.file, expression, p); } }
            apparent_opt = p; unsafe { if (f := _.c.hooks.apparent_contextual_fn) apparent_opt = f(_.c.hooks.ctx, _.file, expression); }
            if (is_pushed) { unsafe { if (_.c.hooks.pop_contextual_fn != null) _.c.hooks.pop_contextual_fn.?(_.c.hooks.ctx); } }
        }
        if (is_pushed) { unsafe { if (_.c.hooks.pop_contextual_fn != null) _.c.hooks.pop_contextual_fn.?(_.c.hooks.ctx); } }
        unsafe { if (_.c.hooks.end_recheck_fn != null) _.c.hooks.end_recheck_fn.?(_.c.hooks.ctx, outer); }
        if (plain_opt == null || apparent_opt == null) return OptTypeResult{ Ok: null };
        let plain = plain_opt.?;
        let apparent = apparent_opt.?;
        if (is_settled) { plain = unsafe { _.c.awaited(plain) }; apparent = unsafe { _.c.awaited(apparent) }; }
        switch (_.withoutNullish(plain)) { .Ok v => { plain = v; } .Err g => return OptTypeResult{ Err: g } }
        switch (_.withoutNullish(apparent)) { .Ok v => { apparent = v; } .Err g => return OptTypeResult{ Err: g } }
        if (plain == TYPE_ID_NEVER || apparent == TYPE_ID_NEVER) return OptTypeResult{ Ok: null };
        if (_.everyTypeHasFlag(plain, TF_PRIMITIVE)) return OptTypeResult{ Ok: plain };
        if (!unsafe { _.c.isUnion(apparent) }) return OptTypeResult{ Ok: apparent };
        return OptTypeResult{ Ok: null };
    }
    fn everyTypeHasFlag(ty: TypeId, flag: u64): bool {
        const parts = unsafe { _.c.parts(ty) };
        if (parts.len == 0) return (unsafe { _.c.flagsOf(ty) } & flag) != 0;
        let i: usize = 0;
        while (i < parts.len) : (i += 1) { if ((unsafe { _.c.flagsOf(parts[i]) } & flag) == 0) return false; }
        return true;
    }
    fn enclosingLiteral(expression: ExprId): ExprId? {
        let parent = Parent.None; unsafe { if (f := _.c.hooks.parent_of_expr_fn) parent = f(_.c.hooks.ctx, _.file, expression); }
        let literal: ExprId = NONE_ID;
        switch (parent) {
            .Prop prop => { literal = NONE_ID; unsafe { if (f := _.c.hooks.prop_owner_fn) literal = f(_.c.hooks.ctx, _.file, prop); } }
            .Expr outer => { literal = outer; }
            .None => return null,
        }
        if (literal == NONE_ID) return null;
        let kind = ExprKind.Other; unsafe { if (f := _.c.hooks.expr_kind_fn) kind = f(_.c.hooks.ctx, _.file, literal); }
        return switch (kind) { .Object => literal, .Array => literal, else => null };
    }
    fn pushEnclosingLiteralContext(*_, expression: ExprId): bool {
        const lit = _.enclosingLiteral(expression);
        if (lit == null) return false;
        const has_ctx = _.literalContext(lit.?);
        if (!has_ctx.found) return false;
        unsafe { if (_.c.hooks.push_contextual_fn != null) _.c.hooks.push_contextual_fn.?(_.c.hooks.ctx, _.file, lit.?, has_ctx.ty); }
        return true;
    }
    fn literalContext(*_, literal: ExprId): LiteralCtxLookup {
        const sl = _.memo.literal_contexts.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].expr == literal) return LiteralCtxLookup{ found: true, ty: sl[i].expected }; }
        if (_.isStackLow() || unsafe { !_.c.flow_analysis_disabled.isEmpty() }) return LiteralCtxLookup{};
        const is_pushed = _.pushEnclosingLiteralContext(literal);
        let expected: TypeId? = null; unsafe { if (f := _.c.hooks.contextual_type_fn) expected = f(_.c.hooks.ctx, _.file, literal, true); }
        if (is_pushed) { unsafe { if (_.c.hooks.pop_contextual_fn != null) _.c.hooks.pop_contextual_fn.?(_.c.hooks.ctx); } }
        let is_unresolved = false;
        if (e := expected) { is_unresolved = e == TYPE_ID_UNRESOLVED; }
        const is_final = unsafe { _.c.flow_analysis_disabled.isEmpty() && !_.c.ran_out_of_stack } && !is_unresolved;
        if (!is_final) return LiteralCtxLookup{};
        _.memo.literal_contexts.push(LiteralCtxMemoEntry{ expr: literal, expected: expected });
        return LiteralCtxLookup{ found: true, ty: expected };
    }
    fn jsxAttributesType(*_, element: ExprId): OptTypeResult {
        if (_.answers_nothing || _.lacks_stack) return OptTypeResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed = OptTypeResult{ Err: .UnreachedNode };
        if (_.requireLiveExpression(element) == null) { computed = _.computeJsxAttributesType(element); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) OptTypeResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn computeJsxAttributesType(*_, element: ExprId): OptTypeResult {
        const props_res = _.findJsxPropsType(element);
        let declared_opt: TypeId? = null;
        switch (props_res) { .Ok v => { declared_opt = v; } .Err g => return OptTypeResult{ Err: g } }
        if (declared_opt == null) return OptTypeResult{ Ok: null };
        let declared = declared_opt.?;
        switch (_.withoutNullish(declared)) { .Ok v => { declared = v; } .Err g => return OptTypeResult{ Err: g } }
        if (declared == TYPE_ID_NEVER) return OptTypeResult{ Ok: null };
        let outer: u32 = 0; unsafe { if (f := _.c.hooks.begin_recheck_fn) outer = f(_.c.hooks.ctx); }
        const matching = declared;
        unsafe { if (_.c.hooks.end_recheck_fn != null) _.c.hooks.end_recheck_fn.?(_.c.hooks.ctx, outer); }
        return switch (_.resolved(matching)) { .Ok t => OptTypeResult{ Ok: t }, .Err g => OptTypeResult{ Err: g }, };
    }
    fn findJsxPropsType(*_, element: ExprId): OptTypeResult {
        let kind = ExprKind.Other; unsafe { if (f := _.c.hooks.expr_kind_fn) kind = f(_.c.hooks.ctx, _.file, element); }
        let tag: ExprId = NONE_ID;
        switch (kind) { .Jsx t => { tag = t; } else => return OptTypeResult{ Ok: null } }
        if (tag == NONE_ID) return OptTypeResult{ Ok: null };
        let is_intrinsic = false; unsafe { if (f := _.c.hooks.jsx_is_intrinsic_fn) is_intrinsic = f(_.c.hooks.ctx, _.file, tag); }
        if (is_intrinsic) {
            let attr: TypeId? = null; unsafe { if (f := _.c.hooks.jsx_intrinsic_attr_fn) attr = f(_.c.hooks.ctx, _.file, element, tag); }
            return OptTypeResult{ Ok: attr };
        }
        let found = ResolvedSig{}; unsafe { if (f := _.c.hooks.resolved_sig_fn) found = f(_.c.hooks.ctx, _.file, element); }
        if (found.sig == null) { return switch (_.resolved(found.ret)) { .Ok => OptTypeResult{ Ok: null }, .Err g => OptTypeResult{ Err: g }, }; }
        const sig = found.sig.?;
        let ref_kind = JsxReferenceKind.Function; unsafe { if (f := _.c.hooks.jsx_ref_kind_fn) ref_kind = f(_.c.hooks.ctx, _.file, tag); }
        const prop_name = switch (ref_kind) {
            .Component => if (unsafe { _.c.hooks.jsx_name_from_container_fn != null }) unsafe { _.c.hooks.jsx_name_from_container_fn.?(_.c.hooks.ctx, _.file, element, KNOWN_ELEMENT_ATTRIBUTES_PROPERTY) } else JsxName.Missing,
            else => JsxName.Missing,
        };
        return switch (prop_name) {
            .Missing => OptTypeResult{ Ok: if (unsafe { _.c.hooks.first_param_type_fn != null }) unsafe { _.c.hooks.first_param_type_fn.?(_.c.hooks.ctx, sig, TYPE_ID_UNKNOWN) } else TYPE_ID_UNKNOWN },
            .Empty => OptTypeResult{ Ok: if (unsafe { _.c.hooks.sig_return_fn != null }) unsafe { _.c.hooks.sig_return_fn.?(_.c.hooks.ctx, sig) } else TYPE_ID_ANY },
            .Name name => OptTypeResult{ Ok: if (unsafe { _.c.hooks.jsx_props_from_member_fn != null }) unsafe { _.c.hooks.jsx_props_from_member_fn.?(_.c.hooks.ctx, sig, name) } else null },
        };
    }
    fn withoutNullish(*_, ty_in: TypeId): CheckedType {
        let ty = ty_in;
        switch (_.resolved(ty)) { .Ok v => { ty = v; } .Err g => return CheckedType{ Err: g } }
        if (!unsafe { _.c.isUnion(ty) }) { return CheckedType{ Ok: if (unsafe { _.c.isNullish(ty) }) TYPE_ID_NEVER else ty }; }
        const is_many = unsafe { _.c.parts(ty).len > 8 };
        if (is_many) {
            const sl = _.memo.unions_without_nullish.slice();
            let i: usize = 0;
            while (i < sl.len) : (i += 1) { if (sl[i].ty == ty) return CheckedType{ Ok: sl[i].filtered }; }
        }
        let filtered: TypeId? = null;
        if (is_many) {
            let growth: GrowthInfo? = null; unsafe { if (f := _.c.hooks.growth_of_fn) growth = f(_.c.hooks.ctx, ty); }
            if (g := growth) {
                const sl = _.memo.unions_without_nullish.slice();
                let i: usize = 0;
                while (i < sl.len) : (i += 1) {
                    if (sl[i].ty == g.from_ty) {
                        const keeps = !unsafe { _.c.isNullish(g.added) };
                        filtered = null; unsafe { if (f := _.c.hooks.filter_grown_union_fn) filtered = f(_.c.hooks.ctx, ty, g, sl[i].filtered, keeps); }
                        break;
                    }
                }
            }
        }
        let result = ty; if (v := filtered) { result = v; } else { unsafe { if (f := _.c.hooks.filter_non_nullish_fn) result = f(_.c.hooks.ctx, ty); } }
        if (is_many) _.memo.unions_without_nullish.push(UnionNoNullMemoEntry{ ty: ty, filtered: result });
        return CheckedType{ Ok: result };
    }
    fn unionOf(*_, members: []const TypeId): CheckedType {
        let i: usize = 0;
        while (i < members.len) : (i += 1) { switch (_.resolved(members[i])) { .Ok => {} .Err g => return CheckedType{ Err: g } } }
        let u = TYPE_ID_NEVER; unsafe { if (f := _.c.hooks.union_of_fn) u = f(_.c.hooks.ctx, members); }
        return CheckedType{ Ok: u };
    }
    fn isAssignable(*_, source_in: TypeId, target_in: TypeId): BoolResult {
        if (_.answers_nothing || _.lacks_stack) return BoolResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed = BoolResult{ Ok: false };
        let ok_res = true;
        let source = source_in;
        let target = target_in;
        switch (_.resolved(source)) { .Ok v => { source = v; } .Err g => { computed = BoolResult{ Err: g }; ok_res = false; } }
        if (ok_res) { switch (_.resolved(target)) { .Ok v => { target = v; } .Err g => { computed = BoolResult{ Err: g }; ok_res = false; } } }
        if (ok_res) {
            const limits_hit = unsafe { _.c.countLimitsHit() };
            unsafe { _.c.relation_entries_for_query = MAX_RELATION_ENTRIES; }
            let rel = BoolResult{ Ok: false }; unsafe { if (f := _.c.hooks.try_related_fn) rel = f(_.c.hooks.ctx, source, target, .Assignable); }
            unsafe { _.c.relation_entries_for_query = null; }
            if (unsafe { _.c.countLimitsHit() } != limits_hit) {
                computed = BoolResult{ Err: .ErrorType };
            } else { computed = switch (rel) { .Ok b => BoolResult{ Ok: b }, .Err => BoolResult{ Err: .Unresolved } }; }
        }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) BoolResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn canBeAsserted(*_, source_in: TypeId, target_in: TypeId): BoolResult {
        if (_.answers_nothing || _.lacks_stack) return BoolResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed = BoolResult{ Ok: false };
        let ok_res = true;
        let source = source_in;
        let target = target_in;
        switch (_.resolved(source)) { .Ok v => { source = v; } .Err g => { computed = BoolResult{ Err: g }; ok_res = false; } }
        if (ok_res) { switch (_.resolved(target)) { .Ok v => { target = v; } .Err g => { computed = BoolResult{ Err: g }; ok_res = false; } } }
        if (ok_res) {
            let r1 = BoolResult{ Ok: false }; unsafe { if (f := _.c.hooks.try_related_fn) r1 = f(_.c.hooks.ctx, target, source, .Comparable); }
            switch (r1) {
                .Ok b1 => {
                    if (b1) {
                        computed = BoolResult{ Ok: true };
                    } else {
                        let r2 = BoolResult{ Ok: false }; unsafe { if (f := _.c.hooks.try_related_fn) r2 = f(_.c.hooks.ctx, source, target, .Comparable); }
                        computed = switch (r2) { .Ok b2 => BoolResult{ Ok: b2 }, .Err => BoolResult{ Err: .Unresolved } };
                    }
                }
                .Err => { computed = BoolResult{ Err: .Unresolved }; }
            }
        }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) BoolResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn memberAccess(*_, access: ExprId): MemberLookupResult {
        const sl = _.memo.member_accesses.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].expr == access) {
                return switch (sl[i].res) {
                    .Ok v => { _.noteAnswerIsKnown(); return MemberLookupResult{ Ok: v }; }
                    .Err r => MemberLookupResult{ Err: _.giveUpAsKnown(r) },
                };
            }
        }
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) return MemberLookupResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed = MemberLookupResult{ Err: .UnreachedNode };
        if (_.requireLiveExpression(access) == null) {
            computed = MemberLookupResult{ Ok: MemberLookup{} }; unsafe { if (f := _.c.hooks.compute_member_access_fn) computed = f(_.c.hooks.ctx, access); }
        }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) MemberLookupResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) { _.memo.member_accesses.push(MemberAccessMemoEntry{ expr: access, res: ans }); }
        return ans;
    }
    fn resolvedCall(*_, call: ExprId): CallTargetResult {
        const sl = _.memo.resolved_calls.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].expr == call) {
                return switch (sl[i].res) {
                    .Ok v => { _.noteAnswerIsKnown(); return CallTargetResult{ Ok: v }; }
                    .Err r => CallTargetResult{ Err: _.giveUpAsKnown(r) },
                };
            }
        }
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) return CallTargetResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed = CallTargetResult{ Err: .UnreachedNode };
        if (_.requireLiveExpression(call) == null) {
            computed = CallTargetResult{ Ok: null }; unsafe { if (f := _.c.hooks.compute_resolved_call_fn) computed = f(_.c.hooks.ctx, call); }
        }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) CallTargetResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) { _.memo.resolved_calls.push(ResolvedCallMemoEntry{ expr: call, res: ans }); }
        return ans;
    }
    fn onlyDeclarationCalled(*_, call: ExprId): FunctionRef? {
        const sl = _.memo.only_declarations_called.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].expr == call) {
                return switch (sl[i].res) { .Ok v => { _.noteAnswerIsKnown(); return v; } .Err r => { * = _.giveUpAsKnown(r); return null; } };
            }
        }
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) { * = _.refuseQuestion(); return null; }
        const tok = _.beginQuestion();
        let computed = FunctionRefResult{ Err: .UnreachedNode };
        if (_.requireLiveExpression(call) == null) {
            let fref: FunctionRef? = null; unsafe { if (f := _.c.hooks.compute_only_decl_called_fn) fref = f(_.c.hooks.ctx, call); }
            computed = FunctionRefResult{ Ok: fref };
        }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) FunctionRefResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) { _.memo.only_declarations_called.push(OnlyDeclCalledMemoEntry{ expr: call, res: ans }); }
        return switch (ans) { .Ok v => v, .Err => null };
    }
    fn isInt32Written(): bool { unsafe { if (f := _.c.hooks.is_int32_written_fn) return f(_.c.hooks.ctx); } return false; }
    fn writtenParameters(*_, function: FunctionRef): []const WrittenParameter {
        const sl = _.memo.written_parameters.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].func.file == function.file && sl[i].func.function == function.function) return sl[i].params; }
        const unstable_before = _.unstable_answers;
        let params: []const WrittenParameter = []; unsafe { if (f := _.c.hooks.compute_written_params_fn) params = f(_.c.hooks.ctx, function); }
        if (_.unstable_answers == unstable_before) { _.memo.written_parameters.push(WrittenParamsMemoEntry{ func: function, params: params }); }
        return params;
    }
    fn askWritten(*_, file: FileId, node: TypeNodeId): WrittenType {
        if (_.answers_nothing || _.lacks_stack) return WrittenType{ GaveUp: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed: WrittenType = .Unwritten; unsafe { if (f := _.c.hooks.compute_written_type_fn) computed = f(_.c.hooks.ctx, file, node); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) WrittenType{ GaveUp: ended.? } else computed;
        switch (ans) { .GaveUp reason => _.noteGaveUp(reason, _.depth == 0), else => {} }
        return ans;
    }
    fn writtenResult(*_, function: FunctionRef): WrittenType {
        const sl = _.memo.written_results.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].func.file == function.file && sl[i].func.function == function.function) return sl[i].written; }
        const unstable_before = _.unstable_answers;
        let ann: TypeNodeId = NONE_ID; unsafe { if (f := _.c.hooks.fn_ret_annotation_fn) ann = f(_.c.hooks.ctx, function); }
        const written = _.askWritten(function.file, ann);
        if (_.unstable_answers == unstable_before) { _.memo.written_results.push(WrittenResultMemoEntry{ func: function, written: written }); }
        return written;
    }
    fn constantEnumAccess(*_, access: ExprId): EnumValueResult {
        if (_.answers_nothing || _.lacks_stack) return EnumValueResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed = EnumValueResult{ Err: .UnreachedNode };
        if (_.requireLiveExpression(access) == null) {
            let v: EnumValue? = null; unsafe { if (f := _.c.hooks.compute_const_enum_access_fn) v = f(_.c.hooks.ctx, access); }
            computed = EnumValueResult{ Ok: v };
        }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) EnumValueResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn accessedEnumMember(*_, access: ExprId): EnumMemberResult {
        if (_.answers_nothing || _.lacks_stack) return EnumMemberResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed = EnumMemberResult{ Err: .UnreachedNode };
        if (_.requireLiveExpression(access) == null) {
            let v: EnumMemberId? = null; unsafe { if (f := _.c.hooks.compute_accessed_enum_member_fn) v = f(_.c.hooks.ctx, access); }
            computed = EnumMemberResult{ Ok: v };
        }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) EnumMemberResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn enumMemberValue(*_, member: EnumMemberId): EnumConstResult {
        if (_.answers_nothing || _.lacks_stack) return EnumConstResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let v: EnumConstant? = null; unsafe { if (f := _.c.hooks.compute_enum_const_fn) v = f(_.c.hooks.ctx, _.file, member); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) EnumConstResult{ Err: ended.? } else EnumConstResult{ Ok: v };
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn writtenType(*_, node: TypeNodeId): WrittenType { return _.askWritten(_.file, node); }
    fn parameterType(*_, parameter: ParamId): CheckedType {
        if (_.answers_nothing || _.lacks_stack) return CheckedType{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let raw: TypeId = TYPE_ID_ANY; unsafe { if (f := _.c.hooks.param_type_fn) raw = f(_.c.hooks.ctx, _.file, parameter); }
        let computed = _.resolved(raw);
        switch (computed) {
            .Ok ty => {
                let inf: TypeId = ty; unsafe { if (f := _.c.hooks.infer_param_type_fn) inf = f(_.c.hooks.ctx, _.file, parameter, ty); }
                computed = CheckedType{ Ok: inf };
            }
            .Err => {}
        }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) CheckedType{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn bindingType(*_, pattern: PatId): CheckedType {
        if (_.answers_nothing || _.lacks_stack) return CheckedType{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let raw: TypeId = TYPE_ID_ANY; unsafe { if (f := _.c.hooks.pat_type_fn) raw = f(_.c.hooks.ctx, _.file, pattern); }
        let computed = _.resolved(raw);
        switch (computed) {
            .Ok ty => {
                let inf: TypeId = ty; unsafe { if (f := _.c.hooks.infer_binding_type_fn) inf = f(_.c.hooks.ctx, pattern, ty); }
                computed = CheckedType{ Ok: inf };
            }
            .Err => {}
        }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) CheckedType{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn whatUsesOfFieldSay(*_, shape: ClassShape, member: ClassMember): CheckedType {
        let cls_ref = ClassRef{};
        switch (shape.declaration) { .Class c => { cls_ref = c; } else => return CheckedType{ Ok: TYPE_ID_ANY } }
        let field: Atom = 0;
        switch (member.name) { .String f => { field = f; } else => return CheckedType{ Ok: TYPE_ID_ANY } }
        if (cls_ref.file != _.file) return CheckedType{ Ok: TYPE_ID_ANY };
        switch (member.source) {
            .ThisStore => {}
            .Member => {}
            else => return CheckedType{ Ok: TYPE_ID_ANY },
        }
        let pos_opt: u32? = 0; unsafe { if (f := _.c.hooks.member_pos_fn) pos_opt = f(_.c.hooks.ctx, _.file, member.source); }
        if (pos_opt == null) return CheckedType{ Ok: TYPE_ID_ANY };
        if (_.answers_nothing || _.lacks_stack) return CheckedType{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let said_raw: TypeId = TYPE_ID_ANY; unsafe { if (f := _.c.hooks.infer_field_type_fn) said_raw = f(_.c.hooks.ctx, cls_ref, field, pos_opt.?); }
        const ended = _.endQuestion(tok);
        if (r := ended) { _.noteGaveUp(r, _.depth == 0); return CheckedType{ Err: r }; }
        let int32_ty: TypeId? = null; unsafe { if (f := _.c.hooks.int32_type_fn) int32_ty = f(_.c.hooks.ctx); }
        const parts = unsafe { _.c.parts(said_raw) };
        let names_list = false;
        let holds_numbers_alone = true;
        let pi: usize = 0;
        while (pi < parts.len) : (pi += 1) {
            const part = parts[pi];
            if (!unsafe { _.c.isArray(part) }) {
                if ((unsafe { _.c.flagsOf(part) } & TF_OBJECT) != 0) return CheckedType{ Ok: TYPE_ID_ANY };
                continue;
            }
            names_list = true;
            const elem = unsafe { _.c.arrayElement(part) };
            if (e := elem) {
                if (!_.everyElementIsNumberOrInt32(e, int32_ty)) holds_numbers_alone = false;
            } else { holds_numbers_alone = false; }
        }
        if (!(names_list && holds_numbers_alone)) return CheckedType{ Ok: said_raw };
        if (_.answers_nothing || _.lacks_stack) return CheckedType{ Err: _.refuseQuestion() };
        const tok2 = _.beginQuestion();
        let names_alone: bool = false; unsafe { if (f := _.c.hooks.are_names_alone_read_off_field_fn) names_alone = f(_.c.hooks.ctx, cls_ref, field); }
        const ended2 = _.endQuestion(tok2);
        if (r := ended2) { _.noteGaveUp(r, _.depth == 0); return CheckedType{ Err: r }; }
        return CheckedType{ Ok: if (names_alone) said_raw else TYPE_ID_ANY };
    }
    fn everyElementIsNumberOrInt32(ty: TypeId, int32_ty: TypeId?): bool {
        const parts = unsafe { _.c.parts(ty) };
        if (parts.len == 0) {
            if (unsafe { _.c.isNumberLike(ty) }) return true;
            if (i32_t := int32_ty) return ty == i32_t;
            return false;
        }
        let i: usize = 0;
        while (i < parts.len) : (i += 1) {
            const p = parts[i];
            const is_i32 = if (int32_ty != null) (p == int32_ty.?) else false;
            if (!unsafe { _.c.isNumberLike(p) } && !is_i32) return false;
        }
        return true;
    }
    fn typeFromLaterFieldStores(*_, shape: ClassShape, member: ClassMember): CheckedType {
        if (!_.canAskAboutField(shape, member)) return CheckedType{ Ok: TYPE_ID_ANY };
        switch (member.name) {
            .String field => {
                unsafe { if (f := _.c.hooks.find_type_stored_later_fn) return f(_.c.hooks.ctx, shape.declaration, field); } return CheckedType{ Ok: TYPE_ID_ANY };
            }
            else => return CheckedType{ Ok: TYPE_ID_ANY },
        }
    }
    fn typedArrayInNamedFields(*_, shape: ClassShape, member: ClassMember): TypeId {
        if (!_.canAskAboutField(shape, member)) return TYPE_ID_ANY;
        let field: Atom = 0;
        switch (member.name) { .String f => { field = f; } else => return TYPE_ID_ANY }
        if (!_.memo.has_typed_arrays_in_fields) {
            _.memo.has_typed_arrays_in_fields = true;
            unsafe { if (f := _.c.hooks.compute_typed_arrays_in_fields_fn) { f(_.c.hooks.ctx, *_.memo.typed_arrays_in_fields); }
            }
        }
        const sl = _.memo.typed_arrays_in_fields.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].field == field) { if (ty := sl[i].ty) return ty; return TYPE_ID_ANY; } }
        return TYPE_ID_ANY;
    }
    fn canAskAboutField(shape: ClassShape, member: ClassMember): bool {
        const is_stored = switch (member.source) { .ThisStore => true, .Member => true, else => false };
        return is_stored && member.side == .Instance && shape.declaration.fileId() == _.file;
    }
    fn usesSayWhatReadIs(*_, pattern: PatId, is_element: bool): bool {
        let has_refs: bool = true; unsafe { if (f := _.c.hooks.has_binding_refs_fn) has_refs = f(_.c.hooks.ctx, _.file, pattern); }
        if (!has_refs) return false;
        if (_.answers_nothing || _.lacks_stack) { * = _.refuseQuestion(); return false; }
        const tok = _.beginQuestion();
        let raw: TypeId = TYPE_ID_ANY; unsafe { if (f := _.c.hooks.pat_type_fn) raw = f(_.c.hooks.ctx, _.file, pattern); }
        const checked = _.resolved(raw);
        const ended = _.endQuestion(tok);
        if (r := ended) { _.noteGaveUp(r, _.depth == 0); return false; }
        let checked_ty: TypeId = TYPE_ID_ANY;
        switch (checked) { .Ok t => { checked_ty = t; } .Err g => { _.noteGaveUp(g, _.depth == 0); return false; } }
        if (!unsafe { _.c.isAny(checked_ty) }) return false;
        if (_.answers_nothing || _.lacks_stack) { * = _.refuseQuestion(); return false; }
        const tok2 = _.beginQuestion();
        let said: TypeId = TYPE_ID_ANY; unsafe { if (f := _.c.hooks.infer_binding_type_fn) said = f(_.c.hooks.ctx, pattern, TYPE_ID_ANY); }
        const ended2 = _.endQuestion(tok2);
        if (r := ended2) { _.noteGaveUp(r, _.depth == 0); return false; }
        if (unsafe { _.c.isAny(said) }) return false;
        const parts = unsafe { _.c.parts(said) };
        let has_array = false;
        let holds_numbers_alone = true;
        let all_primitive = parts.len > 0;
        let names_record = false;
        let i: usize = 0;
        while (i < parts.len) : (i += 1) {
            const part = parts[i];
            const is_arr = unsafe { _.c.isArray(part) };
            const fl = unsafe { _.c.flagsOf(part) };
            if ((fl & TF_PRIMITIVE) == 0) all_primitive = false;
            if ((fl & TF_OBJECT) != 0 && !is_arr) names_record = true;
            if (is_arr) {
                has_array = true;
                const elem = unsafe { _.c.arrayElement(part) };
                if (e := elem) {
                    if (!_.everyElementIsNumberOrInt32(e, null)) holds_numbers_alone = false;
                } else { holds_numbers_alone = false; }
            }
        }
        if (has_array && holds_numbers_alone) return false;
        if (all_primitive && is_element) return false;
        return !names_record;
    }
    fn usesSayListOfLists(*_, pattern: PatId): bool {
        let known: bool? = null; unsafe { if (f := _.c.hooks.lists_of_lists_known_fn) known = f(_.c.hooks.ctx, _.file, pattern); }
        if (k := known) return k;
        return _.computeUsesImplyNestedList(pattern);
    }
    fn computeUsesImplyNestedList(*_, pattern: PatId): bool {
        if (_.answers_nothing || _.lacks_stack) { * = _.refuseQuestion(); return false; }
        const tok = _.beginQuestion();
        let raw: TypeId = TYPE_ID_ANY; unsafe { if (f := _.c.hooks.pat_type_fn) raw = f(_.c.hooks.ctx, _.file, pattern); }
        const checked = _.resolved(raw);
        const ended = _.endQuestion(tok);
        if (r := ended) { _.noteGaveUp(r, _.depth == 0); return false; }
        let checked_ty: TypeId = TYPE_ID_ANY;
        switch (checked) { .Ok t => { checked_ty = t; } .Err g => { _.noteGaveUp(g, _.depth == 0); return false; } }
        if (!unsafe { _.c.isAny(checked_ty) }) return false;
        if (_.answers_nothing || _.lacks_stack) { * = _.refuseQuestion(); return false; }
        const tok2 = _.beginQuestion();
        let said: TypeId = TYPE_ID_ANY; unsafe { if (f := _.c.hooks.infer_binding_type_fn) said = f(_.c.hooks.ctx, pattern, TYPE_ID_ANY); }
        const ended2 = _.endQuestion(tok2);
        if (r := ended2) { _.noteGaveUp(r, _.depth == 0); return false; }
        const parts = unsafe { _.c.parts(said) };
        let names_list = false;
        let rows_may_be_texts = false;
        let i: usize = 0;
        while (i < parts.len) : (i += 1) {
            const part = parts[i];
            if ((unsafe { _.c.flagsOf(part) } & TF_NULLABLE) != 0) continue;
            const elem_opt = unsafe { _.c.arrayElement(part) };
            if (elem_opt == null) return false;
            const eparts = unsafe { _.c.parts(elem_opt.?) };
            let some_arr = false;
            let ei: usize = 0;
            while (ei < eparts.len) : (ei += 1) {
                const held = eparts[ei];
                const is_a = unsafe { _.c.isArray(held) };
                const fl = unsafe { _.c.flagsOf(held) };
                if (is_a) some_arr = true;
                if (!is_a && (fl & (TF_NULLABLE | TF_STRING_LIKE)) == 0) return false;
                if ((fl & TF_STRING_LIKE) != 0) rows_may_be_texts = true;
            }
            if (!some_arr) return false;
            names_list = true;
        }
        if (!names_list) return false;
        if (rows_may_be_texts) {
            if (_.answers_nothing || _.lacks_stack) { * = _.refuseQuestion(); return false; }
            const tok3 = _.beginQuestion();
            let under_nums: bool = false; unsafe { if (f := _.c.hooks.is_read_under_numbers_alone_fn) under_nums = f(_.c.hooks.ctx, pattern); }
            const ended3 = _.endQuestion(tok3);
            if (r := ended3) { _.noteGaveUp(r, _.depth == 0); return false; }
            if (!under_nums) return false;
        }
        return true;
    }
    fn returnType(*_, function: FnId): CheckedType {
        if (_.answers_nothing || _.lacks_stack) return CheckedType{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let raw: TypeId = TYPE_ID_ANY; unsafe { if (f := _.c.hooks.return_type_of_fn_fn) raw = f(_.c.hooks.ctx, _.file, function); }
        let computed = _.resolved(raw);
        switch (computed) {
            .Ok ty => {
                let inf: TypeId = ty; unsafe { if (f := _.c.hooks.infer_result_type_fn) inf = f(_.c.hooks.ctx, _.file, function, ty); }
                computed = CheckedType{ Ok: inf };
            }
            .Err => {}
        }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) CheckedType{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn writtenVariableType(*_, symbol: Sym): WrittenType {
        if (known := _.kept.getVar(symbol)) { if (_.depth == 0) _.stats.asked += 1; return known; }
        if (_.depth == 0) _.stats.asked += 1;
        if (stored := _.memo.getVar(symbol)) return stored;
        const unstable_before = _.unstable_answers;
        _.depth += 1;
        let written: WrittenType = .Unwritten; unsafe { if (f := _.c.hooks.compute_written_var_type_fn) written = f(_.c.hooks.ctx, symbol); }
        _.depth -= 1;
        const is_answer = !written.isGaveUp();
        if (_.unstable_answers != unstable_before) {
            if (is_answer && _.memo.removeVar(symbol)) _.kept.putVar(symbol, written);
        } else if (is_answer) {
            _.kept.putVar(symbol, written);
        } else { _.memo.putVar(symbol, written); }
        return written;
    }
    fn functionSignature(*_, function: FunctionRef): SignatureShape {
        const holds_elsewhere = function.file != _.file;
        if (holds_elsewhere) { if (known := _.kept.getFnSig(function)) { if (_.depth == 0) _.stats.asked += 1; return known; } }
        const was_known = !holds_elsewhere || _.memo.getFnSig(function) != null;
        if (_.depth == 0) _.stats.asked += 1;
        let shape = SignatureShape{};
        if (stored := _.memo.getFnSig(function)) {
            shape = stored;
        } else {
            const unstable_before = _.unstable_answers;
            _.depth += 1;
            shape = SignatureShape{}; unsafe { if (f := _.c.hooks.compute_fn_sig_fn) shape = f(_.c.hooks.ctx, function); }
            _.depth -= 1;
            if (_.unstable_answers == unstable_before) _.memo.putFnSig(function, shape);
        }
        if (!was_known && _.memo.removeFnSig(function)) _.kept.putFnSig(function, shape);
        return shape;
    }
    fn functionResult(*_, function: FunctionRef): CheckedType {
        unsafe { if (f := _.c.hooks.compute_fn_result_fn) return f(_.c.hooks.ctx, function); } return CheckedType{ Ok: TYPE_ID_ANY };
    }
    fn signature(*_, sig: SigId): SignatureShape {
        let file_of_sig: FileId? = null; unsafe { if (f := _.c.hooks.find_file_of_sig_fn) file_of_sig = f(_.c.hooks.ctx, sig); }
        const holds_elsewhere = if (file_of_sig != null) (file_of_sig.? != _.file) else true;
        if (holds_elsewhere) { if (known := _.kept.getSig(sig)) { if (_.depth == 0) _.stats.asked += 1; return known; } }
        const was_known = !holds_elsewhere || _.memo.getSig(sig) != null;
        if (_.depth == 0) _.stats.asked += 1;
        let shape = SignatureShape{};
        if (stored := _.memo.getSig(sig)) {
            shape = stored;
        } else {
            const unstable_before = _.unstable_answers;
            _.depth += 1;
            shape = SignatureShape{}; unsafe { if (f := _.c.hooks.compute_sig_fn) shape = f(_.c.hooks.ctx, sig); }
            _.depth -= 1;
            if (_.unstable_answers == unstable_before) _.memo.putSig(sig, shape);
        }
        if (!was_known && _.memo.removeSig(sig)) _.kept.putSig(sig, shape);
        return shape;
    }
    fn signatureResult(*_, sig: SigId): CheckedType {
        if (_.depth == 0) _.stats.asked += 1;
        if (known := _.memo.getSig(sig)) return known.result.checked;
        const rsl = _.memo.signature_results.slice();
        let i: usize = 0;
        while (i < rsl.len) : (i += 1) { if (rsl[i].sig == sig) return rsl[i].res; }
        let file_of_sig: FileId? = null; unsafe { if (f := _.c.hooks.find_file_of_sig_fn) file_of_sig = f(_.c.hooks.ctx, sig); }
        const holds_elsewhere = if (file_of_sig != null) (file_of_sig.? != _.file) else true;
        if (holds_elsewhere) {
            if (known := _.kept.getSig(sig)) return known.result.checked;
            if (known_ty := _.kept.getSigResult(sig)) return CheckedType{ Ok: known_ty };
        }
        const unstable_before = _.unstable_answers;
        _.depth += 1;
        let res: CheckedType = CheckedType{ Ok: TYPE_ID_ANY }; unsafe { if (f := _.c.hooks.compute_sig_result_fn) res = f(_.c.hooks.ctx, sig); }
        _.depth -= 1;
        if (_.unstable_answers == unstable_before) {
            switch (res) {
                .Ok known_ty => {
                    if (holds_elsewhere) { _.kept.putSigResult(sig, known_ty); }
                    else { _.memo.signature_results.push(SigResultMemoEntry{ sig: sig, res: res }); }
                }
                .Err => { _.memo.signature_results.push(SigResultMemoEntry{ sig: sig, res: res }); }
            }
        }
        return res;
    }
    fn hasAccessorAtOrAbove(*_, declaration: ClassDeclaration): bool {
        let chain = VecBuf<ClassDeclaration>{};
        let seen = VecBuf<ClassDeclaration>{};
        let current: ClassDeclaration? = declaration;
        let has_acc = false;
        while (cls := current) {
            const sl = _.memo.classes_with_accessor_at_or_above.slice();
            let found_memo = false;
            let mi: usize = 0;
            while (mi < sl.len) : (mi += 1) { if (sl[mi].decl.eql(cls)) { has_acc = sl[mi].has_acc; found_memo = true; break; } }
            if (found_memo) break;
            if (containsClassDecl(seen.slice(), cls)) { has_acc = true; break; }
            seen.push(cls);
            chain.push(cls);
            current = _.declaredParent(cls);
        }
        let ci: usize = chain.len;
        while (ci > 0) {
            ci -= 1;
            const cls = chain.slice()[ci];
            if (shape_ptr := _.shapeOf(cls)) {
                const members = unsafe { shape_ptr.members };
                let mi: usize = 0;
                while (mi < members.len) : (mi += 1) {
                    const entry = members[mi];
                    if (entry.side == .Instance && isAccessor(entry.kind)) { has_acc = true; _.memo.insertAccessorName(entry.name); }
                }
            }
            _.memo.classes_with_accessor_at_or_above.push(ClassAccMemoEntry{ decl: cls, has_acc: has_acc });
        }
        return has_acc;
    }
    fn shapeOf(*_, cls: ClassDeclaration): (*const ClassShape!)? {
        return switch (cls) { .Class c => _.classShape(c), .Function f => _.constructorFunctionShape(f), };
    }
    fn declaredParent(*_, cls: ClassDeclaration): ClassDeclaration? {
        const parent: ClassParent? = switch (cls) {
            .Class c => if (unsafe { _.c.hooks.class_parent_fn != null }) unsafe { _.c.hooks.class_parent_fn.?(_.c.hooks.ctx, c) } else null,
            .Function fn_r => if (unsafe { _.c.hooks.ctor_fn_parent_fn != null }) unsafe { _.c.hooks.ctor_fn_parent_fn.?(_.c.hooks.ctx, fn_r) } else null,
        };
        if (p := parent) { return switch (p) { .Declared above => above, .Library => null }; }
        return null;
    }
    fn findAccessorIn(shape: ClassShape, name: MemberName, is_above: bool): bool? {
        if (shape.has_computed_instance_name) return false;
        const file_id = shape.declaration.fileId();
        let i: usize = 0;
        while (i < shape.members.len) : (i += 1) {
            const entry = shape.members[i];
            if (entry.side != .Instance || !entry.name.eql(name)) continue;
            if (isAccessor(entry.kind)) { if (is_above) return true; continue; }
            if (entry.kind == .Field) {
                switch (entry.source) {
                    .Member node => {
                        let fl: u16 = 0; unsafe { if (f := _.c.hooks.member_flags_fn) fl = f(_.c.hooks.ctx, file_id, node); }
                        if ((fl & (HIR_FLAG_AMBIENT | HIR_FLAG_ABSTRACT)) != 0) continue;
                    }
                    .ThisStore => continue,
                    else => {}
                }
            }
            return false;
        }
        if (shape.hasProtoStoreName(name)) return false;
        return null;
    }
    fn findPlaceInRow(*_, declaration: ClassDeclaration): PlaceInRow {
        let chain = VecBuf<ClassDeclaration>{};
        let seen = VecBuf<ClassDeclaration>{};
        let current: ClassDeclaration? = declaration;
        let above: PlaceInRow? = null;
        while (cls := current) {
            const psl = _.memo.places_of_classes.slice();
            let hit = false;
            let pi: usize = 0;
            while (pi < psl.len) : (pi += 1) { if (psl[pi].decl.eql(cls)) { above = psl[pi].place; hit = true; break; } }
            if (hit) break;
            if (_.shapeOf(cls) == null || containsClassDecl(seen.slice(), cls)) break;
            seen.push(cls);
            chain.push(cls);
            current = _.declaredParent(cls);
        }
        let ci: usize = chain.len;
        while (ci > 0) {
            ci -= 1;
            const cls = chain.slice()[ci];
            let place = if (above != null) PlaceInRow{ depth: above.?.depth + 1, has_form: above.?.has_form } else PlaceInRow{};
            if (shape_ptr := _.shapeOf(cls)) {
                const members = unsafe { shape_ptr.members };
                let mi: usize = 0;
                while (mi < members.len) : (mi += 1) {
                    const entry = members[mi];
                    if (entry.side == .Instance && entry.kind == .Field) {
                        const has_form = !entry.form.isDefault();
                        if (has_form) place.has_form = true;
                        _.updateHighestPlace(entry.name, place.depth, entry.is_made_at_birth, has_form);
                    }
                }
            }
            _.memo.places_of_classes.push(PlaceEntry{ decl: cls, place: place });
            above = place;
        }
        return if (above != null) above.? else PlaceInRow{};
    }
    fn updateHighestPlace(*_, name: MemberName, depth: u32, made_at_birth: bool, has_form: bool) {
        let sl = _.memo.highest_places_of_fields.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].name.eql(name)) {
                if (depth < sl[i].highest.any) sl[i].highest.any = depth;
                if (made_at_birth && depth < sl[i].highest.made_at_birth) sl[i].highest.made_at_birth = depth;
                if (has_form) sl[i].highest.has_form = true;
                return;
            }
        }
        _.memo.highest_places_of_fields.push(HighestPlaceEntry{
            name: name,
            highest: HighestPlaces{
                made_at_birth: if (made_at_birth) depth else 0xFFFF_FFFF,
                any: depth,
                has_form: has_form,
            },
        });
    }
    fn getHighestPlace(name: MemberName): HighestPlaces? {
        const sl = _.memo.highest_places_of_fields.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].name.eql(name)) return sl[i].highest; }
        return null;
    }
    fn findFormGivenAbove(*_, shape: ClassShape, name: MemberName): MemberForm? {
        const place = _.findPlaceInRow(shape.declaration);
        const highest_opt = _.getHighestPlace(name);
        if (highest_opt == null) return null;
        const highest = highest_opt.?;
        if (!place.has_form || !highest.has_form) return null;
        switch (shape.declaration) {
            .Function func => {
                let i: usize = 0;
                while (i < shape.members.len) : (i += 1) {
                    const entry = shape.members[i];
                    if (entry.side == .Instance && entry.name.eql(name)) {
                        let passes: bool = true; unsafe { if (f := _.c.hooks.passes_this_on_fn) passes = f(_.c.hooks.ctx, func, entry.source); }
                        if (!passes) return null;
                        break;
                    }
                }
            }
            else => {}
        }
        let chain = VecBuf<ClassDeclaration>{};
        let current = _.declaredParent(shape.declaration);
        let found: MemberForm? = null;
        let step: u32 = highest.made_at_birth;
        while (step < place.depth) : (step += 1) {
            if (cls := current) {
                const fsl = _.memo.forms_given_at_or_above.slice();
                let hit = false;
                let fi: usize = 0;
                while (fi < fsl.len) : (fi += 1) {
                    if (fsl[fi].decl.eql(cls) && fsl[fi].name.eql(name)) { found = fsl[fi].form; hit = true; break; }
                }
                if (hit) break;
                chain.push(cls);
                current = _.declaredParent(cls);
            } else break;
        }
        let ci: usize = chain.len;
        while (ci > 0) {
            ci -= 1;
            const cls = chain.slice()[ci];
            if (found == null) {
                if (shape_ptr := _.shapeOf(cls)) {
                    const members = unsafe { shape_ptr.members };
                    let mi: usize = 0;
                    while (mi < members.len) : (mi += 1) {
                        const entry = members[mi];
                        if (entry.side == .Instance && entry.kind == .Field && entry.name.eql(name) && entry.is_made_at_birth) {
                            found = entry.form;
                            break;
                        }
                    }
                }
            }
            _.memo.forms_given_at_or_above.push(FormAboveEntry{ decl: cls, name: name, form: found });
        }
        return found;
    }
    fn nearestFieldAbove(*_, declaration: ClassDeclaration, name: MemberName): NearestFieldVal? {
        const depth = _.findPlaceInRow(declaration).depth;
        const highest_opt = _.getHighestPlace(name);
        if (highest_opt == null) return null;
        const highest = highest_opt.?.any;
        if (highest >= depth) return null;
        const nsl = _.memo.nearest_fields_above.slice();
        let ni: usize = 0;
        while (ni < nsl.len) : (ni += 1) { if (nsl[ni].decl.eql(declaration) && nsl[ni].name.eql(name)) return nsl[ni].val; }
        let current = _.declaredParent(declaration);
        let found: NearestFieldVal? = null;
        let step: u32 = highest;
        while (step < depth) : (step += 1) {
            if (cls := current) {
                if (shape_ptr := _.shapeOf(cls)) {
                    const members = unsafe { shape_ptr.members };
                    let mi: usize = 0;
                    while (mi < members.len) : (mi += 1) {
                        const entry = members[mi];
                        if (entry.side == .Instance && entry.kind == .Field && entry.name.eql(name)) {
                            found = NearestFieldVal{ decl: cls, types: entry.types };
                            break;
                        }
                    }
                }
                if (found != null) break;
                current = _.declaredParent(cls);
            } else break;
        }
        _.memo.nearest_fields_above.push(NearestFieldEntry{ decl: declaration, name: name, val: found });
        return found;
    }
    fn inheritsAccessor(*_, shape: ClassShape, name: MemberName): bool {
        switch (name) { .String => {} else => return false }
        if (!_.hasAccessorAtOrAbove(shape.declaration) || !_.memo.hasAccessorName(name)) return false;
        if (found := _.findAccessorIn(shape, name, false)) return found;
        let silent = VecBuf<ClassDeclaration>{};
        let seen = VecBuf<ClassDeclaration>{};
        seen.push(shape.declaration);
        let current = _.declaredParent(shape.declaration);
        let found = false;
        while (cls := current) {
            if (containsClassDecl(seen.slice(), cls)) return false;
            seen.push(cls);
            const isl = _.memo.inherited_accessors.slice();
            let hit = false;
            let ii: usize = 0;
            while (ii < isl.len) : (ii += 1) { if (isl[ii].decl.eql(cls) && isl[ii].name.eql(name)) { found = isl[ii].found; hit = true; break; } }
            if (hit) break;
            silent.push(cls);
            const above_ptr = _.shapeOf(cls);
            if (above_ptr == null) { found = false; break; }
            const above = unsafe { above_ptr.?.* };
            if (res := _.findAccessorIn(above, name, true)) { found = res; break; }
            current = _.declaredParent(cls);
        }
        const ssl = silent.slice();
        let si: usize = 0;
        while (si < ssl.len) : (si += 1) { _.memo.inherited_accessors.push(InheritedAccEntry{ decl: ssl[si], name: name, found: found }); }
        return found;
    }
    fn classShape(*_, cls: ClassRef): (*const ClassShape!)? {
        const key = ClassDeclaration{ Class: cls };
        if (_.depth == 0) _.stats.asked += 1;
        const sl = _.memo.classes.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].decl.eql(key)) return sl[i].shape; }
        const unstable_before = _.unstable_answers;
        _.depth += 1;
        let shape: (*const ClassShape!)? = null; unsafe { if (f := _.c.hooks.compute_class_shape_fn) shape = f(_.c.hooks.ctx, cls); }
        _.depth -= 1;
        if (_.unstable_answers == unstable_before) _.memo.classes.push(ClassShapeMemoEntry{ decl: key, shape: shape });
        return shape;
    }
    fn constructorFunctionShape(*_, function: FunctionRef): (*const ClassShape!)? {
        const key = ClassDeclaration{ Function: function };
        if (_.depth == 0) _.stats.asked += 1;
        const sl = _.memo.classes.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].decl.eql(key)) return sl[i].shape; }
        const unstable_before = _.unstable_answers;
        _.depth += 1;
        let shape: (*const ClassShape!)? = null; unsafe { if (f := _.c.hooks.complete_ctor_fn_shape_fn) shape = f(_.c.hooks.ctx, function); }
        _.depth -= 1;
        if (_.unstable_answers == unstable_before) _.memo.classes.push(ClassShapeMemoEntry{ decl: key, shape: shape });
        return shape;
    }
    fn ownConstructorFunctionShape(*_, function: FunctionRef): (*const ClassShape!)? {
        if (_.depth == 0) _.stats.asked += 1;
        const sl = _.memo.own_constructor_function_shapes.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].func.file == function.file && sl[i].func.function == function.function) return sl[i].shape; }
        const unstable_before = _.unstable_answers;
        _.depth += 1;
        let shape: (*const ClassShape!)? = null; unsafe { if (f := _.c.hooks.compute_ctor_fn_shape_fn) shape = f(_.c.hooks.ctx, function); }
        _.depth -= 1;
        if (_.unstable_answers == unstable_before) {
            _.memo.own_constructor_function_shapes.push(OwnCtorShapeEntry{ func: function, shape: shape });
        }
        return shape;
    }
    fn typeShape(*_, ty: TypeId): TypeShapeResult {
        const row = _.kept.typeRow(ty);
        if (known := _.kept.types.slice()[row].shape) { _.noteAnswerIsKnown(); return TypeShapeResult{ Ok: known }; }
        return _.askForTypeShape(ty, row);
    }
    fn askForTypeShape(*_, ty: TypeId, row: TypeRow): TypeShapeResult {
        if (reason := _.findGaveUp(ty, .Shape)) return TypeShapeResult{ Err: _.giveUpAsKnown(reason) };
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) return TypeShapeResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed: TypeShapeResult = TypeShapeResult{ Ok: TypeShape{} }; unsafe { if (f := _.c.hooks.compute_type_shape_fn) computed = f(_.c.hooks.ctx, ty); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) TypeShapeResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) {
            switch (ans) {
                .Ok known => { let sl = _.kept.types.sliceMut(); sl[row].shape = known; }
                .Err reason => _.memo.insertGaveUp(ty, .Shape, reason),
            }
        }
        return ans;
    }
    fn acceptedPrimitives(*_, object_type: TypeId): PrimitiveKindsResult {
        const row = _.kept.objectRow(object_type);
        if (known := _.kept.objects.slice()[row].primitives) { _.noteAnswerIsKnown(); return PrimitiveKindsResult{ Ok: known }; }
        if (reason := _.findGaveUp(object_type, .Primitives)) return PrimitiveKindsResult{ Err: _.giveUpAsKnown(reason) };
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) return PrimitiveKindsResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed: PrimitiveKindsResult = PrimitiveKindsResult{ Ok: PrimitiveKinds{} }; unsafe { if (f := _.c.hooks.compute_accepted_primitives_fn) computed = f(_.c.hooks.ctx, object_type); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) PrimitiveKindsResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) {
            switch (ans) {
                .Ok known => { let sl = _.kept.objects.sliceMut(); sl[row].primitives = known; }
                .Err reason => _.memo.insertGaveUp(object_type, .Primitives, reason),
            }
        }
        return ans;
    }
    fn builtinBase(*_, ty: TypeId): OptTypeShapeResult {
        const row = _.kept.objectRow(ty);
        if (_.kept.objects.slice()[row].has_builtin_base) {
            _.noteAnswerIsKnown();
            return OptTypeShapeResult{ Ok: _.kept.objects.slice()[row].builtin_base };
        }
        if (reason := _.findGaveUp(ty, .BuiltinBase)) return OptTypeShapeResult{ Err: _.giveUpAsKnown(reason) };
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) return OptTypeShapeResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed: OptTypeShapeResult = OptTypeShapeResult{ Ok: null }; unsafe { if (f := _.c.hooks.compute_builtin_base_fn) computed = f(_.c.hooks.ctx, ty); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) OptTypeShapeResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) {
            switch (ans) {
                .Ok known => {
                    let sl = _.kept.objects.sliceMut();
                    sl[row].has_builtin_base = true;
                    sl[row].builtin_base = known;
                }
                .Err reason => _.memo.insertGaveUp(ty, .BuiltinBase, reason),
            }
        }
        return ans;
    }
    fn acceptedBuiltins(*_, object_type: TypeId): BuiltinSliceResult {
        const row = _.kept.objectRow(object_type);
        if (known := _.kept.objects.slice()[row].accepted_builtins) { _.noteAnswerIsKnown(); return BuiltinSliceResult{ Ok: known }; }
        if (reason := _.findGaveUp(object_type, .AcceptedBuiltins)) return BuiltinSliceResult{ Err: _.giveUpAsKnown(reason) };
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) return BuiltinSliceResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed: BuiltinSliceResult = BuiltinSliceResult{ Ok: [] }; unsafe { if (f := _.c.hooks.compute_accepted_builtins_fn) computed = f(_.c.hooks.ctx, object_type); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) BuiltinSliceResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) {
            switch (ans) {
                .Ok known => { let sl = _.kept.objects.sliceMut(); sl[row].accepted_builtins = known; }
                .Err reason => _.memo.insertGaveUp(object_type, .AcceptedBuiltins, reason),
            }
        }
        return ans;
    }
    fn acceptedClassConstructors(*_, object_type: TypeId): ClassRefSliceResult {
        const row = _.kept.objectRow(object_type);
        if (known := _.kept.objects.slice()[row].accepted_class_constructors) {
            _.noteAnswerIsKnown();
            return ClassRefSliceResult{ Ok: known };
        }
        if (reason := _.findGaveUp(object_type, .AcceptedClassConstructors)) { return ClassRefSliceResult{ Err: _.giveUpAsKnown(reason) }; }
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) return ClassRefSliceResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed: ClassRefSliceResult = ClassRefSliceResult{ Ok: [] }; unsafe { if (f := _.c.hooks.compute_accepted_class_ctors_fn) computed = f(_.c.hooks.ctx, object_type); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) ClassRefSliceResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) {
            switch (ans) {
                .Ok known => { let sl = _.kept.objects.sliceMut(); sl[row].accepted_class_constructors = known; }
                .Err reason => _.memo.insertGaveUp(object_type, .AcceptedClassConstructors, reason),
            }
        }
        return ans;
    }
    fn objectMembers(*_, object_type: TypeId): ObjectMemberSliceResult {
        const row = _.kept.objectRow(object_type);
        if (known := _.kept.objects.slice()[row].members) { _.noteAnswerIsKnown(); return ObjectMemberSliceResult{ Ok: known }; }
        const msl = _.memo.members.slice();
        let mi: usize = 0;
        while (mi < msl.len) : (mi += 1) {
            if (msl[mi].ty == object_type) {
                return switch (msl[mi].res) {
                    .Ok v => { _.noteAnswerIsKnown(); return ObjectMemberSliceResult{ Ok: v }; }
                    .Err r => ObjectMemberSliceResult{ Err: _.giveUpAsKnown(r) },
                };
            }
        }
        const unstable_before = _.unstable_answers;
        const had_met = _.has_met_inferred_member;
        _.has_met_inferred_member = false;
        if (_.answers_nothing || _.lacks_stack) {
            _.has_met_inferred_member = had_met;
            return ObjectMemberSliceResult{ Err: _.refuseQuestion() };
        }
        const tok = _.beginQuestion();
        let computed: ObjectMemberSliceResult = ObjectMemberSliceResult{ Ok: [] }; unsafe { if (f := _.c.hooks.compute_object_members_fn) computed = f(_.c.hooks.ctx, object_type); }
        const ended = _.endQuestion(tok);
        const has_inferred = _.has_met_inferred_member;
        _.has_met_inferred_member = has_inferred || had_met;
        const ans = if (ended != null) ObjectMemberSliceResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) {
            switch (ans) {
                .Ok known => {
                    if (!has_inferred) {
                        let sl = _.kept.objects.sliceMut();
                        sl[row].members = known;
                    } else { _.memo.members.push(MembersMemoEntry{ ty: object_type, res: ans }); }
                }
                .Err => _.memo.members.push(MembersMemoEntry{ ty: object_type, res: ans }),
            }
        }
        return ans;
    }
    fn membersTypedOtherwise(*_, object_type: TypeId, base: TypeId): MembersTypedOtherwiseResult {
        let out = MembersTypedOtherwiseResult{};
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) { out.gave_up = _.refuseQuestion(); return out; }
        const tok = _.beginQuestion();
        let by_names_methods: MethodsAbove? = null;
        let by_names: bool = false; unsafe { if (f := _.c.hooks.compute_members_typed_otherwise_fn) by_names = f(_.c.hooks.ctx, object_type, base, *out.found, *by_names_methods); }
        const ended = _.endQuestion(tok);
        if (r := ended) { _.noteGaveUp(r, _.depth == 0); out.gave_up = r; return out; }
        if (by_names) {
            out.ok = true;
            if (_.unstable_answers == unstable_before) out.methods = by_names_methods;
            return out;
        }
        let in_base = _.checkedMembersForNow(base);
        if (!in_base.ok) { out.gave_up = in_base.gave_up; return out; }
        let members = _.checkedMembersForNow(object_type);
        if (!members.ok) { out.gave_up = members.gave_up; return out; }
        const m_sl = members.members.slice();
        const b_sl = in_base.members.slice();
        let bi: usize = 0;
        while (bi < b_sl.len) : (bi += 1) {
            const bm = b_sl[bi];
            let bname: Atom = 0;
            switch (bm.name) { .String n => { bname = n; } else => continue }
            let bty: TypeId = 0;
            switch (bm.checked) { .Ok t => { bty = t; } .Err => continue }
            let mi: usize = 0;
            while (mi < m_sl.len) : (mi += 1) {
                const mm = m_sl[mi];
                switch (mm.name) {
                    .String mn => {
                        if (mn == bname) {
                            switch (mm.checked) {
                                .Ok cty => {
                                    if (cty != bty) {
                                        out.found.push(MemberTypedOtherwise{
                                            kind_in_base: bm.kind, checked: cty, in_base: bty, is_method_above: false,
                                        });
                                    }
                                }
                                .Err => {}
                            }
                            break;
                        }
                    }
                    else => {}
                }
            }
        }
        _.memo.recent0.~init();
        _.memo.recent0.valid = members.is_kept;
        if (members.is_kept) { _.memo.recent0.ty = object_type; _.memo.recent0.members = move members.members; }
        _.memo.recent1.~init();
        _.memo.recent1.valid = in_base.is_kept;
        if (in_base.is_kept) { _.memo.recent1.ty = base; _.memo.recent1.members = move in_base.members; }
        out.ok = true;
        return out;
    }
    fn noteMethodsFollowed(*_, methods: MethodsAbove) { _.memo.insertHeirClass(methods.class_sym); }
    fn checkedMembersForNow(*_, object_type: TypeId): CheckedMembersBatch {
        let out = CheckedMembersBatch{};
        if (_.memo.recent0.valid && _.memo.recent0.ty == object_type) {
            _.memo.recent0.valid = false;
            out.ok = true;
            out.is_kept = true;
            out.members = move _.memo.recent0.members;
            return out;
        }
        if (_.memo.recent1.valid && _.memo.recent1.ty == object_type) {
            _.memo.recent1.valid = false;
            out.ok = true;
            out.is_kept = true;
            out.members = move _.memo.recent1.members;
            return out;
        }
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) { out.gave_up = _.refuseQuestion(); return out; }
        const tok = _.beginQuestion();
        let err_opt: GaveUp? = null; unsafe { if (f := _.c.hooks.compute_checked_members_fn) err_opt = f(_.c.hooks.ctx, object_type, *out.members); }
        const ended = _.endQuestion(tok);
        if (r := ended) { _.noteGaveUp(r, _.depth == 0); out.gave_up = r; return out; }
        if (e := err_opt) { _.noteGaveUp(e, _.depth == 0); out.gave_up = e; return out; }
        out.ok = true;
        out.is_kept = _.unstable_answers == unstable_before;
        return out;
    }
    fn findCheckedMember(*_, receiver: TypeId, name: Atom): OptCheckedMemberResult {
        if (_.answers_nothing || _.lacks_stack) return OptCheckedMemberResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed: OptCheckedMemberResult = OptCheckedMemberResult{ Ok: null }; unsafe { if (f := _.c.hooks.compute_find_checked_member_fn) computed = f(_.c.hooks.ctx, receiver, name); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) OptCheckedMemberResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn listedMembers(*_, object_type: TypeId): ListedMemberSliceResult {
        const row = _.kept.objectRow(object_type);
        if (known := _.kept.objects.slice()[row].listed_members) { _.noteAnswerIsKnown(); return ListedMemberSliceResult{ Ok: known }; }
        if (reason := _.findGaveUp(object_type, .ListedMembers)) return ListedMemberSliceResult{ Err: _.giveUpAsKnown(reason) };
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) return ListedMemberSliceResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed: ListedMemberSliceResult = ListedMemberSliceResult{ Ok: [] }; unsafe { if (f := _.c.hooks.compute_listed_members_fn) computed = f(_.c.hooks.ctx, object_type); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) ListedMemberSliceResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) {
            switch (ans) {
                .Ok known => { let sl = _.kept.objects.sliceMut(); sl[row].listed_members = known; }
                .Err reason => _.memo.insertGaveUp(object_type, .ListedMembers, reason),
            }
        }
        return ans;
    }
    fn creationPlaces(*_, object_type: TypeId): VecBuf<u32> {
        let places = VecBuf<u32>{};
        if (_.answers_nothing || _.lacks_stack) { * = _.refuseQuestion(); return places; }
        const tok = _.beginQuestion();
        unsafe { if (_.c.hooks.compute_creation_places_fn != null) _.c.hooks.compute_creation_places_fn.?(_.c.hooks.ctx, object_type, *places); }
        const ended = _.endQuestion(tok);
        if (r := ended) { _.noteGaveUp(r, _.depth == 0); places.clear(); }
        return places;
    }
    fn listedMemberTypes(*_, object_type: TypeId, member: ListedMember): PositionTypes {
        const row = _.kept.objectRow(object_type);
        if (known := _.kept.findMemberTypes(row, member)) {
            const w = _.writtenAsKnown(known.written);
            const c = switch (known.checked) {
                .Ok v => { _.noteAnswerIsKnown(); return PositionTypes{ written: w, checked: CheckedType{ Ok: v } }; }
                .Err r => CheckedType{ Err: _.giveUpAsKnown(r) },
            };
            return PositionTypes{ written: w, checked: c };
        }
        const unstable_before = _.unstable_answers;
        const had_met = _.has_met_inferred_member;
        _.has_met_inferred_member = false;
        let types: PositionTypes = PositionTypes{}; unsafe { if (f := _.c.hooks.compute_listed_member_types_fn) types = f(_.c.hooks.ctx, object_type, member); }
        const is_inferred = _.has_met_inferred_member;
        _.has_met_inferred_member = is_inferred || had_met;
        const is_answer = !types.written.isGaveUp() && types.checked.isOk();
        if (is_answer && !is_inferred && _.unstable_answers == unstable_before) { _.keepMemberTypes(object_type, row, member, types); }
        return types;
    }
    fn keepsListedMemberTypes(*_, object_type: TypeId, member: ListedMember): bool {
        const row = _.kept.objectRow(object_type);
        return _.kept.findMemberTypes(row, member) != null;
    }
    fn writtenAsKnown(*_, written: WrittenType): WrittenType {
        if (_.depth == 0) { _.stats.asked += 1; return written; }
        if (_.answers_nothing || _.lacks_stack) return WrittenType{ GaveUp: _.refuseQuestion() };
        const tok = _.beginQuestion();
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) WrittenType{ GaveUp: ended.? } else written;
        switch (ans) { .GaveUp reason => _.noteGaveUp(reason, _.depth == 0), else => {} }
        return ans;
    }
    fn keepMemberTypes(*_, object_type: TypeId, row: ObjectRow, member: ListedMember, types: PositionTypes) {
        if (!_.kept.hasRoomForMemberTypes(row)) {
            let count: u32 = 0; unsafe { if (f := _.c.hooks.object_member_count_fn) count = f(_.c.hooks.ctx, object_type); }
            _.kept.makeRoomForMemberTypes(row, count);
        }
        _.kept.keepMemberTypes(row, member, types);
    }
    fn indexSignatures(*_, object_type: TypeId): IndexSigSliceResult {
        const row = _.kept.objectRow(object_type);
        if (known := _.kept.objects.slice()[row].index_signatures) { _.noteAnswerIsKnown(); return IndexSigSliceResult{ Ok: known }; }
        if (reason := _.findGaveUp(object_type, .IndexSignatures)) return IndexSigSliceResult{ Err: _.giveUpAsKnown(reason) };
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) return IndexSigSliceResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed: IndexSigSliceResult = IndexSigSliceResult{ Ok: [] }; unsafe { if (f := _.c.hooks.compute_index_sigs_fn) computed = f(_.c.hooks.ctx, object_type); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) IndexSigSliceResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) {
            switch (ans) {
                .Ok known => { let sl = _.kept.objects.sliceMut(); sl[row].index_signatures = known; }
                .Err reason => _.memo.insertGaveUp(object_type, .IndexSignatures, reason),
            }
        }
        return ans;
    }
    fn findMember(*_, receiver: TypeId, name: Atom): MemberLookupResult {
        if (_.answers_nothing || _.lacks_stack) return MemberLookupResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed: MemberLookupResult = MemberLookupResult{ Ok: MemberLookup{} }; unsafe { if (f := _.c.hooks.compute_find_member_fn) computed = f(_.c.hooks.ctx, receiver, name); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) MemberLookupResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        return ans;
    }
    fn awaitedType(*_, ty: TypeId): CheckedType {
        const row = _.kept.typeRow(ty);
        if (known := _.kept.types.slice()[row].awaited) { _.noteAnswerIsKnown(); return CheckedType{ Ok: known }; }
        if (reason := _.findGaveUp(ty, .Awaited)) return CheckedType{ Err: _.giveUpAsKnown(reason) };
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) return CheckedType{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed = _.resolved(ty);
        switch (computed) {
            .Ok r_ty => { const aw = unsafe { _.c.awaited(r_ty) }; computed = _.resolved(aw); }
            .Err => {}
        }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) CheckedType{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) {
            switch (ans) {
                .Ok known => { let sl = _.kept.types.sliceMut(); sl[row].awaited = known; }
                .Err reason => _.memo.insertGaveUp(ty, .Awaited, reason),
            }
        }
        return ans;
    }
    fn typeIdentity(*_, ty: TypeId): TypeIdentityResult {
        const row = _.kept.typeRow(ty);
        if (known := _.kept.types.slice()[row].identity) { _.noteAnswerIsKnown(); return TypeIdentityResult{ Ok: known }; }
        if (reason := _.findGaveUp(ty, .Identity)) return TypeIdentityResult{ Err: _.giveUpAsKnown(reason) };
        const unstable_before = _.unstable_answers;
        if (_.answers_nothing || _.lacks_stack) return TypeIdentityResult{ Err: _.refuseQuestion() };
        const tok = _.beginQuestion();
        let computed: TypeIdentityResult = TypeIdentityResult{ Ok: TypeIdentity{} }; unsafe { if (f := _.c.hooks.compute_type_identity_fn) computed = f(_.c.hooks.ctx, ty); }
        const ended = _.endQuestion(tok);
        const ans = if (ended != null) TypeIdentityResult{ Err: ended.? } else computed;
        switch (ans) { .Err reason => _.noteGaveUp(reason, _.depth == 0), .Ok => {} }
        if (_.unstable_answers == unstable_before) {
            switch (ans) {
                .Ok known => { let sl = _.kept.types.sliceMut(); sl[row].identity = known; }
                .Err reason => _.memo.insertGaveUp(ty, .Identity, reason),
            }
        }
        return ans;
    }
    fn hasOtherOptionalMembersThanMappedType(object_type: TypeId): bool {
        unsafe { if (f := _.c.hooks.has_other_opt_members_fn) return f(_.c.hooks.ctx, object_type); } return false;
    }
    fn objectOrigin(object_type: TypeId): ObjectOrigin {
        unsafe { if (f := _.c.hooks.compute_object_origin_fn) return f(_.c.hooks.ctx, object_type); } return ObjectOrigin.Computed;
    }
    fn nestingSizeOf(*_, ty: TypeId): usize {
        const sl = _.memo.nesting_sizes.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].ty == ty) return sl[i].size; }
        let sz: usize = 1; unsafe { if (f := _.c.hooks.nesting_size_fn) sz = f(_.c.hooks.ctx, ty); }
        _.memo.nesting_sizes.push(NestingSizeEntry{ ty: ty, size: sz });
        return sz;
    }
    fn familyOf(ty: TypeId): VecBuf<RecursionId> {
        let out = VecBuf<RecursionId>{};
        let is_inter: bool = false; unsafe { if (f := _.c.hooks.is_intersection_fn) is_inter = f(_.c.hooks.ctx, ty); }
        if (!is_inter) {
            let rid: RecursionId = ty; unsafe { if (f := _.c.hooks.recursion_identity_fn) rid = f(_.c.hooks.ctx, ty); }
            out.push(rid);
            return out;
        }
        let sides: []const TypeId = []; unsafe { if (f := _.c.hooks.intersection_sides_fn) sides = f(_.c.hooks.ctx, ty); }
        let i: usize = 0;
        while (i < sides.len) : (i += 1) {
            let rid: RecursionId = sides[i]; unsafe { if (f := _.c.hooks.recursion_identity_fn) rid = f(_.c.hooks.ctx, sides[i]); }
            out.push(rid);
        }
        sortAndDedupU32(*out);
        return out;
    }
    fn growsAlong(*_, path: []const TypeId): bool {
        const MAX_DEPTH: usize = 4;
        if (path.len == 0) return false;
        const target_fam = _.familyOf(path[path.len - 1]);
        let kin = VecBuf<TypeId>{};
        let pi: usize = 0;
        while (pi < path.len) : (pi += 1) {
            const fam = _.familyOf(path[pi]);
            if (u32SliceEql(fam.slice(), target_fam.slice())) kin.push(path[pi]);
        }
        if (kin.len < MAX_DEPTH) return false;
        let lowest_ends = VecBuf<TypeId>{};
        const ksl = kin.slice();
        let ki: usize = 0;
        while (ki < ksl.len) : (ki += 1) {
            const on_path = ksl[ki];
            let replaced = false;
            let esl = lowest_ends.sliceMut();
            let ei: usize = 0;
            while (ei < esl.len) : (ei += 1) {
                let by_height: i8 = 0; unsafe { if (f := _.c.hooks.nesting_order_fn) by_height = f(_.c.hooks.ctx, esl[ei], on_path); }
                let is_ge = by_height > 0;
                if (by_height == 0) { is_ge = _.nestingSizeOf(esl[ei]) >= _.nestingSizeOf(on_path); }
                if (is_ge) {
                    esl[ei] = on_path;
                    replaced = true;
                    break;
                }
            }
            if (!replaced) lowest_ends.push(on_path);
            if (lowest_ends.len == MAX_DEPTH) return true;
        }
        return false;
    }
    fn listedMemberHangsOnTypeArguments(object_type: TypeId, member: ListedMember): bool {
        unsafe { if (f := _.c.hooks.member_hangs_on_type_args_fn) return f(_.c.hooks.ctx, object_type, member); } return false;
    }
    fn typeText(ty: TypeId): VecBuf<u8> {
        let out = VecBuf<u8>{};
        unsafe { if (_.c.hooks.type_to_utf8_fn != null) _.c.hooks.type_to_utf8_fn.?(_.c.hooks.ctx, ty, *out); }
        return out;
    }
    fn typeNameSite(ty: TypeId): FilePos? { return switch (_.objectOrigin(ty)) { .Symbol sym => _.findFirstTypeName(sym), else => null, }; }
    fn findFirstTypeName(symbol: Sym): FilePos? {
        let decls: []const DeclSite = []; unsafe { if (f := _.c.hooks.decls_of_sym_fn) decls = f(_.c.hooks.ctx, symbol); }
        let best: FilePos? = null;
        let i: usize = 0;
        while (i < decls.len) : (i += 1) {
            const d = decls[i];
            const is_type_decl = switch (d.decl) { .Interface => true, .Alias => true, .Class => true, .Other => false, };
            if (!is_type_decl) continue;
            let pos_opt: u32? = null; unsafe { if (f := _.c.hooks.decl_name_pos_fn) pos_opt = f(_.c.hooks.ctx, d.file, d.decl); }
            if (pos := pos_opt) {
                const cand = FilePos{ file: d.file, pos: pos };
                if (b := best) {
                    if (cand.file < b.file || (cand.file == b.file && cand.pos < b.pos)) best = cand;
                } else { best = cand; }
            }
        }
        return best;
    }
}
pub struct LiteralCtxLookup { found: bool = false, ty: TypeId? = null }
fn containsClassDecl(list: []const ClassDeclaration, item: ClassDeclaration): bool {
    let i: usize = 0;
    while (i < list.len) : (i += 1) { if (list[i].eql(item)) return true; }
    return false;
}
fn u32SliceEql(a: []const u32, b: []const u32): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}
fn sortAndDedupU32(buf: *VecBuf<u32>) {
    let sl = buf.sliceMut();
    let i: usize = 1;
    while (i < sl.len) : (i += 1) {
        const key = sl[i];
        let j: usize = i;
        while (j > 0 && sl[j - 1] > key) { sl[j] = sl[j - 1]; j -= 1; }
        sl[j] = key;
    }
    if (sl.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < sl.len) : (r += 1) { if (sl[r] != sl[w - 1]) { sl[w] = sl[r]; w += 1; } }
    buf.len = w;
}
