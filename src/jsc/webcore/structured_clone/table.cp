// Source: bun-v1.5.0 src/jsc/webcore/structured_clone/table.rs | Eco: bun-only

//! Hash tables, generation-stamped index tables, address mark bitsets, and identity maps
//! for structured cloning, with deterministic `~init()` heap cleanup.

pub type MarkedObjects = *!?;
pub type JSObject = *!?;
pub type OpaquePtr = *!?;

pub err AllocError {
    OutOfMemory,
}

pub type MatchIndexFn = *const fn (OpaquePtr, u32): bool;

pub @c {
    fn SCT__allocZeroedU64(count: usize): [*]u64!?;
    fn SCT__freeU64(ptr: [*]u64!?, count: usize);

    fn SCT__allocUsize(count: usize): [*]usize!?;
    fn SCT__freeUsize(ptr: [*]usize!?, count: usize);

    fn SCT__allocMarkBlocks(count: usize): [*][16]u64!?;
    fn SCT__freeMarkBlocks(ptr: [*][16]u64!?, count: usize);

    fn SCT__allocRecent(count: usize): [*]Recent!?;
    fn SCT__freeRecent(ptr: [*]Recent!?, count: usize);

    fn SCT__handleOom();

    fn SCT__MarkedList__len(list: MarkedObjects): usize;
    fn SCT__MarkedList__position(list: MarkedObjects, address: usize, out_found: *bool!): usize;
    fn SCT__MarkedList__get(list: MarkedObjects, index: usize): JSObject;
    fn SCT__MarkedList__push(list: MarkedObjects, obj: JSObject);
    fn SCT__MarkedList__set(list: MarkedObjects, index: usize, obj: JSObject);
    fn SCT__JSObject__address(obj: JSObject): usize;
}

fn nextPowerOfTwo(n: usize): usize {
    if (n <= 1) return 1;
    let p: usize = 1;
    while (p < n) {
        p <<= 1;
    }
    return p;
}

pub struct Hash {
    first_slot: usize = 0,
    /// 24 bits.
    tag: u32 = 0,

    static fn ofNumber(number: u64): Hash {
        const mult: u64 = ((0x9E37_79B9 as u64) << 32) | (0x7F4A_7C15 as u64);
        const mixed = number *% mult;
        return Hash{
            first_slot: u64ToUsize(mixed >> 16),
            tag: u32((mixed >> 40) & 0xFFFF_FFFF),
        };
    }

    /// For bits that have been mixed.
    static fn ofHash(hash: u32): Hash {
        return Hash{
            first_slot: hash as usize,
            tag: hash >> 8,
        };
    }

    /// A power of two.
    fn slotAmong(slots: usize): usize {
        return _.first_slot & (slots - 1);
    }
}

fn u64ToUsize(v: u64): usize {
    return @truncate(v);
}

pub struct ProbeResult {
    found: bool = false,
    value: u32 = 0,
    free_slot: usize = 0,
}

fn neverMatch(ctx: OpaquePtr, index: u32): bool {
    * = ctx;
    * = index;
    return false;
}

/// Finds the index of an item in a list that somebody else has.
pub struct IndexTable {
    /// `generation:8 tag:24 index:32`. A slot of another generation is free.
    slots: [*]u64!? = null,
    slots_len: usize = 0,
    /// How many of them are in use: a power of two.
    size: usize = 0,
    /// The largest `size` since all were free.
    touched: usize = 0,
    generation: u8 = 0,
    count: usize = 0,

    static fn create(): IndexTable {
        return IndexTable{};
    }

    fn probe(hash: Hash, ctx: OpaquePtr, is_it: MatchIndexFn): ProbeResult {
        if (_.size == 0 || _.slots == null) {
            return ProbeResult{ found: false, value: 0, free_slot: 0 };
        }
        const ptr = _.slots.?;
        const mask = _.size -% 1;
        const wanted = ((_.generation as u32) << 24) | hash.tag;
        let position = hash.first_slot & mask;
        while (position < _.size) {
            const slot = unsafe { ptr[position] };
            const upper = u32((slot >> 32) & 0xFFFF_FFFF);
            if ((upper >> 24) != (_.generation as u32)) {
                break;
            }
            const idx = u32(slot & 0xFFFF_FFFF);
            if (upper == wanted && unsafe { is_it(ctx, idx) }) {
                return ProbeResult{ found: true, value: idx, free_slot: position };
            }
            position = (position + 1) & mask;
        }
        return ProbeResult{ found: false, value: 0, free_slot: position };
    }

    fn find(hash: Hash, ctx: OpaquePtr, is_it: MatchIndexFn): u32? {
        const res = _.probe(hash, ctx, is_it);
        if (res.found) return res.value;
        return null;
    }

    /// Call `grow*` first if `isFull()`.
    fn findOrInsert(*_, hash: Hash, index: u32, ctx: OpaquePtr, is_it: MatchIndexFn): u32? {
        const res = _.probe(hash, ctx, is_it);
        if (res.found) return res.value;
        _.fill(res.free_slot, hash, index);
        return null;
    }

    fn fill(*_, position: usize, hash: Hash, index: u32) {
        const upper = ((_.generation as u32) << 24) | hash.tag;
        const entry = ((upper as u64) << 32) | (index as u64);
        if (_.slots != null) {
            let ptr = _.slots.?;
            unsafe { ptr[position] = entry; }
        }
        _.count += 1;
    }

    fn insert(*_, hash: Hash, index: u32) {
        * = _.findOrInsert(hash, index, null, neverMatch);
    }

    fn isFull(): bool {
        return _.count * 2 >= _.size;
    }

    fn emptyWithRoomForMoreThan(*_, count: usize): void!AllocError {
        const growth: usize = if (count < (1 << 15)) 8 else 4;
        const first_size: usize = 16;
        const usual_size: usize = 256;
        let size: usize = 0;
        if (_.size == 0 && count < first_size / 2) {
            size = first_size;
        } else {
            const scaled = (nextPowerOfTwo(count + 1) / 2) * growth;
            size = if (usual_size > scaled) usual_size else scaled;
        }
        if (size > _.slots_len) {
            const new_slots = unsafe { SCT__allocZeroedU64(size) };
            if (new_slots == null) return error.OutOfMemory;
            if (_.slots != null) {
                unsafe { SCT__freeU64(_.slots, _.slots_len); }
            }
            _.slots = new_slots;
            _.slots_len = size;
            _.generation = 0;
        }
        _.size = size;
        _.startGeneration();
        if (size > _.touched) _.touched = size;
    }

    fn startGeneration(*_) {
        _.count = 0;
        if (_.generation == 255) {
            if (_.slots != null) {
                let ptr = _.slots.?;
                let i: usize = 0;
                while (i < _.touched) : (i += 1) {
                    unsafe { ptr[i] = 0; }
                }
            }
            _.touched = _.size;
            _.generation = 1;
        } else {
            _.generation += 1;
        }
    }

    fn clear(*_) {
        const usual_size: usize = 256;
        if (_.count != 0) {
            if (_.count * 16 < _.size) {
                if (_.size > usual_size) _.size = usual_size;
            }
            _.startGeneration();
        }
    }

    fn growWithAddresses(*_, addrs: [*]const usize!?, len: usize) {
        _.emptyWithRoomForMoreThan(len) catch {
            unsafe { SCT__handleOom(); }
            return;
        };
        if (ptr := addrs) {
            let i: usize = 0;
            while (i < len) : (i += 1) {
                const addr = unsafe { ptr[i] };
                _.insert(Hash.ofNumber(addr as u64), u32(i));
            }
        }
    }

    fn growWithObjects(*_, list: MarkedObjects) {
        const len = unsafe { SCT__MarkedList__len(list) };
        _.emptyWithRoomForMoreThan(len) catch {
            unsafe { SCT__handleOom(); }
            return;
        };
        let i: usize = 0;
        while (i < len) : (i += 1) {
            const obj = unsafe { SCT__MarkedList__get(list, i) };
            if (obj != null) {
                const addr = unsafe { SCT__JSObject__address(obj) };
                _.insert(Hash.ofNumber(addr as u64), u32(i));
            }
        }
    }

    ~init() {
        if (_.slots != null) {
            unsafe { SCT__freeU64(_.slots, _.slots_len); }
            _.slots = null;
            _.slots_len = 0;
        }
    }
}

struct AddrMatchCtx {
    list_ptr: [*]const usize!? = null,
    target: usize = 0,
}

fn matchAddressAt(raw_ctx: OpaquePtr, index: u32): bool {
    const ctx: *const AddrMatchCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const ptr = unsafe { ctx.list_ptr };
    if (ptr == null) return false;
    return unsafe { ptr.?[index as usize] == ctx.target };
}

/// Numbers addresses in the order in which they come.
pub struct Addresses {
    table: IndexTable = IndexTable{},
    list_ptr: [*]usize!? = null,
    list_len: usize = 0,
    list_cap: usize = 0,

    fn len(): usize {
        return _.list_len;
    }

    fn pushRaw(*_, address: usize) {
        if (_.list_len == _.list_cap) {
            const new_cap: usize = if (_.list_cap == 0) 16 else _.list_cap * 2;
            const new_opt = unsafe { SCT__allocUsize(new_cap) };
            if (new_opt == null) {
                unsafe { SCT__handleOom(); }
                return;
            }
            let new_ptr = new_opt.?;
            if (old := _.list_ptr) {
                let i: usize = 0;
                while (i < _.list_len) : (i += 1) {
                    unsafe { new_ptr[i] = old[i]; }
                }
                unsafe { SCT__freeUsize(_.list_ptr, _.list_cap); }
            }
            _.list_ptr = new_opt;
            _.list_cap = new_cap;
        }
        if (_.list_ptr != null) {
            let ptr = _.list_ptr.?;
            unsafe { ptr[_.list_len] = address; }
            _.list_len += 1;
        }
    }

    fn find(address: usize): u32? {
        const ctx = AddrMatchCtx{ list_ptr: _.list_ptr, target: address };
        return _.table.find(Hash.ofNumber(address as u64), unsafe { &ctx }, matchAddressAt);
    }

    /// `null` if `address` is new. It has the next number then.
    fn findOrPush(*_, address: usize): u32? {
        if (_.table.isFull()) {
            _.table.growWithAddresses(_.list_ptr, _.list_len);
        }
        const hash = Hash.ofNumber(address as u64);
        const next = u32(_.list_len);
        const ctx = AddrMatchCtx{ list_ptr: _.list_ptr, target: address };
        const found = _.table.findOrInsert(hash, next, unsafe { &ctx }, matchAddressAt);
        if (found == null) {
            _.pushRaw(address);
        }
        return found;
    }

    fn clear(*_) {
        _.table.clear();
        _.list_len = 0;
    }

    ~init() {
        if (_.list_ptr != null) {
            unsafe { SCT__freeUsize(_.list_ptr, _.list_cap); }
            _.list_ptr = null;
            _.list_len = 0;
            _.list_cap = 0;
        }
    }
}

pub struct RecentBlock {
    known: usize = 0,
    number: u32 = 0,
}

/// A bit for every 16 bytes of the address space, which no two cells share.
pub struct Marks {
    blocks: Addresses = Addresses{},
    bits_ptr: [*][16]u64!? = null,
    bits_len: usize = 0,
    bits_cap: usize = 0,
    /// One more than the block, and its number.
    recent: [16]RecentBlock = [
        RecentBlock{}, RecentBlock{}, RecentBlock{}, RecentBlock{},
        RecentBlock{}, RecentBlock{}, RecentBlock{}, RecentBlock{},
        RecentBlock{}, RecentBlock{}, RecentBlock{}, RecentBlock{},
        RecentBlock{}, RecentBlock{}, RecentBlock{}, RecentBlock{},
    ],

    fn pushZeroBlock(*_): u32 {
        if (_.bits_len == _.bits_cap) {
            const new_cap: usize = if (_.bits_cap == 0) 8 else _.bits_cap * 2;
            const new_opt = unsafe { SCT__allocMarkBlocks(new_cap) };
            if (new_opt == null) {
                unsafe { SCT__handleOom(); }
                return 0;
            }
            let new_ptr = new_opt.?;
            if (old := _.bits_ptr) {
                let i: usize = 0;
                while (i < _.bits_len) : (i += 1) {
                    unsafe { new_ptr[i] = old[i]; }
                }
                unsafe { SCT__freeMarkBlocks(_.bits_ptr, _.bits_cap); }
            }
            _.bits_ptr = new_opt;
            _.bits_cap = new_cap;
        }
        const z: u64 = 0;
        if (_.bits_ptr != null) {
            let ptr = _.bits_ptr.?;
            unsafe {
                ptr[_.bits_len] = [ z, z, z, z, z, z, z, z, z, z, z, z, z, z, z, z ];
            }
            _.bits_len += 1;
        }
        return u32(_.bits_len - 1);
    }

    fn numberOf(*_, block: usize): u32 {
        let number: u32 = 0;
        if (existing := _.blocks.findOrPush(block)) {
            number = existing;
        } else {
            number = _.pushZeroBlock();
        }
        _.recent[block % 16] = RecentBlock{ known: block + 1, number: number };
        return number;
    }

    fn blockNumber(*_, address: usize): u32 {
        const block = address >> 14;
        const entry = _.recent[block % 16];
        if (entry.known == block + 1) return entry.number;
        return _.numberOf(block);
    }

    fn isSet(*_, address: usize): bool {
        const number = _.blockNumber(address);
        const word_idx = (address >> 10) % 16;
        const bit: u64 = (@as(u64, 1)) << @truncate((address >> 4) % 64);
        if (ptr := _.bits_ptr) {
            const word = unsafe { ptr[number as usize][word_idx] };
            return (word & bit) != 0;
        }
        return false;
    }

    /// False if it has been set before.
    fn set(*_, address: usize): bool {
        const number = _.blockNumber(address);
        const word_idx = (address >> 10) % 16;
        const bit: u64 = (@as(u64, 1)) << @truncate((address >> 4) % 64);
        if (_.bits_ptr != null) {
            let ptr = _.bits_ptr.?;
            const old = unsafe { ptr[number as usize][word_idx] };
            const is_new = (old & bit) == 0;
            unsafe { ptr[number as usize][word_idx] = old | bit; }
            return is_new;
        }
        return false;
    }

    fn clear(*_) {
        _.blocks.clear();
        _.bits_len = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            _.recent[i] = RecentBlock{};
        }
    }

    ~init() {
        if (_.bits_ptr != null) {
            unsafe { SCT__freeMarkBlocks(_.bits_ptr, _.bits_cap); }
            _.bits_ptr = null;
            _.bits_len = 0;
            _.bits_cap = 0;
        }
    }
}

pub enum Search: u8 {
    OneByOne = 0,
    Marks = 1,
    Table = 2,
}

struct ObjectMatchCtx {
    list: MarkedObjects = null,
    address: usize = 0,
}

fn matchObjectAt(raw_ctx: OpaquePtr, index: u32): bool {
    const ctx: *const ObjectMatchCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const list = unsafe { ctx.list };
    const address = unsafe { ctx.address };
    const obj = unsafe { SCT__MarkedList__get(list, index as usize) };
    if (obj == null) return false;
    return unsafe { SCT__JSObject__address(obj) == address };
}

/// Finds the index of an object in a list, to which only this adds objects.
pub struct Identities {
    search: Search = .OneByOne,
    marks: Marks = Marks{},
    table: IndexTable = IndexTable{},

    /// `null` if `object` is new. It is the last in `list` then.
    fn findOrPush(*_, list: MarkedObjects, object: JSObject): u32? {
        const few: usize = 8;
        const addr = unsafe { SCT__JSObject__address(object) };
        const list_len = unsafe { SCT__MarkedList__len(list) };
        let found: u32? = null;
        if (_.search == .Marks && _.marks.set(addr)) {
            found = null;
        } else if (_.search == .OneByOne && list_len < few) {
            let pos_found = false;
            const pos = unsafe { SCT__MarkedList__position(list, addr, &pos_found) };
            if (pos_found) found = u32(pos);
        } else {
            found = _.findOrInsert(list, addr, u32(list_len));
        }
        if (found == null) {
            unsafe { SCT__MarkedList__push(list, object); }
        }
        return found;
    }

    fn findOrInsert(*_, list: MarkedObjects, address: usize, index: u32): u32? {
        if (_.search == .OneByOne) {
            _.search = .Marks;
            const len = unsafe { SCT__MarkedList__len(list) };
            let i: usize = 0;
            while (i < len) : (i += 1) {
                const obj = unsafe { SCT__MarkedList__get(list, i) };
                if (obj != null) {
                    * = _.marks.set(unsafe { SCT__JSObject__address(obj) });
                }
            }
            if (_.marks.set(address)) {
                return null;
            }
        }
        if (_.search == .Marks || _.table.isFull()) {
            _.growTable(list);
        }
        const ctx = ObjectMatchCtx{ list: list, address: address };
        return _.table.findOrInsert(Hash.ofNumber(address as u64), index, unsafe { &ctx }, matchObjectAt);
    }

    fn growTable(*_, list: MarkedObjects) {
        _.search = .Table;
        _.table.growWithObjects(list);
    }

    fn find(*_, list: MarkedObjects, address: usize): u32? {
        if (_.search == .OneByOne) {
            let pos_found = false;
            const pos = unsafe { SCT__MarkedList__position(list, address, &pos_found) };
            if (pos_found) return u32(pos);
            return null;
        }
        if (_.search == .Marks) {
            if (!_.marks.isSet(address)) return null;
            _.growTable(list);
        }
        const ctx = ObjectMatchCtx{ list: list, address: address };
        return _.table.find(Hash.ofNumber(address as u64), unsafe { &ctx }, matchObjectAt);
    }

    /// Puts an object that is new in a slot that has been left empty.
    fn fill(*_, list: MarkedObjects, index: u32, object: JSObject) {
        const addr = unsafe { SCT__JSObject__address(object) };
        if (_.search == .Marks) {
            * = _.marks.set(addr);
        } else if (_.search == .Table) {
            * = _.findOrInsert(list, addr, index);
        }
        unsafe { SCT__MarkedList__set(list, index as usize, object); }
    }

    fn clear(*_) {
        if (_.search != .OneByOne) {
            _.search = .OneByOne;
            _.marks.clear();
            _.table.clear();
        }
    }
}

@c pub struct Recent {
    address: usize = 0,
    generation: u32 = 0,
    number: u32 = 0,
}

pub struct RecentLookup {
    found: bool = false,
    number: u32 = 0,
    slot_index: usize = 0,
}

/// Remembers a number for most of the addresses that it is told of, until it `isWornOut()`.
pub struct RecentAddresses {
    slots_ptr: [*]Recent!? = null,
    slots_len: usize = 0,
    /// How many of them are in use: a power of two.
    size: usize = 0,
    generation: u32 = 0,
    count: usize = 0,

    /// When `found == false`, write the new number via `setNumber(res.slot_index, number)`.
    fn findOrInsert(*_, address: usize): RecentLookup {
        if (_.count == _.size) {
            _.grow();
        }
        const idx = (address >> 4) & (_.size -% 1);
        if (_.slots_ptr != null) {
            let ptr = _.slots_ptr.?;
            const slot = unsafe { ptr[idx] };
            if (slot.address == address && slot.generation == _.generation) {
                return RecentLookup{ found: true, number: slot.number, slot_index: idx };
            }
            unsafe {
                ptr[idx].address = address;
                ptr[idx].generation = _.generation;
            }
            _.count += 1;
            return RecentLookup{ found: false, number: 0, slot_index: idx };
        }
        return RecentLookup{ found: false, number: 0, slot_index: 0 };
    }

    fn setNumber(*_, slot_index: usize, number: u32) {
        if (_.slots_ptr != null) {
            let ptr = _.slots_ptr.?;
            unsafe { ptr[slot_index].number = number; }
        }
    }

    fn grow(*_) {
        const first_size: usize = 16;
        if (_.isWornOut()) return;
        const scaled = _.size * 4;
        _.size = if (first_size > scaled) first_size else scaled;
        if (_.size > _.slots_len) {
            const new_opt = unsafe { SCT__allocRecent(_.size) };
            if (new_opt == null) {
                unsafe { SCT__handleOom(); }
                return;
            }
            if (_.slots_ptr != null) {
                unsafe { SCT__freeRecent(_.slots_ptr, _.slots_len); }
            }
            let new_ptr = new_opt.?;
            _.slots_ptr = new_opt;
            _.slots_len = _.size;
            let i: usize = 0;
            while (i < _.slots_len) : (i += 1) {
                unsafe { new_ptr[i] = Recent{}; }
            }
        }
        _.startGeneration();
        _.count = 0;
    }

    fn isWornOut(): bool {
        const max_size: usize = 1 << 16;
        return _.count >= max_size;
    }

    fn startGeneration(*_) {
        if (_.generation == 0xFFFF_FFFF) {
            if (_.slots_ptr != null) {
                let ptr = _.slots_ptr.?;
                let i: usize = 0;
                while (i < _.slots_len) : (i += 1) {
                    unsafe { ptr[i] = Recent{}; }
                }
            }
            _.generation = 1;
        } else {
            _.generation += 1;
        }
    }

    fn clear(*_) {
        const usual_size: usize = 256;
        if (_.count != 0) {
            if (_.size > usual_size) _.size = usual_size;
            _.count = 0;
            _.startGeneration();
        }
    }

    ~init() {
        if (_.slots_ptr != null) {
            unsafe { SCT__freeRecent(_.slots_ptr, _.slots_len); }
            _.slots_ptr = null;
            _.slots_len = 0;
        }
    }
}
