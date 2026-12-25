// Source: bun-v1.5.0 src/sort/shared.rs | Eco: standalone
//! The sorts of slices, compiled once via `index_sort`.

import index_sort from "./index_sort.cp";

pub type Ordering = index_sort.Ordering;

/// Slice sorting facade delegating to shared non-generic index sorts.
pub struct SharedSort {
    /// Stable ascending sort through `index_sort.sortSlice`.
    @inline static fn sharedSort(comptime T: type, items: []T) {
        index_sort.sortSlice(T, items);
    }

    /// Stable sort with custom comparator through `index_sort.sortSliceBy`.
    @inline static fn sharedSortBy(comptime T: type, comptime Ctx: type, items: []T, ctx: Ctx, comptime compare: fn (Ctx, T, T): Ordering) {
        index_sort.sortSliceBy(T, Ctx, items, ctx, compare);
    }

    /// As `sharedSortBy`, but sorts short lists (<= 20 elements) inline without indirect calls.
    @inline static fn sortShortBy(comptime T: type, comptime Ctx: type, items: []T, ctx: Ctx, comptime compare: fn (Ctx, T, T): Ordering) {
        if (items.len > 20) {
            index_sort.sortSliceBy(T, Ctx, items, ctx, compare);
            return;
        }
        if (items.len < 2) return;
        let descents: usize = 0;
        while (descents + 1 < items.len && compare(ctx, items[descents + 1], items[descents]) == .lt) {
            descents += 1;
        }
        if (descents > 0) {
            index_sort.reverseSlice(T, items[0..(descents + 1)]);
        }
        let end: usize = @max(descents, 1) + 1;
        while (end < items.len) : (end += 1) {
            let at: usize = end;
            while (at > 0 && compare(ctx, items[at], items[at - 1]) == .lt) {
                std.mem.swap(T, &items[at - 1], &items[at]);
                at -= 1;
            }
        }
    }

    /// For a comparison that isn't a total order, matching Go's `slices.SortStableFunc`.
    @inline static fn sharedSortByAsGo(comptime T: type, comptime Ctx: type, items: []T, ctx: Ctx, comptime compare: fn (Ctx, T, T): Ordering) {
        index_sort.goStableSortSliceBy(T, Ctx, items, ctx, compare);
    }

    /// Stable sort by key through `index_sort.sortSliceByKey`.
    @inline static fn sharedSortByKey(comptime T: type, comptime K: type, comptime Ctx: type, items: []T, ctx: Ctx, comptime key: fn (Ctx, T): K) {
        index_sort.sortSliceByKey(T, K, Ctx, items, ctx, key);
    }

    /// Calls `key` once for each element and sorts stably.
    @inline static fn sharedSortByCachedKey(comptime T: type, comptime K: type, comptime Ctx: type, items: []T, ctx: Ctx, comptime key: fn (Ctx, T): K) {
        index_sort.sortSliceByCachedKey(T, K, Ctx, items, ctx, key);
    }

    /// Unstable ascending sort through `index_sort.sortSliceUnstable`.
    @inline static fn sharedSortUnstable(comptime T: type, items: []T) {
        index_sort.sortSliceUnstable(T, items);
    }

    /// Unstable sort with custom comparator through `index_sort.sortSliceUnstableBy`.
    @inline static fn sharedSortUnstableBy(comptime T: type, comptime Ctx: type, items: []T, ctx: Ctx, comptime compare: fn (Ctx, T, T): Ordering) {
        index_sort.sortSliceUnstableBy(T, Ctx, items, ctx, compare);
    }

    /// Unstable sort by key through `index_sort.sortSliceUnstableByKey`.
    @inline static fn sharedSortUnstableByKey(comptime T: type, comptime K: type, comptime Ctx: type, items: []T, ctx: Ctx, comptime key: fn (Ctx, T): K) {
        index_sort.sortSliceUnstableByKey(T, K, Ctx, items, ctx, key);
    }
}
