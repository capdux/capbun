// Source: bun-v1.5.0 src/sema/check/aot/object_members.rs | Eco: standalone
//! AOT object-member queries: member listing, index signatures, member access,
//! class/base override comparisons, creation order, and declared written types.

pub type Atom = u32;
pub type FileId = u32;
pub type ExprId = u32;
pub type NodeId = u32;
pub type SymbolId = u32;
pub type TypeId = u32;
pub type MapperId = u32;

pub const MAPPER_IDENTITY: MapperId = 0;
pub const TYPE_NEVER: TypeId = 1;
pub err GaveUp { Unresolved, Cycle, Budget }

pub struct Sym {
    file: FileId = 0, id: SymbolId = 0,
    fn eql(other: Sym): bool { return _.file == other.file && _.id == other.id; }
}

pub enum ReceiverKind: u8 { Object, Class, Container, Other }
pub enum UsesReceiverArguments: u8 { No, Yes }
pub union(enum) LookupKey { Name: Atom, Type: TypeId }
pub enum ShapeKind: u8 { Object, Class, Array, Tuple, Builtin, Other }
pub struct TypeShape { kind: ShapeKind = .Other, has_members_flag: bool = false, fn hasMembers(): bool { return _.has_members_flag; } }
pub enum MemberKind: u8 { Field, Method, Getter, Setter, Accessor }

pub union(enum) MemberName {
    String: Atom, Private: Atom, Symbol: Atom,
    fn atom(): Atom { return switch (_) { .String => |a| a, .Private => |a| a, .Symbol => |a| a }; }
    fn isPrivate(): bool { return switch (_) { .Private => true, else => false }; }
    fn isString(): bool { return switch (_) { .String => true, else => false }; }
}

pub union(enum) WrittenType { Unwritten: void, Written: TypeId, GaveUp: u8 }
pub union(enum) CheckedType {
    Ok: TypeId, Err: u8,
    fn isOk(): bool { return switch (_) { .Ok => true, .Err => false }; }
}

pub struct PositionTypes {
    written: WrittenType = WrittenType{ Unwritten: {} },
    checked: CheckedType = CheckedType{ Err: 0 },
    static fn unwrittenErr(code: u8): PositionTypes {
        return PositionTypes{ written: WrittenType{ Unwritten: {} }, checked: CheckedType{ Err: code } };
    }
}

pub struct ObjectMember { name: MemberName = MemberName{ String: 0 }, kind: MemberKind = .Field, types: PositionTypes = PositionTypes{} }
pub struct IndexSignature { key_type: TypeId = 0, types: PositionTypes = PositionTypes{} }
pub struct CheckedMember { name: MemberName = MemberName{ String: 0 }, kind: MemberKind = .Field, checked: CheckedType = CheckedType{ Err: 0 } }
pub struct ListedMember { name: MemberName = MemberName{ String: 0 }, property_index: u32 = 0 }
pub union(enum) MemberLookup { Member: ObjectMember, Index: IndexSignature, Absent: void }
pub struct MemberTypedOtherwise { kind_in_base: MemberKind = .Field, checked: TypeId = 0, in_base: TypeId = 0, is_method_above: bool = false }
pub struct MethodsAbove { owner_class: Sym = Sym{}, count: usize = 0 }
pub union(enum) PropSource { Symbol: Sym, Literal: u32, Type: u32, Other: void }
pub struct Prop { name: Atom = 0, mapper: MapperId = MAPPER_IDENTITY, source: PropSource = PropSource{ Other: {} } }
pub struct MembersView { props: []const Prop = [], mapper: MapperId = MAPPER_IDENTITY }
pub struct IndexInfo { key_type: TypeId = 0, value_type: TypeId = 0, is_enum_number_index_info: bool = false }
pub struct StructuredMembers { index_infos: []const IndexInfo = [], mapper: MapperId = MAPPER_IDENTITY }
pub struct PlainClassInfo { props: []const Prop = [], extended: Sym? = null }
pub struct PropAndMapper { prop: Prop = Prop{}, mapper: MapperId = MAPPER_IDENTITY }
pub union(enum) MemberKey { Name: Atom, PrivateName: Atom, Computed: ExprId }
pub struct MemberAccessParts { object: ExprId = 0, key: MemberKey = MemberKey{ Name: 0 } }
pub struct FileNode { file: FileId = 0, node: NodeId = 0 }
pub union(enum) Origin { TypeLiteral: FileNode, Mapped: FileNode, ClassStatic: Sym, Function: Sym, Other: void }
pub union(enum) TypeData { ThisParam: Sym, Ref: Sym, Anon: Origin, Union: []const TypeId, Intersection: []const TypeId, Other: void }
pub struct NamesTypedEntry { names: []const Atom = [], count: usize = 0 }
pub struct CreationItem { number: u32 = 0, assignment: ExprId? = null }
pub struct PlacedMember { place: u32 = 0, member: MemberTypedOtherwise = MemberTypedOtherwise{} }

pub struct MembersTypedOtherwiseResult {
    found: MemberTypedOtherwiseVec = MemberTypedOtherwiseVec{},
    methods: MethodsAbove? = null,
    ~init() { _.found.~init(); }
}

pub struct ObjectMemberVec {
    ptr: ([*]ObjectMember!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const ObjectMember { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]ObjectMember = undefined; return e[0..0]; }
    fn push(*_, item: ObjectMember) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(ObjectMember, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct CheckedMemberVec {
    ptr: ([*]CheckedMember!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const CheckedMember { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]CheckedMember = undefined; return e[0..0]; }
    fn push(*_, item: CheckedMember) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(CheckedMember, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct ListedMemberVec {
    ptr: ([*]ListedMember!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const ListedMember { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]ListedMember = undefined; return e[0..0]; }
    fn push(*_, item: ListedMember) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(ListedMember, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct IndexSignatureVec {
    ptr: ([*]IndexSignature!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const IndexSignature { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]IndexSignature = undefined; return e[0..0]; }
    fn push(*_, item: IndexSignature) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(IndexSignature, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct U32Vec {
    ptr: ([*]u32!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const u32 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]u32 = undefined; return e[0..0]; }
    fn contains(v: u32): bool { for (it of _.slice()) { if (it == v) return true; } return false; }
    fn push(*_, item: u32) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(u32, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    fn pushUnique(*_, item: u32): bool { if (_.contains(item)) return false; _.push(item); return true; }
    fn resizeZero(*_, count: usize) {
        if (count == 0) return;
        unsafe { let mem = std.heap.c_allocator.alloc(u32, count) catch @panic("OOM"); let i: usize = 0; while (i < count) : (i += 1) mem[i] = 0; _.ptr = mem.ptr; _.len_val = count; _.cap_val = count; }
    }
    fn set(*_, index: usize, value: u32) { if (index < _.len_val) { unsafe { _.ptr.?[index] = value; } } }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct SymVec {
    ptr: ([*]Sym!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn push(*_, item: Sym) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(Sym, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    fn pop(*_): Sym? { if (_.len_val == 0) return null; _.len_val -= 1; return unsafe { _.ptr.?[_.len_val] }; }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct PlacedMemberVec {
    ptr: ([*]PlacedMember!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn push(*_, item: PlacedMember) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(PlacedMember, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    fn sortByPlace(*_) {
        if (_.len_val < 2) return;
        let i: usize = 1;
        while (i < _.len_val) : (i += 1) {
            const key = unsafe { _.ptr.?[i] };
            let j: usize = i;
            while (j > 0 && unsafe { _.ptr.?[j - 1].place } > key.place) : (j -= 1) { unsafe { _.ptr.?[j] = _.ptr.?[j - 1]; } }
            unsafe { _.ptr.?[j] = key; }
        }
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct MemberTypedOtherwiseVec {
    ptr: ([*]MemberTypedOtherwise!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const MemberTypedOtherwise { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]MemberTypedOtherwise = undefined; return e[0..0]; }
    fn push(*_, item: MemberTypedOtherwise) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(MemberTypedOtherwise, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct CreationItemVec {
    ptr: ([*]CreationItem!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn sliceMut(*_): []CreationItem { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]CreationItem = undefined; return e[0..0]; }
    fn push(*_, item: CreationItem) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(CreationItem, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub fn receiverKind(shape: TypeShape): ReceiverKind {
    return switch (shape.kind) {
        .Object => .Object, .Class => .Class, .Array, .Tuple, .Builtin => .Container, .Other => .Other,
    };
}

pub fn lookupWrittenType(lookup: MemberLookup): WrittenType {
    return switch (lookup) {
        .Member => |m| m.types.written, .Index => |s| s.types.written, .Absent => WrittenType{ Unwritten: {} },
    };
}

pub fn replaceWrittenType(lookup: MemberLookup, written: WrittenType): MemberLookup {
    return switch (lookup) {
        .Member => |m| MemberLookup{ Member: ObjectMember{ name: m.name, kind: m.kind, types: PositionTypes{ written: written, checked: m.types.checked } } },
        .Index => |s| MemberLookup{ Index: IndexSignature{ key_type: s.key_type, types: PositionTypes{ written: written, checked: s.types.checked } } },
        .Absent => MemberLookup{ Absent: {} },
    };
}

fn propsHasName(props: []const Prop, name: Atom): bool {
    for (p of props) { if (p.name == name) return true; }
    return false;
}

pub type OptMembersView = MembersView?;
pub type OptStructuredMembers = StructuredMembers?;
pub type OptPlainClassInfo = PlainClassInfo?;
pub type OptPropAndMapper = PropAndMapper?;
pub type OptU32 = u32?;
pub type OptMapperId = MapperId?;
pub type OptAtomSlice = ([]const Atom)?;
pub type OptNamesTypedEntry = NamesTypedEntry?;
pub type OptExprId = ExprId?;
pub type OptMemberAccessParts = MemberAccessParts?;
pub type OptAtom = Atom?;
pub type OptIndexInfo = IndexInfo?;

pub const TypeDataFn = *const fn (*!?, TypeId) TypeData;
pub const DeclaredTypeFn = *const fn (*!?, Sym) TypeId;
pub const ReducedFn = *const fn (*!?, TypeId) TypeId;
pub const TypeShapeFn = *const fn (*!?, TypeId) TypeShape ! GaveUp;
pub const MembersFn = *const fn (*!?, TypeId) OptMembersView;
pub const StructuredMembersFn = *const fn (*!?, TypeId) OptStructuredMembers;
pub const MemberNameFn = *const fn (*!?, Atom) MemberName;
pub const MemberOfPropFn = *const fn (*!?, Prop, MapperId, MapperId) ObjectMember;
pub const CheckedMemberOfPropFn = *const fn (*!?, Prop, MapperId) CheckedMember;
pub const ListedMemberOfPropFn = *const fn (*!?, Prop, u32) ListedMember;
pub const TypesOfPropFn = *const fn (*!?, Prop, MapperId, MapperId) PositionTypes;
pub const IndexSignatureFn = *const fn (*!?, TypeId, IndexInfo, MapperId, MapperId) IndexSignature;
pub const AllocMembersFn = *const fn (*!?, []const ObjectMember) []const ObjectMember;
pub const AllocListedFn = *const fn (*!?, []const ListedMember) []const ListedMember;
pub const AllocIndexSigsFn = *const fn (*!?, []const IndexSignature) []const IndexSignature;
pub const AllocAtomsFn = *const fn (*!?, []const Atom) []const Atom;
pub const PlainClassFn = *const fn (*!?, Sym) OptPlainClassInfo;
pub const GetPropExFn = *const fn (*!?, TypeId, Atom, bool) OptPropAndMapper;
pub const PlaceInPlainClassFn = *const fn (*!?, Sym, Atom) OptU32;
pub const MapperOfRefFn = *const fn (*!?, TypeId, Sym) OptMapperId;
pub const SameFnDeclFn = *const fn (*!?, TypeId, TypeId) bool;
pub const MemoHasComparedFn = *const fn (*!?, Sym) bool;
pub const MemoGetMethodsFn = *const fn (*!?, Sym) OptAtomSlice;
pub const MemoSetMethodsFn = *const fn (*!?, Sym, []const Atom) void;
pub const MemoGetNamesFn = *const fn (*!?, Sym) OptNamesTypedEntry;
pub const MemoSetNamesFn = *const fn (*!?, Sym, NamesTypedEntry) void;
pub const ResolvedFn = *const fn (*!?, TypeId) TypeId ! GaveUp;
pub const FirstExpandoFn = *const fn (*!?, Sym) OptExprId;
pub const MoveInnerAssignsFn = *const fn (*!?, FileId, []CreationItem) void;
pub const DiscardFn = *const fn (*!?) void;
pub const WasDiscardedFn = *const fn (*!?) bool;
pub const TypeOfPropFn = *const fn (*!?, Prop, MapperId) TypeId;
pub const ContainsTypeVarsFn = *const fn (*!?, TypeId) bool;
pub const MemberKeyOfExprFn = *const fn (*!?, FileId, ExprId) OptMemberAccessParts;
pub const TypeOfExprFn = *const fn (*!?, FileId, ExprId) TypeId;
pub const WithoutNullishFn = *const fn (*!?, TypeId) TypeId ! GaveUp;
pub const LiteralKeyFn = *const fn (*!?, FileId, ExprId) OptAtom;
pub const PropNameOfTypeFn = *const fn (*!?, TypeId) OptAtom;
pub const IndexInfoForNameFn = *const fn (*!?, TypeId, Atom) OptIndexInfo;
pub const IndexInfoForTypeFn = *const fn (*!?, TypeId, TypeId) OptIndexInfo;
pub const ReducedApparentFn = *const fn (*!?, TypeId) TypeId;
pub const TypeArgsFn = *const fn (*!?, TypeId) []const TypeId;
pub const MakeUnionFn = *const fn (*!?, []const TypeId) TypeId;
pub const MakeIntersectionFn = *const fn (*!?, []const TypeId) TypeId;
pub const TypeFromNodeFn = *const fn (*!?, FileId, NodeId) TypeId;
pub const TypeOfSymFn = *const fn (*!?, Sym) TypeId;

pub struct Queries {
    ctx: *!? = null, file: FileId = 0,
    type_data: TypeDataFn, declared_type: DeclaredTypeFn, reduced: ReducedFn, type_shape: TypeShapeFn,
    members_fn: MembersFn, structured_members: StructuredMembersFn, member_name: MemberNameFn,
    member_of_prop: MemberOfPropFn, checked_member_of_prop: CheckedMemberOfPropFn,
    listed_member_of_prop: ListedMemberOfPropFn, types_of_prop: TypesOfPropFn, index_signature: IndexSignatureFn,
    alloc_members: AllocMembersFn, alloc_listed: AllocListedFn, alloc_index_sigs: AllocIndexSigsFn, alloc_atoms: AllocAtomsFn,
    plain_class: PlainClassFn, get_prop_ex: GetPropExFn, place_in_plain_class: PlaceInPlainClassFn,
    mapper_of_ref: MapperOfRefFn, same_fn_decl: SameFnDeclFn, memo_has_compared: MemoHasComparedFn,
    memo_get_methods: MemoGetMethodsFn, memo_set_methods: MemoSetMethodsFn, memo_get_names: MemoGetNamesFn,
    memo_set_names: MemoSetNamesFn, resolved_fn: ResolvedFn, first_expando: FirstExpandoFn,
    move_inner_assigns: MoveInnerAssignsFn, discard_until_recheck: DiscardFn, was_discarded: WasDiscardedFn,
    type_of_prop: TypeOfPropFn, contains_type_vars: ContainsTypeVarsFn, member_key_of_expr: MemberKeyOfExprFn,
    type_of_expr: TypeOfExprFn, without_nullish: WithoutNullishFn, literal_key: LiteralKeyFn,
    prop_name_of_type: PropNameOfTypeFn, index_info_for_name: IndexInfoForNameFn,
    index_info_for_type: IndexInfoForTypeFn, reduced_apparent: ReducedApparentFn, type_args: TypeArgsFn,
    make_union: MakeUnionFn, make_intersection: MakeIntersectionFn, type_from_node: TypeFromNodeFn, type_of_sym: TypeOfSymFn,

    fn resolveObjectType(*_, ty: TypeId): TypeId {
        return switch (_.type_data(_.ctx, ty)) {
            .ThisParam => |sym| _.declared_type(_.ctx, sym),
            .Union => _.reduced(_.ctx, ty),
            else => ty,
        };
    }

    fn computeObjectMembers(*_, raw_ty: TypeId): []const ObjectMember ! GaveUp {
        const ty = _.resolveObjectType(raw_ty);
        const shape = _.type_shape(_.ctx, ty)?;
        let empty: [0]ObjectMember = undefined;
        if (!shape.hasMembers()) return empty[0..0];
        const m_opt = _.members_fn(_.ctx, ty);
        if (m_opt == null) return empty[0..0];
        const members = m_opt.?;
        const skips_private = receiverKind(shape) == .Object;
        let list = ObjectMemberVec{};
        for (prop of members.props) {
            if (_.member_name(_.ctx, prop.name).isPrivate() && skips_private) continue;
            list.push(_.member_of_prop(_.ctx, prop, members.mapper, members.mapper));
        }
        return _.alloc_members(_.ctx, list.slice());
    }

    fn computeCheckedMembersForNow(*_, raw_ty: TypeId): CheckedMemberVec ! GaveUp {
        const ty = _.resolveObjectType(raw_ty);
        const shape = _.type_shape(_.ctx, ty)?;
        let list = CheckedMemberVec{};
        if (!shape.hasMembers()) return list;
        if (members := _.members_fn(_.ctx, ty)) {
            const skips_private = receiverKind(shape) == .Object;
            for (prop of members.props) {
                if (_.member_name(_.ctx, prop.name).isPrivate() && skips_private) continue;
                list.push(_.checked_member_of_prop(_.ctx, prop, members.mapper));
            }
        }
        return list;
    }

    fn computeMembersTypedOtherwise(*_, raw_instance: TypeId, raw_base: TypeId): MembersTypedOtherwiseResult? {
        const instance = _.resolveObjectType(raw_instance);
        const base = _.resolveObjectType(raw_base);
        const cls = switch (_.type_data(_.ctx, instance)) { .Ref => |sym| sym, else => return null };
        const above = switch (_.type_data(_.ctx, base)) { .Ref => |sym| sym, else => return null };
        const plain_opt = _.plain_class(_.ctx, cls);
        if (plain_opt == null) return null;
        const declared = plain_opt.?;
        if (declared.extended == null) return null;
        if (!declared.extended.?.eql(above)) return null;
        const typed_opt = _.namesTypedByThis(above);
        if (typed_opt == null) return null;
        const typed_entry = typed_opt.?;
        if (typed_entry.names.len * 4 > typed_entry.count) return null;

        let names = U32Vec{};
        for (prop of declared.props) names.push(prop.name);
        for (name of typed_entry.names) {
            if (!propsHasName(declared.props, name)) names.push(name);
        }
        let methods = U32Vec{};
        let at: Sym? = above;
        while (current := at) {
            if (_.memo_has_compared(_.ctx, current)) break;
            if (decl_there := _.memo_get_methods(_.ctx, current)) {
                for (name of decl_there) {
                    if (methods.pushUnique(name) && !propsHasName(declared.props, name)) names.push(name);
                }
            }
            if (info := _.plain_class(_.ctx, current)) { at = info.extended; } else { at = null; }
        }
        let unique_names = U32Vec{};
        for (name of names.slice()) { * = unique_names.pushUnique(name); }

        let is_every_type_known = true;
        let placed = PlacedMemberVec{};
        for (name of unique_names.slice()) {
            const in_base_opt = _.get_prop_ex(_.ctx, base, name, true);
            if (in_base_opt == null) continue;
            const to_member = _.checked_member_of_prop(_.ctx, in_base_opt.?.prop, in_base_opt.?.mapper);
            const in_cls_opt = _.get_prop_ex(_.ctx, instance, name, true);
            if (in_cls_opt == null) continue;
            const from_member = _.checked_member_of_prop(_.ctx, in_cls_opt.?.prop, in_cls_opt.?.mapper);
            is_every_type_known = is_every_type_known && from_member.checked.isOk() && to_member.checked.isOk();
            if (to_member.name.isString()) {
                switch (from_member.checked) {
                    .Ok => |from_ty| switch (to_member.checked) {
                        .Ok => |to_ty| {
                            if (from_ty != to_ty) {
                                const place_opt = _.place_in_plain_class(_.ctx, above, name);
                                if (place_opt == null) return null;
                                placed.push(PlacedMember{
                                    place: place_opt.?,
                                    member: MemberTypedOtherwise{
                                        kind_in_base: to_member.kind, checked: from_ty, in_base: to_ty,
                                        is_method_above: methods.contains(name),
                                    },
                                });
                            }
                        },
                        .Err => {},
                    },
                    .Err => {},
                }
            }
        }
        placed.sortByPlace();
        let found = MemberTypedOtherwiseVec{};
        let idx: usize = 0;
        while (idx < placed.len_val) : (idx += 1) found.push(unsafe { placed.ptr.?[idx].member });
        const methods_above: MethodsAbove? = if (is_every_type_known) MethodsAbove{ owner_class: above, count: methods.len_val } else null;
        return MembersTypedOtherwiseResult{ found: move found, methods: methods_above };
    }

    fn namesTypedByThis(*_, cls: Sym): NamesTypedEntry? {
        let heirs = SymVec{};
        let empty_atoms: [0]Atom = undefined;
        let names: []const Atom = empty_atoms[0..0];
        let count: usize = 0;
        let at: Sym? = cls;
        while (current := at) {
            if (known := _.memo_get_names(_.ctx, current)) { names = known.names; count = known.count; break; }
            const info_opt = _.plain_class(_.ctx, current);
            if (info_opt == null) return null;
            at = info_opt.?.extended;
            heirs.push(current);
        }
        while (current := heirs.pop()) {
            const info_opt = _.plain_class(_.ctx, current);
            if (info_opt == null) return null;
            const info = info_opt.?;
            const reference = _.declared_type(_.ctx, current);
            const mapper_opt = _.mapper_of_ref(_.ctx, reference, current);
            if (mapper_opt == null) return null;
            const mapper = mapper_opt.?;
            let all_atoms = U32Vec{};
            let method_atoms = U32Vec{};
            for (prop of info.props) {
                const with_this = _.checked_member_of_prop(_.ctx, prop, MAPPER_IDENTITY);
                const with_cls = _.checked_member_of_prop(_.ctx, prop, mapper);
                let handled = false;
                switch (with_this.checked) {
                    .Ok => |wt| switch (with_cls.checked) {
                        .Ok => |wc| {
                            if (wt == wc) { handled = true; }
                            else if (_.same_fn_decl(_.ctx, wt, wc)) { method_atoms.push(prop.name); handled = true; }
                        },
                        .Err => {},
                    },
                    .Err => {},
                }
                if (!handled) all_atoms.push(prop.name);
            }
            _.memo_set_methods(_.ctx, current, _.alloc_atoms(_.ctx, method_atoms.slice()));
            let overrides = false;
            for (name of names) { if (propsHasName(info.props, name)) { overrides = true; break; } }
            if (all_atoms.len_val > 0 || overrides) {
                for (name of names) { if (!propsHasName(info.props, name)) all_atoms.push(name); }
                names = _.alloc_atoms(_.ctx, all_atoms.slice());
            }
            count += info.props.len;
            _.memo_set_names(_.ctx, current, NamesTypedEntry{ names: names, count: count });
        }
        return NamesTypedEntry{ names: names, count: count };
    }

    fn computeFindCheckedMember(*_, receiver: TypeId, name: Atom): (CheckedMember?) ! GaveUp {
        const res_receiver = _.resolved_fn(_.ctx, receiver)?;
        if (found := _.get_prop_ex(_.ctx, res_receiver, name, false)) {
            return _.checked_member_of_prop(_.ctx, found.prop, found.mapper);
        }
        return null;
    }

    fn computeListedMembers(*_, raw_ty: TypeId): []const ListedMember ! GaveUp {
        const ty = _.resolveObjectType(raw_ty);
        const shape = _.type_shape(_.ctx, ty)?;
        let empty: [0]ListedMember = undefined;
        if (!shape.hasMembers()) return empty[0..0];
        const m_opt = _.members_fn(_.ctx, ty);
        if (m_opt == null) return empty[0..0];
        const members = m_opt.?;
        const skips_private = receiverKind(shape) == .Object;
        let list = ListedMemberVec{};
        let prop_idx: u32 = 0;
        for (prop of members.props) {
            const member = _.listed_member_of_prop(_.ctx, prop, prop_idx);
            prop_idx += 1;
            if (member.name.isPrivate() && skips_private) continue;
            list.push(member);
        }
        return _.alloc_listed(_.ctx, list.slice());
    }

    fn computeCreationPlaces(*_, raw_ty: TypeId): U32Vec {
        let places = U32Vec{};
        const ty = _.resolveObjectType(raw_ty);
        const m_opt = _.members_fn(_.ctx, ty);
        if (m_opt == null) return places;
        const members = m_opt.?;
        let has_assigned = false;
        for (prop of members.props) {
            switch (prop.source) {
                .Symbol => |sym| { if (_.first_expando(_.ctx, sym) != null) { has_assigned = true; break; } },
                else => {},
            }
        }
        if (!has_assigned) return places;
        let file: FileId? = null;
        let numbered = CreationItemVec{};
        let num: u32 = 0;
        for (prop of members.props) {
            let assign: ExprId? = null;
            switch (prop.source) {
                .Symbol => |sym| {
                    const matches_file = file == null || file.? == sym.file;
                    if (matches_file) {
                        if (expando := _.first_expando(_.ctx, sym)) { file = sym.file; assign = expando; }
                    }
                },
                else => {},
            }
            numbered.push(CreationItem{ number: num, assignment: assign });
            num += 1;
        }
        if (file == null) return places;
        _.move_inner_assigns(_.ctx, file.?, numbered.sliceMut());
        places.resizeZero(numbered.len_val);
        let place: u32 = 0;
        for (item of numbered.sliceMut()) { places.set(usize(item.number), place); place += 1; }
        return places;
    }

    fn computeListedMemberTypes(*_, raw_ty: TypeId, member: ListedMember): PositionTypes {
        const ty = _.resolveObjectType(raw_ty);
        const m_opt = _.members_fn(_.ctx, ty);
        if (m_opt == null) return PositionTypes.unwrittenErr(0);
        const members = m_opt.?;
        const idx = usize(member.property_index);
        if (idx >= members.props.len || members.props[idx].name != member.name.atom()) {
            _.discard_until_recheck(_.ctx);
            if (!_.was_discarded(_.ctx)) @panic("the members of a type have changed under a task that runs alone");
            return PositionTypes.unwrittenErr(0);
        }
        return _.types_of_prop(_.ctx, members.props[idx], members.mapper, members.mapper);
    }

    fn computeListedMemberHangsOnTypeArguments(*_, raw_ty: TypeId, member: ListedMember): bool {
        const ty = _.resolveObjectType(raw_ty);
        const m_opt = _.members_fn(_.ctx, ty);
        if (m_opt == null) return true;
        const members = m_opt.?;
        const idx = usize(member.property_index);
        if (idx >= members.props.len || members.props[idx].name != member.name.atom()) return true;
        const prop = members.props[idx];
        const is_written_out = switch (prop.source) { .Symbol, .Literal, .Type => true, .Other => false };
        if (!is_written_out || prop.mapper != MAPPER_IDENTITY) return true;
        const declared = _.type_of_prop(_.ctx, prop, MAPPER_IDENTITY);
        const res = _.resolved_fn(_.ctx, declared) catch return true;
        return _.contains_type_vars(_.ctx, res);
    }

    fn computeIndexSignatures(*_, raw_ty: TypeId): []const IndexSignature ! GaveUp {
        const ty = _.resolveObjectType(raw_ty);
        let empty: [0]IndexSignature = undefined;
        const shape = _.type_shape(_.ctx, ty)?;
        if (!shape.hasMembers()) return empty[0..0];
        const s_opt = _.structured_members(_.ctx, ty);
        if (s_opt == null) return empty[0..0];
        const members = s_opt.?;
        if (members.index_infos.len == 0) return empty[0..0];
        let list = IndexSignatureVec{};
        for (info of members.index_infos) {
            if (!info.is_enum_number_index_info) {
                list.push(_.index_signature(_.ctx, ty, info, members.mapper, members.mapper));
            }
        }
        return _.alloc_index_sigs(_.ctx, list.slice());
    }

    fn computeFindMember(*_, receiver: TypeId, name: Atom): MemberLookup ! GaveUp {
        return _.lookupMember(receiver, name, .Yes);
    }

    fn computeMemberAccess(*_, access: ExprId): MemberLookup ! GaveUp {
        const parts_opt = _.member_key_of_expr(_.ctx, _.file, access);
        if (parts_opt == null) return MemberLookup{ Absent: {} };
        const parts = parts_opt.?;
        const receiver = _.without_nullish(_.ctx, _.type_of_expr(_.ctx, _.file, parts.object))?;
        if (receiver == TYPE_NEVER) return MemberLookup{ Absent: {} };
        return switch (parts.key) {
            .Name => |name| _.lookupMember(receiver, name, .No),
            .PrivateName => |name| _.lookupMember(receiver, name, .No),
            .Computed => |index| _.findComputedMember(receiver, index, .No),
        };
    }

    fn lookupMember(*_, receiver: TypeId, name: Atom, arguments: UsesReceiverArguments): MemberLookup ! GaveUp {
        const res = _.resolved_fn(_.ctx, receiver)?;
        return _.findMemberByKey(res, LookupKey{ Name: name }, arguments);
    }

    fn findComputedMember(*_, receiver: TypeId, index: ExprId, arguments: UsesReceiverArguments): MemberLookup ! GaveUp {
        if (receiverKind(_.type_shape(_.ctx, receiver)?) == .Container) return MemberLookup{ Absent: {} };
        if (name := _.literal_key(_.ctx, _.file, index)) return _.lookupMember(receiver, name, arguments);
        const key_ty = _.resolved_fn(_.ctx, _.type_of_expr(_.ctx, _.file, index))?;
        if (name := _.prop_name_of_type(_.ctx, key_ty)) return _.lookupMember(receiver, name, arguments);
        return _.findMemberByKey(receiver, LookupKey{ Type: key_ty }, arguments);
    }

    fn findMemberByKey(*_, receiver: TypeId, key: LookupKey, arguments: UsesReceiverArguments): MemberLookup {
        const found = _.findMemberInType(receiver, key);
        return switch (arguments) {
            .Yes => found,
            .No => _.removeReceiverArguments(found, receiver, key),
        };
    }

    fn findMemberInType(*_, ty: TypeId, key: LookupKey): MemberLookup {
        switch (key) {
            .Name => |name| {
                if (found := _.get_prop_ex(_.ctx, ty, name, false)) {
                    return MemberLookup{ Member: _.member_of_prop(_.ctx, found.prop, found.mapper, found.mapper) };
                }
                if (_.member_name(_.ctx, name).isPrivate()) return MemberLookup{ Absent: {} };
                if (info := _.index_info_for_name(_.ctx, ty, name)) return _.indexLookup(ty, info);
                return MemberLookup{ Absent: {} };
            },
            .Type => |key_ty| {
                if (info := _.index_info_for_type(_.ctx, ty, key_ty)) return _.indexLookup(ty, info);
                return MemberLookup{ Absent: {} };
            },
        }
    }

    fn indexLookup(*_, owner: TypeId, info: IndexInfo): MemberLookup {
        return MemberLookup{ Index: _.index_signature(_.ctx, owner, info, MAPPER_IDENTITY, MAPPER_IDENTITY) };
    }

    fn removeReceiverArguments(*_, found: MemberLookup, receiver: TypeId, key: LookupKey): MemberLookup {
        const instantiated = lookupWrittenType(found);
        return switch (instantiated) {
            .Written => replaceWrittenType(found, _.declaredWrittenType(receiver, key, instantiated)),
            .Unwritten, .GaveUp => found,
        };
    }

    fn declaredWrittenType(*_, receiver: TypeId, key: LookupKey, instantiated: WrittenType): WrittenType {
        const apparent = _.reduced_apparent(_.ctx, receiver);
        const decl_opt = _.declaredForm(apparent);
        if (decl_opt == null) return WrittenType{ Unwritten: {} };
        const declared = decl_opt.?;
        if (declared == apparent) return instantiated;
        const resolved = _.resolved_fn(_.ctx, declared) catch return WrittenType{ GaveUp: 0 };
        return lookupWrittenType(_.findMemberInType(resolved, key));
    }

    fn declaredForm(*_, ty: TypeId): TypeId? {
        return switch (_.type_data(_.ctx, ty)) {
            .Ref => |target| _.referenceDeclaredForm(ty, target),
            .Anon => |origin| _.originDeclaredForm(ty, origin),
            .Union => |parts| {
                let forms = U32Vec{};
                let same = true;
                for (part of parts) {
                    const form_opt = _.declaredForm(part);
                    if (form_opt == null) return null;
                    if (form_opt.? != part) same = false;
                    forms.push(form_opt.?);
                }
                return if (same) ty else _.make_union(_.ctx, forms.slice());
            },
            .Intersection => |parts| {
                let forms = U32Vec{};
                let same = true;
                for (part of parts) {
                    if (form := _.declaredForm(part)) {
                        if (form != part) same = false;
                        forms.push(form);
                    } else { same = false; }
                }
                if (forms.len_val == 0) return null;
                return if (same) ty else _.make_intersection(_.ctx, forms.slice());
            },
            else => null,
        };
    }

    fn referenceDeclaredForm(*_, reference: TypeId, target: Sym): TypeId {
        const declared = _.declared_type(_.ctx, target);
        const params = _.type_args(_.ctx, declared);
        const ref_args = _.type_args(_.ctx, reference);
        if (ref_args.len >= params.len) {
            let matches = true;
            let i: usize = 0;
            while (i < params.len) : (i += 1) {
                if (ref_args[i] != params[i]) { matches = false; break; }
            }
            if (matches) return reference;
        }
        return declared;
    }

    fn originDeclaredForm(*_, ty: TypeId, origin: Origin): TypeId {
        return switch (origin) {
            .TypeLiteral => |fn_node| _.type_from_node(_.ctx, fn_node.file, fn_node.node),
            .Mapped => |fn_node| _.type_from_node(_.ctx, fn_node.file, fn_node.node),
            .ClassStatic => |sym| _.type_of_sym(_.ctx, sym),
            .Function => |sym| _.type_of_sym(_.ctx, sym),
            .Other => ty,
        };
    }
}
