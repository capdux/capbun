// Source: bun-v1.5.0 src/sema/check/aot/type_identity/walk.rs | Eco: standalone
//! Cycle-aware structural walker producing canonical 128-bit type-identity keys
//! with Tarjan-style SCC refinement and object-origin classification.

pub type Key = [2]u64;
pub type TypeId = u32;
pub type FileId = u32;
pub type TypeNodeId = u32;
pub type ExprId = u32;
pub type FnId = u32;
pub type ScopeId = u32;
pub type Atom = u32;
pub type Sym = u64;

pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const PROP_DECLARED_IN_LITERAL: u32 = 1 << 0;
pub const PROP_WIDEN: u32 = 1 << 1;

const MUL0: u64 = (@as(u64, 0x9e37_79b9) << 32) | @as(u64, 0x7f4a_7c15);
const MUL1: u64 = (@as(u64, 0xc2b2_ae3d) << 32) | @as(u64, 0x27d4_eb4f);
const INIT0: u64 = (@as(u64, 0x243f_6a88) << 32) | @as(u64, 0x85a3_08d3);
const INIT1: u64 = (@as(u64, 0x1319_8a2e) << 32) | @as(u64, 0x0370_7344);

inline fn foldLane(a: u64, b: u64): u64 {
    const prod: u128 = @as(u128, a) * @as(u128, b);
    return @as(u64, @truncate(prod)) ^ @as(u64, @truncate(prod >> 64));
}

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
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub enum Tag: u8 {
    Anything, TypeVariable, Never, Undefined, Null, Boolean, BooleanLiteral, Number,
    NumberLiteral, NumericEnumMember, BigInt, BigIntLiteral, String, StringLiteral,
    TemplateLiteral, Symbol, AnyObject, Function, ClassConstructor, Array, Tuple,
    Builtin, Class, Object, Union, Int32, NamedObject, TypeLiteral, MappedType,
    ObjectLiteral, Intersection, Untrusted, BackReference, Cyclic, ConstructorFunctionInstance,
}

pub struct Description {
    lanes: Key,

    static fn start(tag: Tag): Description {
        let d = Description{ lanes: [INIT0, INIT1] };
        d.word(@as(u64, @intFromEnum(tag)));
        return d;
    }
    fn word(*_, w: u64) {
        _.lanes[0] = foldLane(_.lanes[0] ^ w, MUL0);
        _.lanes[1] = foldLane(std.math.rotl(u64, _.lanes[1], 23) ^ w, MUL1);
    }
    fn key(*_, k: Key) { _.word(k[0]); _.word(k[1]); }
    fn keys(*_, list: []const Key) { _.word(@as(u64, list.len)); for (k of list) _.key(k); }
    fn written(*_, opt: Key?) {
        if (k := opt) { _.word(1); _.key(k); } else { _.word(0); }
    }
    fn bytes(*_, data: []const u8) {
        _.word(@as(u64, data.len));
        let off: usize = 0;
        while (off + 8 <= data.len) : (off += 8) _.word(std.mem.readInt(u64, data[off..off + 8][0..8], .little));
        if (off < data.len) {
            let tail: u64 = 0;
            let shift: u6 = 0;
            while (off < data.len) : (off += 1) { tail |= @as(u64, data[off]) << shift; shift +%= 8; }
            _.word(tail);
        }
    }
    fn file(*_, file_id: FileId) { _.word(@as(u64, file_id)); }
    fn symbol(*_, sym: Sym) { _.word(sym); }
    fn member(*_, name_key: u64, kind: u8, is_optional: bool, opt: Key?) {
        _.word(name_key); _.word(@as(u64, kind)); _.word(if (is_optional) 1 else 0); _.written(opt);
    }
    fn finish(): Key { return _.lanes; }
}

pub fn leaf(tag: Tag): Key { return Description.start(tag).finish(); }
pub fn leafWord(tag: Tag, w: u64): Key { let d = Description.start(tag); d.word(w); return d.finish(); }
pub fn leafBytes(tag: Tag, data: []const u8): Key { let d = Description.start(tag); d.bytes(data); return d.finish(); }
pub fn keyLess(a: Key, b: Key): bool { return a[0] < b[0] || (a[0] == b[0] && a[1] < b[1]); }
pub fn keyEql(a: Key, b: Key): bool { return a[0] == b[0] && a[1] == b[1]; }

pub fn optKeyLess(a: Key?, b: Key?): bool {
    if (ka := a) { if (kb := b) return keyLess(ka, kb); return false; }
    return b != null;
}
pub fn optKeyEql(a: Key?, b: Key?): bool {
    if (ka := a) { if (kb := b) return keyEql(ka, kb); return false; }
    return b == null;
}

pub enum GaveUp: u8 {
    Unresolved, Unsupported, CycleTooDeep,
    fn isFunctionOfKey(): bool { return _ == .Unsupported; }
}

pub union(enum) WrittenType { Written: TypeId, Unwritten: void, GaveUp: GaveUp }
pub enum Trust: u8 { Trusted, Untrusted }
pub enum Literalness: u8 { No, Literal, Partial, WidenedPartial, Other }
pub enum PropSource: u8 { Literal, Other }
pub enum ScopeKind: u8 { File, Module, Other }

pub struct Prop { flags: u32 = 0, source: PropSource = .Other }
pub struct StoredShape { created_from: TypeId? = null, props: []const Prop = [], literal: Literalness = .No, symbol_file: FileId = ID_NONE, symbol_expr: ExprId = ID_NONE }
pub struct FileNode { file: FileId, node: TypeNodeId }
pub struct FileExpr { file: FileId, expression: ExprId }
pub struct FileFn { file: FileId, function: FnId }
pub struct TypeParamData { file: FileId, param: u32 }
pub struct TupleElement { kind: u8, ty: TypeId }
pub struct BuiltinTypeClass { class_id: u32, type_name: u32 }
pub struct ClassRef { file: FileId, class_id: u32 }
pub struct MemberEntry { name_key: u64, kind: u8, is_optional: bool, written: WrittenType }
pub struct IndexSigEntry { key_kind: u8, written: WrittenType }
pub struct TypeMappingPair { source: TypeId, target: TypeId }
pub struct ScopeNode { kind: ScopeKind, parent: ScopeId = ID_NONE }
pub struct CachedIdentity { ty: TypeId, key: Key, unstable_answers: u64 }
pub struct BigIntLit { digits: Atom, is_negative: bool }
pub struct TemplateLit { texts: []const Atom, types: []const TypeId }
pub struct BuiltinRef { builtin: BuiltinTypeClass, arguments: []const TypeId }

pub union(enum) Origin { TypeLiteral: FileNode, Mapped: FileNode, ObjectLiteral: FileExpr, WidenedLiteral: FileExpr, ClassStatic: Sym, Function: Sym, EnumObject: Sym, Module: Sym, Namespace: Sym, GlobalThis: void }
pub union(enum) ObjectOrigin { Symbol: Sym, TypeLiteral: FileNode, MappedType: FileNode, ObjectLiteral: FileExpr, Computed: void }
pub union(enum) TypeData { Ref: Sym, Synth: StoredShape, Anon: Origin, TypeParam: TypeParamData, Intersection: []const TypeId, Other: void }

pub union(enum) ShapeKind {
    Anything: u8, TypeVariable: TypeId?, Never: void, Undefined: void, Null: void,
    Boolean: void, BooleanLiteral: bool, Number: void, NumberLiteral: f64, NumericEnumMember: f64,
    BigInt: void, BigIntLiteral: BigIntLit, String: void, StringLiteral: Atom, TemplateLiteral: TemplateLit,
    Symbol: void, AnyObject: void, Function: FileFn?, ClassConstructor: ClassRef, Array: TypeId,
    Tuple: []const TupleElement, Builtin: BuiltinRef, Class: ClassRef, ConstructorFunctionInstance: FileFn,
    Object: void, Union: []const TypeId, Int32: TypeId,
}

pub struct TypeShape { kind: ShapeKind, trust: Trust = .Trusted }
pub union(enum) WalkOutcome { Ok: Key, Err: GaveUp }
pub union(enum) PartOutcome { Ok: Key?, Err: GaveUp }
pub union(enum) VoidOutcome { Ok: void, Err: GaveUp }

pub struct Queries {
    stack_low: bool = false, unstable_answers: u64 = 0,
    type_data: []const TypeData = [], type_shapes: []const TypeShape = [],
    type_args: []const []const TypeId = [], type_mappings: []const []const TypeMappingPair = [],
    object_members_table: []const []const MemberEntry = [], index_sigs_table: []const []const IndexSigEntry = [],
    accepted_primitives_table: []const u32 = [], alias_symbols: []const Sym = [],
    top_level_aliases: []const Sym = [], atom_texts: []const []const u8 = [],
    known_identities: List<CachedIdentity> = List<CachedIdentity>{},

    ~init() { _.known_identities.~init(); }

    fn data(ty: TypeId): TypeData { return if (@as(usize, ty) < _.type_data.len) _.type_data[@as(usize, ty)] else .Other; }
    fn typeShape(ty: TypeId): TypeShape { return if (@as(usize, ty) < _.type_shapes.len) _.type_shapes[@as(usize, ty)] else TypeShape{ kind: .Never }; }
    fn typeArguments(ty: TypeId): []const TypeId { return if (@as(usize, ty) < _.type_args.len) _.type_args[@as(usize, ty)] else []; }
    fn typeMapping(ty: TypeId): []const TypeMappingPair { return if (@as(usize, ty) < _.type_mappings.len) _.type_mappings[@as(usize, ty)] else []; }
    fn objectMembers(ty: TypeId): []const MemberEntry { return if (@as(usize, ty) < _.object_members_table.len) _.object_members_table[@as(usize, ty)] else []; }
    fn indexSignatures(ty: TypeId): []const IndexSigEntry { return if (@as(usize, ty) < _.index_sigs_table.len) _.index_sigs_table[@as(usize, ty)] else []; }
    fn acceptedPrimitives(ty: TypeId): u32 { return if (@as(usize, ty) < _.accepted_primitives_table.len) _.accepted_primitives_table[@as(usize, ty)] else 0; }
    fn aliasOfType(ty: TypeId): Sym? {
        const idx = @as(usize, ty);
        return if (idx < _.alias_symbols.len && _.alias_symbols[idx] != 0) _.alias_symbols[idx] else null;
    }
    fn isTopLevelAlias(alias: Sym): bool { for (a of _.top_level_aliases) if (a == alias) return true; return false; }
    fn atomBytes(atom: Atom): []const u8 { return if (@as(usize, atom) < _.atom_texts.len) _.atom_texts[@as(usize, atom)] else ""; }
    fn findKnownIdentity(ty: TypeId): Key? {
        for (e of _.known_identities.slice()) if (e.ty == ty) return e.key;
        return null;
    }
    fn rememberIdentity(*_, ty: TypeId, key: Key, unstable: u64) {
        _.known_identities.push(CachedIdentity{ ty: ty, key: key, unstable_answers: unstable });
    }
    fn computeObjectOrigin(ty: TypeId): ObjectOrigin {
        const td = _.data(ty);
        switch (td) { .Ref sym => return ObjectOrigin{ .Symbol = sym }, else => {} }
        if (alias := _.aliasOfType(ty)) if (_.isTopLevelAlias(alias)) return ObjectOrigin{ .Symbol = alias };
        switch (td) {
            .Synth shape => {
                if (isMadeByACheckOfALiteral(shape) && shape.symbol_expr != ID_NONE) {
                    return ObjectOrigin{ .ObjectLiteral = FileExpr{ file: shape.symbol_file, expression: shape.symbol_expr } };
                }
            },
            else => {},
        }
        const origin = switch (td) { .Anon o => o, else => return .Computed };
        return switch (origin) {
            .TypeLiteral fn_node => ObjectOrigin{ .TypeLiteral = fn_node },
            .Mapped fn_node => ObjectOrigin{ .MappedType = fn_node },
            .ObjectLiteral fe => ObjectOrigin{ .ObjectLiteral = fe },
            .WidenedLiteral fe => ObjectOrigin{ .ObjectLiteral = fe },
            .ClassStatic sym => ObjectOrigin{ .Symbol = sym },
            .Function sym => ObjectOrigin{ .Symbol = sym },
            .EnumObject sym => ObjectOrigin{ .Symbol = sym },
            .Module sym => ObjectOrigin{ .Symbol = sym },
            .Namespace sym => ObjectOrigin{ .Symbol = sym },
            .GlobalThis => .Computed,
        };
    }
}

pub fn isMadeByACheckOfALiteral(shape: StoredShape): bool {
    if (shape.created_from != null) return false;
    let has_widen = false;
    for (prop of shape.props) {
        if ((prop.flags & PROP_DECLARED_IN_LITERAL) == 0 && prop.source != .Literal) return false;
        if ((prop.flags & PROP_WIDEN) != 0) has_widen = true;
    }
    return switch (shape.literal) {
        .Literal, .Partial, .WidenedPartial => shape.props.len > 0,
        .No => has_widen,
        else => false,
    };
}

pub fn isTopLevelScope(scopes: []const ScopeNode, start: ScopeId): bool {
    let cur = start;
    while (cur != ID_NONE && @as(usize, cur) < scopes.len) {
        const sc = scopes[@as(usize, cur)];
        switch (sc.kind) { .File => return true, .Module => cur = sc.parent, .Other => return false }
    }
    return false;
}

pub fn lowerReference(left: usize?, right: usize?): usize? {
    if (l := left) { if (r := right) return if (l < r) l else r; return l; }
    return right;
}

fn unknownPart(reason: GaveUp): PartOutcome {
    return if (reason.isFunctionOfKey()) PartOutcome{ .Ok = null } else PartOutcome{ .Err = reason };
}

fn classDescription(tag: Tag, cls: ClassRef): Description {
    let d = Description.start(tag);
    d.file(cls.file);
    d.word(@as(u64, cls.class_id));
    return d;
}

pub union(enum) Visit { Pending: usize, Described: Key }
struct VisitEntry { ty: TypeId, state: Visit }
struct DescribedMember { name_key: u64, kind: u8, is_optional: bool, written: Key? }
struct DescribedIndex { key_kind: u8, written: Key? }
struct KeyPair { source: Key?, target: Key? }

fn sortDedupKeys(list: *List<Key>) {
    let items = list.sliceMut();
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const k = items[i];
        let j = i;
        while (j > 0 && keyLess(k, items[j - 1])) : (j -= 1) items[j] = items[j - 1];
        items[j] = k;
    }
    if (items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < items.len) : (r += 1) if (!keyEql(items[r], items[w - 1])) { items[w] = items[r]; w += 1; }
    list.len_val = w;
}

fn sortDedupOptKeys(list: *List<Key?>) {
    let items = list.sliceMut();
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const k = items[i];
        let j = i;
        while (j > 0 && optKeyLess(k, items[j - 1])) : (j -= 1) items[j] = items[j - 1];
        items[j] = k;
    }
    if (items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < items.len) : (r += 1) if (!optKeyEql(items[r], items[w - 1])) { items[w] = items[r]; w += 1; }
    list.len_val = w;
}

pub struct Walk {
    visits: List<VisitEntry> = List<VisitEntry>{},
    pending: List<TypeId> = List<TypeId>{},
    lowest_reference: usize? = null,
    is_refining: bool = false,

    ~init() { _.visits.~init(); _.pending.~init(); }

    fn getVisit(ty: TypeId): Visit? {
        for (e of _.visits.slice()) if (e.ty == ty) return e.state;
        return null;
    }
    fn setVisit(*_, ty: TypeId, state: Visit) {
        for (*e of _.visits.sliceMut()) if (e.ty == ty) { e.state = state; return; }
        _.visits.push(VisitEntry{ ty: ty, state: state });
    }
    fn removeVisit(*_, ty: TypeId) {
        let items = _.visits.sliceMut();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (items[i].ty == ty) { items[i] = items[items.len - 1]; _.visits.len_val -= 1; return; }
        }
    }

    fn describe(*_, queries: *Queries, ty: TypeId): WalkOutcome {
        if (queries.stack_low) return WalkOutcome{ .Err = .Unresolved };
        if (v := _.getVisit(ty)) {
            return switch (v) {
                .Pending index => { _.lowest_reference = lowerReference(_.lowest_reference, index); return WalkOutcome{ .Ok = leaf(.BackReference) }; },
                .Described k => WalkOutcome{ .Ok = k },
            };
        }
        if (known_key := queries.findKnownIdentity(ty)) return WalkOutcome{ .Ok = known_key };
        return _.describeUnvisited(queries, ty);
    }

    fn describeUnvisited(*_, queries: *Queries, ty: TypeId): WalkOutcome {
        const index = _.pending.len_val;
        const unstable = queries.unstable_answers;
        const enclosing = _.lowest_reference;
        _.lowest_reference = null;
        _.setVisit(ty, Visit{ .Pending = index });
        _.pending.push(ty);
        const described = _.describeShape(queries, ty);
        const lowest = _.lowest_reference;
        _.lowest_reference = enclosing;
        switch (described) {
            .Ok k => {
                if (low := lowest) {
                    if (low == index) return _.describeComponent(queries, index, unstable);
                    _.lowest_reference = lowerReference(enclosing, low);
                    return WalkOutcome{ .Ok = k };
                }
                _.pending.len_val = index;
                _.setVisit(ty, Visit{ .Described = k });
                if (!_.is_refining) queries.rememberIdentity(ty, k, unstable);
                return WalkOutcome{ .Ok = k };
            },
            .Err reason => {
                const p_items = _.pending.slice();
                let i = index;
                while (i < p_items.len) : (i += 1) _.removeVisit(p_items[i]);
                _.pending.len_val = index;
                return WalkOutcome{ .Err = reason };
            },
        }
    }

    fn describeComponent(*_, queries: *Queries, first: usize, unstable: u64): WalkOutcome {
        const count = _.pending.len_val - first;
        let members = List<TypeId>{};
        members.appendSlice(_.pending.slice()[first..]);
        _.pending.len_val = first;

        const was_refining = _.is_refining;
        _.is_refining = true;
        let keys = List<Key>{};
        let classes = List<Key>{};
        let i: usize = 0;
        while (i < count) : (i += 1) keys.push(leaf(.BackReference));
        classes.push(leaf(.BackReference));

        let fail_reason: GaveUp? = null;
        while (true) {
            const m_slice = members.slice();
            let k_slice = keys.sliceMut();
            let m: usize = 0;
            while (m < count) : (m += 1) _.setVisit(m_slice[m], Visit{ .Described = k_slice[m] });
            m = 0;
            while (m < count) : (m += 1) {
                switch (_.describeShape(queries, m_slice[m])) {
                    .Ok k => k_slice[m] = k,
                    .Err r => { fail_reason = r; break; },
                }
            }
            if (fail_reason != null) break;
            const prev_count = classes.len_val;
            classes.len_val = 0;
            classes.appendSlice(keys.slice());
            sortDedupKeys(*classes);
            if (classes.len_val == prev_count) break;
        }
        _.is_refining = was_refining;

        if (r := fail_reason) {
            for (mem of members.slice()) _.removeVisit(mem);
            return WalkOutcome{ .Err = r };
        }
        let comp = Description.start(.Cyclic);
        comp.keys(classes.slice());
        const comp_key = comp.finish();
        let k_mut = keys.sliceMut();
        const m_sl = members.slice();
        let idx: usize = 0;
        while (idx < count) : (idx += 1) {
            let d = Description.start(.Cyclic);
            d.key(k_mut[idx]);
            d.key(comp_key);
            const final_key = d.finish();
            k_mut[idx] = final_key;
            _.setVisit(m_sl[idx], Visit{ .Described = final_key });
            if (!_.is_refining) queries.rememberIdentity(m_sl[idx], final_key, unstable);
        }
        return WalkOutcome{ .Ok = k_mut[0] };
    }

    fn describeShape(*_, queries: *Queries, ty: TypeId): WalkOutcome {
        const shape = queries.typeShape(ty);
        const key = switch (_.describeKind(queries, ty, shape.kind)) { .Ok k => k, .Err r => return WalkOutcome{ .Err = r } };
        if (shape.trust == .Trusted) return WalkOutcome{ .Ok = key };
        let d = Description.start(.Untrusted);
        d.key(key);
        return WalkOutcome{ .Ok = d.finish() };
    }

    fn describeKind(*_, queries: *Queries, ty: TypeId, kind: ShapeKind): WalkOutcome {
        return switch (kind) {
            .Anything reason => WalkOutcome{ .Ok = leafWord(.Anything, @as(u64, reason)) },
            .TypeVariable constraint => _.describeTypeVariable(queries, ty, constraint),
            .Never => WalkOutcome{ .Ok = leaf(.Never) },
            .Undefined => WalkOutcome{ .Ok = leaf(.Undefined) },
            .Null => WalkOutcome{ .Ok = leaf(.Null) },
            .Boolean => WalkOutcome{ .Ok = leaf(.Boolean) },
            .BooleanLiteral v => WalkOutcome{ .Ok = leafWord(.BooleanLiteral, if (v) 1 else 0) },
            .Number => WalkOutcome{ .Ok = leaf(.Number) },
            .NumberLiteral v => WalkOutcome{ .Ok = leafWord(.NumberLiteral, @bitCast(v)) },
            .NumericEnumMember v => WalkOutcome{ .Ok = leafWord(.NumericEnumMember, @bitCast(v)) },
            .BigInt => WalkOutcome{ .Ok = leaf(.BigInt) },
            .BigIntLiteral lit => {
                let d = Description.start(.BigIntLiteral);
                d.word(if (lit.is_negative) 1 else 0);
                d.bytes(queries.atomBytes(lit.digits));
                return WalkOutcome{ .Ok = d.finish() };
            },
            .String => WalkOutcome{ .Ok = leaf(.String) },
            .StringLiteral atom => WalkOutcome{ .Ok = leafBytes(.StringLiteral, queries.atomBytes(atom)) },
            .TemplateLiteral tpl => {
                let d = Description.start(.TemplateLiteral);
                d.word(@as(u64, tpl.texts.len));
                for (text of tpl.texts) d.bytes(queries.atomBytes(text));
                switch (_.describeList(queries, *d, tpl.types)) { .Ok => return WalkOutcome{ .Ok = d.finish() }, .Err r => return WalkOutcome{ .Err = r } }
            },
            .Symbol => WalkOutcome{ .Ok = leaf(.Symbol) },
            .AnyObject => WalkOutcome{ .Ok = leaf(.AnyObject) },
            .Function decl_opt => {
                let d = Description.start(.Function);
                if (decl := decl_opt) { d.word(1); d.file(decl.file); d.word(@as(u64, decl.function)); } else { d.word(0); }
                return WalkOutcome{ .Ok = d.finish() };
            },
            .ClassConstructor cls => WalkOutcome{ .Ok = classDescription(.ClassConstructor, cls).finish() },
            .Array elem => {
                let d = Description.start(.Array);
                switch (_.describePart(queries, elem)) { .Ok p => { d.written(p); return WalkOutcome{ .Ok = d.finish() }; }, .Err r => return WalkOutcome{ .Err = r } }
            },
            .Tuple elements => _.describeTuple(queries, elements),
            .Builtin bref => _.describeBuiltin(queries, bref.builtin, bref.arguments),
            .Class cls => {
                let d = classDescription(.Class, cls);
                d.word(@as(u64, queries.acceptedPrimitives(ty)));
                return WalkOutcome{ .Ok = d.finish() };
            },
            .ConstructorFunctionInstance func => {
                let d = Description.start(.ConstructorFunctionInstance);
                d.file(func.file); d.word(@as(u64, func.function));
                return WalkOutcome{ .Ok = d.finish() };
            },
            .Object => _.describeObject(queries, ty),
            .Union members => _.describeUnion(queries, members),
            .Int32 base => {
                let d = Description.start(.Int32);
                switch (_.describePart(queries, base)) { .Ok p => { d.written(p); return WalkOutcome{ .Ok = d.finish() }; }, .Err r => return WalkOutcome{ .Err = r } }
            },
        };
    }

    fn describeList(*_, queries: *Queries, desc: *Description, types: []const TypeId): VoidOutcome {
        desc.word(@as(u64, types.len));
        for (t of types) switch (_.describePart(queries, t)) { .Ok p => desc.written(p), .Err r => return VoidOutcome{ .Err = r } }
        return .Ok;
    }

    fn describePart(*_, queries: *Queries, ty: TypeId): PartOutcome {
        return switch (_.describe(queries, ty)) { .Ok k => PartOutcome{ .Ok = k }, .Err r => unknownPart(r) };
    }

    fn describeWritten(*_, queries: *Queries, wt: WrittenType): PartOutcome {
        return switch (wt) { .Written ty => _.describePart(queries, ty), .Unwritten => PartOutcome{ .Ok = null }, .GaveUp r => unknownPart(r) };
    }

    fn describeTypeVariable(*_, queries: *Queries, ty: TypeId, constraint: TypeId?): WalkOutcome {
        let d = Description.start(.TypeVariable);
        switch (queries.data(ty)) { .TypeParam tp => { d.word(1); d.file(tp.file); d.word(@as(u64, tp.param)); }, else => d.word(0) }
        if (c := constraint) {
            switch (_.describePart(queries, c)) { .Ok p => d.written(p), .Err r => return WalkOutcome{ .Err = r } }
        } else { d.written(null); }
        return WalkOutcome{ .Ok = d.finish() };
    }

    fn describeTuple(*_, queries: *Queries, elements: []const TupleElement): WalkOutcome {
        let d = Description.start(.Tuple);
        d.word(@as(u64, elements.len));
        for (elem of elements) {
            d.word(@as(u64, elem.kind));
            switch (_.describePart(queries, elem.ty)) { .Ok p => d.written(p), .Err r => return WalkOutcome{ .Err = r } }
        }
        return WalkOutcome{ .Ok = d.finish() };
    }

    fn describeBuiltin(*_, queries: *Queries, builtin_cls: BuiltinTypeClass, arguments: []const TypeId): WalkOutcome {
        let d = Description.start(.Builtin);
        d.word(@as(u64, builtin_cls.class_id));
        d.word(@as(u64, builtin_cls.type_name));
        return switch (_.describeList(queries, *d, arguments)) { .Ok => WalkOutcome{ .Ok = d.finish() }, .Err r => WalkOutcome{ .Err = r } };
    }

    fn describeUnion(*_, queries: *Queries, members: []const TypeId): WalkOutcome {
        let keys = List<Key?>{};
        keys.ensureCap(members.len);
        for (m of members) switch (_.describePart(queries, m)) { .Ok p => keys.push(p), .Err r => return WalkOutcome{ .Err = r } }
        sortDedupOptKeys(*keys);
        let d = Description.start(.Union);
        d.word(@as(u64, keys.len_val));
        for (k of keys.slice()) d.written(k);
        return WalkOutcome{ .Ok = d.finish() };
    }

    fn describeObject(*_, queries: *Queries, ty: TypeId): WalkOutcome {
        return switch (queries.computeObjectOrigin(ty)) {
            .Symbol sym => _.describeNamed(queries, ty, sym),
            .TypeLiteral fn_node => _.describeTypeNode(queries, .TypeLiteral, fn_node, ty),
            .MappedType fn_node => _.describeTypeNode(queries, .MappedType, fn_node, ty),
            .ObjectLiteral fe => {
                let d = Description.start(.ObjectLiteral);
                d.file(fe.file); d.word(@as(u64, fe.expression));
                return switch (_.describeMapping(queries, *d, ty)) { .Ok => WalkOutcome{ .Ok = d.finish() }, .Err r => WalkOutcome{ .Err = r } };
            },
            .Computed => switch (queries.data(ty)) {
                .Intersection parts => {
                    let d = Description.start(.Intersection);
                    return switch (_.describeList(queries, *d, parts)) { .Ok => WalkOutcome{ .Ok = d.finish() }, .Err r => WalkOutcome{ .Err = r } };
                },
                else => _.describeStructure(queries, ty),
            },
        };
    }

    fn describeNamed(*_, queries: *Queries, ty: TypeId, sym: Sym): WalkOutcome {
        let d = Description.start(.NamedObject);
        d.symbol(sym);
        return switch (_.describeList(queries, *d, queries.typeArguments(ty))) { .Ok => WalkOutcome{ .Ok = d.finish() }, .Err r => WalkOutcome{ .Err = r } };
    }

    fn describeTypeNode(*_, queries: *Queries, tag: Tag, fn_node: FileNode, ty: TypeId): WalkOutcome {
        let d = Description.start(tag);
        d.file(fn_node.file); d.word(@as(u64, fn_node.node));
        return switch (_.describeMapping(queries, *d, ty)) { .Ok => WalkOutcome{ .Ok = d.finish() }, .Err r => WalkOutcome{ .Err = r } };
    }

    fn describeMapping(*_, queries: *Queries, desc: *Description, ty: TypeId): VoidOutcome {
        const count = queries.typeMapping(ty).len;
        if (count == 0) { desc.word(0); return .Ok; }
        let pairs = List<KeyPair>{};
        pairs.ensureCap(count);
        let idx: usize = 0;
        while (idx < count) : (idx += 1) {
            const pair = queries.typeMapping(ty)[idx];
            const src = switch (_.describePart(queries, pair.source)) { .Ok p => p, .Err r => return VoidOutcome{ .Err = r } };
            const tgt = switch (_.describePart(queries, pair.target)) { .Ok p => p, .Err r => return VoidOutcome{ .Err = r } };
            pairs.push(KeyPair{ source: src, target: tgt });
        }
        let ps = pairs.sliceMut();
        let i: usize = 1;
        while (i < ps.len) : (i += 1) {
            const k = ps[i];
            let j = i;
            while (j > 0 && (optKeyLess(k.source, ps[j - 1].source) || (optKeyEql(k.source, ps[j - 1].source) && optKeyLess(k.target, ps[j - 1].target)))) : (j -= 1) ps[j] = ps[j - 1];
            ps[j] = k;
        }
        desc.word(@as(u64, ps.len));
        for (p of ps) { desc.written(p.source); desc.written(p.target); }
        return .Ok;
    }

    fn describeStructure(*_, queries: *Queries, ty: TypeId): WalkOutcome {
        const members_len = queries.objectMembers(ty).len;
        const sigs_len = queries.indexSignatures(ty).len;
        let d = Description.start(.Object);
        d.word(@as(u64, queries.acceptedPrimitives(ty)));
        d.word(@as(u64, members_len));

        let described = List<DescribedMember>{};
        described.ensureCap(members_len);
        let m_idx: usize = 0;
        while (m_idx < members_len) : (m_idx += 1) {
            const mem = queries.objectMembers(ty)[m_idx];
            const wt = switch (_.describeWritten(queries, mem.written)) { .Ok p => p, .Err r => return WalkOutcome{ .Err = r } };
            described.push(DescribedMember{ name_key: mem.name_key, kind: mem.kind, is_optional: mem.is_optional, written: wt });
        }
        let dm = described.sliceMut();
        let i: usize = 1;
        while (i < dm.len) : (i += 1) {
            const k = dm[i];
            let j = i;
            while (j > 0 && k.name_key < dm[j - 1].name_key) : (j -= 1) dm[j] = dm[j - 1];
            dm[j] = k;
        }
        for (m of dm) d.member(m.name_key, m.kind, m.is_optional, m.written);

        let index_keys = List<DescribedIndex>{};
        index_keys.ensureCap(sigs_len);
        let s_idx: usize = 0;
        while (s_idx < sigs_len) : (s_idx += 1) {
            const sig = queries.indexSignatures(ty)[s_idx];
            const wt = switch (_.describeWritten(queries, sig.written)) { .Ok p => p, .Err r => return WalkOutcome{ .Err = r } };
            index_keys.push(DescribedIndex{ key_kind: sig.key_kind, written: wt });
        }
        let ik = index_keys.sliceMut();
        i = 1;
        while (i < ik.len) : (i += 1) {
            const k = ik[i];
            let j = i;
            while (j > 0 && (k.key_kind < ik[j - 1].key_kind || (k.key_kind == ik[j - 1].key_kind && optKeyLess(k.written, ik[j - 1].written)))) : (j -= 1) ik[j] = ik[j - 1];
            ik[j] = k;
        }
        d.word(@as(u64, ik.len));
        for (s of ik) { d.word(@as(u64, s.key_kind)); d.written(s.written); }
        return WalkOutcome{ .Ok = d.finish() };
    }
}

pub fn computeTypeIdentity(queries: *Queries, ty: TypeId): WalkOutcome {
    let walk = Walk{};
    return walk.describe(queries, ty);
}
