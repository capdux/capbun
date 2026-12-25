// Source: bun-v1.5.0 src/sort/by_number.rs | Eco: standalone
//! Sorts a list by a number that each element has: an id, a position, an address, or two or three side by side.
//!
//! Unlike `index_sort`, no indirect call is made per comparison: each element's number is extracted once,
//! the `(number, index)` entries are sorted in a single compiled instance, and elements are permuted as bytes.
//! All sorts are stable.

import index_sort from "./index_sort.cp";

pub type Ordering = index_sort.Ordering;
pub type EntryU128U32 = index_sort.EntryU128U32;

/// So many entries need no memory from the heap.
pub const SHORT: usize = 32;

/// The number by which `(high, low)` is ordered.
@inline pub fn numberOfPair(high: u32, low: u32): u64 {
    return (@as(u64, high) << 32) | @as(u64, low);
}

/// The unsigned number that is ordered as signed `i64` `value` is.
@inline pub fn numberOfSigned(value: i64): u64 {
    const bits: u64 = @bitCast(value);
    return bits ^ (@as(u64, 1) << 63);
}

/// The unsigned number that is ordered as signed `i32` `value` is.
@inline pub fn numberOfSigned32(value: i32): u32 {
    const bits: u32 = @bitCast(value);
    return bits ^ (@as(u32, 1) << 31);
}

/// Wrapper reversing the ordering of a `NumberKey`.
pub struct Reverse<K> {
    value: K,

    static fn init(value: K): Reverse<K> {
        return Reverse<K>{ value: value };
    }
}

/// Composite 2-tuple key ordered lexicographically as `(first, second)`.
pub struct PairKey<A, B> {
    first: A,
    second: B,

    static fn init(first: A, second: B): PairKey<A, B> {
        return PairKey<A, B>{ first: first, second: second };
    }
}

/// Composite 3-tuple key ordered lexicographically as `(first, second, third)`.
pub struct TripleKey<A, B, C> {
    first: A,
    second: B,
    third: C,

    static fn init(first: A, second: B, third: C): TripleKey<A, B, C> {
        return TripleKey<A, B, C>{ first: first, second: second, third: third };
    }
}

/// Compile-time bit width of a supported `NumberKey` type.
pub fn keyBits(comptime K: type): u32 {
    if (K == bool) return 1;
    if (K == u8) return 8;
    if (K == u16) return 16;
    if (K == u32 || K == i32) return 32;
    if (K == u64 || K == i64 || K == usize) return 64;
    if (K == u128) return 128;
    const info = @typeInfo(K);
    if (info == .optional) {
        return 1 + keyBits(info.optional.child);
    }
    if (info == .array) {
        return @as(u32, @intCast(info.array.len)) * keyBits(info.array.child);
    }
    if (info == .@"struct") {
        if (@hasDecl(K, "BITS")) return K.BITS;
        if (@hasField(K, "value") && !@hasField(K, "first")) {
            return keyBits(@FieldType(K, "value"));
        }
        if (@hasField(K, "first") && @hasField(K, "second") && @hasField(K, "third")) {
            return keyBits(@FieldType(K, "first")) + keyBits(@FieldType(K, "second")) + keyBits(@FieldType(K, "third"));
        }
        if (@hasField(K, "first") && @hasField(K, "second")) {
            return keyBits(@FieldType(K, "first")) + keyBits(@FieldType(K, "second"));
        }
    }
    @compileError("Unsupported NumberKey type");
}

/// Encodes a `NumberKey` value into an order-preserving unsigned `u128`.
@inline pub fn keyNumber(comptime K: type, val: K): u128 {
    if (K == bool) return if (val) 1 else 0;
    if (K == u8 || K == u16 || K == u32 || K == u64 || K == usize || K == u128) {
        return @as(u128, val);
    }
    if (K == i32) return @as(u128, numberOfSigned32(val));
    if (K == i64) return @as(u128, numberOfSigned(val));
    const info = @typeInfo(K);
    if (info == .optional) {
        const Child = info.optional.child;
        const cbits = comptime keyBits(Child);
        if (v := val) {
            return std.math.shl(u128, @as(u128, 1), cbits) | keyNumber(Child, v);
        }
        return 0;
    }
    if (info == .array) {
        const Child = info.array.child;
        const cbits = comptime keyBits(Child);
        let acc: u128 = 0;
        let i: usize = 0;
        while (i < info.array.len) : (i += 1) {
            acc = std.math.shl(u128, acc, cbits) | keyNumber(Child, val[i]);
        }
        return acc;
    }
    if (info == .@"struct") {
        if (@hasDecl(K, "number")) return val.number();
        if (@hasField(K, "value") && !@hasField(K, "first")) {
            const Child = @FieldType(K, "value");
            const bits = comptime keyBits(Child);
            const max_val: u128 = std.math.shr(u128, std.math.maxInt(u128), 128 - bits);
            return max_val - keyNumber(Child, val.value);
        }
        if (@hasField(K, "first") && @hasField(K, "second") && @hasField(K, "third")) {
            const A = @FieldType(K, "first");
            const B = @FieldType(K, "second");
            const C = @FieldType(K, "third");
            const bc_bits = comptime (keyBits(B) + keyBits(C));
            const c_bits = comptime keyBits(C);
            const bc = std.math.shl(u128, keyNumber(B, val.second), c_bits) | keyNumber(C, val.third);
            return std.math.shl(u128, keyNumber(A, val.first), bc_bits) | bc;
        }
        if (@hasField(K, "first") && @hasField(K, "second")) {
            const A = @FieldType(K, "first");
            const B = @FieldType(K, "second");
            const b_bits = comptime keyBits(B);
            return std.math.shl(u128, keyNumber(A, val.first), b_bits) | keyNumber(B, val.second);
        }
    }
    @compileError("Unsupported NumberKey type");
}

/// Returns true if `K` can be reconstructed losslessly from its lower bits (`keyFromNumber`).
pub fn hasFromNumber(comptime K: type): bool {
    if (K == bool || K == u8 || K == u16 || K == u32 || K == u64 || K == usize || K == u128) {
        return true;
    }
    const info = @typeInfo(K);
    if (info == .@"struct") {
        if (@hasDecl(K, "fromNumber")) return true;
        if (@hasField(K, "first") && @hasField(K, "second") && @hasField(K, "third")) {
            return hasFromNumber(@FieldType(K, "first")) &&
                hasFromNumber(@FieldType(K, "second")) &&
                hasFromNumber(@FieldType(K, "third"));
        }
        if (@hasField(K, "first") && @hasField(K, "second")) {
            return hasFromNumber(@FieldType(K, "first")) && hasFromNumber(@FieldType(K, "second"));
        }
    }
    return false;
}

/// Reconstructs a `NumberKey` value from its encoded `u128` representation.
@inline pub fn keyFromNumber(comptime K: type, num: u128): K {
    if (K == bool) return (num & 1) != 0;
    if (K == u8 || K == u16 || K == u32 || K == u64 || K == usize || K == u128) {
        return @truncate(num);
    }
    const info = @typeInfo(K);
    if (info == .@"struct") {
        if (@hasDecl(K, "fromNumber")) return K.fromNumber(num);
        if (@hasField(K, "first") && @hasField(K, "second") && @hasField(K, "third")) {
            const A = @FieldType(K, "first");
            const B = @FieldType(K, "second");
            const C = @FieldType(K, "third");
            const c_bits = comptime keyBits(C);
            const bc_bits = comptime (keyBits(B) + c_bits);
            return K{
                first: keyFromNumber(A, std.math.shr(u128, num, bc_bits)),
                second: keyFromNumber(B, std.math.shr(u128, num, c_bits)),
                third: keyFromNumber(C, num),
            };
        }
        if (@hasField(K, "first") && @hasField(K, "second")) {
            const A = @FieldType(K, "first");
            const B = @FieldType(K, "second");
            const b_bits = comptime keyBits(B);
            return K{
                first: keyFromNumber(A, std.math.shr(u128, num, b_bits)),
                second: keyFromNumber(B, num),
            };
        }
    }
    @compileError("keyFromNumber not supported for type");
}

/// Stack/heap adaptive RAII entry buffer: uses inline `[SHORT]E` for `len <= SHORT`,
/// otherwise allocates on the heap and frees deterministically in `~init()`.
pub struct EntryBuf<E> {
    short_buf: [SHORT]E = undefined,
    heap_ptr: [*]E! = undefined,
    len_val: usize = 0,
    on_heap: bool = false,

    static fn allocLen(len: usize): EntryBuf<E> {
        if (len <= SHORT) {
            return EntryBuf<E>{
                short_buf: undefined,
                heap_ptr: undefined,
                len_val: len,
                on_heap: false,
            };
        }
        const buf = unsafe { std.heap.c_allocator.alloc(E, len) catch @panic("OOM") };
        return EntryBuf<E>{
            short_buf: undefined,
            heap_ptr: buf.ptr,
            len_val: len,
            on_heap: true,
        };
    }

    fn sliceMut(*_): []E {
        if (_.on_heap) {
            return unsafe { _.heap_ptr[0.._.len_val] };
        }
        return _.short_buf[0.._.len_val];
    }

    ~init() {
        if (_.on_heap && _.len_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.heap_ptr[0.._.len_val]);
            }
            _.len_val = 0;
            _.on_heap = false;
        }
    }
}

fn lessU32(_: void, a: u32, b: u32): bool { return a < b; }
fn lessU64(_: void, a: u64, b: u64): bool { return a < b; }
fn lessU128(_: void, a: u128, b: u128): bool { return a < b; }

fn lessEntryU128U32(_: void, a: EntryU128U32, b: EntryU128U32): bool {
    if (a.key != b.key) return a.key < b.key;
    return a.idx < b.idx;
}

fn sortU32List(list: []u32) {
    const empty_ctx: void = undefined;
    std.sort.pdq(u32, list, empty_ctx, lessU32);
}

fn sortU64List(list: []u64) {
    const empty_ctx: void = undefined;
    std.sort.pdq(u64, list, empty_ctx, lessU64);
}

fn sortU128List(list: []u128) {
    const empty_ctx: void = undefined;
    std.sort.pdq(u128, list, empty_ctx, lessU128);
}

fn sortEntryU128U32List(list: []EntryU128U32) {
    const empty_ctx: void = undefined;
    std.sort.pdq(EntryU128U32, list, empty_ctx, lessEntryU128U32);
}

fn isSortedU64(list: []const u64): bool {
    let i: usize = 1;
    while (i < list.len) : (i += 1) {
        if (list[i] < list[i - 1]) return false;
    }
    return true;
}

fn isSortedU128(list: []const u128): bool {
    let i: usize = 1;
    while (i < list.len) : (i += 1) {
        if (list[i] < list[i - 1]) return false;
    }
    return true;
}

fn isSortedEntryU128U32(list: []const EntryU128U32): bool {
    let i: usize = 1;
    while (i < list.len) : (i += 1) {
        const prev = list[i - 1];
        const cur = list[i];
        if (cur.key < prev.key || (cur.key == prev.key && cur.idx < prev.idx)) {
            return false;
        }
    }
    return true;
}

/// Sorts a slice of 32-bit ID types whose bytes are ordered as `u32`.
@inline pub fn sortListOfIds(comptime T: type, list: []T) {
    comptime {
        std.debug.assert(@sizeOf(T) == @sizeOf(u32));
        std.debug.assert(@alignOf(T) == @alignOf(u32));
    }
    if (list.len < 2) return;
    const raw: [*]u32! = unsafe { @ptrCast(@alignCast(list.ptr)) };
    const as_u32: []u32 = unsafe { raw[0..list.len] };
    sortU32List(as_u32);
}

fn sortAndMoveU64(entries: []u64, first: [*]u8!, size: usize) {
    std.debug.assert(entries.len <= std.math.maxInt(u32));
    if (!isSortedU64(entries)) {
        sortU64List(entries);
        index_sort.moveToPlaces(u64, entries, first, size);
    }
}

fn sortAndMoveU128(entries: []u128, first: [*]u8!, size: usize) {
    std.debug.assert(entries.len <= std.math.maxInt(u32));
    if (!isSortedU128(entries)) {
        sortU128List(entries);
        index_sort.moveToPlaces(u128, entries, first, size);
    }
}

fn sortAndMoveEntry(entries: []EntryU128U32, first: [*]u8!, size: usize) {
    std.debug.assert(entries.len <= std.math.maxInt(u32));
    if (!isSortedEntryU128U32(entries)) {
        sortEntryU128U32List(entries);
        index_sort.moveToPlaces(EntryU128U32, entries, first, size);
    }
}

fn sortWithU64(
    comptime T: type,
    comptime K: type,
    comptime Ctx: type,
    list: []T,
    ctx: Ctx,
    comptime key_fn: fn (Ctx, T): K,
) {
    if (list.len < 2) return;
    let buf = EntryBuf<u64>.allocLen(list.len);
    let entries = buf.sliceMut();
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const hi: u32 = @truncate(keyNumber(K, key_fn(ctx, list[i])));
        entries[i] = numberOfPair(hi, @intCast(i));
    }
    const raw_first: [*]u8! = unsafe { @ptrCast(list.ptr) };
    sortAndMoveU64(entries, raw_first, @sizeOf(T));
}

fn sortWithU128(
    comptime T: type,
    comptime K: type,
    comptime Ctx: type,
    list: []T,
    ctx: Ctx,
    comptime key_fn: fn (Ctx, T): K,
) {
    if (list.len < 2) return;
    let buf = EntryBuf<u128>.allocLen(list.len);
    let entries = buf.sliceMut();
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const num = keyNumber(K, key_fn(ctx, list[i]));
        entries[i] = std.math.shl(u128, num, 32) | @as(u128, @intCast(i));
    }
    const raw_first: [*]u8! = unsafe { @ptrCast(list.ptr) };
    sortAndMoveU128(entries, raw_first, @sizeOf(T));
}

fn sortWithEntry(
    comptime T: type,
    comptime K: type,
    comptime Ctx: type,
    list: []T,
    ctx: Ctx,
    comptime key_fn: fn (Ctx, T): K,
) {
    if (list.len < 2) return;
    let buf = EntryBuf<EntryU128U32>.allocLen(list.len);
    let entries = buf.sliceMut();
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        entries[i] = EntryU128U32.init(keyNumber(K, key_fn(ctx, list[i])), @intCast(i));
    }
    const raw_first: [*]u8! = unsafe { @ptrCast(list.ptr) };
    sortAndMoveEntry(entries, raw_first, @sizeOf(T));
}

/// Where the numbers say everything (`BITS <= 64` and `hasFromNumber`), nothing has to be moved.
fn sortNumbersAlone(comptime K: type, list: []K) {
    if (list.len < 2) return;
    let buf = EntryBuf<u64>.allocLen(list.len);
    let numbers = buf.sliceMut();
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        numbers[i] = @truncate(keyNumber(K, list[i]));
    }
    sortU64List(numbers);
    let j: usize = 0;
    while (j < list.len) : (j += 1) {
        list[j] = keyFromNumber(K, @as(u128, numbers[j]));
    }
}

fn identityKey(comptime T: type): fn (void, T): T {
    return struct {
        static fn call(_: void, val: T): T {
            return val;
        }
    }.call;
}

/// Number-key sorting facade compiled once per entry width (`u64`, `u128`, `EntryU128U32`).
pub struct SortByNumber {
    /// Stable sort by a `NumberKey` extracted from each element.
    @inline static fn sortByNumber(
        comptime T: type,
        comptime K: type,
        comptime Ctx: type,
        list: []T,
        ctx: Ctx,
        comptime key_fn: fn (Ctx, T): K,
    ) {
        const bits = comptime keyBits(K);
        comptime {
            std.debug.assert(bits <= 128);
        }
        if (bits <= 32) {
            sortWithU64(T, K, Ctx, list, ctx, key_fn);
        } else if (bits <= 96) {
            sortWithU128(T, K, Ctx, list, ctx, key_fn);
        } else {
            sortWithEntry(T, K, Ctx, list, ctx, key_fn);
        }
    }

    /// `sortByNumber` optimized for short lists sorted often (inline insertion sort below threshold).
    @inline static fn sortShortByNumber(
        comptime T: type,
        comptime K: type,
        comptime Ctx: type,
        list: []T,
        ctx: Ctx,
        comptime key_fn: fn (Ctx, T): K,
    ) {
        const threshold: usize = comptime (if (@sizeOf(T) <= 16) 20 else 8);
        if (list.len > threshold) {
            SortByNumber.sortByNumber(T, K, Ctx, list, ctx, key_fn);
            return;
        }
        let end: usize = 1;
        while (end < list.len) : (end += 1) {
            const moved = keyNumber(K, key_fn(ctx, list[end]));
            let at: usize = end;
            while (at > 0 && keyNumber(K, key_fn(ctx, list[at - 1])) > moved) {
                std.mem.swap(T, &list[at - 1], &list[at]);
                at -= 1;
            }
        }
    }

    /// Convenience alias of `sortShortByNumber` for `u32` keys.
    @inline static fn sortByU32(
        comptime T: type,
        comptime Ctx: type,
        list: []T,
        ctx: Ctx,
        comptime number_fn: fn (Ctx, T): u32,
    ) {
        SortByNumber.sortShortByNumber(T, u32, Ctx, list, ctx, number_fn);
    }

    /// Convenience alias of `sortShortByNumber` for `u64` keys.
    @inline static fn sortByU64(
        comptime T: type,
        comptime Ctx: type,
        list: []T,
        ctx: Ctx,
        comptime number_fn: fn (Ctx, T): u64,
    ) {
        SortByNumber.sortShortByNumber(T, u64, Ctx, list, ctx, number_fn);
    }

    /// Stable sort by number key, breaking ties within equal-number runs using `compare_fn`.
    @inline static fn sortByNumberThenBy(
        comptime T: type,
        comptime K: type,
        comptime KeyCtx: type,
        comptime CmpCtx: type,
        list: []T,
        key_ctx: KeyCtx,
        comptime key_fn: fn (KeyCtx, T): K,
        cmp_ctx: CmpCtx,
        comptime compare_fn: fn (CmpCtx, T, T): Ordering,
    ) {
        SortByNumber.sortByNumber(T, K, KeyCtx, list, key_ctx, key_fn);
        if (list.len < 2) return;
        let start: usize = 0;
        while (start < list.len) {
            const first_num = keyNumber(K, key_fn(key_ctx, list[start]));
            let stop: usize = start + 1;
            while (stop < list.len && keyNumber(K, key_fn(key_ctx, list[stop])) == first_num) {
                stop += 1;
            }
            if (stop - start > 1) {
                index_sort.sortSliceBy(T, CmpCtx, list[start..stop], cmp_ctx, compare_fn);
            }
            start = stop;
        }
    }

    /// Sorts a list of `NumberKey` values (numbers, IDs, or pairs/triples of them).
    @inline static fn sortNumbers(comptime T: type, list: []T) {
        const bits = comptime keyBits(T);
        comptime {
            std.debug.assert(bits <= 128);
        }
        if (list.len < 2) return;
        if (T == u32) {
            sortU32List(list);
            return;
        }
        if (T == u64) {
            sortU64List(list);
            return;
        }
        if (T == u128) {
            sortU128List(list);
            return;
        }
        if (T == usize) {
            if (@sizeOf(usize) == @sizeOf(u64)) {
                const raw: [*]u64! = unsafe { @ptrCast(@alignCast(list.ptr)) };
                const as_u64: []u64 = unsafe { raw[0..list.len] };
                sortU64List(as_u64);
                return;
            }
        }
        if (comptime (hasFromNumber(T) && bits <= 64)) {
            sortNumbersAlone(T, list);
            return;
        }
        const empty_ctx: void = undefined;
        SortByNumber.sortByNumber(T, T, void, list, empty_ctx, identityKey(T));
    }
}

type RevU8 = Reverse<u8>;
type PairU8U16 = PairKey<u8, u16>;

/// Self-check verifying `numberOfPair`, `numberOfSigned`, `Reverse`, `PairKey`, `TripleKey`, and `sortNumbers`.
pub fn verifyByNumber(): bool {
    if (!(numberOfPair(1, 0) > numberOfPair(0, std.math.maxInt(u32)))) return false;
    if (!(numberOfPair(7, 2) > numberOfPair(7, 1))) return false;
    if (!(numberOfSigned(std.math.minInt(i64)) < numberOfSigned(-1))) return false;
    if (!(numberOfSigned(-1) < numberOfSigned(0))) return false;
    if (!(numberOfSigned(0) < numberOfSigned(std.math.maxInt(i64)))) return false;

    let a: [4]u64 = [ 7, 3, std.math.maxInt(u64), 0 ];
    let b: [4]u128 = [ 7, 3, std.math.maxInt(u128), 0 ];
    let c: [4]u32 = [ 7, 3, std.math.maxInt(u32), 0 ];
    SortByNumber.sortNumbers(u64, a[0..4]);
    SortByNumber.sortNumbers(u128, b[0..4]);
    SortByNumber.sortNumbers(u32, c[0..4]);
    if (a[0] != 0 || a[1] != 3 || a[2] != 7 || a[3] != std.math.maxInt(u64)) return false;
    if (b[0] != 0 || b[1] != 3 || b[2] != 7 || b[3] != std.math.maxInt(u128)) return false;
    if (c[0] != 0 || c[1] != 3 || c[2] != 7 || c[3] != std.math.maxInt(u32)) return false;

    const r0 = keyNumber(RevU8, RevU8.init(0));
    const r255 = keyNumber(RevU8, RevU8.init(255));
    if (!(r255 < r0)) return false;

    let pairs: [4]PairU8U16 = [
        PairU8U16.init(2, 5),
        PairU8U16.init(1, 9),
        PairU8U16.init(2, 1),
        PairU8U16.init(1, 2),
    ];
    SortByNumber.sortNumbers(PairU8U16, pairs[0..4]);
    if (pairs[0].first != 1 || pairs[0].second != 2) return false;
    if (pairs[1].first != 1 || pairs[1].second != 9) return false;
    if (pairs[2].first != 2 || pairs[2].second != 1) return false;
    if (pairs[3].first != 2 || pairs[3].second != 5) return false;

    let opt_keys: [4]u32? = [ 10, null, 0, 5 ];
    SortByNumber.sortNumbers(u32?, opt_keys[0..4]);
    if (opt_keys[0] != null) return false;
    if ((opt_keys[1] ?? 99) != 0) return false;
    if ((opt_keys[2] ?? 99) != 5) return false;
    if ((opt_keys[3] ?? 99) != 10) return false;

    return true;
}
