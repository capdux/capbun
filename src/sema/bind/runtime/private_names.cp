// Source: bun-v1.5.0 src/sema/bind/runtime/private_names.rs | Eco: standalone
//! Collects runtime private-name tables (names, declaring members, and resolved references) for classes.

pub type ClassId = u32;
pub type MemberId = u32;
pub type ExprId = u32;
pub type Atom = u32;
pub type PrivateNameId = u32;

pub const FLAG_ACCESSOR: u32 = 1 << 0;
pub const FLAG_AMBIENT: u32 = 1 << 1;
pub const FLAG_ABSTRACT: u32 = 1 << 2;
pub const FLAG_STATIC: u32 = 1 << 3;

pub enum MemberKind: u8 {
    Property,
    Method,
    Getter,
    Setter,
    Other,
}

pub enum ClassSide: u8 {
    Instance,
    Static,

    static fn ofFlags(flags: u32): ClassSide {
        return if ((flags & FLAG_STATIC) != 0) .Static else .Instance;
    }
}

pub enum PrivateMembersTag: u8 {
    Field,
    Method,
    Accessor,
    AutoAccessor,
}

pub struct PrivateMembers {
    tag: PrivateMembersTag = .Field,
    member: MemberId = 0,
    getter: MemberId? = null,
    setter: MemberId? = null,
}

pub struct PrivateName {
    class_id: ClassId,
    name: Atom,
    first_member: MemberId,
    members: PrivateMembers,
    side: ClassSide,
}

pub struct MemberBinding {
    member: MemberId,
    id: PrivateNameId,
}

pub struct ReferenceBinding {
    reference: ExprId,
    id: PrivateNameId,
}

pub struct PrivateReference {
    reference: ExprId,
    name: Atom,
    class_id: ClassId?,
}

pub struct MemberNode {
    kind: MemberKind = .Other,
    flags: u32 = 0,
    private_name: Atom? = null,
    has_runtime: bool = true,
}

pub struct ClassNode {
    flags: u32 = 0,
    has_scope: bool = true,
    members: []const MemberId = [],
}

pub struct PrivateNameList {
    ptr: ([*]PrivateName!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn slice(): []const PrivateName {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]PrivateName = undefined;
        return empty[0..0];
    }

    fn push(*_, item: PrivateName) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                if (p := _.ptr) {
                    const mem = std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.alloc(PrivateName, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            if (_.ptr != null) {
                let p = _.ptr.?;
                p[_.len_val] = item;
            }
        }
        _.len_val += 1;
    }

    fn mergeAt(*_, idx: usize, later: PrivateMembers) {
        unsafe {
            if (_.ptr != null) {
                let p = _.ptr.?;
                p[idx].members = mergeMembers(p[idx].members, later);
            }
        }
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct MemberBindingList {
    ptr: ([*]MemberBinding!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn push(*_, item: MemberBinding) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                if (p := _.ptr) {
                    const mem = std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.alloc(MemberBinding, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            if (_.ptr != null) {
                let p = _.ptr.?;
                p[_.len_val] = item;
            }
        }
        _.len_val += 1;
    }

    fn sortByMember(*_) {
        if (_.len_val < 2) return;
        if (p := _.ptr) {
            const s = unsafe { p[0.._.len_val] };
            const empty_ctx: void = undefined;
            std.sort.pdq(MemberBinding, s, empty_ctx, memberBindingLessThan);
        }
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct ReferenceBindingList {
    ptr: ([*]ReferenceBinding!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn push(*_, item: ReferenceBinding) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                if (p := _.ptr) {
                    const mem = std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.alloc(ReferenceBinding, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            if (_.ptr != null) {
                let p = _.ptr.?;
                p[_.len_val] = item;
            }
        }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

struct KeySlot {
    occupied: bool = false,
    class_id: ClassId = 0,
    name: Atom = 0,
    id: PrivateNameId = 0,
}

struct PrivateKeyMap {
    ptr: ([*]KeySlot!)? = null,
    cap_val: usize = 0,
    len_val: usize = 0,

    fn hashKey(class_id: ClassId, name: Atom): usize {
        const k: u64 = (u64(class_id) << 32) | u64(name);
        return usize((k *% 0x517c_c1b7_2722_0a95) >> 16);
    }

    fn grow(*_) {
        const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
        let new_mem = unsafe { std.heap.c_allocator.alloc(KeySlot, new_cap) catch @panic("OOM") };
        for (*slot of new_mem) {
            slot.occupied = false;
        }
        const mask = new_cap - 1;
        if (old := _.ptr) {
            let i: usize = 0;
            while (i < _.cap_val) : (i += 1) {
                const entry = unsafe { old[i] };
                if (!entry.occupied) continue;
                let pos = _.hashKey(entry.class_id, entry.name) & mask;
                while (new_mem[pos].occupied) {
                    pos = (pos + 1) & mask;
                }
                new_mem[pos] = entry;
            }
            unsafe { std.heap.c_allocator.free(old[0.._.cap_val]); }
        }
        _.ptr = new_mem.ptr;
        _.cap_val = new_cap;
    }

    fn get(class_id: ClassId, name: Atom): PrivateNameId? {
        if (_.cap_val == 0) return null;
        if (p := _.ptr) {
            const mask = _.cap_val - 1;
            let pos = _.hashKey(class_id, name) & mask;
            while (true) {
                const entry = unsafe { p[pos] };
                if (!entry.occupied) return null;
                if (entry.class_id == class_id && entry.name == name) return entry.id;
                pos = (pos + 1) & mask;
            }
        }
        return null;
    }

    fn insert(*_, class_id: ClassId, name: Atom, id: PrivateNameId) {
        if (_.len_val * 2 >= _.cap_val) _.grow();
        if (_.ptr != null) {
            let p = _.ptr.?;
            const mask = _.cap_val - 1;
            let pos = _.hashKey(class_id, name) & mask;
            while (true) {
                const entry = unsafe { p[pos] };
                if (!entry.occupied) {
                    unsafe {
                        p[pos] = KeySlot{ occupied: true, class_id: class_id, name: name, id: id };
                    }
                    _.len_val += 1;
                    return;
                }
                pos = (pos + 1) & mask;
            }
        }
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

pub struct PrivateNameTables {
    names: PrivateNameList = PrivateNameList{},
    members: MemberBindingList = MemberBindingList{},
    references: ReferenceBindingList = ReferenceBindingList{},
}

fn memberBindingLessThan(_: void, a: MemberBinding, b: MemberBinding): bool {
    return a.member < b.member;
}

fn privateRefLessThan(_: void, a: PrivateReference, b: PrivateReference): bool {
    return a.reference < b.reference;
}

pub fn declaredMembers(node: MemberNode, member: MemberId): PrivateMembers? {
    if (node.kind == .Property) {
        if ((node.flags & FLAG_ACCESSOR) != 0) {
            return PrivateMembers{ tag: .AutoAccessor, member: member };
        }
        return PrivateMembers{ tag: .Field, member: member };
    }
    if (node.kind == .Method) return PrivateMembers{ tag: .Method, member: member };
    if (node.kind == .Getter) return PrivateMembers{ tag: .Accessor, getter: member, setter: null };
    if (node.kind == .Setter) return PrivateMembers{ tag: .Accessor, getter: null, setter: member };
    return null;
}

pub fn mergeMembers(earlier: PrivateMembers, later: PrivateMembers): PrivateMembers {
    if (earlier.tag == .Accessor && later.tag == .Accessor) {
        return PrivateMembers{
            tag: .Accessor,
            getter: earlier.getter ?? later.getter,
            setter: earlier.setter ?? later.setter,
        };
    }
    return earlier;
}

pub fn computePrivateNames(
    classes: []const ClassNode,
    member_nodes: []const MemberNode,
    references: []PrivateReference,
    tables: *PrivateNameTables,
) {
    let names = PrivateNameList{};
    let members = MemberBindingList{};
    let ids = PrivateKeyMap{};

    let ci: usize = 0;
    while (ci < classes.len) : (ci += 1) {
        const cls = classes[ci];
        if (!cls.has_scope || (cls.flags & FLAG_AMBIENT) != 0) continue;
        const class_id = u32(ci);
        for (member of cls.members) {
            const node = member_nodes[usize(member)];
            const name = node.private_name ?? continue;
            const declared = declaredMembers(node, member) ?? continue;
            const is_decl_only = (node.flags & (FLAG_AMBIENT | FLAG_ABSTRACT)) != 0;
            if (is_decl_only || !node.has_runtime) continue;

            let id: PrivateNameId = 0;
            if (existing := ids.get(class_id, name)) {
                id = existing;
                names.mergeAt(usize(id), declared);
            } else {
                id = u32(names.len_val);
                ids.insert(class_id, name, id);
                names.push(PrivateName{
                    class_id: class_id,
                    name: name,
                    first_member: member,
                    members: declared,
                    side: ClassSide.ofFlags(node.flags),
                });
            }
            members.push(MemberBinding{ member: member, id: id });
        }
    }

    members.sortByMember();
    if (references.len > 1) {
        const empty_ctx: void = undefined;
        std.sort.pdq(PrivateReference, references, empty_ctx, privateRefLessThan);
    }

    let resolved = ReferenceBindingList{};
    let prev_ref: ExprId? = null;
    for (r of references) {
        if (prev := prev_ref) {
            if (prev == r.reference) continue;
        }
        prev_ref = r.reference;
        if (cid := r.class_id) {
            if (id := ids.get(cid, r.name)) {
                resolved.push(ReferenceBinding{ reference: r.reference, id: id });
            }
        }
    }

    tables.references = move resolved;
    tables.names = move names;
    tables.members = move members;
}
