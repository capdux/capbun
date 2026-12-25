// Source: bun-v1.5.0 src/sema/check/aot/kept_answers.rs | Eco: standalone
//! Memoized AOT type-query answers, fixed-size paged block storage (`Blocks<T>`), and task hand-on lifecycle.

pub type Atom = u32;
pub type FileId = u32;
pub type TypeNodeId = u32;
pub type SigId = u32;
pub type TypeId = u32;
pub type PrimitiveKinds = u16;
pub type BuiltinShape = u8;
pub type TypeIdentity = u64;
pub type GaveUp = u8;

pub const ROWS_IN_BLOCK: usize = 1 << 10;

pub struct Sym { file: FileId, id: u32 }
pub struct TypeShape { tag: u8 = 0, data: u64 = 0 }
pub struct ClassRef { file: FileId = 0, id: u32 = 0 }
pub struct FunctionRef { file: FileId = 0, id: u32 = 0 }
pub struct ObjectMember { name: Atom = 0, flags: u16 = 0 }
pub struct IndexSignature { key_kind: u8 = 0, value_type: TypeId = 0 }
pub struct PositionTypes { read_type: TypeId = 0, write_type: TypeId = 0 }
pub struct MemberTypeSlot { present: bool = false, name: Atom = 0, types: PositionTypes = PositionTypes{} }
pub struct BuiltinBaseAnswer { base: TypeShape? = null }
pub struct LastRowCache { ty: TypeId, row: TypeRow }

pub struct ListedMember {
    name_atom: Atom = 0,
    property_index: u32 = 0,
    fn atom(): Atom { return _.name_atom; }
}

pub enum KeptFact: u8 { ListsInt32 = 0, HasLayoutInEveryValue = 1 }

pub enum TypeQuestion: u8 {
    Shape = 0,
    Awaited = 1,
    Primitives = 2,
    BuiltinBase = 3,
    AcceptedBuiltins = 4,
    AcceptedClassConstructors = 5,
    ListedMembers = 6,
    IndexSignatures = 7,
    Identity = 8,
}

pub struct TypeRow {
    raw: u32 = 0,
    fn number(): u32 { return _.raw; }
}

pub struct ObjectRow {
    raw: u32 = 0,
    fn number(): u32 { return _.raw; }
}

pub struct TypeAnswers {
    shape: TypeShape? = null,
    identity: TypeIdentity? = null,
    awaited: TypeId? = null,
    reads_untrusted_declaration: bool? = null,
    facts: u8 = 0,
    object: u32 = 0,
}

pub struct ObjectAnswers {
    primitives: PrimitiveKinds? = null,
    builtin_base: BuiltinBaseAnswer? = null,
    accepted_builtins: ([]const BuiltinShape)? = null,
    accepted_class_constructors: ([]const ClassRef)? = null,
    members: ([]const ObjectMember)? = null,
    listed_members: ([]const ListedMember)? = null,
    index_signatures: ([]const IndexSignature)? = null,
    first_member_type: u32 = 0,
    member_type_count: u32 = 0,
}

pub struct Blocks<T> {
    blocks_ptr: ([*]*!)? = null,
    blocks_len: usize = 0,
    blocks_cap: usize = 0,
    len: usize = 0,

    fn count(): usize { return _.len; }

    fn get(index: usize): *const T!? {
        if (index >= _.len) return null;
        if (bp := _.blocks_ptr) {
            return unsafe {
                const blk = bp[index / ROWS_IN_BLOCK] as *const [ROWS_IN_BLOCK]T!;
                &blk[index % ROWS_IN_BLOCK]
            };
        }
        return null;
    }

    fn getMut(*_, index: usize): *T!? {
        if (index >= _.len) return null;
        if (bp := _.blocks_ptr) {
            return unsafe {
                const blk = bp[index / ROWS_IN_BLOCK] as *[ROWS_IN_BLOCK]T!;
                &blk[index % ROWS_IN_BLOCK]
            };
        }
        return null;
    }

    fn at(index: usize): T {
        const bp = _.blocks_ptr.?;
        return unsafe {
            const blk = bp[index / ROWS_IN_BLOCK] as *const [ROWS_IN_BLOCK]T!;
            blk[index % ROWS_IN_BLOCK]
        };
    }

    fn setAt(*_, index: usize, value: T) {
        let bp = _.blocks_ptr.?;
        unsafe {
            let blk = bp[index / ROWS_IN_BLOCK] as *[ROWS_IN_BLOCK]T!;
            blk[index % ROWS_IN_BLOCK] = value;
        }
    }

    fn push(*_, value: T) {
        const index = _.len;
        _.growTo(index + 1);
        _.setAt(index, value);
    }

    fn growTo(*_, new_len: usize) {
        if (new_len < _.len) return;
        _.len = new_len;
        if (_.blocks_len * ROWS_IN_BLOCK < new_len) _.addBlocks();
    }

    fn addBlocks(*_) {
        while (_.blocks_len * ROWS_IN_BLOCK < _.len) {
            if (_.blocks_len == _.blocks_cap) {
                const next_cap = if (_.blocks_cap == 0) usize(4) else _.blocks_cap * 2;
                const next_arr = unsafe { std.heap.page_allocator.alloc(*!, next_cap) catch return };
                if (old := _.blocks_ptr) {
                    unsafe {
                        @memcpy(next_arr[0.._.blocks_len], old[0.._.blocks_len]);
                        std.heap.page_allocator.free(old[0.._.blocks_cap]);
                    }
                }
                _.blocks_ptr = next_arr.ptr;
                _.blocks_cap = next_cap;
            }
            const blk = unsafe { std.heap.page_allocator.create([ROWS_IN_BLOCK]T) catch return };
            unsafe {
                @memset(blk[0..ROWS_IN_BLOCK], std.mem.zeroes(T));
                let bp = _.blocks_ptr.?;
                bp[_.blocks_len] = blk as *!;
            }
            _.blocks_len += 1;
        }
    }

    fn reset(*_) {
        if (bp := _.blocks_ptr) {
            unsafe {
                let i: usize = 0;
                while (i < _.blocks_len) : (i += 1) {
                    const blk = bp[i] as *[ROWS_IN_BLOCK]T!;
                    std.heap.page_allocator.destroy(blk);
                }
                std.heap.page_allocator.free(bp[0.._.blocks_cap]);
            }
            _.blocks_ptr = null;
            _.blocks_len = 0;
            _.blocks_cap = 0;
            _.len = 0;
        }
    }

    ~init() { _.reset(); }
}

pub struct ByType {
    ptr: ([*]u32)? = null,
    len: usize = 0,

    fn get(ty: TypeId): u32 {
        const idx = usize(ty);
        if (idx >= _.len) return 0;
        if (p := _.ptr) return unsafe { p[idx] };
        return 0;
    }

    fn set(*_, ty: TypeId, row: u32) {
        const idx = usize(ty);
        if (idx >= _.len) {
            let next_len = if (_.len == 0) usize(64) else _.len * 2;
            while (next_len <= idx) next_len *= 2;
            const next_buf = unsafe { std.heap.page_allocator.alloc(u32, next_len) catch return };
            unsafe {
                @memset(next_buf, 0);
                if (old := _.ptr) {
                    @memcpy(next_buf[0.._.len], old[0.._.len]);
                    std.heap.page_allocator.free(old[0.._.len]);
                }
            }
            _.ptr = next_buf.ptr;
            _.len = next_len;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[idx] = row; }
        }
    }

    fn reset(*_) {
        if (p := _.ptr) {
            unsafe { std.heap.page_allocator.free(p[0.._.len]); }
            _.ptr = null;
            _.len = 0;
        }
    }

    ~init() { _.reset(); }
}

pub struct KeptMemo {
    rows: ByType = ByType{},
    types: Blocks<TypeAnswers> = Blocks<TypeAnswers>{},
    objects: Blocks<ObjectAnswers> = Blocks<ObjectAnswers>{},
    member_types: Blocks<MemberTypeSlot> = Blocks<MemberTypeSlot>{},
    subtypes_count: usize = 0,
    last_row: LastRowCache? = null,

    fn findType(ty: TypeId): *const TypeAnswers!? {
        const row = _.rows.get(ty);
        if (row == 0) return null;
        return _.types.get(usize(row - 1));
    }

    fn typeRow(*_, ty: TypeId): TypeRow {
        if (last := _.last_row) {
            if (last.ty == ty) return last.row;
        }
        const existing = _.rows.get(ty);
        const row = if (existing == 0) _.addType(ty) else TypeRow{ raw: existing - 1 };
        _.last_row = LastRowCache{ ty: ty, row: row };
        return row;
    }

    fn addType(*_, ty: TypeId): TypeRow {
        _.types.push(TypeAnswers{});
        const count = u32(_.types.count());
        _.rows.set(ty, count);
        return TypeRow{ raw: count - 1 };
    }

    fn objectRow(*_, ty: TypeId): ObjectRow {
        const trow = _.typeRow(ty);
        const obj = _.types.at(usize(trow.raw)).object;
        if (obj == 0) return _.addObject(trow.raw);
        return ObjectRow{ raw: obj - 1 };
    }

    fn addObject(*_, row: u32): ObjectRow {
        _.objects.push(ObjectAnswers{});
        const count = u32(_.objects.count());
        if (ta := _.types.getMut(usize(row))) {
            unsafe { ta.object = count; }
        }
        return ObjectRow{ raw: count - 1 };
    }

    fn typeAt(*_, row: TypeRow): *TypeAnswers!? { return _.types.getMut(usize(row.raw)); }
    fn objectAt(*_, row: ObjectRow): *ObjectAnswers!? { return _.objects.getMut(usize(row.raw)); }

    fn findMemberTypes(row: ObjectRow, member: ListedMember): PositionTypes? {
        const obj = _.objects.at(usize(row.raw));
        if (member.property_index >= obj.member_type_count) return null;
        const slot = _.member_types.at(usize(obj.first_member_type + member.property_index));
        if (slot.present && slot.name == member.atom()) return slot.types;
        return null;
    }

    fn hasRoomForMemberTypes(row: ObjectRow): bool {
        return _.objects.at(usize(row.raw)).member_type_count != 0;
    }

    fn makeRoomForMemberTypes(*_, row: ObjectRow, count: u32) {
        const start = u32(_.member_types.count());
        if (obj := _.objects.getMut(usize(row.raw))) {
            unsafe {
                obj.first_member_type = start;
                obj.member_type_count = count;
            }
        }
        _.member_types.growTo(_.member_types.count() + usize(count));
    }

    fn keepMemberTypes(*_, row: ObjectRow, member: ListedMember, types: PositionTypes) {
        const obj = _.objects.at(usize(row.raw));
        if (member.property_index < obj.member_type_count) {
            _.member_types.setAt(
                usize(obj.first_member_type + member.property_index),
                MemberTypeSlot{ present: true, name: member.atom(), types: types },
            );
        }
    }

    fn clear(*_) {
        _.rows.reset();
        _.types.reset();
        _.objects.reset();
        _.member_types.reset();
        _.subtypes_count = 0;
        _.last_row = null;
    }

    ~init() { _.clear(); }
}

pub type HandOnFn = *const fn (*!?) *!?;
pub struct KeptPair { memo: KeptMemo, arena: *!? }

pub struct KeptAnswers {
    memo: KeptMemo = KeptMemo{},
    arena: *!? = null,
    of_lowering: *!? = null,
    of_lowering_in_last_task: *!? = null,
    hand_on_of_lowering: HandOnFn? = null,
    alloc_arena: (*const fn () *!?)? = null,
    free_arena: (*const fn (*!?))? = null,

    fn take(*_): KeptPair {
        let arena = _.arena;
        _.arena = null;
        if (arena == null) {
            if (alloc_fn := _.alloc_arena) arena = alloc_fn();
        }
        let taken = move _.memo;
        _.memo = KeptMemo{};
        taken.last_row = null;
        return KeptPair{ memo: move taken, arena: arena };
    }

    fn putBack(*_, move memo: KeptMemo, arena: *!?) {
        _.memo = move memo;
        _.arena = arena;
    }

    fn clear(*_) {
        _.memo.clear();
        if (a := _.arena) {
            if (free_fn := _.free_arena) free_fn(a);
            _.arena = null;
        }
        let state = _.of_lowering;
        _.of_lowering = null;
        if (state == null) {
            state = _.of_lowering_in_last_task;
            _.of_lowering_in_last_task = null;
        }
        if (st := state) {
            if (hand_on := _.hand_on_of_lowering) _.of_lowering_in_last_task = hand_on(st);
        }
    }

    ~init() { _.clear(); }
}
