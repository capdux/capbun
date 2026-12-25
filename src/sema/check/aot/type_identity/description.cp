// Source: bun-v1.5.0 src/sema/check/aot/type_identity/description.rs | Eco: standalone
//! Structured 128-bit type-identity digest builder and canonical untyped-object member hashing.

pub type Key = [2]u64;
pub type FileId = u32;
pub type Atom = u32;

const MUL0: u64 = (@as(u64, 0x9e37_79b9) << 32) | @as(u64, 0x7f4a_7c15);
const MUL1: u64 = (@as(u64, 0xc2b2_ae3d) << 32) | @as(u64, 0x27d4_eb4f);
const INIT0: u64 = (@as(u64, 0x243f_6a88) << 32) | @as(u64, 0x85a3_08d3);
const INIT1: u64 = (@as(u64, 0x1319_8a2e) << 32) | @as(u64, 0x0370_7344);
const FX_SEED: u64 = (@as(u64, 0x517c_c1b7) << 32) | @as(u64, 0x2722_0a95);

inline fn fold_lane(a: u64, b: u64): u64 {
    const prod: u128 = @as(u128, a) * @as(u128, b);
    return @as(u64, @truncate(prod)) ^ @as(u64, @truncate(prod >> 64));
}

pub struct Lanes {
    lanes: Key,

    static fn start(): Lanes { return Lanes{ lanes: [INIT0, INIT1] }; }

    fn add(*_, word: u64) {
        _.lanes[0] = fold_lane(_.lanes[0] ^ word, MUL0);
        _.lanes[1] = fold_lane(std.math.rotl(u64, _.lanes[1], 23) ^ word, MUL1);
    }
}

fn fx_hash_bytes(data: []const u8): u64 {
    let hash: u64 = 0;
    let off: usize = 0;
    while (off + 8 <= data.len) : (off += 8) {
        const w = std.mem.readInt(u64, data[off..off + 8][0..8], .little);
        hash = (std.math.rotl(u64, hash, 5) ^ w) *% FX_SEED;
    }
    while (off < data.len) : (off += 1) {
        hash = (std.math.rotl(u64, hash, 5) ^ @as(u64, data[off])) *% FX_SEED;
    }
    return hash;
}

pub enum Tag: u8 {
    Anything,
    TypeVariable,
    Never,
    Undefined,
    Null,
    Boolean,
    BooleanLiteral,
    Number,
    NumberLiteral,
    NumericEnumMember,
    BigInt,
    BigIntLiteral,
    String,
    StringLiteral,
    TemplateLiteral,
    Symbol,
    AnyObject,
    Function,
    ClassConstructor,
    Array,
    Tuple,
    Builtin,
    Class,
    Object,
    Union,
    Int32,
    NamedObject,
    TypeLiteral,
    MappedType,
    ObjectLiteral,
    Intersection,
    Untrusted,
    BackReference,
    Cyclic,
    ConstructorFunctionInstance,
}

pub enum ObjectMemberKind: u8 {
    Field,
    Getter,
    Setter,
    Method,
}

pub union(enum) NameKey {
    String: []const u8,
    Symbol: []const u8,
    Private: []const u8,
}

pub union(enum) MemberName {
    String: Atom,
    Symbol: Atom,
    Private: Atom,
}

pub struct Sym {
    file: FileId,
    id: u32,
}

pub struct ClassRef {
    file: FileId,
    cls_id: u32,
}

pub struct UntypedMember {
    name: []const u8,
    kind: ObjectMemberKind,
}

pub struct QueriesView {
    ctx: *!? = null,
    file_name_fn: *const fn (*!?, FileId) []const u8,
    canonical_sym_fn: *const fn (*!?, Sym) Sym,
    first_part_sym_fn: *const fn (*!?, Sym) Sym?,
    atom_bytes_fn: *const fn (*!?, Atom) []const u8,
}

pub struct Description {
    lanes: Lanes,

    static fn new(tag: Tag): Description {
        let desc = Description{ lanes: Lanes.start() };
        desc.word(@intFromEnum(tag));
        return desc;
    }

    fn word(*_, w: u64) {
        _.lanes.add(w);
    }

    fn bytes(*_, data: []const u8) {
        _.word(@intCast(data.len));
        let off: usize = 0;
        while (off + 8 <= data.len) : (off += 8) {
            _.word(std.mem.readInt(u64, data[off..off + 8][0..8], .little));
        }
        let last: u64 = 0;
        let idx: usize = 0;
        while (off + idx < data.len) : (idx += 1) {
            last |= @as(u64, data[off + idx]) << @as(u6, @intCast(8 * idx));
        }
        _.word(last ^ (@as(u64, data.len) << 56));
    }

    fn key(*_, k: Key) {
        _.word(k[0]);
        _.word(k[1]);
    }

    fn keys(*_, ks: []const Key) {
        _.word(@intCast(ks.len));
        for (k of ks) _.key(k);
    }

    fn file(*_, queries: QueriesView, file_id: FileId) {
        _.word(fx_hash_bytes(queries.file_name_fn(queries.ctx, file_id)));
    }

    fn symbol(*_, queries: QueriesView, sym: Sym) {
        const canon = queries.canonical_sym_fn(queries.ctx, sym);
        let chosen = canon;
        if (first := queries.first_part_sym_fn(queries.ctx, canon)) chosen = first;
        _.file(queries, chosen.file);
        _.word(@as(u64, chosen.id));
    }

    fn written(*_, w: Key?) {
        if (k := w) {
            _.word(1);
            _.key(k);
        } else {
            _.word(0);
        }
    }

    fn name(*_, n: NameKey) {
        switch (n) {
            .String s => { _.word(0); _.bytes(s); },
            .Symbol s => { _.word(1); _.bytes(s); },
            .Private s => { _.word(2); _.bytes(s); },
        }
    }

    fn member(*_, n: NameKey, kind: ObjectMemberKind, is_optional: bool, w: Key?) {
        _.name(n);
        _.word(@intFromEnum(kind));
        _.word(if (is_optional) 1 else 0);
        _.written(w);
    }

    fn finish(move _): Key {
        const out: Key = _.lanes.lanes;
        return out;
    }
}

pub fn leaf(tag: Tag): Key {
    const desc = Description.new(tag);
    const out: Key = desc.finish();
    return out;
}

pub fn leaf_word(tag: Tag, w: u64): Key {
    let desc = Description.new(tag);
    desc.word(w);
    const out: Key = desc.finish();
    return out;
}

pub fn leaf_bytes(tag: Tag, data: []const u8): Key {
    let desc = Description.new(tag);
    desc.bytes(data);
    const out: Key = desc.finish();
    return out;
}

pub fn class_description(queries: QueriesView, tag: Tag, cls_ref: ClassRef): Description {
    let desc = Description.new(tag);
    desc.file(queries, cls_ref.file);
    desc.word(@as(u64, cls_ref.cls_id));
    return desc;
}

pub fn member_name_key(queries: QueriesView, n: MemberName): NameKey {
    return switch (n) {
        .String atom => NameKey{ String: queries.atom_bytes_fn(queries.ctx, atom) },
        .Symbol atom => NameKey{ Symbol: queries.atom_bytes_fn(queries.ctx, atom) },
        .Private atom => {
            std.debug.assert(false);
            return NameKey{ Private: queries.atom_bytes_fn(queries.ctx, atom) };
        },
    };
}

pub fn describe_untyped_members(members: []const UntypedMember): Key {
    if (count := count_if_in_order(members)) {
        const out: Key = describe_members_in_order(count, members);
        return out;
    }
    if (members.len <= 8) {
        let stack_buf: [8]UntypedMember = undefined;
        let i: usize = 0;
        while (i < members.len) : (i += 1) { stack_buf[i] = members[i]; }
        const out: Key = describe_listed_untyped_members(stack_buf[0..members.len]);
        return out;
    }
    let heap_buf = unsafe { std.heap.c_allocator.alloc(UntypedMember, members.len) catch @panic("OOM") };
    defer unsafe { std.heap.c_allocator.free(heap_buf); }
    let i: usize = 0;
    while (i < members.len) : (i += 1) { heap_buf[i] = members[i]; }
    const out: Key = describe_listed_untyped_members(heap_buf);
    return out;
}

/// The number of members, if each name comes strictly after the one before it.
fn count_if_in_order(members: []const UntypedMember): usize? {
    let count: usize = 0;
    let before: []const u8 = "";
    for (m of members) {
        if (count != 0 && std.mem.order(u8, before, m.name) != .lt) return null;
        before = m.name;
        count += 1;
    }
    return count;
}

fn describe_members_in_order(count: usize, members: []const UntypedMember): Key {
    let desc = Description.new(.Object);
    desc.word(@intCast(count));
    for (m of members) {
        desc.member(NameKey{ String: m.name }, m.kind, false, null);
    }
    desc.word(0);
    const out: Key = desc.finish();
    return out;
}

fn less_untyped_member(_: void, a: UntypedMember, b: UntypedMember): bool {
    return std.mem.order(u8, a.name, b.name) == .lt;
}

fn describe_listed_untyped_members(sorted: []UntypedMember): Key {
    const empty_ctx: void = undefined;
    std.sort.insertion(UntypedMember, sorted, empty_ctx, less_untyped_member);
    let count: usize = 0;
    let at: usize = 0;
    while (at < sorted.len) : (at += 1) {
        const later = sorted[at];
        if (count > 0 && std.mem.eql(u8, sorted[count - 1].name, later.name)) {
            sorted[count - 1] = later;
        } else {
            sorted[count] = later;
            count += 1;
        }
    }
    const out: Key = describe_members_in_order(count, sorted[0..count]);
    return out;
}
