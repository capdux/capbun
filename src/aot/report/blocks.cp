// Source: bun-v1.5.0 src/aot/report/blocks.rs | Eco: standalone

pub struct IndexRange {
    start: usize,
    end: usize,
    fn isEmpty(): bool { return _.start >= _.end; }
    fn len(): usize { return if (_.end > _.start) _.end - _.start else 0; }
    fn eql(other: IndexRange): bool { return _.start == other.start && _.end == other.end; }
}

/// Finds the items of a sorted list by their keys, without a search through all of them.
pub struct Blocks {
    shift: u5,
    starts: std.array_list.Managed(u32),

    static fn initDefault(allocator: std.mem.Allocator): Blocks {
        return Blocks{ shift: 0, starts: std.array_list.Managed(u32).init(allocator) };
    }
    ~init() { _.starts.deinit(); }

    static fn withShift(allocator: std.mem.Allocator, keys: []const u32, shift: u5): Blocks! {
        let max_shifted: usize = 0;
        for (k of keys) {
            const shifted = @as(usize, k >> shift);
            if (shifted > max_shifted) max_shifted = shifted;
        }
        let starts = std.array_list.Managed(u32).init(allocator);
        errdefer starts.deinit();
        starts.appendNTimes(0, max_shifted + 2)?;
        for (k of keys) starts.items[@as(usize, k >> shift) + 1] += 1;
        let block: usize = 1;
        while (block < starts.items.len) : (block += 1) starts.items[block] += starts.items[block - 1];
        return Blocks{ shift: shift, starts: move starts };
    }

    static fn ofOffsets(allocator: std.mem.Allocator, offsets: []const u32): Blocks! {
        let last: usize = 0;
        for (off of offsets) {
            const v = @as(usize, off);
            if (v > last) last = v;
        }
        const denom: usize = if (offsets.len > 1) offsets.len else 1;
        const log_val: u32 = std.math.log2_int(usize, (last / denom) + 1) + 1;
        const clamped: u5 = if (log_val >= 31) 31 else @as(u5, @intCast(log_val));
        return Blocks.withShift(allocator, offsets, clamped);
    }

    /// The indices of the items in the block of `key`.
    fn around(key: u32): IndexRange {
        const block = @as(usize, key >> _.shift);
        if (block + 1 < _.starts.items.len) {
            return IndexRange{ start: @as(usize, _.starts.items[block]), end: @as(usize, _.starts.items[block + 1]) };
        }
        if (_.starts.items.len == 0) return IndexRange{ start: 0, end: 0 };
        const end_val = @as(usize, _.starts.items[_.starts.items.len - 1]);
        return IndexRange{ start: end_val, end: end_val };
    }

    /// The indices of the items at `offset` in a sorted slice of keys.
    fn atKeys(sorted_keys: []const u32, offset: u32): IndexRange {
        const rng = _.around(offset);
        let lo: usize = rng.start;
        let hi: usize = rng.end;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (sorted_keys[mid] < offset) { lo = mid + 1; } else { hi = mid; }
        }
        const first = lo;
        lo = first;
        hi = rng.end;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (sorted_keys[mid] == offset) { lo = mid + 1; } else { hi = mid; }
        }
        return IndexRange{ start: first, end: lo };
    }

    fn splitRanges(allocator: std.mem.Allocator): std.array_list.Managed(IndexRange)! {
        let out = std.array_list.Managed(IndexRange).init(allocator);
        errdefer out.deinit();
        if (_.starts.items.len >= 2) {
            let i: usize = 0;
            while (i + 1 < _.starts.items.len) : (i += 1) {
                const s = @as(usize, _.starts.items[i]);
                const e = @as(usize, _.starts.items[i + 1]);
                if (e > s) out.append(IndexRange{ start: s, end: e })?;
            }
        }
        return move out;
    }

    fn orderOf(allocator: std.mem.Allocator, keys: []const u32): std.array_list.Managed(u32)! {
        let free = std.array_list.Managed(u32).init(allocator);
        defer free.deinit();
        free.appendSlice(_.starts.items)?;
        let order = std.array_list.Managed(u32).init(allocator);
        errdefer order.deinit();
        order.appendNTimes(0, keys.len)?;
        let idx: usize = 0;
        while (idx < keys.len) : (idx += 1) {
            const bucket = @as(usize, keys[idx] >> _.shift);
            order.items[@as(usize, free.items[bucket])] = @as(u32, @intCast(idx));
            free.items[bucket] += 1;
        }
        if (_.starts.items.len >= 2) {
            let b: usize = 0;
            while (b + 1 < _.starts.items.len) : (b += 1) {
                const s = @as(usize, _.starts.items[b]);
                const e = @as(usize, _.starts.items[b + 1]);
                sortBlockIndices(order.items[s..e], keys);
            }
        }
        return move order;
    }
}

fn sortBlockIndices(block: []u32, keys: []const u32) {
    if (block.len <= 1) return;
    let is_sorted = true;
    let k: usize = 1;
    while (k < block.len) : (k += 1) {
        if (keys[@as(usize, block[k - 1])] > keys[@as(usize, block[k])]) { is_sorted = false; break; }
    }
    if (is_sorted) return;
    let i: usize = 1;
    while (i < block.len) : (i += 1) {
        const val = block[i];
        const key_val = keys[@as(usize, val)];
        let j: usize = i;
        while (j > 0 && keys[@as(usize, block[j - 1])] > key_val) : (j -= 1) block[j] = block[j - 1];
        block[j] = val;
    }
}

pub fn applyPermutationInPlace(comptime T: type, items: []T, order: []u32) {
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (order[i] == @as(u32, @intCast(i))) continue;
        let current = i;
        const saved = items[i];
        while (true) {
            const next = @as(usize, order[current]);
            order[current] = @as(u32, @intCast(current));
            if (next == i) { items[current] = saved; break; }
            items[current] = items[next];
            current = next;
        }
    }
}

/// Items with one offset stay in their order.
pub fn sortByOffset(comptime T: type, allocator: std.mem.Allocator, items: []T, offsets: []const u32): Blocks! {
    let blocks = Blocks.ofOffsets(allocator, offsets)?;
    errdefer blocks.~init();
    let order = blocks.orderOf(allocator, offsets)?;
    defer order.deinit();
    applyPermutationInPlace(T, items, order.items);
    return move blocks;
}

/// For ids, which have no large gaps. Each gets its own block.
pub fn sortById(comptime T: type, allocator: std.mem.Allocator, items: []T, ids: []const u32): Blocks! {
    let blocks = Blocks.withShift(allocator, ids, 0)?;
    errdefer blocks.~init();
    let order = blocks.orderOf(allocator, ids)?;
    defer order.deinit();
    applyPermutationInPlace(T, items, order.items);
    return move blocks;
}
