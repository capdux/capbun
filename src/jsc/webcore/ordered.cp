// Source: bun-v1.5.0 src/jsc/webcore/ordered.rs | Eco: bun-only

//! Values in the order of their ids, each greater than those before.
//! Removing an item takes logarithmic time on average.

/// Where a walk is that can add and remove as it goes.
pub struct Cursor {
    ids_start: u64 = 0,
    ids_end: u64 = 0,
    /// Where the entry for `ids_start` is, unless the entries have moved.
    index: usize = 0,

    /// It does not get to what has this id or a greater one.
    static fn upTo(end: u64): Cursor {
        return Cursor{
            ids_start: 0,
            ids_end: end,
            index: 0,
        };
    }
}

/// Ordered map keyed by strictly increasing `u64` ids with inline small-buffer storage
/// and deterministic `~init()` heap cleanup when spilled.
pub fn Ordered(comptime T: type, comptime INLINE: usize): type {
    return struct {
        pub const Entry = struct {
            id: u64 = 0,
            value: T? = null,
        };

        pub const EntryRef = struct {
            id: u64,
            value: *const T,
        };

        pub const FEW: usize = 16;

        pub const Iter = struct {
            entries: []const Entry,
            pos: usize = 0,

            fn next(*_): EntryRef? {
                while (_.pos < _.entries.len) {
                    const idx = _.pos;
                    _.pos += 1;
                    if (_.entries[idx].value != null) {
                        return EntryRef{
                            id: _.entries[idx].id,
                            value: &_.entries[idx].value.?,
                        };
                    }
                }
                return null;
            }
        };

        inline_buf: [INLINE]Entry = undefined,
        heap_ptr: ([*]Entry!)? = null,
        heap_cap: usize = 0,
        slot_len: usize = 0,
        count: usize = 0,

        static fn init(): @This() {
            return @This(){
                inline_buf: undefined,
                heap_ptr: null,
                heap_cap: 0,
                slot_len: 0,
                count: 0,
            };
        }

        fn spilled(): bool {
            return _.heap_ptr != null;
        }

        fn capacity(): usize {
            if (_.heap_ptr != null) return _.heap_cap;
            return INLINE;
        }

        fn entriesSlice(): []const Entry {
            if (p := _.heap_ptr) {
                return unsafe { p[0.._.slot_len] };
            }
            return _.inline_buf[0.._.slot_len];
        }

        fn entriesSliceMut(*_): []Entry {
            if (p := _.heap_ptr) {
                return unsafe { p[0.._.slot_len] };
            }
            return _.inline_buf[0.._.slot_len];
        }

        fn len(): usize {
            return _.count;
        }

        fn isEmpty(): bool {
            return _.count == 0;
        }

        fn bytesOnHeap(): usize {
            if (_.heap_ptr != null) {
                return _.heap_cap * @sizeOf(Entry);
            }
            return 0;
        }

        fn reallocate(*_, new_cap: usize)! {
            const target_cap = if (new_cap > _.slot_len) new_cap else _.slot_len;
            const new_slice = unsafe { std.heap.c_allocator.alloc(Entry, target_cap)? };
            const cur = _.entriesSlice();
            let i: usize = 0;
            while (i < cur.len) : (i += 1) {
                new_slice[i] = cur[i];
            }
            if (old_ptr := _.heap_ptr) {
                unsafe { std.heap.c_allocator.free(old_ptr[0.._.heap_cap]); }
            }
            _.heap_ptr = new_slice.ptr;
            _.heap_cap = target_cap;
        }

        fn push(*_, id: u64, value: T)! {
            const cur = _.entriesSlice();
            if (cur.len > 0) {
                std.debug.assert(cur[cur.len - 1].id < id);
            }
            if (_.slot_len == _.capacity()) {
                const grown = if (_.capacity() == 0) FEW else _.capacity() * 2;
                _.reallocate(grown)?;
            }
            if (p := _.heap_ptr) {
                unsafe {
                    p[_.slot_len] = Entry{ id: id, value: value };
                }
            } else {
                _.inline_buf[_.slot_len] = Entry{ id: id, value: value };
            }
            _.slot_len += 1;
            _.count += 1;
        }

        fn last(): (*const T)? {
            const cur = _.entriesSlice();
            if (cur.len == 0) return null;
            const tail = &cur[cur.len - 1];
            if (tail.value != null) {
                return &tail.value.?;
            }
            return null;
        }

        fn iter(): Iter {
            return Iter{
                entries: _.entriesSlice(),
                pos: 0,
            };
        }

        fn position(id: u64): usize? {
            const cur = _.entriesSlice();
            if (cur.len == 0) return null;
            const first = cur[0].id;
            const last_id = cur[cur.len - 1].id;
            if (id < first || id > last_id) return null;

            // No more entries than ids are between it and either end.
            const dist_end: usize = @intCast(last_id - id);
            const start = (cur.len - 1) -| dist_end;
            const dist_start: usize = @intCast(id - first);
            const end_candidate = dist_start +| 1;
            const end = if (cur.len < end_candidate) cur.len else end_candidate;

            let lo = start;
            let hi = end;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const mid_id = cur[mid].id;
                if (mid_id < id) {
                    lo = mid + 1;
                } else if (mid_id > id) {
                    hi = mid;
                } else {
                    return mid;
                }
            }
            return null;
        }

        fn getMut(*_, id: u64): (*T)? {
            const idx = _.position(id) ?? return null;
            const cur = _.entriesSliceMut();
            if (cur[idx].value != null) {
                return &cur[idx].value.?;
            }
            return null;
        }

        fn remove(*_, id: u64): T? {
            const removed = _.position(id) ?? return null;
            const cur = _.entriesSliceMut();
            const val = cur[removed].value ?? return null;
            cur[removed].value = null;
            _.count -= 1;

            while (_.slot_len > 0 && cur[_.slot_len - 1].value == null) {
                _.slot_len -= 1;
            }
            if (_.slot_len > 2 * _.count) {
                let write_idx: usize = 0;
                let read_idx: usize = 0;
                while (read_idx < _.slot_len) : (read_idx += 1) {
                    if (cur[read_idx].value != null) {
                        if (write_idx != read_idx) {
                            cur[write_idx] = cur[read_idx];
                        }
                        write_idx += 1;
                    }
                }
                _.slot_len = write_idx;
            }
            const used = if (_.slot_len > FEW) _.slot_len else FEW;
            if (_.heap_ptr != null && _.heap_cap > 8 * used) {
                _.reallocate(2 * used) catch {};
            }
            return val;
        }

        fn partitionPoint(target_id: u64): usize {
            const cur = _.entriesSlice();
            let lo: usize = 0;
            let hi: usize = cur.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                if (cur[mid].id < target_id) {
                    lo = mid + 1;
                } else {
                    hi = mid;
                }
            }
            return lo;
        }

        fn next(cursor: *Cursor): EntryRef? {
            const cur = _.entriesSlice();
            if (cursor.index > 0) {
                const before = cursor.index - 1;
                if (before >= cur.len || cur[before].id + 1 != cursor.ids_start) {
                    cursor.index = _.partitionPoint(cursor.ids_start);
                }
            }
            while (cursor.index < cur.len) {
                const idx = cursor.index;
                const entry_id = cur[idx].id;
                if (entry_id >= cursor.ids_end) {
                    return null;
                }
                cursor.index += 1;
                cursor.ids_start = entry_id + 1;
                if (cur[idx].value != null) {
                    return EntryRef{
                        id: entry_id,
                        value: &cur[idx].value.?,
                    };
                }
            }
            return null;
        }

        ~init() {
            if (p := _.heap_ptr) {
                unsafe { std.heap.c_allocator.free(p[0.._.heap_cap]); }
                _.heap_ptr = null;
                _.heap_cap = 0;
            }
            _.slot_len = 0;
            _.count = 0;
        }
    };
}
