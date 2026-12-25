// Source: bun-v1.5.0 src/sort/index_sort.rs | Eco: standalone
//! Non-generic sorts over index arrays. Every distinct `slice::sort_by` element/comparator pair
//! instantiates several KB of sort code; sorting `u32` indices through a type-erased comparator shares one.

pub type Ordering = std.math.Order;

/// The standard library sorts up to this many items by insertion too. So the result for those is what it gives,
/// even if the comparison isn't a total order.
pub const INSERTION_RUN: usize = 20;

/// Go's `blockSize`.
pub const GO_BLOCK: usize = 20;

/// A list of up to this many elements is sorted without memory from the heap.
pub const SHORT: usize = 32;

/// Type-erased index comparator function pointer.
pub const CompareFn = *const fn (*!, u32, u32) Ordering;

/// Type-erased comparison closure over `u32` indices so all slice sorts share one compiled sort instance.
pub struct By {
    ctx: *!,
    call_fn: CompareFn,

    static fn init(ctx: *!, call_fn: CompareFn): By {
        return By{ ctx: ctx, call_fn: call_fn };
    }

    @inline fn compare(a: u32, b: u32): Ordering {
        return _.call_fn(_.ctx, a, b);
    }
}

/// Owned `u32` index buffer with deterministic RAII cleanup (`~init()`).
pub struct IndexBuf {
    ptr: [*]u32! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): IndexBuf {
        return IndexBuf{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    static fn withCapacity(cap: usize): IndexBuf {
        if (cap == 0) return IndexBuf.init();
        const buf = unsafe { std.heap.c_allocator.alloc(u32, cap) catch @panic("OOM") };
        return IndexBuf{ ptr: buf.ptr, len_val: 0, cap_val: buf.len };
    }

    fn len(): usize {
        return _.len_val;
    }

    fn isEmpty(): bool {
        return _.len_val == 0;
    }

    fn slice(): []const u32 {
        if (_.len_val == 0) {
            let empty: [0]u32 = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn sliceMut(*_): []u32 {
        if (_.len_val == 0) {
            let empty: [0]u32 = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn clear(*_) {
        _.len_val = 0;
    }

    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val;
        while (new_cap < needed) {
            new_cap = @max(new_cap * 2, needed);
        }
        unsafe {
            const buf = if (_.cap_val == 0)
                std.heap.c_allocator.alloc(u32, new_cap) catch @panic("OOM")
            else
                std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = buf.ptr;
            _.cap_val = buf.len;
        }
    }

    fn extendFromSlice(*_, data: []const u32) {
        if (data.len == 0) return;
        const needed = _.len_val + data.len;
        _.reserve(needed);
        unsafe {
            @memcpy(_.ptr[_.len_val..needed], data);
        }
        _.len_val = needed;
    }

    fn push(*_, val: u32) {
        const needed = _.len_val + 1;
        _.reserve(needed);
        unsafe {
            _.ptr[_.len_val] = val;
        }
        _.len_val = needed;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// Owned generic key buffer for `sortSliceByCachedKey`, freed deterministically via `~init()`.
pub struct KeyBuf<K> {
    ptr: [*]K! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn allocLen(count: usize): KeyBuf<K> {
        if (count == 0) return KeyBuf<K>{ ptr: undefined, len_val: 0, cap_val: 0 };
        const buf = unsafe { std.heap.c_allocator.alloc(K, count) catch @panic("OOM") };
        return KeyBuf<K>{ ptr: buf.ptr, len_val: count, cap_val: buf.len };
    }

    fn slice(): []const K {
        if (_.len_val == 0) {
            let empty: [0]K = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn sliceMut(*_): []K {
        if (_.len_val == 0) {
            let empty: [0]K = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// Composite `(u128, u32)` entry for >96-bit number keys paired with their original index.
pub struct EntryU128U32 {
    key: u128,
    idx: u32,

    static fn init(key: u128, idx: u32): EntryU128U32 {
        return EntryU128U32{ key: key, idx: idx };
    }
}

/// Reverse a mutable slice in place.
pub fn reverseSlice(comptime T: type, slice: []T) {
    if (slice.len < 2) return;
    let lo: usize = 0;
    let hi: usize = slice.len - 1;
    while (lo < hi) {
        std.mem.swap(T, &slice[lo], &slice[hi]);
        lo += 1;
        hi -= 1;
    }
}

/// Rotate `slice` left by `mid` elements in place.
pub fn rotateLeft(comptime T: type, slice: []T, mid: usize) {
    if (mid == 0 || mid >= slice.len) return;
    reverseSlice(T, slice[0..mid]);
    reverseSlice(T, slice[mid..slice.len]);
    reverseSlice(T, slice);
}

/// Rotate `slice` right by `k` elements in place.
pub fn rotateRight(comptime T: type, slice: []T, k: usize) {
    if (k == 0 || k >= slice.len) return;
    rotateLeft(T, slice, slice.len - k);
}

fn byLessThan(by: By, a: u32, b: u32): bool {
    return by.compare(a, b) == .lt;
}

fn sortStable(indices: []u32, by: By) {
    std.sort.block(u32, indices, by, byLessThan);
}

fn sortUnstable(indices: []u32, by: By) {
    std.sort.pdq(u32, indices, by, byLessThan);
}

/// Each item goes to the left for as long as it is less than the one before it.
/// The standard library's and Go's ask the same.
fn insertionSort(run: []u32, by: By) {
    let end: usize = 1;
    while (end < run.len) : (end += 1) {
        let at: usize = end;
        while (at > 0 && by.compare(run[end], run[at - 1]) == .lt) {
            at -= 1;
        }
        rotateRight(u32, run[at..(end + 1)], 1);
    }
}

/// Bottom-up merge sort over `u32` indices. Safe for non-total orders.
fn mergeSort(indices: []u32, by: By) {
    let pos: usize = 0;
    while (pos < indices.len) {
        const stop = @min(pos + INSERTION_RUN, indices.len);
        insertionSort(indices[pos..stop], by);
        pos = stop;
    }
    let left = IndexBuf.init();
    let width: usize = INSERTION_RUN;
    while (width < indices.len) {
        let start: usize = 0;
        while (start < indices.len) {
            const stop = @min(start + 2 * width, indices.len);
            merge(indices[start..stop], width, &left, by);
            start = stop;
        }
        width *= 2;
    }
}

/// Merges `both[0..middle]` with `both[middle..]`. `left` is the scratch copy of the first half.
fn merge(both: []u32, middle: usize, left: *IndexBuf, by: By) {
    if (middle >= both.len || by.compare(both[middle], both[middle - 1]) != .lt) {
        return;
    }
    left.clear();
    left.extendFromSlice(both[0..middle]);
    const left_s = left.slice();
    let from_left: usize = 0;
    let from_right: usize = middle;
    let to: usize = 0;
    while (from_left < middle && from_right < both.len) {
        if (by.compare(both[from_right], left_s[from_left]) == .lt) {
            both[to] = both[from_right];
            from_right += 1;
        } else {
            both[to] = left_s[from_left];
            from_left += 1;
        }
        to += 1;
    }
    if (from_left < middle) {
        @memcpy(both[to..from_right], left_s[from_left..middle]);
    }
}

/// Go's `stableCmpFunc`. See `goStableSortSliceBy`.
fn goStableSort(indices: []u32, by: By) {
    let pos: usize = 0;
    while (pos < indices.len) {
        const stop = @min(pos + GO_BLOCK, indices.len);
        insertionSort(indices[pos..stop], by);
        pos = stop;
    }
    let width: usize = GO_BLOCK;
    while (width < indices.len) {
        let start: usize = 0;
        while (start < indices.len) {
            const stop = @min(start + 2 * width, indices.len);
            if (width < stop - start) {
                symMerge(indices[start..stop], width, by);
            }
            start = stop;
        }
        width *= 2;
    }
}

/// Go's `symMergeCmpFunc`: merges `both[0..middle]` with `both[middle..]`, neither empty.
/// Moves items by rotating alone, matching Go 1.24's exact comparison sequence even for non-total orders.
fn symMerge(both: []u32, middle: usize, by: By) {
    const len = both.len;
    if (middle == 1) {
        let low: usize = 1;
        let high: usize = len;
        while (low < high) {
            const at = (low + high) / 2;
            if (by.compare(both[at], both[0]) == .lt) {
                low = at + 1;
            } else {
                high = at;
            }
        }
        rotateLeft(u32, both[0..low], 1);
        return;
    }
    if (middle + 1 == len) {
        let low: usize = 0;
        let high: usize = middle;
        while (low < high) {
            const at = (low + high) / 2;
            if (by.compare(both[middle], both[at]) == .lt) {
                high = at;
            } else {
                low = at + 1;
            }
        }
        rotateRight(u32, both[low..len], 1);
        return;
    }
    const half = len / 2;
    const sum = half + middle;
    let start: usize = if (middle > half) sum - len else 0;
    let stop: usize = if (middle > half) half else middle;
    while (start < stop) {
        const at = (start + stop) / 2;
        if (by.compare(both[sum - 1 - at], both[at]) == .lt) {
            stop = at;
        } else {
            start = at + 1;
        }
    }
    const end = sum - start;
    if (start < middle && middle < end) {
        rotateLeft(u32, both[start..end], middle - start);
    }
    if (0 < start && start < half) {
        symMerge(both[0..half], start, by);
    }
    if (half < end && end < len) {
        symMerge(both[half..len], end - half, by);
    }
}

/// Stable sort of `indices` by `by`.
pub fn sortIndices(indices: []u32, by: By) {
    sortStable(indices, by);
}

/// Unstable sort of `indices` by `by`.
pub fn sortIndicesUnstable(indices: []u32, by: By) {
    sortUnstable(indices, by);
}

/// Stable merge sort of `indices` safe for non-total comparators.
pub fn mergeSortIndices(indices: []u32, by: By) {
    mergeSort(indices, by);
}

/// Go-compatible stable sort of `indices`.
pub fn goStableSortIndices(indices: []u32, by: By) {
    goStableSort(indices, by);
}

/// `0..len` as an owned `IndexBuf`, the usual starting point for index sorts.
pub fn identity(len: usize): IndexBuf {
    std.debug.assert(len <= std.math.maxInt(u32));
    let buf = IndexBuf.withCapacity(len);
    let i: usize = 0;
    while (i < len) : (i += 1) {
        unsafe {
            buf.ptr[i] = @intCast(i);
        }
    }
    buf.len_val = len;
    return move buf;
}

/// Extracts the `u32` index stored in a numbered entry (`u32`, `u64`, `u128`, or `EntryU128U32`).
@inline pub fn numberedIndex(comptime N: type, entry: N): u32 {
    if (N == EntryU128U32) return entry.idx;
    return @truncate(entry);
}

/// Updates the `u32` index stored in a numbered entry.
@inline pub fn numberedSetIndex(comptime N: type, entry: *N, idx: u32) {
    if (N == EntryU128U32) {
        entry.idx = idx;
    } else {
        entry.* = @as(N, idx);
    }
}

/// Swaps `count` non-overlapping elements of `Part` at `a` and `b`.
@inline fn swapBlocks(comptime Part: type, a: [*]Part!, b: [*]Part!, count: usize) {
    unsafe {
        if (count == 1) {
            const tmp = a[0];
            a[0] = b[0];
            b[0] = tmp;
        } else {
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const tmp = a[i];
                a[i] = b[i];
                b[i] = tmp;
            }
        }
    }
}

/// Follows each cycle of the permutation once, moving elements in place by byte blocks.
@inline fn followCycles(comptime N: type, comptime Part: type, order: []N, first: [*]Part!, count: usize) {
    let start: usize = 0;
    while (start < order.len) : (start += 1) {
        let place: usize = start;
        while (true) {
            const src_idx = @as(usize, numberedIndex(N, order[place]));
            numberedSetIndex(N, &order[place], @intCast(place));
            if (src_idx == start) break;
            unsafe {
                swapBlocks(Part, first + (place * count), first + (src_idx * count), count);
            }
            place = src_idx;
        }
    }
}

/// Reorders `order.len` values of `size` bytes at `first` according to the permutation in `order`.
pub fn moveToPlaces(comptime N: type, order: []N, first: [*]u8!, size: usize) {
    if (size == 0 || order.len < 2) return;
    unsafe {
        if (size == 4) {
            followCycles(N, [4]u8, order, @ptrCast(first), 1);
        } else if (size == 8) {
            followCycles(N, [8]u8, order, @ptrCast(first), 1);
        } else if (size == 12) {
            followCycles(N, [12]u8, order, @ptrCast(first), 1);
        } else if (size == 16) {
            followCycles(N, [16]u8, order, @ptrCast(first), 1);
        } else if (size == 24) {
            followCycles(N, [24]u8, order, @ptrCast(first), 1);
        } else {
            followCycles(N, u8, order, first, size);
        }
    }
}

pub enum Algorithm {
    stable,
    unstable,
    merge,
    go_stable,
}

fn sortAndMove(algorithm: Algorithm, first: [*]u8!, len: usize, size: usize, by: By) {
    if (len < 2) return;
    if (len <= SHORT) {
        let short_buf: [SHORT]u32 = undefined;
        let i: usize = 0;
        while (i < len) : (i += 1) {
            short_buf[i] = @intCast(i);
        }
        const order = short_buf[0..len];
        if (algorithm == .stable) {
            sortStable(order, by);
        } else if (algorithm == .unstable) {
            sortUnstable(order, by);
        } else if (algorithm == .merge) {
            mergeSort(order, by);
        } else {
            goStableSort(order, by);
        }
        moveToPlaces(u32, order, first, size);
        return;
    }
    let long_buf = identity(len);
    const order = long_buf.sliceMut();
    if (algorithm == .stable) {
        sortStable(order, by);
    } else if (algorithm == .unstable) {
        sortUnstable(order, by);
    } else if (algorithm == .merge) {
        mergeSort(order, by);
    } else {
        goStableSort(order, by);
    }
    moveToPlaces(u32, order, first, size);
}

/// Reorders `items` in place so that `items[i]` becomes the element that was at `order[i]`,
/// without a scratch buffer; `order` must be a permutation of `0..items.len` and is consumed.
pub fn applyPermutationInPlace(comptime T: type, items: []T, order: []u32) {
    std.debug.assert(items.len == order.len);
    const DONE: u32 = std.math.maxInt(u32);
    let start: usize = 0;
    while (start < items.len) : (start += 1) {
        if (order[start] == DONE) continue;
        let cur: usize = start;
        while (true) {
            const next = @as(usize, order[cur]);
            order[cur] = DONE;
            if (next == start) break;
            std.mem.swap(T, &items[cur], &items[next]);
            cur = next;
        }
    }
}

/// Only the comparison thunk is compiled for `T`; the sorting algorithm is shared.
pub fn sortSliceWith(
    comptime T: type,
    comptime Ctx: type,
    algorithm: Algorithm,
    items: []T,
    ctx: Ctx,
    comptime cmp_fn: fn (Ctx, T, T): Ordering,
) {
    if (items.len < 2) return;
    const State = struct {
        ptr: [*]const T!,
        user_ctx: Ctx,
    };
    const thunk = struct {
        static fn call(raw: *!, a: u32, b: u32): Ordering {
            const st: *const State! = unsafe { @ptrCast(@alignCast(raw)) };
            const va = unsafe { st.ptr[@as(usize, a)] };
            const vb = unsafe { st.ptr[@as(usize, b)] };
            return cmp_fn(st.user_ctx, va, vb);
        }
    };
    let state = State{ ptr: items.ptr, user_ctx: ctx };
    const raw_ctx: *! = unsafe { @ptrCast(&state) };
    const raw_first: [*]u8! = unsafe { @ptrCast(items.ptr) };
    sortAndMove(algorithm, raw_first, items.len, @sizeOf(T), By.init(raw_ctx, thunk.call));
}

/// Sorts arbitrary elements through the shared stable index sort.
pub fn sortSliceBy(
    comptime T: type,
    comptime Ctx: type,
    items: []T,
    ctx: Ctx,
    comptime cmp_fn: fn (Ctx, T, T): Ordering,
) {
    sortSliceWith(T, Ctx, .stable, items, ctx, cmp_fn);
}

/// Stable merge sort for a comparator that may not be a total order.
pub fn mergeSortSliceBy(
    comptime T: type,
    comptime Ctx: type,
    items: []T,
    ctx: Ctx,
    comptime cmp_fn: fn (Ctx, T, T): Ordering,
) {
    sortSliceWith(T, Ctx, .merge, items, ctx, cmp_fn);
}

/// Go's `slices.SortStableFunc`: asks `cmp_fn` the same questions in the same order.
pub fn goStableSortSliceBy(
    comptime T: type,
    comptime Ctx: type,
    items: []T,
    ctx: Ctx,
    comptime cmp_fn: fn (Ctx, T, T): Ordering,
) {
    sortSliceWith(T, Ctx, .go_stable, items, ctx, cmp_fn);
}

/// Unstable counterpart of `sortSliceBy`.
pub fn sortSliceUnstableBy(
    comptime T: type,
    comptime Ctx: type,
    items: []T,
    ctx: Ctx,
    comptime cmp_fn: fn (Ctx, T, T): Ordering,
) {
    sortSliceWith(T, Ctx, .unstable, items, ctx, cmp_fn);
}

/// Natural ascending ordering for primitive numeric/scalar types.
@inline pub fn defaultOrder(comptime T: type, a: T, b: T): Ordering {
    return std.math.order(a, b);
}

fn defaultCmp(comptime T: type): fn (void, T, T): Ordering {
    return struct {
        static fn call(_: void, a: T, b: T): Ordering {
            return std.math.order(a, b);
        }
    }.call;
}

/// Sorts `items` stably in natural ascending order through `sortSliceBy`.
pub fn sortSlice(comptime T: type, items: []T) {
    const empty_ctx: void = undefined;
    sortSliceBy(T, void, items, empty_ctx, defaultCmp(T));
}

/// Sorts `items` unstably in natural ascending order through `sortSliceUnstableBy`.
pub fn sortSliceUnstable(comptime T: type, items: []T) {
    const empty_ctx: void = undefined;
    sortSliceUnstableBy(T, void, items, empty_ctx, defaultCmp(T));
}

/// Sorts `items` stably by key extracted with `key_fn`.
pub fn sortSliceByKey(
    comptime T: type,
    comptime K: type,
    comptime Ctx: type,
    items: []T,
    ctx: Ctx,
    comptime key_fn: fn (Ctx, T): K,
) {
    const wrapper = struct {
        static fn cmp(c: Ctx, a: T, b: T): Ordering {
            return std.math.order(key_fn(c, a), key_fn(c, b));
        }
    };
    sortSliceBy(T, Ctx, items, ctx, wrapper.cmp);
}

/// Sorts `items` unstably by key extracted with `key_fn`.
pub fn sortSliceUnstableByKey(
    comptime T: type,
    comptime K: type,
    comptime Ctx: type,
    items: []T,
    ctx: Ctx,
    comptime key_fn: fn (Ctx, T): K,
) {
    const wrapper = struct {
        static fn cmp(c: Ctx, a: T, b: T): Ordering {
            return std.math.order(key_fn(c, a), key_fn(c, b));
        }
    };
    sortSliceUnstableBy(T, Ctx, items, ctx, wrapper.cmp);
}

/// Stable sort calling `key_fn` exactly once per element, backed by an RAII `KeyBuf<K>`.
pub fn sortSliceByCachedKey(
    comptime T: type,
    comptime K: type,
    comptime Ctx: type,
    items: []T,
    ctx: Ctx,
    comptime key_fn: fn (Ctx, T): K,
) {
    if (items.len < 2) return;
    let keys = KeyBuf<K>.allocLen(items.len);
    let key_slice = keys.sliceMut();
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        key_slice[i] = key_fn(ctx, items[i]);
    }
    const State = struct {
        ptr: [*]const K!,
    };
    const thunk = struct {
        static fn call(raw: *!, a: u32, b: u32): Ordering {
            const st: *const State! = unsafe { @ptrCast(@alignCast(raw)) };
            const ka = unsafe { st.ptr[@as(usize, a)] };
            const kb = unsafe { st.ptr[@as(usize, b)] };
            return std.math.order(ka, kb);
        }
    };
    let state = State{ ptr: key_slice.ptr };
    const raw_ctx: *! = unsafe { @ptrCast(&state) };
    const raw_first: [*]u8! = unsafe { @ptrCast(items.ptr) };
    sortAndMove(.stable, raw_first, items.len, @sizeOf(T), By.init(raw_ctx, thunk.call));
}

/// Stable partition: elements for which `pred_fn` is true move to the front, relative order preserved.
pub fn stablePartition(
    comptime T: type,
    comptime Ctx: type,
    items: []T,
    ctx: Ctx,
    comptime pred_fn: fn (Ctx, T): bool,
): usize {
    let front: usize = 0;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (pred_fn(ctx, items[i])) {
            rotateRight(T, items[front..(i + 1)], 1);
            front += 1;
        }
    }
    return front;
}

/// 0 < 1 < 2 < 0 by remainder modulo 3 (non-total order test helper).
pub fn testCircleOrder(a: u32, b: u32): Ordering {
    const tbl: [3]Ordering = [ .eq, .gt, .lt ];
    return tbl[@as(usize, (a + 3 - (b % 3)) % 3)];
}

/// Deterministic coin-toss antisymmetric non-total order test helper.
pub fn testCoinTossOrder(a: u32, b: u32): Ordering {
    const lo = @min(a, b);
    const hi = @max(a, b);
    const toss: u32 = (lo *% 0x9E37_79B1) ^ (hi *% 0x85EB_CA6B);
    const ord = std.math.order(a, b);
    if (ord == .eq) return .eq;
    if ((@popCount(toss) % 2) == 0) return ord;
    return if (ord == .lt) .gt else .lt;
}

/// Result of `testSortedAsGo`: comparison count and rolling question hash.
pub struct GoQuestionSummary {
    count: u32,
    asked: u32,
}

/// Runs `goStableSortSliceBy` on `i * 11 % len` and records comparison count and exact question hash.
pub fn testSortedAsGo(len: u32, comptime cmp: fn (u32, u32): Ordering): GoQuestionSummary {
    let items = IndexBuf.withCapacity(@as(usize, len));
    let i: u32 = 0;
    while (i < len) : (i += 1) {
        items.push((i * 11) % len);
    }
    const Probe = struct {
        count: u32,
        asked: u32,
    };
    let probe = Probe{ count: 0, asked: 0 };
    const probeCmp = struct {
        static fn call(p: *Probe, a: u32, b: u32): Ordering {
            p.count += 1;
            p.asked = (p.asked *% 31) +% (a * 1009 + b);
            return cmp(a, b);
        }
    };
    goStableSortSliceBy(u32, @TypeOf(&probe), items.sliceMut(), &probe, probeCmp.call);
    return GoQuestionSummary{ count: probe.count, asked: probe.asked };
}

/// Self-check verifying Go 1.24 `slices.SortStableFunc` exact question counts and hashes.
pub fn verifyGoStableExact(): bool {
    const c1 = testSortedAsGo(21, testCircleOrder);
    if (c1.count != 33 || c1.asked != 3_990_134_517) return false;
    const c2 = testSortedAsGo(25, testCircleOrder);
    if (c2.count != 55 || c2.asked != 4_027_449_448) return false;
    const c3 = testSortedAsGo(41, testCircleOrder);
    if (c3.count != 87 || c3.asked != 1_257_487_390) return false;
    const c4 = testSortedAsGo(100, testCircleOrder);
    if (c4.count != 250 || c4.asked != 2_426_472_811) return false;
    const t1 = testSortedAsGo(21, testCoinTossOrder);
    if (t1.count != 46 || t1.asked != 463_171_968) return false;
    const t2 = testSortedAsGo(25, testCoinTossOrder);
    if (t2.count != 72 || t2.asked != 3_613_303_437) return false;
    const t3 = testSortedAsGo(41, testCoinTossOrder);
    if (t3.count != 109 || t3.asked != 345_428_119) return false;
    const t4 = testSortedAsGo(100, testCoinTossOrder);
    if (t4.count != 365 || t4.asked != 1_584_551_272) return false;
    return true;
}
