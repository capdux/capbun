// Source: bun-v1.5.0 src/collections/id.rs
//! Tables that take one type of index.
//!
//! Migrated from `bun-ref/src/collections/id.rs`:
//! - Strong typed `u32` IDs (`DefineId`) and sentinel optional IDs (`DefineOptionalId`)
//! - Borrowed table views (`IdSlice`, `IdSliceMut`) with read-only (`_`) vs exclusive mutable (`*_`) separation
//! - Owned growable table (`IdList`, avoiding CP builtin `Vec<T>` collision) with deterministic RAII `~init()`
//! - Typed bitset (`IdSet`) backed by `DynamicBitSet` with deterministic RAII `~init()`

import std from "std";
import bun from "bun";
import * as bit_set from "./bit_set.cp";

const DynamicBitSet = bit_set.DynamicBitSet;
const BitRange = bit_set.Range;

/// Half-open index range of typed IDs `[start, end)`.
pub fn IdRange(comptime I: type): type {
    return struct {
        start: usize,
        end: usize,

        static fn init(start: usize, end: usize): @This() {
            // An end that is known to fit lets the compiler index with the counter itself.
            return @This(){ start: start, end: I.fromIndex(end).index() };
        }

        fn len(): usize { return if (_.end > _.start) _.end - _.start else 0; }
        fn isEmpty(): bool { return _.start >= _.end; }
        fn clone(): @This() { return @This(){ start: _.start, end: _.end }; }

        fn next(*_): I? {
            if (_.start >= _.end) return null;
            const idx = _.start;
            _.start += 1;
            return I.fromIndex(idx);
        }

        fn nextBack(*_): I? {
            if (_.start >= _.end) return null;
            _.end -= 1;
            return I.fromIndex(_.end);
        }
    };
}

/// Declares a `u32` that is an `Id` (mirrors Rust `define_id!`).
/// It has the layout, order and hash of the underlying `u32`.
pub fn DefineId(comptime Tag: type): type {
    return struct {
        raw_value: u32 = 0,

        static const TagType = Tag;

        static fn init(number: u32): @This() { return @This(){ raw_value: number }; }
        static fn default(): @This() { return @This(){ raw_value: 0 }; }
        fn get(): u32 { return _.raw_value; }
        static fn fromIndex(idx: usize): @This() { return @This(){ raw_value: @intCast(idx) }; }
        fn index(): usize { return _.raw_value as usize; }

        /// `MaybeId` contract: returns the index of this ID.
        fn indexOrPastEnd(): usize { return _.raw_value as usize; }

        static fn range(start: usize, end: usize): IdRange(@This()) {
            return IdRange(@This()).init(start, end);
        }

        /// For `==` and `startsWith`, which the standard library only makes a `memcmp` for integers.
        static fn numbers(ids: []const @This()): []const u32 {
            if (ids.len == 0) {
                let empty: [0]u32 = undefined;
                return empty[0..0];
            }
            const ptr: [*]const u32! = unsafe { @ptrCast(ids.ptr) };
            return unsafe { ptr[0..ids.len] };
        }

        /// `ids.contains(self)`, vectorized over the underlying `u32` representation.
        fn isIn(comptime T: type, ids: []const T): bool {
            comptime { std.debug.assert(@sizeOf(T) == @sizeOf(u32)); }
            if (ids.len == 0) return false;
            const ptr: [*]const u32! = unsafe { @ptrCast(ids.ptr) };
            const raw_slice = unsafe { ptr[0..ids.len] };
            return std.mem.indexOfScalar(u32, raw_slice, _.raw_value) != null;
        }

        fn identityHash(): u64 { return _.raw_value as u64; }
        fn eql(other: @This()): bool { return _.raw_value == other.raw_value; }
        fn order(other: @This()): std.math.Order { return std.math.order(_.raw_value, other.raw_value); }
        fn sortKey(): u32 { return _.raw_value; }
        static fn fromSortKey(number: u32): @This() { return @This(){ raw_value: number }; }

        fn format(writer: auto): ! {
            writer.print("{d}", .{ _.raw_value })?;
        }
    };
}

/// Declares an `Option` of a `DefineId` type that is as small as the id (`u32::MAX` sentinel),
/// for compact tables and files (mirrors Rust `define_optional_id!`).
pub fn DefineOptionalId(comptime I: type): type {
    return struct {
        raw_value: u32 = std.math.maxInt(u32),

        static const NONE: @This() = @This(){ raw_value: std.math.maxInt(u32) };

        static fn default(): @This() { return NONE; }
        static fn some(id: I): @This() { return @This(){ raw_value: id.get() }; }
        static fn fromOptional(id: I?): @This() { return if (v := id) some(v) else NONE; }

        fn get(): I? {
            if (_.raw_value == std.math.maxInt(u32)) return null;
            return I.init(_.raw_value);
        }

        fn isSome(): bool { return _.raw_value != std.math.maxInt(u32); }
        fn isNone(): bool { return _.raw_value == std.math.maxInt(u32); }

        /// The id, if it names a row of `table`, with one comparison.
        fn within(comptime T: type, table: IdSlice(I, T)): I? {
            const candidate = I.init(_.raw_value);
            return if (table.has(candidate)) candidate else null;
        }

        /// The id, if `set` has a bit for it, with one comparison.
        fn withinSet(set: IdSet(I)): I? {
            const candidate = I.init(_.raw_value);
            return if (candidate.index() < set.bitLength()) candidate else null;
        }

        /// `MaybeId` contract: `NONE` returns `u32::MAX`, which is past the end of any table.
        fn indexOrPastEnd(): usize { return _.raw_value as usize; }
        fn eql(other: @This()): bool { return _.raw_value == other.raw_value; }
        fn eqlId(id: I): bool { return _.raw_value == id.get(); }
        fn order(other: @This()): std.math.Order { return std.math.order(_.raw_value, other.raw_value); }

        fn format(writer: auto): ! {
            if (v := _.get()) {
                writer.print("Some({d})", .{ v.get() })?;
            } else {
                writer.writeAll("None")?;
            }
        }
    };
}

/// Enumerated entry returned by `IdSlice.iterEnumerated`.
pub fn EnumeratedRow(comptime I: type, comptime T: type): type {
    return struct { id: I, row: *const T! };
}

/// Mutable enumerated entry returned by `IdSliceMut.iterEnumeratedMut`.
pub fn EnumeratedRowMut(comptime I: type, comptime T: type): type {
    return struct { id: I, row: *T! };
}

/// Double-ended enumerated iterator over an `IdSlice`.
pub fn EnumeratedIter(comptime I: type, comptime T: type): type {
    return struct {
        rows: []const T,
        front: usize,
        back: usize,

        static fn init(rows: []const T, start: usize): @This() {
            return @This(){ rows: rows, front: @min(start, rows.len), back: rows.len };
        }

        fn len(): usize { return if (_.back > _.front) _.back - _.front else 0; }
        fn clone(): @This() { return @This(){ rows: _.rows, front: _.front, back: _.back }; }

        fn next(*_): EnumeratedRow(I, T)? {
            if (_.front >= _.back) return null;
            const idx = _.front;
            _.front += 1;
            return EnumeratedRow(I, T){ id: I.fromIndex(idx), row: &_.rows[idx] };
        }

        fn nextBack(*_): EnumeratedRow(I, T)? {
            if (_.front >= _.back) return null;
            _.back -= 1;
            return EnumeratedRow(I, T){ id: I.fromIndex(_.back), row: &_.rows[_.back] };
        }
    };
}

/// Double-ended mutable enumerated iterator over an `IdSliceMut`.
pub fn EnumeratedIterMut(comptime I: type, comptime T: type): type {
    return struct {
        rows: []T,
        front: usize,
        back: usize,

        static fn init(rows: []T): @This() {
            return @This(){ rows: rows, front: 0, back: rows.len };
        }

        fn len(): usize { return if (_.back > _.front) _.back - _.front else 0; }

        fn next(*_): EnumeratedRowMut(I, T)? {
            if (_.front >= _.back) return null;
            const idx = _.front;
            _.front += 1;
            return EnumeratedRowMut(I, T){ id: I.fromIndex(idx), row: &_.rows[idx] };
        }

        fn nextBack(*_): EnumeratedRowMut(I, T)? {
            if (_.front >= _.back) return null;
            _.back -= 1;
            return EnumeratedRowMut(I, T){ id: I.fromIndex(_.back), row: &_.rows[_.back] };
        }
    };
}

/// Read-only borrowed table indexed by `I` (mirrors Rust `&IdSlice<I, T>`).
pub fn IdSlice(comptime I: type, comptime T: type): type {
    return struct {
        rows: []const T,

        static fn init(rows: []const T): @This() { return @This(){ rows: rows }; }

        static fn default(): @This() {
            let empty: [0]T = undefined;
            return @This(){ rows: empty[0..0] };
        }

        fn raw(): []const T { return _.rows; }
        fn len(): usize { return _.rows.len; }
        fn isEmpty(): bool { return _.rows.len == 0; }

        /// Accepts either `I` or `DefineOptionalId(I)` via `indexOrPastEnd()`.
        fn get(id: auto): (*const T!)? {
            const idx = id.indexOrPastEnd();
            return if (idx < _.rows.len) &_.rows[idx] else null;
        }

        /// Direct indexed access (panics on out-of-bounds, mirrors `Index<I>`).
        fn at(id: I): *const T! { return &_.rows[id.index()]; }
        /// Whether `id` names a row.
        fn has(id: I): bool { return id.index() < _.rows.len; }
        /// The id that the next row gets.
        fn nextId(): I { return I.fromIndex(_.rows.len); }
        fn ids(): IdRange(I) { return IdRange(I).init(0, _.nextId().index()); }
        fn iterEnumerated(): EnumeratedIter(I, T) { return EnumeratedIter(I, T).init(_.rows, 0); }

        /// Jumps directly to `first` without walking skipped rows.
        fn iterEnumeratedFrom(first: I): EnumeratedIter(I, T) {
            return EnumeratedIter(I, T).init(_.rows, first.index());
        }

        /// The id of the first row that `predicate` accepts.
        fn findId(ctx: auto, comptime predicate: anytype): I? {
            let idx: usize = 0;
            while (idx < _.rows.len) : (idx += 1) {
                if (predicate(ctx, &_.rows[idx])) return I.fromIndex(idx);
            }
            return null;
        }
    };
}

/// Exclusive mutable borrowed table indexed by `I` (mirrors Rust `&mut IdSlice<I, T>`).
pub fn IdSliceMut(comptime I: type, comptime T: type): type {
    return struct {
        rows: []T,

        static fn init(rows: []T): @This() { return @This(){ rows: rows }; }
        fn asConst(): IdSlice(I, T) { return IdSlice(I, T).init(_.rows); }
        fn raw(): []const T { return _.rows; }
        fn rawMut(*_): []T { return _.rows; }
        fn len(): usize { return _.rows.len; }
        fn isEmpty(): bool { return _.rows.len == 0; }

        fn get(id: auto): (*const T!)? {
            const idx = id.indexOrPastEnd();
            return if (idx < _.rows.len) &_.rows[idx] else null;
        }

        fn getMut(*_, id: auto): (*T!)? {
            const idx = id.indexOrPastEnd();
            return if (idx < _.rows.len) &_.rows[idx] else null;
        }

        fn at(id: I): *const T! { return &_.rows[id.index()]; }
        fn atMut(*_, id: I): *T! { return &_.rows[id.index()]; }
        fn has(id: I): bool { return id.index() < _.rows.len; }
        fn nextId(): I { return I.fromIndex(_.rows.len); }
        fn ids(): IdRange(I) { return IdRange(I).init(0, _.nextId().index()); }
        fn iterEnumerated(): EnumeratedIter(I, T) { return EnumeratedIter(I, T).init(_.rows, 0); }
        fn iterEnumeratedMut(*_): EnumeratedIterMut(I, T) { return EnumeratedIterMut(I, T).init(_.rows); }
    };
}

/// Owned growable table indexed by `I` (mirrors Rust `IdVec<I, T>`).
///
/// Ownership & borrowing contract:
/// - Owns its backing heap buffer; deterministic RAII `~init()` frees the buffer automatically.
/// - Read-only access borrows `_`; mutations require exclusive `*_`.
/// - `intoOwnedSlice(move _)` transfers ownership of the backing buffer to the caller.
pub fn IdList(comptime I: type, comptime T: type): type {
    return struct {
        ptr: ([*]T!)?,
        len_val: usize,
        cap_val: usize,

        static fn init(): @This() { return @This(){ ptr: null, len_val: 0, cap_val: 0 }; }
        static fn default(): @This() { return @This().init(); }

        static fn withCapacity(cap: usize): @This() {
            let list = @This().init();
            list.reserveExact(cap);
            return move list;
        }

        static fn fromElem(row: T, count: usize): @This() {
            let list = @This().withCapacity(count);
            let i: usize = 0;
            while (i < count) : (i += 1) {
                list.push(row);
            }
            return move list;
        }

        static fn fromSlice(items: []const T): @This() {
            let list = @This().withCapacity(items.len);
            if (items.len > 0) {
                if (p := list.ptr) {
                    unsafe { @memcpy(p[0..items.len], items); }
                    list.len_val = items.len;
                }
            }
            return move list;
        }

        fn len(): usize { return _.len_val; }
        fn isEmpty(): bool { return _.len_val == 0; }
        fn capacity(): usize { return _.cap_val; }

        fn raw(): []const T {
            if (p := _.ptr) return unsafe { p[0.._.len_val] };
            let empty: [0]T = undefined;
            return empty[0..0];
        }

        fn rawMut(*_): []T {
            if (p := _.ptr) return unsafe { p[0.._.len_val] };
            let empty: [0]T = undefined;
            return empty[0..0];
        }

        fn asSlice(): IdSlice(I, T) { return IdSlice(I, T).init(_.raw()); }
        fn asMutSlice(*_): IdSliceMut(I, T) { return IdSliceMut(I, T).init(_.rawMut()); }
        fn get(id: auto): (*const T!)? { return _.asSlice().get(id); }

        fn getMut(*_, id: auto): (*T!)? {
            let view = _.asMutSlice();
            return view.getMut(id);
        }

        fn at(id: I): *const T! { return _.asSlice().at(id); }

        fn atMut(*_, id: I): *T! {
            let view = _.asMutSlice();
            return view.atMut(id);
        }

        fn has(id: I): bool { return id.index() < _.len_val; }
        fn nextId(): I { return I.fromIndex(_.len_val); }
        fn ids(): IdRange(I) { return IdRange(I).init(0, _.nextId().index()); }
        fn iterEnumerated(): EnumeratedIter(I, T) { return EnumeratedIter(I, T).init(_.raw(), 0); }
        fn iterEnumeratedMut(*_): EnumeratedIterMut(I, T) { return EnumeratedIterMut(I, T).init(_.rawMut()); }
        fn findId(ctx: auto, comptime predicate: anytype): I? { return _.asSlice().findId(ctx, predicate); }

        fn growTo(*_, new_cap: usize) {
            if (new_cap <= _.cap_val) return;
            const buf = unsafe { bun.handleOom(bun.default_allocator.alloc(T, new_cap)) };
            if (old_p := _.ptr) {
                if (_.len_val > 0) unsafe { @memcpy(buf[0.._.len_val], old_p[0.._.len_val]); }
                if (_.cap_val > 0) unsafe { bun.default_allocator.free(old_p[0.._.cap_val]); }
            }
            _.ptr = buf.ptr;
            _.cap_val = buf.len;
        }

        fn reserve(*_, additional: usize) {
            const needed = _.len_val + additional;
            if (needed <= _.cap_val) return;
            let new_cap = if (_.cap_val == 0) @as(usize, 8) else _.cap_val * 2;
            while (new_cap < needed) new_cap = new_cap * 2;
            _.growTo(new_cap);
        }

        fn reserveExact(*_, additional: usize) {
            const needed = _.len_val + additional;
            if (needed <= _.cap_val) return;
            _.growTo(needed);
        }

        fn push(*_, row: T) {
            _.reserve(1);
            if (_.ptr != null) {
                let p = _.ptr.?;
                unsafe { p[_.len_val] = row; }
                _.len_val += 1;
            }
        }

        fn extendFromFn(*_, count: usize, ctx: auto, comptime make_row: anytype) {
            _.reserve(count);
            let i: usize = 0;
            while (i < count) : (i += 1) {
                _.push(make_row(ctx, i));
            }
        }

        /// Moves all rows out of `other` into `_`, leaving `other` empty.
        fn append(*_, other: *@This()) {
            if (other.len_val == 0) return;
            _.reserve(other.len_val);
            if (dst := _.ptr) {
                if (src := other.ptr) {
                    unsafe { @memcpy(dst[_.len_val.._.len_val + other.len_val], src[0..other.len_val]); }
                    _.len_val += other.len_val;
                    other.len_val = 0;
                }
            }
        }

        fn resize(*_, new_len: usize, row: T) {
            if (new_len > _.len_val) {
                const add = new_len - _.len_val;
                _.reserve(add);
                let i: usize = 0;
                while (i < add) : (i += 1) _.push(row);
            } else {
                _.len_val = new_len;
            }
        }

        fn truncate(*_, new_len: usize) { _.len_val = @min(_.len_val, new_len); }

        /// Splits off `[at_idx..len]` into a new owned `IdList`, retaining `[0..at_idx]`.
        fn splitOff(*_, at_idx: usize): @This() {
            std.debug.assert(at_idx <= _.len_val);
            const tail_len = _.len_val - at_idx;
            let tail = @This().withCapacity(tail_len);
            if (tail_len > 0) {
                if (src := _.ptr) {
                    if (dst := tail.ptr) {
                        unsafe { @memcpy(dst[0..tail_len], src[at_idx.._.len_val]); }
                        tail.len_val = tail_len;
                    }
                }
            }
            _.len_val = at_idx;
            return move tail;
        }

        fn clear(*_) { _.len_val = 0; }
        fn clone(): @This() { return @This().fromSlice(_.raw()); }

        /// Consumes `_` and transfers the backing slice ownership to the caller.
        fn intoOwnedSlice(move _): []T {
            if (p := _.ptr) return unsafe { p[0.._.len_val] };
            let empty: [0]T = undefined;
            return empty[0..0];
        }

        /// Deterministic RAII destructor (mirrors Rust `Drop for Vec<T>`).
        ~init() {
            if (p := _.ptr) {
                if (_.cap_val > 0) unsafe { bun.default_allocator.free(p[0.._.cap_val]); }
                _.ptr = null;
                _.len_val = 0;
                _.cap_val = 0;
            }
        }
    };
}

/// Iterator over set IDs in an `IdSet`, lowest first.
pub fn IdSetIter(comptime I: type): type {
    return struct {
        inner: DynamicBitSet.Iterator(.{ .kind = .set, .direction = .forward }),

        fn next(*_): I? {
            if (idx := _.inner.next()) return I.fromIndex(idx);
            return null;
        }
    };
}

/// One bit for each row (mirrors Rust `IdSet<I>`).
///
/// Ownership & borrowing contract:
/// - Owns its `DynamicBitSet`; deterministic RAII `~init()` releases the underlying bit buffer.
/// - Read-only queries borrow `_`; mutations require exclusive `*_`.
pub fn IdSet(comptime I: type): type {
    return struct {
        bits: DynamicBitSet,

        static fn default(): @This() {
            return @This(){ bits: DynamicBitSet{ allocator: bun.default_allocator } };
        }

        static fn fromBitSet(move bits: DynamicBitSet): @This() {
            return @This(){ bits: move bits };
        }

        static fn initEmpty(len: usize): @This()! {
            const bits = DynamicBitSet.initEmpty(bun.default_allocator, len)?;
            return @This(){ bits: bits };
        }

        fn clone(): @This()! {
            const cloned = _.bits.clone(bun.default_allocator)?;
            return @This(){ bits: cloned };
        }

        fn resize(*_, new_len: usize, fill: bool): ! { _.bits.resize(new_len, fill)?; }
        fn raw(): *const DynamicBitSet! { return &_.bits; }
        fn bitLength(): usize { return _.bits.capacity(); }
        fn count(): usize { return _.bits.count(); }
        fn isSet(id: I): bool { return _.bits.isSet(id.index()); }

        fn isSetAllowOutOfBound(id: auto, out_of_bounds: bool): bool {
            const idx = id.indexOrPastEnd();
            return if (idx >= _.bits.capacity()) out_of_bounds else _.bits.isSet(idx);
        }

        fn set(*_, id: I) { _.bits.set(id.index()); }
        fn unset(*_, id: I) { _.bits.unset(id.index()); }

        fn setAll(*_, value: bool) {
            const len = _.bits.capacity();
            if (len > 0) _.bits.setRangeValue(BitRange{ start: 0, end: len }, value);
        }

        fn toggleAll(*_) { _.bits.toggleAll(); }
        fn eql(other: @This()): bool { return _.bits.eql(other.bits); }
        fn subsetOf(other: @This()): bool { return _.bits.unmanaged.subsetOf(other.bits.unmanaged); }

        fn copyFrom(*_, other: @This()) {
            const len = @min(_.bits.capacity(), other.bits.capacity());
            let i: usize = 0;
            while (i < len) : (i += 1) _.bits.setValue(i, other.bits.isSet(i));
        }

        fn setRangeValue(*_, start: I, end: I, value: bool) {
            _.bits.setRangeValue(BitRange{ start: start.index(), end: end.index() }, value);
        }

        fn setUnion(*_, other: @This()) { _.bits.setUnion(other.bits); }
        fn setIntersection(*_, other: @This()) { _.bits.setIntersection(other.bits); }

        fn setExclude(*_, other: @This()) {
            let it = other.bits.iterator(.{ .kind = .set, .direction = .forward });
            const limit = _.bits.capacity();
            while (idx := it.next()) {
                if (idx < limit) _.bits.unset(idx);
            }
        }

        /// The ids that are set, lowest first.
        fn iter(): IdSetIter(I) {
            return IdSetIter(I){ inner: _.bits.iterator(.{ .kind = .set, .direction = .forward }) };
        }

        /// Deterministic RAII destructor releasing the underlying `DynamicBitSet`.
        ~init() { _.bits.deinit(); }
    };
}
