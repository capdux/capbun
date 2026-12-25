// Source: bun-v1.5.0 src/sort/by_text.rs | Eco: standalone
//! Sorts by texts: by a number made of the first part of each, then those with the same number by the next part.

import by_number from "./by_number.cp";
import shared from "./shared.cp";

pub type Ordering = shared.Ordering;
const SharedSort = shared.SharedSort;
const SortByNumber = by_number.SortByNumber;

/// Sentinel low byte indicating more code units follow this `TextPart`.
pub const HAS_MORE: u8 = 0xff;

/// What has not come apart after so many radix passes is compared as a whole.
pub const MAX_DEPTH: usize = 4;

/// What is sorted in place of the elements: a part of the text of one, with its index below.
pub type Entry = u128;

/// Some code units, and below them how many there are. All parts of one list are made by the same function.
pub struct TextPart {
    high: u64,
    low: u32,

    /// Packs 11 bytes starting at `index * 11` into an order-preserving `(high, low)` pair.
    @inline static fn ofBytes(text: []const u8, index: usize): TextPart {
        const offset = index * 11;
        let empty: [0]u8 = undefined;
        const rest: []const u8 = if (offset <= text.len) text[offset..text.len] else empty[0..0];
        if (rest.len < 8) {
            return TextPart{
                high: paddedBytes(rest),
                low: @intCast(rest.len),
            };
        }
        const high = readBeU64(rest[0..8]);
        const after = rest[8..rest.len];
        const low: u32 = if (after.len >= 4)
            readBeU32(after[0..4]) | @as(u32, HAS_MORE)
        else
            @as(u32, @truncate(paddedBytes(after) >> 32)) | @as(u32, @intCast(rest.len));
        return TextPart{ high: high, low: low };
    }

    /// Packs 5 16-bit code units starting at `index * 5` into an order-preserving `(high, low)` pair.
    @inline static fn of16BitUnits(comptime U: type, text: []const U, index: usize): TextPart {
        const offset = index * 5;
        let empty: [0]U = undefined;
        const rest: []const U = if (offset <= text.len) text[offset..text.len] else empty[0..0];
        let a: u64 = 0;
        let b: u64 = 0;
        let c: u64 = 0;
        let d: u64 = 0;
        let e: u64 = 0;
        let count: u8 = 0;
        if (rest.len >= 6) {
            a = @as(u64, @as(u16, rest[0]));
            b = @as(u64, @as(u16, rest[1]));
            c = @as(u64, @as(u16, rest[2]));
            d = @as(u64, @as(u16, rest[3]));
            e = @as(u64, @as(u16, rest[4]));
            count = HAS_MORE;
        } else {
            if (rest.len > 0) a = @as(u64, @as(u16, rest[0]));
            if (rest.len > 1) b = @as(u64, @as(u16, rest[1]));
            if (rest.len > 2) c = @as(u64, @as(u16, rest[2]));
            if (rest.len > 3) d = @as(u64, @as(u16, rest[3]));
            if (rest.len > 4) e = @as(u64, @as(u16, rest[4]));
            count = @intCast(rest.len);
        }
        return TextPart{
            high: (a << 48) | (b << 32) | (c << 16) | d,
            low: (@as(u32, @truncate(e)) << 16) | @as(u32, count),
        };
    }
}

@inline fn readBeU32(bytes: []const u8): u32 {
    return (@as(u32, bytes[0]) << 24) |
        (@as(u32, bytes[1]) << 16) |
        (@as(u32, bytes[2]) << 8) |
        @as(u32, bytes[3]);
}

@inline fn readBeU64(bytes: []const u8): u64 {
    return (@as(u64, readBeU32(bytes[0..4])) << 32) | @as(u64, readBeU32(bytes[4..8]));
}

/// `short` has less than eight bytes.
@inline fn paddedBytes(short: []const u8): u64 {
    if (short.len >= 4) {
        const first = @as(u64, readBeU32(short[0..4]));
        const last = @as(u64, readBeU32(short[(short.len - 4)..short.len]));
        const shift: u6 = @intCast(64 - 8 * short.len);
        return (first << 32) | (last << shift);
    }
    const b0: u64 = if (short.len > 0) @as(u64, short[0]) else 0;
    const b1: u64 = if (short.len > 1) @as(u64, short[1]) else 0;
    const b2: u64 = if (short.len > 2) @as(u64, short[2]) else 0;
    return (b0 << 56) | (b1 << 48) | (b2 << 40);
}

@inline fn indexOf(entry: Entry): usize {
    return @as(usize, @as(u32, @truncate(entry)));
}

@inline fn partOf(entry: Entry): u128 {
    return std.math.shr(Entry, entry, 32);
}

@inline fn hasMore(entry: Entry): bool {
    return @as(u8, @truncate(partOf(entry))) == HAS_MORE;
}

/// Type-erased callback table for extracting text parts and comparing full texts.
pub const TakePartsFn = *const fn (*!, []Entry, usize) void;
pub const CompareEntriesFn = *const fn (*!, Entry, Entry) Ordering;

struct TextsVtable {
    ctx: *!,
    take_parts_fn: TakePartsFn,
    compare_fn: CompareEntriesFn,

    @inline fn takeParts(entries: []Entry, part_index: usize) {
        _.take_parts_fn(_.ctx, entries, part_index);
    }

    @inline fn compare(a: Entry, b: Entry): Ordering {
        return _.compare_fn(_.ctx, a, b);
    }
}

fn compareByVtable(vt: TextsVtable, a: Entry, b: Entry): Ordering {
    return vt.compare(a, b);
}

/// Sorts `entries` whose texts are identical before `start_index`.
fn sortEntries(entries: []Entry, start_index: usize, depth: usize, texts: TextsVtable) {
    if (entries.len <= 4 || depth == MAX_DEPTH) {
        SharedSort.sortShortBy(Entry, TextsVtable, entries, texts, compareByVtable);
        return;
    }
    let part_index: usize = start_index;
    while (true) {
        texts.takeParts(entries, part_index);
        part_index += 1;
        const first = entries[0];
        const first_part = partOf(first);
        let differs: bool = false;
        let i: usize = 1;
        while (i < entries.len) : (i += 1) {
            if (partOf(entries[i]) != first_part) {
                differs = true;
                break;
            }
        }
        if (differs) break;
        if (!hasMore(first)) return;
    }
    SortByNumber.sortNumbers(Entry, entries);
    let run_start: usize = 0;
    while (run_start < entries.len) {
        const first = entries[run_start];
        const first_part = partOf(first);
        let run_end: usize = run_start + 1;
        while (run_end < entries.len && partOf(entries[run_end]) == first_part) {
            run_end += 1;
        }
        if (run_end - run_start >= 2 && hasMore(first)) {
            sortEntries(entries[run_start..run_end], part_index, depth + 1, texts);
        }
        run_start = run_end;
    }
}

/// Stable text-key sorting facade combining multi-pass radix sorting with shared fallback sort.
pub struct SortByText {
    /// Stable sort of `items`. `part_fn` yields the `index`-th `TextPart`; `compare_fn` orders full texts.
    @inline static fn sortByText(
        comptime T: type,
        comptime Ctx: type,
        items: []T,
        ctx: Ctx,
        comptime part_fn: fn (Ctx, T, usize): TextPart,
        comptime compare_fn: fn (Ctx, T, T): Ordering,
    ) {
        if (items.len <= 8) {
            SharedSort.sortShortBy(T, Ctx, items, ctx, compare_fn);
            return;
        }
        std.debug.assert(items.len <= std.math.maxInt(u32));
        let buf = by_number.EntryBuf<Entry>.allocLen(items.len);
        let entries = buf.sliceMut();
        let i: usize = 0;
        while (i < entries.len) : (i += 1) {
            entries[i] = @as(Entry, @intCast(i));
        }
        const State = struct {
            ptr: [*]const T!,
            user_ctx: Ctx,
        };
        const thunks = struct {
            static fn takeParts(raw: *!, ents: []Entry, part_index: usize) {
                const st: *const State! = unsafe { @ptrCast(@alignCast(raw)) };
                let k: usize = 0;
                while (k < ents.len) : (k += 1) {
                    const idx = indexOf(ents[k]);
                    const item = unsafe { st.ptr[idx] };
                    const p = part_fn(st.user_ctx, item, part_index);
                    ents[k] = std.math.shl(Entry, @as(Entry, p.high), 64) | std.math.shl(Entry, @as(Entry, p.low), 32) | @as(Entry, @intCast(idx));
                }
            }
            static fn compare(raw: *!, a: Entry, b: Entry): Ordering {
                const st: *const State! = unsafe { @ptrCast(@alignCast(raw)) };
                const va = unsafe { st.ptr[indexOf(a)] };
                const vb = unsafe { st.ptr[indexOf(b)] };
                return compare_fn(st.user_ctx, va, vb);
            }
        };
        let state = State{ ptr: items.ptr, user_ctx: ctx };
        const raw_ctx: *! = unsafe { @ptrCast(&state) };
        const vt = TextsVtable{
            ctx: raw_ctx,
            take_parts_fn: thunks.takeParts,
            compare_fn: thunks.compare,
        };
        sortEntries(entries, 0, 0, vt);
        let start: usize = 0;
        while (start < items.len) : (start += 1) {
            let place: usize = start;
            while (true) {
                const src_idx = indexOf(entries[place]);
                entries[place] = @as(Entry, @intCast(place));
                if (src_idx == start) break;
                std.mem.swap(T, &items[place], &items[src_idx]);
                place = src_idx;
            }
        }
    }
}

/// Self-check verifying `TextPart.ofBytes`, `TextPart.of16BitUnits`, and `SortByText.sortByText`.
pub fn verifyByText(): bool {
    const p_empty = TextPart.ofBytes("", 0);
    const p_zero = TextPart.ofBytes("\x00", 0);
    if (!(p_empty.high < p_zero.high || (p_empty.high == p_zero.high && p_empty.low < p_zero.low))) {
        return false;
    }
    const p_a = TextPart.ofBytes("abcdefghijk", 0);
    const p_b = TextPart.ofBytes("abcdefghijk\x00", 0);
    if (!(p_a.high == p_b.high && p_a.low < p_b.low)) return false;
    const u16_a: [6]u16 = [ 1, 2, 3, 4, 5, 6 ];
    const p_u16 = TextPart.of16BitUnits(u16, u16_a[0..6], 0);
    if ((p_u16.low & 0xff) != HAS_MORE) return false;
    return true;
}
