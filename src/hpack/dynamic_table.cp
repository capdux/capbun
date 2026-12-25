// Source: bun-v1.5.0 src/hpack/dynamic_table.rs | Eco: standalone
//! RFC 7541 §4.

import * as static_table from "./static_table.cp";

/// The initial value of `SETTINGS_HEADER_TABLE_SIZE` (RFC 9113 §6.5.2).
pub const DEFAULT_TABLE_SIZE: usize = 4096;

const ENTRY_OVERHEAD: usize = 32;
const MIN_SPARE_LEN: usize = 128;
const MIN_SPARE_ENTRIES: usize = 8;
/// In bytes of memory.
const NOT_WORTH_FREEING: usize = 1024;
/// glibc up to 2.39 copies more with `rep movsb`, which Zen 3 and 4 are slow at for some distances (BZ 30994).
const MAX_COPY_LEN: usize = 2048;

/// What a field counts for in the size of a table.
pub fn entrySize(name_len: usize, value_len: usize): usize {
    return name_len + value_len + ENTRY_OVERHEAD;
}

/// Owned growable byte buffer with deterministic RAII release (`~init()`).
pub struct ByteBuf {
    allocator: std.mem.Allocator,
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(allocator: std.mem.Allocator): ByteBuf {
        return ByteBuf{ allocator: allocator, ptr: undefined, len_val: 0, cap_val: 0 };
    }

    static fn withCapacity(allocator: std.mem.Allocator, initial_cap: usize): ByteBuf {
        let buf = ByteBuf.init(allocator);
        if (initial_cap > 0) buf.ensureCapacity(initial_cap);
        return move buf;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { _.allocator.free(_.ptr[0.._.cap_val]); }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }

    fn slice(): []const u8 {
        if (_.len_val == 0) return "";
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn sliceMut(*_): []u8 {
        if (_.len_val == 0) { let empty: [0]u8 = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn ensureCapacity(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val;
        while (new_cap < needed) {
            new_cap = if (new_cap < 1024) new_cap * 2 else new_cap + (new_cap / 2);
            if (new_cap < needed) new_cap = needed;
        }
        unsafe {
            if (_.cap_val == 0) {
                const mem = _.allocator.alloc(u8, new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            } else {
                const new_mem = _.allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = new_mem.ptr;
                _.cap_val = new_mem.len;
            }
        }
    }

    fn push(*_, byte: u8) {
        if (_.len_val == _.cap_val) _.ensureCapacity(_.len_val + 1);
        unsafe { _.ptr[_.len_val] = byte; }
        _.len_val += 1;
    }

    fn extendFromSlice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        const needed = _.len_val + bytes.len;
        if (needed > _.cap_val) _.ensureCapacity(needed);
        unsafe { @memcpy(_.ptr[_.len_val..needed], bytes); }
        _.len_val = needed;
    }

    fn resize(*_, new_len: usize, fill: u8) {
        if (new_len > _.len_val) {
            if (new_len > _.cap_val) _.ensureCapacity(new_len);
            unsafe { @memset(_.ptr[_.len_val..new_len], fill); }
        }
        _.len_val = new_len;
    }

    fn truncate(*_, new_len: usize) {
        if (new_len < _.len_val) _.len_val = new_len;
    }

    fn drainRange(*_, start: usize, end: usize) {
        if (start >= end || end > _.len_val) return;
        const tail_len = _.len_val - end;
        if (tail_len > 0) {
            unsafe { std.mem.copyForwards(u8, _.ptr[start .. start + tail_len], _.ptr[end.._.len_val]); }
        }
        _.len_val -= (end - start);
    }
}

/// Where the name and, right after it, the value of an entry are stored.
pub struct Place {
    start: u32,
    /// 0 if the name is not stored, but in the static table.
    name_len: u32,
    value_len: u32,
    /// Of an entry with this name, or 0.
    static_index: u8,

    fn name(): Name {
        if (_.static_index == 0) return Name{ stored: StoredName{ start: _.start, len: _.name_len } };
        return Name{ static: _.static_index };
    }

    fn storedLen(): usize { return usize(_.name_len) + usize(_.value_len); }
    fn size(): usize { return entrySize(static_table.name(_.static_index).len, _.storedLen()); }
}

pub struct StoredName { start: u32, len: u32 }

pub union(enum) Name {
    static: u8,
    /// The start and the length.
    stored: StoredName,
    fresh: []const u8,

    fn staticIndex(): u8 {
        switch (_) {
            .static index => return index,
            else => return 0,
        }
    }
}

pub struct Entry<T> { place: Place, links: T }

/// Power-of-two ring buffer deque of `Entry<T>` with deterministic RAII cleanup.
pub struct EntryDeque<T> {
    allocator: std.mem.Allocator,
    places: [*]Place! = undefined,
    links: [*]T! = undefined,
    head: usize = 0,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(allocator: std.mem.Allocator): EntryDeque<T> {
        return EntryDeque<T>{ allocator: allocator, places: undefined, links: undefined, head: 0, len_val: 0, cap_val: 0 };
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { _.allocator.free(_.places[0.._.cap_val]); _.allocator.free(_.links[0.._.cap_val]); }
            _.cap_val = 0;
            _.len_val = 0;
            _.head = 0;
        }
    }

    fn len(): usize { return _.len_val; }
    fn capacity(): usize { return _.cap_val; }

    fn get(age: usize): Entry<T>? {
        if (age >= _.len_val) return null;
        const idx = (_.head + age) & (_.cap_val - 1);
        return unsafe { Entry<T>{ place: _.places[idx], links: _.links[idx] } };
    }

    fn back(): Entry<T>? {
        if (_.len_val == 0) return null;
        return _.get(_.len_val - 1);
    }

    fn setPlaceStart(*_, age: usize, start: u32) {
        if (age >= _.len_val) return;
        const idx = (_.head + age) & (_.cap_val - 1);
        unsafe { _.places[idx].start = start; }
    }

    fn reallocLinear(*_, new_cap: usize) {
        unsafe {
            let new_places = _.allocator.alloc(Place, new_cap) catch @panic("OOM");
            let new_links = _.allocator.alloc(T, new_cap) catch @panic("OOM");
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                const src_idx = (_.head + i) & (_.cap_val - 1);
                new_places[i] = _.places[src_idx];
                new_links[i] = _.links[src_idx];
            }
            if (_.cap_val > 0) {
                _.allocator.free(_.places[0.._.cap_val]);
                _.allocator.free(_.links[0.._.cap_val]);
            }
            _.places = new_places.ptr;
            _.links = new_links.ptr;
            _.cap_val = new_cap;
            _.head = 0;
        }
    }

    fn pushFront(*_, item: Entry<T>) {
        if (_.len_val == _.cap_val) {
            _.reallocLinear(if (_.cap_val == 0) 4 else _.cap_val * 2);
        }
        _.head = (_.head -% 1) & (_.cap_val - 1);
        unsafe {
            _.places[_.head] = item.place;
            _.links[_.head] = item.links;
        }
        _.len_val += 1;
    }

    fn popBack(*_): Entry<T>? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        const idx = (_.head + _.len_val) & (_.cap_val - 1);
        return unsafe { Entry<T>{ place: _.places[idx], links: _.links[idx] } };
    }

    fn shrinkTo(*_, min_cap: usize) {
        if (_.cap_val == 0) return;
        const want = @max(_.len_val, min_cap);
        let target: usize = 4;
        while (target < want) target *= 2;
        if (target < _.cap_val) _.reallocLinear(target);
    }
}

pub struct DynamicTable<T> {
    allocator: std.mem.Allocator,
    /// The newest comes first.
    entries: EntryDeque<T>,
    /// A ring. An entry that does not fit in at the end leaves a gap there.
    storage_ptr: [*]u8! = undefined,
    storage_len: usize = 0,
    /// Where the newest entry ends.
    end: usize = 0,
    /// How many entries have entered since `end` was at the start.
    in_this_lap: usize = 0,
    size: usize = 0,
    max_size: usize = DEFAULT_TABLE_SIZE,

    static fn init(allocator: std.mem.Allocator): DynamicTable<T> {
        return DynamicTable<T>{
            allocator: allocator, entries: EntryDeque<T>.init(allocator),
            storage_ptr: undefined, storage_len: 0, end: 0, in_this_lap: 0, size: 0, max_size: DEFAULT_TABLE_SIZE,
        };
    }

    ~init() {
        if (_.storage_len > 0) {
            unsafe { _.allocator.free(_.storage_ptr[0.._.storage_len]); }
            _.storage_len = 0;
        }
        _.entries.~init();
    }

    fn maxSize(): usize { return _.max_size; }

    fn setMaxSize(*_, max_size: usize) {
        _.max_size = max_size;
        _.evictDownTo(max_size);
        if (_.holdsTooMuch()) {
            * = _.relocate(0, Name{ fresh: "" });
        }
    }

    /// The newest has age 0.
    fn get(age: usize): Entry<T>? { return _.entries.get(age); }

    fn storageSlice(start: u32, len: u32): []const u8 {
        const s = usize(start);
        const e = s + usize(len);
        if (e > _.storage_len) return "";
        return unsafe { _.storage_ptr[s..e] };
    }

    fn name(n: Name): []const u8 {
        switch (n) {
            .static index => return static_table.name(index),
            .stored s => return _.storageSlice(s.start, s.len),
            .fresh bytes => return bytes,
        }
    }

    fn value(place: Place): []const u8 {
        return _.storageSlice(place.start + place.name_len, place.value_len);
    }

    /// Returns `null` if the field is too large to enter. What that evicts stays in its place for now.
    fn insert(*_, name_in: Name, val: []const u8, links: T): Place? {
        let name_cur = name_in;
        const raw_name_len = _.name(name_cur).len;
        const ent_size = entrySize(raw_name_len, val.len);
        const target = if (_.max_size > ent_size) _.max_size - ent_size else 0;
        _.evictDownTo(target);
        if (ent_size > _.max_size) return null;
        _.size += ent_size;

        const static_idx = name_cur.staticIndex();
        const stored_name_len: usize = if (static_idx == 0) raw_name_len else 0;
        const total_len = stored_name_len + val.len;
        if (_.holdsTooMuch() || !_.findRoom(total_len)) {
            name_cur = _.relocate(total_len, name_cur);
        }
        const start = _.end;
        switch (name_cur) {
            .stored s => {
                const src_start = usize(s.start);
                const src_end = src_start + usize(s.len);
                std.debug.assert(!(start >= src_start + 1 && start < src_end));
                let at: usize = src_start;
                while (at < src_end) : (at += MAX_COPY_LEN) {
                    const piece_end = @min(src_end, at + MAX_COPY_LEN);
                    const piece_len = piece_end - at;
                    const dst_at = start + (at - src_start);
                    unsafe {
                        std.mem.copyForwards(u8, _.storage_ptr[dst_at .. dst_at + piece_len], _.storage_ptr[at..piece_end]);
                    }
                }
            },
            .fresh bytes => {
                if (stored_name_len > 0) {
                    unsafe { @memcpy(_.storage_ptr[start .. start + stored_name_len], bytes); }
                }
            },
            .static => {},
        }
        if (val.len > 0) {
            unsafe { @memcpy(_.storage_ptr[start + stored_name_len .. start + total_len], val); }
        }

        const place = Place{
            start: @intCast(start),
            name_len: @intCast(stored_name_len),
            value_len: @intCast(val.len),
            static_index: static_idx,
        };
        _.entries.pushFront(Entry<T>{ place: place, links: links });
        _.end += total_len;
        _.in_this_lap += 1;
        return place;
    }

    fn evictDownTo(*_, target_size: usize) {
        while (_.size > target_size) {
            if (oldest := _.entries.popBack()) {
                _.size -= oldest.place.size();
            } else break;
        }
    }

    /// Returns whether `len` bytes are free at `end`, which may go back to the start for that.
    fn findRoom(*_, len: usize): bool {
        let oldest: usize = _.storage_len;
        if (entry := _.entries.back()) oldest = usize(entry.place.start);
        if (_.in_this_lap < _.entries.len()) return oldest - _.end >= len;
        if (_.storage_len - _.end >= len) return true;
        _.end = 0;
        _.in_this_lap = 0;
        return oldest >= len;
    }

    /// Never right after `relocate`.
    fn holdsTooMuch(): bool {
        const entry_bytes = @sizeOf(Place) + @sizeOf(T);
        comptime { std.debug.assert(entry_bytes <= ENTRY_OVERHEAD); }
        const held = _.storage_len + _.entries.capacity() * entry_bytes;
        return held > 2 * _.size + NOT_WORTH_FREEING;
    }

    fn capacityFor(used: usize, len: usize): usize {
        const needed = used + len;
        // Moving that much is cheap. Beyond it, what is spare has to be in proportion to what moves.
        const limit: usize = if (_.max_size <= DEFAULT_TABLE_SIZE) DEFAULT_TABLE_SIZE else usize(std.math.maxInt(u32));
        return @min(limit, needed + @min(used, needed / 2) + MIN_SPARE_LEN);
    }

    /// Moves the entries to new storage that has at least `len` bytes for the next, and its name with them.
    fn relocate(*_, len: usize, name_in: Name): Name {
        let name_cur = name_in;
        let used: usize = 0;
        let i: usize = 0;
        while (i < _.entries.len()) : (i += 1) {
            if (e := _.entries.get(i)) used += e.place.storedLen();
        }
        const cap_n = _.capacityFor(used, len);
        let new_ptr: [*]u8! = undefined;
        if (cap_n > 0) {
            unsafe {
                const mem = _.allocator.alloc(u8, cap_n) catch @panic("OOM");
                new_ptr = mem.ptr;
            }
        }
        let cursor: usize = 0;
        let rev_i: usize = _.entries.len();
        while (rev_i > 0) {
            rev_i -= 1;
            if (e := _.entries.get(rev_i)) {
                const src = _.storageSlice(e.place.start, e.place.name_len + e.place.value_len);
                _.entries.setPlaceStart(rev_i, @intCast(cursor));
                let pos: usize = 0;
                while (pos < src.len) : (pos += MAX_COPY_LEN) {
                    const end_pos = @min(src.len, pos + MAX_COPY_LEN);
                    const chunk_len = end_pos - pos;
                    unsafe { @memcpy(new_ptr[cursor .. cursor + chunk_len], src[pos..end_pos]); }
                    cursor += chunk_len;
                }
            }
        }
        switch (name_cur) {
            .stored s => {
                const src = _.storageSlice(s.start, s.len);
                const new_start: u32 = @intCast(cursor);
                let pos: usize = 0;
                while (pos < src.len) : (pos += MAX_COPY_LEN) {
                    const end_pos = @min(src.len, pos + MAX_COPY_LEN);
                    const chunk_len = end_pos - pos;
                    unsafe { @memcpy(new_ptr[cursor .. cursor + chunk_len], src[pos..end_pos]); }
                    cursor += chunk_len;
                }
                name_cur = Name{ stored: StoredName{ start: new_start, len: s.len } };
            },
            else => {},
        }
        if (cursor < cap_n) unsafe { @memset(new_ptr[cursor..cap_n], 0); }
        if (_.storage_len > 0) unsafe { _.allocator.free(_.storage_ptr[0.._.storage_len]); }
        _.storage_ptr = new_ptr;
        _.storage_len = cap_n;
        _.end = used;
        _.in_this_lap = _.entries.len();
        _.entries.shrinkTo(2 * _.entries.len() + MIN_SPARE_ENTRIES);
        return name_cur;
    }
}
