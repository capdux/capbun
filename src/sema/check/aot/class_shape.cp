// Source: bun-v1.5.0 src/sema/check/aot/class_shape.rs | Eco: standalone
//! AOT class and constructor-function shape computation: collects parameter properties,
//! written class members, prototype/static/this stores, setter store ordering, and field forms.

pub type FileId = u32;
pub type ClassId = u32;
pub type FnId = u32;
pub type ExprId = u32;
pub type MemberId = u32;
pub type ParamId = u32;
pub type PropId = u32;
pub type ModifierId = u32;
pub type TypeNodeId = u32;
pub type SymbolId = u32;
pub type TypeId = u32;
pub type Atom = u32;
pub type MapperId = u32;

pub const FEWEST_FIELDS_OF_INITIALIZER: usize = 4;
pub const U32_MAX: u32 = 0xFFFF_FFFF;
pub const SYM_NONE: SymbolId = 0xFFFF_FFFF;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const TYPE_ANY: TypeId = 0;
pub const ATOM_GET: Atom = 1;
pub const ATOM_SET: Atom = 2;

pub const FLAG_PARAMETER_PROPERTY: u32 = 1 << 0;
pub const FLAG_OPTIONAL: u32 = 1 << 1;
pub const FLAG_AMBIENT: u32 = 1 << 2;
pub const FLAG_ABSTRACT: u32 = 1 << 3;
pub const FLAG_STATIC: u32 = 1 << 4;
pub const FLAG_ACCESSOR: u32 = 1 << 5;
pub const FLAG_ASYNC: u32 = 1 << 6;
pub const FLAG_GENERATOR: u32 = 1 << 7;

pub struct ClassRef { file: FileId = 0, cls: ClassId = 0 }
pub struct FunctionRef { file: FileId = 0, func: FnId = 0 }
pub struct Sym { file: FileId = 0, id: SymbolId = 0 }

pub enum ClassSide: u8 {
    Instance, Static,
    static fn ofFlags(flags: u32): ClassSide { return if ((flags & FLAG_STATIC) != 0) .Static else .Instance; }
}

pub union(enum) ClassDeclaration { Class: ClassRef, Function: FunctionRef }
pub enum ObjectMemberKind: u8 { Field, Method, Getter, Setter, GetterAndSetter }
pub enum MemberForm: u8 { Unknown, Plain, NonWritable, NonConfigurable }
pub enum StoreForm: u8 { Plain, Logical, Compound }
pub enum StoredBy: u8 { OwnerInEveryConstruction, Owner, Callee }
pub enum StorePlace: u8 { Instance, Prototype, Class }
pub enum MemberKind: u8 { Constructor, Property, Method, Getter, Setter, IndexSignature, StaticBlock }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method, StaticBlock }
pub enum GaveUpCode: u8 { Unresolved, ErrorType, UnreachedNode, Cycle, Budget }

pub union(enum) MemberName {
    String: Atom, Private: Atom, Symbol: Atom,
    fn eql(other: MemberName): bool {
        return switch (_) {
            .String a => switch (other) { .String b => a == b, else => false },
            .Private a => switch (other) { .Private b => a == b, else => false },
            .Symbol a => switch (other) { .Symbol b => a == b, else => false },
        };
    }
}

pub union(enum) WrittenType { Unwritten: void, Written: TypeId, GaveUp: GaveUpCode }
pub union(enum) CheckedType { Ok: TypeId, Err: GaveUpCode }

pub struct PositionTypes {
    written: WrittenType = WrittenType{ Unwritten: {} },
    checked: CheckedType = CheckedType{ Err: .Unresolved },
    static fn unwritten(checked: CheckedType): PositionTypes {
        return PositionTypes{ written: WrittenType{ Unwritten: {} }, checked: checked };
    }
}

pub struct ThisStoreSource { store: ExprId = 0, may_be_defined_above: bool = false }
pub union(enum) ClassMemberSource {
    Member: MemberId, ParameterProperty: ParamId, ThisStore: ThisStoreSource, PrototypeStore: ExprId, StaticStore: ExprId,
}

pub struct ClassMember {
    name: MemberName = MemberName{ String: 0 }, kind: ObjectMemberKind = .Field,
    source: ClassMemberSource = ClassMemberSource{ Member: 0 }, is_made_at_birth: bool = false,
    types: PositionTypes = PositionTypes{}, side: ClassSide = .Instance,
    is_optional: bool = false, form: MemberForm = .Unknown,
}

pub union(enum) ThisOwner { Instance: ClassId, Static: ClassId, Function: FnId }
pub union(enum) BindingStoreKind { Static: void, Prototype: ObjectMemberKind }
pub struct BindingStore { name: Atom = 0, kind: BindingStoreKind = BindingStoreKind{ Static: {} }, source: ExprId = 0, value: ExprId = EXPR_NONE, form: StoreForm = .Plain }
pub struct ThisStore { name: Atom = 0, assign: ExprId = 0, value: ExprId = EXPR_NONE, form: StoreForm = .Plain, stored_by: StoredBy = .Owner, defined: MemberForm = .Unknown, birth: u32 = U32_MAX }
pub union(enum) Definition { Unknown: void, Accessor: FnId? }
pub struct DefinedName {
    name: Atom = 0, definition: Definition = Definition{ Unknown: {} },
    fn isUnknown(): bool { return switch (_) { .Unknown => true, else => false }; }
}

pub struct StoreCandidate {
    name: Atom = 0, kind: ObjectMemberKind = .Field, place: StorePlace = .Instance,
    store: ExprId = 0, value: ExprId = EXPR_NONE, form: StoreForm = .Plain,
    stored_by: StoredBy = .Owner, defined: MemberForm = .Unknown, birth: u32 = U32_MAX,

    fn source(names_defined_on_prototype: []const Atom): ClassMemberSource {
        return switch (_.place) {
            .Instance => ClassMemberSource{
                ThisStore: ThisStoreSource{ store: _.store, may_be_defined_above: sliceContainsAtom(names_defined_on_prototype, _.name) },
            },
            .Prototype => ClassMemberSource{ PrototypeStore: _.store },
            .Class => ClassMemberSource{ StaticStore: _.store },
        };
    }

    fn isOfConstructorFunction(): bool {
        return switch (_.place) { .Instance => _.form == .Plain, .Prototype => true, .Class => false };
    }
}

pub struct AtomVec {
    ptr: ([*]Atom!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const Atom { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]Atom = undefined; return e[0..0]; }
    fn push(*_, val: Atom) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(Atom, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = val; } _.len_val += 1;
    }
    fn contains(val: Atom): bool { return sliceContainsAtom(_.slice(), val); }
    fn insertUnique(*_, val: Atom): bool { if (_.contains(val)) return false; _.push(val); return true; }
    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct StoreCandidateVec {
    ptr: ([*]StoreCandidate!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const StoreCandidate { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]StoreCandidate = undefined; return e[0..0]; }
    fn push(*_, item: StoreCandidate) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(StoreCandidate, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    fn extendSlice(*_, items: []const StoreCandidate) { for (item of items) _.push(item); }
    fn insertAt(*_, index: usize, items: []const StoreCandidate) {
        if (items.len == 0) return;
        const old_len = _.len_val;
        const ins = if (index > old_len) old_len else index;
        const need = old_len + items.len;
        if (need > _.cap_val) {
            let nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            while (nc < need) nc *= 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(StoreCandidate, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        let i = old_len;
        while (i > ins) { i -= 1; unsafe { _.ptr.?[i + items.len] = _.ptr.?[i]; } }
        let k: usize = 0;
        while (k < items.len) : (k += 1) unsafe { _.ptr.?[ins + k] = items[k]; }
        _.len_val = need;
    }
    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct ClassMemberVec {
    ptr: ([*]ClassMember!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const ClassMember { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]ClassMember = undefined; return e[0..0]; }
    fn push(*_, item: ClassMember) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(ClassMember, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct MemberNameVec {
    ptr: ([*]MemberName!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const MemberName { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]MemberName = undefined; return e[0..0]; }
    fn push(*_, item: MemberName) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(MemberName, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct ClassShape {
    declaration: ClassDeclaration = ClassDeclaration{ Class: ClassRef{} },
    members: ClassMemberVec = ClassMemberVec{},
    names_stored_in_prototype: MemberNameVec = MemberNameVec{},
    has_computed_instance_name: bool = false,
    ~init() { _.members.~init(); _.names_stored_in_prototype.~init(); }
}

pub struct StoreCandidates {
    stores: StoreCandidateVec = StoreCandidateVec{},
    prototype_accessor_names: AtomVec = AtomVec{},
    names_defined_on_prototype: AtomVec = AtomVec{},
    ~init() { _.stores.~init(); _.prototype_accessor_names.~init(); _.names_defined_on_prototype.~init(); }
}

pub struct ComputedNames { has_instance_name: bool = false }
pub union(enum) PropKey { None: void, Name: Atom, Private: Atom, Computed: ExprId }
pub union(enum) Decl { Class: ClassId, Interface: u32, Module: u32, Fn: FnId, Other: u32 }
pub union(enum) Parent { Expr: ExprId, Prop: PropId, Other: void }
pub union(enum) FnOwner { Expr: ExprId, Other: void }

pub struct MemberInfo { kind: MemberKind = .Property, flags: u32 = 0, ty: TypeNodeId = 0, func: FnId = 0, start: u32 = 0, end: u32 = 0 }
pub struct ParamInfo { flags: u32 = 0, ty: TypeNodeId = 0, ident_name: Atom? = null }
pub struct FuncInfo { kind: FnKind = .Decl, flags: u32 = 0, has_body: bool = false, ret: TypeNodeId = 0, params: []const ParamId = [], setter_type_node: TypeNodeId = 0, setter_value_param: ParamId? = null }
pub struct AssignExpr { is_plain_assign: bool = false, target: ExprId = EXPR_NONE, value: ExprId = EXPR_NONE }
pub struct PropAndMapper { prop: u32 = 0, mapper: MapperId = 0 }

pub struct HirView {
    ctx: *!? = null,
    class_members_fn: *const fn (*!?, ClassId) []const MemberId,
    class_has_decorator_fn: *const fn (*!?, ClassId) bool,
    member_info_fn: *const fn (*!?, MemberId) MemberInfo,
    runtime_member_kind_fn: *const fn (*!?, MemberId) MemberKind,
    runtime_member_key_fn: *const fn (*!?, MemberId) PropKey,
    runtime_property_key_fn: *const fn (*!?, PropId) PropKey,
    is_legacy_decorated_member_fn: *const fn (*!?, MemberId) bool,
    func_info_fn: *const fn (*!?, FnId) FuncInfo,
    param_info_fn: *const fn (*!?, ParamId) ParamInfo,
    expr_pos_fn: *const fn (*!?, ExprId) u32,
    skip_type_assertions_fn: *const fn (*!?, ExprId) ExprId,
    assign_expr_fn: *const fn (*!?, ExprId) AssignExpr,
    member_key_object_fn: *const fn (*!?, ExprId) ExprId?,
    is_prototype_property_fn: *const fn (*!?, ExprId) bool,
}

pub struct BoundView {
    ctx: *!? = null,
    runtime_computed: bool = false,
    declared_class_sym_fn: *const fn (*!?, ClassId) SymbolId?,
    inner_class_sym_fn: *const fn (*!?, ClassId) SymbolId?,
    declared_fn_sym_fn: *const fn (*!?, FnId) SymbolId?,
    has_class_symbol_fn: *const fn (*!?, ClassId) bool,
    is_stable_binding_fn: *const fn (*!?, SymbolId) bool,
    is_stable_beside_evals_fn: *const fn (*!?, SymbolId) bool,
    fn_owner_fn: *const fn (*!?, FnId) FnOwner,
    parent_of_expr_fn: *const fn (*!?, ExprId) Parent,
    prop_owner_fn: *const fn (*!?, PropId) ExprId,
    find_prototype_object_held_by_fn: *const fn (*!?, ExprId) ExprId?,
    find_stored_function_fn: *const fn (*!?, ExprId) FnId?,
    move_inner_assignments_first_fn: *const fn (*!?, *StoreCandidateVec),
}

pub struct StoreIndexView {
    ctx: *!? = null,
    this_stores_of_fn: *const fn (*!?, ThisOwner) []const ThisStore,
    binding_stores_of_fn: *const fn (*!?, SymbolId) []const BindingStore,
    names_defined_on_prototype_of_fn: *const fn (*!?, ThisOwner) []const DefinedName,
}

pub struct WrittenStoresView { ctx: *!? = null, is_named_prototype_literal_fn: *const fn (*!?, ExprId) bool }
pub struct MemberSideKey { name: MemberName, side: ClassSide }

pub struct MemberSideSet {
    ptr: ([*]MemberSideKey!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn contains(name: MemberName, side: ClassSide): bool {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) { const k = unsafe { _.ptr.?[i] }; if (k.side == side && k.name.eql(name)) return true; }
        return false;
    }
    fn insertUnique(*_, name: MemberName, side: ClassSide): bool {
        if (_.contains(name, side)) return false;
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(MemberSideKey, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = MemberSideKey{ name: name, side: side }; } _.len_val += 1;
        return true;
    }
    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct MemberAccessorKey { name: MemberName, kind: ObjectMemberKind }

pub struct MemberAccessorSet {
    ptr: ([*]MemberAccessorKey!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn insertUnique(*_, name: MemberName, kind: ObjectMemberKind): bool {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) { const k = unsafe { _.ptr.?[i] }; if (k.kind == kind && k.name.eql(name)) return false; }
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(MemberAccessorKey, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = MemberAccessorKey{ name: name, kind: kind }; } _.len_val += 1;
        return true;
    }
    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct AmbientPlace { name: MemberName, place: usize, used: bool = false }

pub struct AmbientPlaceVec {
    ptr: ([*]AmbientPlace!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn push(*_, item: AmbientPlace) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(AmbientPlace, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    fn popForName(*_, name: MemberName): usize? {
        let i = _.len_val;
        while (i > 0) {
            i -= 1;
            const item = unsafe { _.ptr.?[i] };
            if (!item.used && item.name.eql(name)) { unsafe { _.ptr.?[i].used = true; } return item.place; }
        }
        return null;
    }
    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct FieldFormEntry { name: Atom = 0, form: MemberForm = .Unknown, earliest: u32 = U32_MAX }

pub struct FieldFormMap {
    ptr: ([*]FieldFormEntry!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn findIndex(name: Atom): usize? {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) { if (unsafe { _.ptr.?[i].name == name }) return i; }
        return null;
    }
    fn getForm(name: Atom): MemberForm {
        if (idx := _.findIndex(name)) return unsafe { _.ptr.?[idx].form };
        return .Unknown;
    }
    fn record(*_, name: Atom, birth: u32, form: MemberForm) {
        if (idx := _.findIndex(name)) {
            const earliest = unsafe { _.ptr.?[idx].earliest };
            if (birth < earliest) {
                unsafe { _.ptr.?[idx].earliest = birth; _.ptr.?[idx].form = form; }
            } else if (earliest == U32_MAX) {
                if (unsafe { _.ptr.?[idx].form != form }) unsafe { _.ptr.?[idx].form = .Unknown; }
            }
            return;
        }
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(FieldFormEntry, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = FieldFormEntry{ name: name, form: form, earliest: birth }; } _.len_val += 1;
    }
    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct FirstStoredEntry { name: Atom = 0, place: StorePlace = .Instance, value: ExprId = EXPR_NONE }

pub struct StoredValueCache {
    initialized: bool = false,
    ptr: ([*]FirstStoredEntry!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn ensureInit(*_, stores: []const StoreCandidate) {
        if (_.initialized) return;
        _.initialized = true;
        for (other of stores) {
            if (other.form == .Compound || _.lookup(other.name, other.place) != null) continue;
            if (_.len_val == _.cap_val) {
                const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
                unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(FirstStoredEntry, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
            }
            unsafe { _.ptr.?[_.len_val] = FirstStoredEntry{ name: other.name, place: other.place, value: other.value }; }
            _.len_val += 1;
        }
    }

    fn lookup(name: Atom, place: StorePlace): ExprId? {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            const entry = unsafe { _.ptr.?[i] };
            if (entry.name == name && entry.place == place) return entry.value;
        }
        return null;
    }

    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct Queries {
    ctx: *!? = null,
    file: FileId = 0,
    hir_fn: *const fn (*!?, FileId) HirView,
    bound_fn: *const fn (*!?, FileId) BoundView,
    store_index_fn: *const fn (*!?, FileId) StoreIndexView,
    written_stores_fn: *const fn (*!?, FileId) WrittenStoresView,
    atom_bytes_fn: *const fn (*!?, Atom) []const u8,
    member_name_fn: *const fn (*!?, Atom) MemberName,
    symbol_member_name_fn: *const fn (*!?, FileId, ExprId) Atom?,
    compute_written_type_fn: *const fn (*!?, FileId, TypeNodeId) WrittenType,
    type_of_param_fn: *const fn (*!?, FileId, ParamId) CheckedType,
    return_type_of_fn_fn: *const fn (*!?, FileId, FnId) CheckedType,
    type_of_expr_widened_fn: *const fn (*!?, FileId, ExprId) CheckedType,
    class_sym_fn: *const fn (*!?, FileId, ClassId) Sym,
    type_of_symbol_fn: *const fn (*!?, Sym) CheckedType,
    declared_type_fn: *const fn (*!?, Sym) CheckedType,
    get_property_of_type_fn: *const fn (*!?, TypeId, Atom) PropAndMapper?,
    type_of_prop_fn: *const fn (*!?, u32, MapperId) CheckedType,
    initializers_at_path_fn: *const fn (*!?, FunctionRef) []const FnId,
    methods_called_off_new_objects_fn: *const fn (*!?, FileId) []const Atom,
    names_under_computed_prototype_keys_fn: *const fn (*!?, FileId, SymbolId) []const Atom,
    is_named_by_new_fn: *const fn (*!?, FunctionRef) bool,
    is_held_by_name_or_returned_fn: *const fn (*!?, FunctionRef) bool,
    is_used_like_constructor_fn: *const fn (*!?, FunctionRef) bool,
    compiled_class_fn: *const fn (*!?, Sym) ClassRef?,
    decls_of_sym_fn: *const fn (*!?, Sym) []const Decl,

    fn computeClassShape(*_, class_ref: ClassRef): ClassShape {
        const declaration = ClassDeclaration{ Class: class_ref };
        const hir = _.hir_fn(_.ctx, class_ref.file);
        const bound = _.bound_fn(_.ctx, class_ref.file);
        let members = ClassMemberVec{};
        _.addParameterProperties(class_ref.file, class_ref.cls, *members);
        const computed = _.addWrittenMembers(class_ref.file, class_ref.cls, *members);
        let names_in_proto = MemberNameVec{};
        if (bound.runtime_computed) {
            const index = _.store_index_fn(_.ctx, class_ref.file);
            const owners: [2]ThisOwner = [ThisOwner{ Instance: class_ref.cls }, ThisOwner{ Static: class_ref.cls }];
            let candidates = storeCandidates(
                hir, bound, index, owners[0..2],
                bound.declared_class_sym_fn(bound.ctx, class_ref.cls),
                bound.inner_class_sym_fn(bound.ctx, class_ref.cls),
            );
            moveStoresOfSetters(hir, class_ref.cls, *candidates.stores);
            names_in_proto.~init();
            names_in_proto = _.namesStoredInPrototype(unsafe { &candidates });
            _.addStores(class_ref.file, *members, move candidates);
        }
        return ClassShape{
            declaration: declaration, members: move members,
            names_stored_in_prototype: move names_in_proto, has_computed_instance_name: computed.has_instance_name,
        };
    }

    fn findFieldsStoredByMethods(*_, func_ref: FunctionRef, candidates: *const StoreCandidates!, own_names: []const Atom): StoreCandidateVec {
        const bound = _.bound_fn(_.ctx, func_ref.file);
        const index = _.store_index_fn(_.ctx, func_ref.file);
        let known_names = AtomVec{};
        for (a of own_names) known_names.push(a);
        const cstores = unsafe { candidates.stores.slice() };
        for (st of cstores) known_names.push(st.name);
        let names = AtomVec{};
        let stores = StoreCandidateVec{};
        for (method of cstores) {
            if (method.place != .Prototype) continue;
            const mfn_opt = bound.find_stored_function_fn(bound.ctx, method.value);
            if (mfn_opt == null) continue;
            for (st of index.this_stores_of_fn(index.ctx, ThisOwner{ Function: mfn_opt.? })) {
                if (known_names.contains(st.name)) continue;
                * = names.insertUnique(st.name);
                stores.push(StoreCandidate{
                    name: st.name, kind: .Field, place: .Instance, store: st.assign, value: st.value,
                    form: st.form, stored_by: .Callee, defined: st.defined, birth: U32_MAX,
                });
            }
        }
        if (names.len_val > own_names.len) return StoreCandidateVec{};
        if (stores.len_val > 0) {
            if (ctor := bound.declared_fn_sym_fn(bound.ctx, func_ref.func)) {
                const blocked = _.names_under_computed_prototype_keys_fn(_.ctx, func_ref.file, ctor);
                let kept = StoreCandidateVec{};
                for (st of stores.slice()) { if (!sliceContainsAtom(blocked, st.name)) kept.push(st); }
                return move kept;
            }
        }
        return move stores;
    }

    fn computeConstructorFunctionShape(*_, func_ref: FunctionRef): ClassShape? {
        const declaration = ClassDeclaration{ Function: func_ref };
        const hir = _.hir_fn(_.ctx, func_ref.file);
        const bound = _.bound_fn(_.ctx, func_ref.file);
        if (!canBeConstructorFunction(hir.func_info_fn(hir.ctx, func_ref.func)) || !bound.runtime_computed) return null;
        const written = _.written_stores_fn(_.ctx, func_ref.file);
        if (isWrittenAsMethod(hir, bound, written, func_ref.func)) return null;
        const index = _.store_index_fn(_.ctx, func_ref.file);
        const owners: [1]ThisOwner = [ThisOwner{ Function: func_ref.func }];
        let candidates = storeCandidates(hir, bound, index, owners[0..1], bound.declared_fn_sym_fn(bound.ctx, func_ref.func), null);
        let callees = AtomVec{};
        for (c of _.initializers_at_path_fn(_.ctx, func_ref)) callees.push(c);
        let own_names = AtomVec{};
        for (st of candidates.stores.slice()) { if (st.place == .Instance) * = own_names.insertUnique(st.name); }
        if (callees.len_val == 0) {
            let empty_atoms: [0]Atom = undefined;
            const called_off = if (own_names.len_val == 0) empty_atoms[0..0] else _.methods_called_off_new_objects_fn(_.ctx, func_ref.file);
            for (method of candidates.stores.slice()) {
                if (method.place != .Prototype) continue;
                const mfn_opt = bound.find_stored_function_fn(bound.ctx, method.value);
                if (mfn_opt == null) continue;
                const mfn = mfn_opt.?;
                let is_init = own_names.len_val == 0;
                if (!is_init && sliceContainsAtom(called_off, method.name)) {
                    let extra = AtomVec{};
                    for (st of index.this_stores_of_fn(index.ctx, ThisOwner{ Function: mfn })) {
                        if (!own_names.contains(st.name)) * = extra.insertUnique(st.name);
                    }
                    is_init = extra.len_val >= FEWEST_FIELDS_OF_INITIALIZER;
                }
                if (is_init) callees.push(mfn);
            }
        }
        for (callee of callees.slice()) {
            for (st of index.this_stores_of_fn(index.ctx, ThisOwner{ Function: callee })) {
                candidates.stores.push(StoreCandidate{
                    name: st.name, kind: .Field, place: .Instance, store: st.assign, value: st.value,
                    form: st.form, stored_by: .Callee, defined: st.defined, birth: U32_MAX,
                });
            }
        }
        const by_methods = _.findFieldsStoredByMethods(func_ref, unsafe { &candidates }, own_names.slice());
        candidates.stores.extendSlice(by_methods.slice());
        let stores_like_ctor = false;
        let stores_by_itself = false;
        for (st of candidates.stores.slice()) {
            if (st.isOfConstructorFunction()) {
                stores_like_ctor = true;
                if (st.stored_by != .Callee) stores_by_itself = true;
            }
        }
        if (!stores_like_ctor && !_.is_named_by_new_fn(_.ctx, func_ref)) return null;
        if (!stores_by_itself) {
            if (!_.is_held_by_name_or_returned_fn(_.ctx, func_ref) || !_.is_used_like_constructor_fn(_.ctx, func_ref)) return null;
        }
        let members = ClassMemberVec{};
        let names_in_proto = _.namesStoredInPrototype(unsafe { &candidates });
        _.addStores(func_ref.file, *members, move candidates);
        let is_ctor = false;
        for (m of members.slice()) {
            switch (m.source) { .ThisStore, .PrototypeStore => { is_ctor = true; break; }, else => {} }
        }
        if (!is_ctor && stores_like_ctor) return null;
        return ClassShape{
            declaration: declaration, members: move members,
            names_stored_in_prototype: move names_in_proto, has_computed_instance_name: false,
        };
    }

    fn namesStoredInPrototype(candidates: *const StoreCandidates!): MemberNameVec {
        let names = AtomVec{};
        for (st of unsafe { candidates.stores.slice() }) { if (st.place == .Prototype) names.push(st.name); }
        for (a of unsafe { candidates.prototype_accessor_names.slice() }) names.push(a);
        if (names.len_val > 1) {
            let i: usize = 1;
            while (i < names.len_val) : (i += 1) {
                let j = i;
                while (j > 0) : (j -= 1) {
                    const a = unsafe { names.ptr.?[j - 1] }; const b = unsafe { names.ptr.?[j] };
                    if (std.mem.order(u8, _.atom_bytes_fn(_.ctx, a), _.atom_bytes_fn(_.ctx, b)) == .gt) {
                        unsafe { names.ptr.?[j - 1] = b; names.ptr.?[j] = a; }
                    } else break;
                }
            }
        }
        let out = MemberNameVec{};
        let i: usize = 0;
        while (i < names.len_val) : (i += 1) {
            const cur = unsafe { names.ptr.?[i] };
            if (i > 0 && cur == unsafe { names.ptr.?[i - 1] }) continue;
            out.push(_.member_name_fn(_.ctx, cur));
        }
        return move out;
    }

    fn addParameterProperties(*_, file: FileId, cls: ClassId, members: *ClassMemberVec) {
        const hir = _.hir_fn(_.ctx, file);
        let ctor_opt: MemberId? = null;
        for (mid of hir.class_members_fn(hir.ctx, cls)) {
            if (hir.runtime_member_kind_fn(hir.ctx, mid) == .Constructor) {
                if (hir.func_info_fn(hir.ctx, hir.member_info_fn(hir.ctx, mid).func).has_body) { ctor_opt = mid; break; }
            }
        }
        if (ctor_opt == null) return;
        const ctor_fn = hir.func_info_fn(hir.ctx, hir.member_info_fn(hir.ctx, ctor_opt.?).func);
        for (pid of ctor_fn.params) {
            const pinfo = hir.param_info_fn(hir.ctx, pid);
            if ((pinfo.flags & FLAG_PARAMETER_PROPERTY) == 0 || pinfo.ident_name == null) continue;
            const types = _.declaredPosition(file, pinfo.ty, _.type_of_param_fn(_.ctx, file, pid));
            members.push(ClassMember{
                name: _.member_name_fn(_.ctx, pinfo.ident_name.?), kind: .Field,
                source: ClassMemberSource{ ParameterProperty: pid }, is_made_at_birth: true,
                types: types, side: .Instance, is_optional: (pinfo.flags & FLAG_OPTIONAL) != 0, form: .Unknown,
            });
        }
    }

    fn addWrittenMembers(*_, file: FileId, cls: ClassId, members: *ClassMemberVec): ComputedNames {
        const hir = _.hir_fn(_.ctx, file);
        let computed = ComputedNames{};
        for (id of hir.class_members_fn(hir.ctx, cls)) {
            const info = hir.member_info_fn(hir.ctx, id);
            switch (hir.runtime_member_key_fn(hir.ctx, id)) {
                .None => {},
                .Computed key => {
                    const is_field = info.kind == .Property && (info.flags & FLAG_ACCESSOR) == 0;
                    const sym_name = if (is_field) _.symbol_member_name_fn(_.ctx, file, key) else null;
                    if (name := sym_name) {
                        if (m := _.writtenMember(ClassRef{ file: file, cls: cls }, id, name)) members.push(m);
                    } else if ((info.flags & FLAG_STATIC) == 0) {
                        computed.has_instance_name = true;
                    }
                },
                .Name name, .Private name => {
                    if (m := _.writtenMember(ClassRef{ file: file, cls: cls }, id, name)) members.push(m);
                },
            }
        }
        return computed;
    }

    fn writtenMember(*_, class_ref: ClassRef, id: MemberId, name: Atom): ClassMember? {
        const file = class_ref.file;
        const hir = _.hir_fn(_.ctx, file);
        const info = hir.member_info_fn(hir.ctx, id);
        const side = ClassSide.ofFlags(info.flags);
        let kind: ObjectMemberKind = .Field;
        let types = PositionTypes{};
        let is_opt = false;
        switch (info.kind) {
            .Property => {
                kind = if ((info.flags & FLAG_ACCESSOR) != 0) .GetterAndSetter else .Field;
                types = _.declaredPosition(file, info.ty, _.checkedMemberType(class_ref, name, side));
                is_opt = (info.flags & (FLAG_OPTIONAL | FLAG_AMBIENT | FLAG_ABSTRACT)) != 0;
            },
            .Method => {
                if (!hir.func_info_fn(hir.ctx, info.func).has_body) return null;
                kind = .Method;
                types = PositionTypes.unwritten(_.checkedMemberType(class_ref, name, side));
            },
            .Getter => {
                const finfo = hir.func_info_fn(hir.ctx, info.func);
                if (!finfo.has_body) return null;
                kind = .Getter;
                types = _.declaredPosition(file, finfo.ret, _.return_type_of_fn_fn(_.ctx, file, info.func));
            },
            .Setter => {
                const finfo = hir.func_info_fn(hir.ctx, info.func);
                if (!finfo.has_body) return null;
                kind = .Setter;
                let checked = CheckedType{ Err: .ErrorType };
                if (vp := finfo.setter_value_param) { checked = _.type_of_param_fn(_.ctx, file, vp); }
                types = _.declaredPosition(file, finfo.setter_type_node, checked);
            },
            else => return null,
        }
        return ClassMember{
            name: _.member_name_fn(_.ctx, name), kind: kind, source: ClassMemberSource{ Member: id },
            is_made_at_birth: kind == .Field && (info.flags & (FLAG_AMBIENT | FLAG_ABSTRACT)) == 0,
            types: types, side: side, is_optional: is_opt, form: .Unknown,
        };
    }

    fn declaredPosition(*_, file: FileId, node: TypeNodeId, checked: CheckedType): PositionTypes {
        return PositionTypes{ written: _.compute_written_type_fn(_.ctx, file, node), checked: checked };
    }

    fn checkedMemberType(*_, class_ref: ClassRef, name: Atom, side: ClassSide): CheckedType {
        const bound = _.bound_fn(_.ctx, class_ref.file);
        if (!bound.has_class_symbol_fn(bound.ctx, class_ref.cls)) return CheckedType{ Err: .UnreachedNode };
        const symbol = _.class_sym_fn(_.ctx, class_ref.file, class_ref.cls);
        const recv_res = switch (side) {
            .Static => _.type_of_symbol_fn(_.ctx, symbol),
            .Instance => _.declared_type_fn(_.ctx, symbol),
        };
        const receiver = switch (recv_res) { .Ok t => t, .Err e => return CheckedType{ Err: e } };
        const pm_opt = _.get_property_of_type_fn(_.ctx, receiver, name);
        if (pm_opt == null) return CheckedType{ Err: .Unresolved };
        const pm = pm_opt.?;
        return _.type_of_prop_fn(_.ctx, pm.prop, pm.mapper);
    }

    fn addStores(*_, file: FileId, members: *ClassMemberVec, move candidates: StoreCandidates) {
        let declared = MemberSideSet{};
        for (m of members.slice()) * = declared.insertUnique(m.name, m.side);
        let added_accessors = MemberAccessorSet{};
        let in_every = AtomVec{};
        let made_at_birth = AtomVec{};
        let proto_methods = AtomVec{};
        const stores = candidates.stores.slice();
        for (st of stores) {
            if (st.stored_by == .OwnerInEveryConstruction) * = in_every.insertUnique(st.name);
            if (st.birth != U32_MAX) * = made_at_birth.insertUnique(st.name);
            if (st.place == .Prototype && st.kind == .Method) * = proto_methods.insertUnique(st.name);
        }
        const forms = formsOfInstanceFields(stores);
        const hir = _.hir_fn(_.ctx, file);
        let only_declared = AmbientPlaceVec{};
        let rev_i = members.len_val;
        while (rev_i > 0) {
            rev_i -= 1;
            const m = unsafe { members.ptr.?[rev_i] };
            const is_ambient = switch (m.source) {
                .Member mid => (hir.member_info_fn(hir.ctx, mid).flags & FLAG_AMBIENT) != 0,
                else => false,
            };
            if (is_ambient && m.side == .Instance && m.kind == .Field) only_declared.push(AmbientPlace{ name: m.name, place: rev_i });
        }
        let values_cache = StoredValueCache{};
        for (cand of stores) {
            const name = _.member_name_fn(_.ctx, cand.name);
            const side: ClassSide = switch (cand.place) { .Class => .Static, .Instance, .Prototype => .Instance };
            if (cand.place == .Instance && cand.kind == .Field) {
                if (place := only_declared.popForName(name)) {
                    unsafe {
                        members.ptr.?[place].source = ClassMemberSource{ ThisStore: ThisStoreSource{ store: cand.store, may_be_defined_above: false } };
                        members.ptr.?[place].is_optional = !in_every.contains(cand.name);
                        members.ptr.?[place].is_made_at_birth = made_at_birth.contains(cand.name);
                    }
                    continue;
                }
            }
            let is_new = false;
            if (isGetterOrSetter(cand.kind)) {
                is_new = !declared.contains(name, side) && added_accessors.insertUnique(name, cand.kind);
            } else {
                const is_acc = side == .Instance && candidates.prototype_accessor_names.contains(cand.name);
                const hides_m = cand.place == .Instance && proto_methods.contains(cand.name);
                is_new = !is_acc && !hides_m && declared.insertUnique(name, side);
            }
            if (!is_new) continue;
            const stored_val = findStoredValue(stores, *values_cache, cand);
            let checked = CheckedType{ Ok: TYPE_ANY };
            if (val := stored_val) {
                checked = if (file == _.file) _.type_of_expr_widened_fn(_.ctx, file, val) else CheckedType{ Err: .Unresolved };
            }
            const is_always = cand.place == .Instance && in_every.contains(cand.name);
            const form: MemberForm = switch (cand.place) { .Instance => forms.getForm(cand.name), .Prototype, .Class => cand.defined };
            members.push(ClassMember{
                name: name, kind: cand.kind, source: cand.source(candidates.names_defined_on_prototype.slice()),
                types: PositionTypes.unwritten(checked), side: side, is_optional: !is_always,
                is_made_at_birth: cand.place == .Instance && made_at_birth.contains(cand.name), form: form,
            });
        }
    }

    fn computeClassOfBinding(symbol: Sym): ClassRef? {
        const class_opt = _.compiled_class_fn(_.ctx, symbol);
        if (class_opt == null) return null;
        const class_ref = class_opt.?;
        for (d of _.decls_of_sym_fn(_.ctx, symbol)) { if (!canMergeWithClass(d)) return null; }
        const hir = _.hir_fn(_.ctx, class_ref.file);
        const bound = _.bound_fn(_.ctx, class_ref.file);
        let has_dec_ctor = false;
        for (mid of hir.class_members_fn(hir.ctx, class_ref.cls)) {
            if (hir.member_info_fn(hir.ctx, mid).kind == .Constructor && hir.is_legacy_decorated_member_fn(hir.ctx, mid)) {
                has_dec_ctor = true; break;
            }
        }
        const is_decorated = has_dec_ctor || hir.class_has_decorator_fn(hir.ctx, class_ref.cls);
        const decl_opt = bound.declared_class_sym_fn(bound.ctx, class_ref.cls);
        if (decl_opt == null) return null;
        if (!is_decorated && bound.is_stable_binding_fn(bound.ctx, decl_opt.?)) return class_ref;
        return null;
    }
}

pub fn sliceContainsAtom(slice: []const Atom, needle: Atom): bool {
    for (a of slice) { if (a == needle) return true; }
    return false;
}

pub fn canMergeWithClass(decl: Decl): bool { return switch (decl) { .Class, .Interface, .Module => true, else => false }; }

pub fn canBeConstructorFunction(info: FuncInfo): bool {
    return switch (info.kind) { .Decl, .Expr => (info.flags & (FLAG_ASYNC | FLAG_GENERATOR)) == 0, else => false };
}

pub fn isPrototypeObject(hir: HirView, bound: BoundView, object: ExprId): bool {
    const obj = hir.skip_type_assertions_fn(hir.ctx, object);
    return hir.is_prototype_property_fn(hir.ctx, obj) || bound.find_prototype_object_held_by_fn(bound.ctx, obj) != null;
}

pub fn isStoredIntoProtoProperty(hir: HirView, bound: BoundView, value: ExprId): bool {
    switch (bound.parent_of_expr_fn(bound.ctx, value)) {
        .Expr parent => {
            if (parent == EXPR_NONE) return false;
            const asgn = hir.assign_expr_fn(hir.ctx, parent);
            if (!asgn.is_plain_assign || asgn.value != value) return false;
            return hir.is_prototype_property_fn(hir.ctx, hir.skip_type_assertions_fn(hir.ctx, asgn.target));
        },
        else => return false,
    }
}

pub fn isStoredIntoProtoMember(hir: HirView, bound: BoundView, value: ExprId): bool {
    switch (bound.parent_of_expr_fn(bound.ctx, value)) {
        .Expr parent => {
            if (parent == EXPR_NONE) return false;
            const asgn = hir.assign_expr_fn(hir.ctx, parent);
            if (!asgn.is_plain_assign || asgn.value != value) return false;
            if (obj := hir.member_key_object_fn(hir.ctx, asgn.target)) return isPrototypeObject(hir, bound, obj);
            return false;
        },
        else => return false,
    }
}

pub fn isWrittenAsMethod(hir: HirView, bound: BoundView, written: WrittenStoresView, func: FnId): bool {
    const expr_id = switch (bound.fn_owner_fn(bound.ctx, func)) { .Expr e => e, .Other => return false };
    switch (bound.parent_of_expr_fn(bound.ctx, expr_id)) {
        .Prop prop => {
            const is_acc = switch (hir.runtime_property_key_fn(hir.ctx, prop)) {
                .Name name => name == ATOM_GET || name == ATOM_SET,
                else => false,
            };
            const literal = bound.prop_owner_fn(bound.ctx, prop);
            return is_acc || written.is_named_prototype_literal_fn(written.ctx, literal) || isStoredIntoProtoProperty(hir, bound, literal);
        },
        else => return isStoredIntoProtoMember(hir, bound, expr_id),
    }
}

pub fn storeCandidates(
    hir: HirView, bound: BoundView, index: StoreIndexView, this_owners: []const ThisOwner, outer: SymbolId?, inner_in: SymbolId?,
): StoreCandidates {
    let stores = StoreCandidateVec{};
    for (owner of this_owners) {
        const place: StorePlace = switch (owner) { .Instance, .Function => .Instance, .Static => .Class };
        for (st of index.this_stores_of_fn(index.ctx, owner)) {
            stores.push(StoreCandidate{
                name: st.name, kind: .Field, place: place, store: st.assign, value: st.value,
                form: st.form, stored_by: st.stored_by, defined: st.defined, birth: st.birth,
            });
        }
    }
    let inner: SymbolId? = inner_in;
    if (inn := inner_in) { if (out := outer) { if (out == inn) inner = null; } }
    let names_defined_on_proto = AtomVec{};
    let proto_acc_names = AtomVec{};
    for (owner of this_owners) {
        for (dn of index.names_defined_on_prototype_of_fn(index.ctx, owner)) {
            if (dn.isUnknown()) * = names_defined_on_proto.insertUnique(dn.name) else * = proto_acc_names.insertUnique(dn.name);
        }
    }
    let is_stable = true;
    if (out := outer) { is_stable = bound.is_stable_beside_evals_fn(bound.ctx, out); }
    const syms: [2]SymbolId? = [outer, inner];
    for (sym_opt of syms) {
        if (sym := sym_opt) {
            for (bs of index.binding_stores_of_fn(index.ctx, sym)) {
                switch (bs.kind) { .Prototype k => { if (isGetterOrSetter(k)) * = proto_acc_names.insertUnique(bs.name); }, .Static => {} }
                if (is_stable) stores.push(bindingCandidate(bs));
            }
        }
    }
    sortStoreCandidates(hir, *stores);
    bound.move_inner_assignments_first_fn(bound.ctx, *stores);
    for (owner of this_owners) {
        for (dn of index.names_defined_on_prototype_of_fn(index.ctx, owner)) {
            if (!dn.isUnknown()) addStoresOfSetter(hir, index, dn, *stores);
        }
    }
    return StoreCandidates{
        stores: move stores, prototype_accessor_names: move proto_acc_names, names_defined_on_prototype: move names_defined_on_proto,
    };
}

pub fn sortStoreCandidates(hir: HirView, stores: *StoreCandidateVec) {
    if (stores.len_val <= 1) return;
    let i: usize = 1;
    while (i < stores.len_val) : (i += 1) {
        let j = i;
        while (j > 0) : (j -= 1) {
            const a = unsafe { stores.ptr.?[j - 1] }; const b = unsafe { stores.ptr.?[j] };
            const a_cal = a.stored_by == .Callee; const b_cal = b.stored_by == .Callee;
            let swap = false;
            if (a_cal != b_cal) {
                swap = a_cal;
            } else {
                const pa = hir.expr_pos_fn(hir.ctx, a.store);
                const pb = hir.expr_pos_fn(hir.ctx, b.store);
                swap = if (pa != pb) pa > pb else a.store > b.store;
            }
            if (swap) { unsafe { stores.ptr.?[j - 1] = b; stores.ptr.?[j] = a; } } else break;
        }
    }
}

pub fn addStoresOfSetter(hir: HirView, index: StoreIndexView, accessor: DefinedName, stores: *StoreCandidateVec) {
    let setter_opt: FnId? = null;
    switch (accessor.definition) {
        .Accessor s_opt => { setter_opt = s_opt; },
        .Unknown => { return; },
    }
    if (setter_opt == null) return;
    const setter = setter_opt.?;
    let place_opt: usize? = null;
    let i: usize = 0;
    while (i < stores.len_val) : (i += 1) {
        const st = unsafe { stores.ptr.?[i] };
        if (st.place == .Instance && st.name == accessor.name && st.stored_by == .OwnerInEveryConstruction) { place_opt = i; break; }
    }
    if (place_opt == null) return;
    const place = place_opt.?;
    const birth = hir.expr_pos_fn(hir.ctx, unsafe { stores.ptr.?[place].store });
    let of_setter = StoreCandidateVec{};
    for (st of index.this_stores_of_fn(index.ctx, ThisOwner{ Function: setter })) {
        if (st.stored_by == .Callee) continue;
        of_setter.push(StoreCandidate{
            name: st.name, kind: .Field, place: .Instance, store: st.assign, value: st.value,
            form: st.form, stored_by: st.stored_by, defined: st.defined,
            birth: if (st.stored_by == .OwnerInEveryConstruction) birth else U32_MAX,
        });
    }
    stores.insertAt(place, of_setter.slice());
}

pub fn moveStoresOfSetters(hir: HirView, cls: ClassId, stores: *StoreCandidateVec) {
    for (id of hir.class_members_fn(hir.ctx, cls)) {
        const info = hir.member_info_fn(hir.ctx, id);
        const name = switch (hir.runtime_member_key_fn(hir.ctx, id)) { .Name n => n, else => continue };
        if (info.kind != .Setter || (info.flags & FLAG_STATIC) != 0) continue;
        let has_runner = false;
        for (st of stores.slice()) {
            if (st.place == .Instance && st.name == name && st.stored_by == .OwnerInEveryConstruction) { has_runner = true; break; }
        }
        if (!has_runner) continue;
        let of_setter = StoreCandidateVec{};
        let others = StoreCandidateVec{};
        for (st of stores.slice()) {
            const pos = hir.expr_pos_fn(hir.ctx, st.store);
            if (st.place == .Instance && pos >= info.start && pos < info.end) of_setter.push(st) else others.push(st);
        }
        let place = others.len_val;
        let i: usize = 0;
        while (i < others.len_val) : (i += 1) {
            const st = unsafe { others.ptr.?[i] };
            if (st.place == .Instance && st.name == name && st.stored_by == .OwnerInEveryConstruction) { place = i; break; }
        }
        others.insertAt(place, of_setter.slice());
        stores.~init();
        stores.* = move others;
    }
}

pub fn bindingCandidate(store: BindingStore): StoreCandidate {
    const kind: ObjectMemberKind = switch (store.kind) { .Static => .Field, .Prototype k => k };
    const place: StorePlace = switch (store.kind) { .Static => .Class, .Prototype => .Prototype };
    return StoreCandidate{
        name: store.name, kind: kind, place: place, store: store.source, value: store.value,
        form: store.form, stored_by: .Owner, defined: .Unknown, birth: U32_MAX,
    };
}

pub fn formsOfInstanceFields(stores: []const StoreCandidate): FieldFormMap {
    let forms = FieldFormMap{};
    let any_defined = false;
    for (st of stores) { if (st.defined != .Unknown) { any_defined = true; break; } }
    if (any_defined) {
        for (st of stores) { if (st.place == .Instance) forms.record(st.name, st.birth, st.defined); }
    }
    return move forms;
}

pub fn findStoredValue(stores: []const StoreCandidate, cache: *StoredValueCache, candidate: StoreCandidate): ExprId? {
    return switch (candidate.form) {
        .Plain, .Logical => if (candidate.value != EXPR_NONE) candidate.value else null,
        .Compound => { cache.ensureInit(stores); return cache.lookup(candidate.name, candidate.place); },
    };
}

pub fn isGetterOrSetter(kind: ObjectMemberKind): bool {
    return switch (kind) { .Getter, .Setter => true, .Field, .Method, .GetterAndSetter => false };
}
