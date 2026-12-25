// Source: bun-v1.5.0 src/aot/link/merge_types.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_ids from "../ir/ids.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_refs from "../ir/references.cp";
import ir_types from "../ir/types.cp";
import beside from "./beside.cp";
import grouped_mod from "./grouped.cp";
import numbering from "./numbering.cp";
import tables_mod from "./tables.cp";

pub const BuiltinClass = builtins_id.BuiltinClass;
pub const BuiltinId = builtins_id.BuiltinId;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const StringId = ir_ids.StringId;
pub const TypeId = ir_ids.TypeId;
pub const InParallel = ir_parallel.InParallel;
pub const IdMap = ir_refs.IdMap;
pub const ClassPart = ir_types.ClassPart;
pub const DistinctTypes = ir_types.DistinctTypes;
pub const OpaqueKind = ir_types.OpaqueKind;
pub const Primitives = ir_types.Primitives;
pub const Type = ir_types.Type;
pub const TypeRef = ir_types.TypeRef;
pub const TypeTable = ir_types.TypeTable;
pub const Types = ir_types.Types;
pub const StepClockStub = beside.StepClockStub;
pub const Grouped = grouped_mod.Grouped;
pub const TableIds = numbering.TableIds;
pub const LinkTables = tables_mod.LinkTables;

pub const WELL_KNOWN_COUNT: usize = TypeTable.WELL_KNOWN_COUNT;
pub const END_OF_LIST: u32 = 0;
pub const TYPES_IN_A_RUN: usize = 1 << 12;
pub const WORDS_IN_MOST_ROWS: usize = 16;
pub const MAX_PART_BITS: u32 = 10;
pub const MIN_PART_LENGTH: usize = 1 << 10;
pub const MAX_BUCKET_COUNT: usize = 256;
pub const SAMPLES_PER_BUCKET: usize = 8;
pub const MIN_BUCKET_LENGTH: usize = 256;
pub const NO_GROUP: u32 = std.math.maxInt(u32);

pub struct TypesByHeight {
    numbers: std.array_list.Managed(u32),
    starts: std.array_list.Managed(u32),

    static fn new(allocator: std.mem.Allocator, types: Types): TypesByHeight! {
        let heights = std.array_list.Managed(u32).init(allocator);
        defer heights.deinit();
        heights.ensureTotalCapacity(types.len())?;

        let idx: usize = 0;
        while (idx < types.len()) : (idx += 1) {
            const ty = types.get(idx);
            let max_h: u32 = 0;
            let has_child = false;
            for (part of ty.classes) {
                for (cid of part.contents) {
                    const candidate = heights.items[cid.index()] + 1;
                    if (!has_child || candidate > max_h) {
                        max_h = candidate;
                        has_child = true;
                    }
                }
            }
            heights.appendAssumeCapacity(if (has_child) max_h else 0);
        }

        const slice = if (heights.items.len > WELL_KNOWN_COUNT)
            heights.items[WELL_KNOWN_COUNT..]
        else
            heights.items[heights.items.len..heights.items.len];

        let height_count: usize = 0;
        for (h of slice) {
            const need = @as(usize, h) + 1;
            if (need > height_count) height_count = need;
        }

        let starts = std.array_list.Managed(u32).init(allocator);
        errdefer starts.deinit();
        starts.resize(height_count + 1)?;
        @memset(starts.items, 0);
        for (h of slice) {
            starts.items[@as(usize, h) + 1] += 1;
        }
        let running: u32 = 0;
        for (*s of starts.items) {
            running += s.*;
            s.* = running;
        }

        let next_places = std.array_list.Managed(u32).init(allocator);
        defer next_places.deinit();
        next_places.appendSlice(starts.items)?;

        let numbers = std.array_list.Managed(u32).init(allocator);
        errdefer numbers.deinit();
        numbers.resize(slice.len)?;

        let offset: usize = 0;
        while (offset < slice.len) : (offset += 1) {
            const h = @as(usize, slice[offset]);
            const place = next_places.items[h];
            numbers.items[@as(usize, place)] = @as(u32, @intCast(WELL_KNOWN_COUNT + offset));
            next_places.items[h] = place + 1;
        }

        return TypesByHeight{
            numbers: move numbers,
            starts: move starts,
        };
    }

    fn heightCount(): usize {
        if (_.starts.items.len == 0) return 0;
        return _.starts.items.len - 1;
    }

    fn atHeight(height: usize): []const u32 {
        if (height + 1 >= _.starts.items.len) return _.numbers.items[0..0];
        const start = @as(usize, _.starts.items[height]);
        const end = @as(usize, _.starts.items[height + 1]);
        return _.numbers.items[start..end];
    }

    ~init() {
        _.numbers.deinit();
        _.starts.deinit();
    }
}

pub fn numberOfSigned(value: i64): u64 {
    const bits: u64 = @bitCast(value);
    const sign_mask: u64 = (@as(u64, 1) << 63);
    return bits ^ sign_mask;
}

fn lessThanU32(_: void, a: u32, b: u32): bool {
    return a < b;
}

fn pushProgramIds(
    comptime I: type,
    row: *std.array_list.Managed(u32),
    named: []const I,
    program_ids: []const I?,
): bool! {
    for (id of named) {
        const mapped = program_ids[id.index()];
        if (m := mapped) {
            row.append(m.toWord() + 1)?;
        } else {
            return false;
        }
    }
    return true;
}

fn pushSortedList(
    comptime I: type,
    row: *std.array_list.Managed(u32),
    named: []const I,
    program_ids: []const I?,
): bool! {
    const start = row.items.len;
    if (!(pushProgramIds(I, row, named, program_ids)?)) return false;
    const empty_ctx: void = undefined;
    std.mem.sort(u32, row.items[start..], empty_ctx, lessThanU32);
    row.append(END_OF_LIST)?;
    return true;
}

pub fn pushRow(
    row: *std.array_list.Managed(u32),
    ty: TypeRef,
    map: *const IdMap,
): bool! {
    const min_word = numberOfSigned(ty.minimum);
    const max_word = numberOfSigned(ty.maximum);
    row.append(ty.primitives.toWire())?;
    row.append(ty.flags.toWire())?;
    const opaque_word: u32 = if (ok := ty.opaque_kind) ok.toWire() + 1 else 0;
    row.append(opaque_word)?;

    if (env := ty.environment) {
        const env_arr: [1]LayoutId = [ env ];
        if (!(pushProgramIds(LayoutId, row, env_arr[0..1], map.layouts)?)) return false;
    }
    row.append(END_OF_LIST)?;

    row.append(@as(u32, @truncate(min_word >> 32)))?;
    row.append(@as(u32, @truncate(min_word)))?;
    row.append(@as(u32, @truncate(max_word >> 32)))?;
    row.append(@as(u32, @truncate(max_word)))?;

    if (!(pushSortedList(StringId, row, ty.strings, map.strings)?)) return false;
    if (!(pushSortedList(LayoutId, row, ty.layouts, map.layouts)?)) return false;

    for (part of ty.classes) {
        row.append(part.builtin_class.toWire() + 1)?;
        if (!(pushProgramIds(TypeId, row, part.contents, map.types)?)) return false;
        row.append(END_OF_LIST)?;
    }
    row.append(END_OF_LIST)?;

    for (bid of ty.builtins) {
        row.append(bid.toWire() + 1)?;
    }
    row.append(END_OF_LIST)?;

    return pushSortedList(FunctionId, row, ty.functions, map.functions);
}

pub struct FirstWords {
    w0: u32,
    w1: u32,
    w2: u32,

    fn order(other: FirstWords): std.math.Order {
        const o0 = std.math.order(_.w0, other.w0);
        if (o0 != .eq) return o0;
        const o1 = std.math.order(_.w1, other.w1);
        if (o1 != .eq) return o1;
        return std.math.order(_.w2, other.w2);
    }
}

pub fn firstWords(row: []const u32): FirstWords {
    return FirstWords{
        w0: if (row.len > 0) row[0] else 0,
        w1: if (row.len > 1) row[1] else 0,
        w2: if (row.len > 2) row[2] else 0,
    };
}

pub fn compareRows(a: []const u32, b: []const u32): std.math.Order {
    const shorter = @min(a.len, b.len);
    let i: usize = 0;
    while (i < shorter) : (i += 1) {
        if (a[i] != b[i]) return std.math.order(a[i], b[i]);
    }
    return std.math.order(a.len, b.len);
}

pub struct CompareBehindResult {
    order: std.math.Order,
    words_alike: usize,
}

pub fn compareRowsBehind(a: []const u32, b: []const u32, words_alike: usize): CompareBehindResult {
    const shorter = @min(a.len, b.len);
    let at = words_alike;
    while (at < shorter && a[at] == b[at]) : (at += 1) {}
    const ord: std.math.Order = if (at < shorter)
        std.math.order(a[at], b[at])
    else
        std.math.order(a.len, b.len);
    return CompareBehindResult{ order: ord, words_alike: at };
}

pub fn countSplittersUpTo(splitters: []const []const u32, row: []const u32): usize {
    let low: usize = 0;
    let high: usize = splitters.len;
    let alike_below: usize = 0;
    let alike_above: usize = 0;
    while (low < high) {
        const middle = low + (high - low) / 2;
        const prefix = @min(alike_below, alike_above);
        const cmp = compareRowsBehind(splitters[middle], row, prefix);
        if (cmp.order == .lt || cmp.order == .eq) {
            low = middle + 1;
            alike_below = cmp.words_alike;
        } else {
            high = middle;
            alike_above = cmp.words_alike;
        }
    }
    return low;
}

pub fn keepHash(hash: u64): u64 {
    return hash;
}

fn fxHashRow(row: []const u32): u64 {
    const k_hi: u64 = 0x517cc1b7;
    const k_lo: u64 = 0x27220a95;
    const k: u64 = (k_hi << 32) | k_lo;
    let h: u64 = 0;
    for (word of row) {
        const rot = std.math.rotl(u64, h, 5);
        h = (rot ^ @as(u64, word)) *% k;
    }
    const rot_len = std.math.rotl(u64, h, 5);
    return (rot_len ^ @as(u64, row.len)) *% k;
}

pub struct Hashing {
    weaken: *const fn (u64): u64,
    part_bits: u32,

    static fn new(weaken: *const fn (u64): u64, count: usize): Hashing {
        const scaled = @max(count / MIN_PART_LENGTH, 1);
        const log2_val = @as(u32, std.math.log2_int(usize, scaled));
        const bits = @min(log2_val, MAX_PART_BITS);
        return Hashing{ weaken: weaken, part_bits: bits };
    }

    fn hashOf(row: []const u32): u64 {
        return _.weaken(fxHashRow(row));
    }

    fn partCount(): usize {
        return @as(usize, 1) << @as(u6, @intCast(_.part_bits));
    }

    fn partOf(hash: u64): usize {
        const shift: u6 = @intCast(63 - _.part_bits);
        return @as(usize, @intCast((hash >> 1) >> shift));
    }
}

pub struct TypeEntry {
    hash: u64,
    run: u32,
    place: u32,
}

@assertLayout(TypeEntry, 16);

pub struct TypeCut {
    tables: u32,
    numbers: []const u32,
}

pub struct TypeRun {
    tables: u32,
    numbers: std.array_list.Managed(u32),
    rows: std.array_list.Managed(u32),
    ends: std.array_list.Managed(u32),
    entries: Grouped(TypeEntry),

    static fn new(
        allocator: std.mem.Allocator,
        run: u32,
        cut: TypeCut,
        types: Types,
        map: *const IdMap,
        hashing: Hashing,
    ): TypeRun! {
        const count = cut.numbers.len;
        let numbers = std.array_list.Managed(u32).init(allocator);
        errdefer numbers.deinit();
        numbers.ensureTotalCapacity(count)?;

        let rows = std.array_list.Managed(u32).init(allocator);
        errdefer rows.deinit();
        rows.ensureTotalCapacity(count * WORDS_IN_MOST_ROWS)?;

        let ends = std.array_list.Managed(u32).init(allocator);
        errdefer ends.deinit();
        ends.ensureTotalCapacity(count)?;

        let entries = std.array_list.Managed(TypeEntry).init(allocator);
        defer entries.deinit();
        entries.ensureTotalCapacity(count)?;

        let parts = std.array_list.Managed(u32).init(allocator);
        defer parts.deinit();
        parts.ensureTotalCapacity(count)?;

        for (number of cut.numbers) {
            const start = rows.items.len;
            const ok = pushRow(&rows, types.get(@as(usize, number)), map)?;
            if (!ok) {
                rows.items.len = start;
                continue;
            }
            const hash = hashing.hashOf(rows.items[start..]);
            entries.appendAssumeCapacity(TypeEntry{
                hash: hash,
                run: run,
                place: @as(u32, @intCast(numbers.items.len)),
            });
            parts.appendAssumeCapacity(@as(u32, @intCast(hashing.partOf(hash))));
            numbers.appendAssumeCapacity(number);
            ends.appendAssumeCapacity(@as(u32, @intCast(rows.items.len)));
        }

        const grouped = Grouped(TypeEntry).new(allocator, entries.items, parts.items, hashing.partCount())?;
        return TypeRun{
            tables: cut.tables,
            numbers: move numbers,
            rows: move rows,
            ends: move ends,
            entries: move grouped,
        };
    }

    fn row(place: u32): []const u32 {
        const start: usize = if (place > 0) @as(usize, _.ends.items[@as(usize, place - 1)]) else 0;
        const end: usize = @as(usize, _.ends.items[@as(usize, place)]);
        return _.rows.items[start..end];
    }

    ~init() {
        _.numbers.deinit();
        _.rows.deinit();
        _.ends.deinit();
        _.entries.~init();
    }
}

fn rowAt(runs: []const TypeRun, entry: TypeEntry): []const u32 {
    return runs[@as(usize, entry.run)].row(entry.place);
}

fn lessThanEntryByHash(_: void, a: TypeEntry, b: TypeEntry): bool {
    return a.hash < b.hash;
}

fn listTypesOfPart(
    allocator: std.mem.Allocator,
    runs: []const TypeRun,
    part: usize,
): (std.array_list.Managed(TypeEntry))! {
    let total: usize = 0;
    for (run of runs) total += run.entries.inGroup(part).len;

    let entries = std.array_list.Managed(TypeEntry).init(allocator);
    defer entries.deinit();
    entries.ensureTotalCapacity(total)?;
    for (run of runs) entries.appendSliceAssumeCapacity(run.entries.inGroup(part));

    const empty_ctx: void = undefined;
    std.mem.sort(TypeEntry, entries.items, empty_ctx, lessThanEntryByHash);

    let listed = std.array_list.Managed(TypeEntry).init(allocator);
    errdefer listed.deinit();

    let idx: usize = 0;
    while (idx < entries.items.len) {
        const group_hash = entries.items[idx].hash;
        const first_listed = listed.items.len;
        while (idx < entries.items.len && entries.items[idx].hash == group_hash) : (idx += 1) {
            const entry = entries.items[idx];
            const row = rowAt(runs, entry);
            let duplicate = false;
            let k = first_listed;
            while (k < listed.items.len) : (k += 1) {
                if (std.mem.eql(u32, rowAt(runs, listed.items[k]), row)) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) listed.append(entry)?;
        }
    }
    return move listed;
}

pub struct ListedAt {
    part: usize,
    place: usize,
}

pub struct ListedTypes {
    hashing: Hashing?,
    by_part: std.array_list.Managed(std.array_list.Managed(TypeEntry)),

    static fn new(
        allocator: std.mem.Allocator,
        runs: []const TypeRun,
        hashing: Hashing,
        in_parallel: InParallel,
    ): ListedTypes! {
        * = in_parallel;
        const count = hashing.partCount();
        let by_part = std.array_list.Managed(std.array_list.Managed(TypeEntry)).init(allocator);
        errdefer {
            for (*p of by_part.items) p.deinit();
            by_part.deinit();
        }
        by_part.ensureTotalCapacity(count)?;
        let part: usize = 0;
        while (part < count) : (part += 1) {
            by_part.appendAssumeCapacity(listTypesOfPart(allocator, runs, part)?);
        }
        return ListedTypes{ hashing: hashing, by_part: move by_part };
    }

    static fn ofDifferentTypes(
        allocator: std.mem.Allocator,
        runs: []const TypeRun,
        in_parallel: InParallel,
    ): ListedTypes! {
        * = in_parallel;
        let by_part = std.array_list.Managed(std.array_list.Managed(TypeEntry)).init(allocator);
        errdefer {
            for (*p of by_part.items) p.deinit();
            by_part.deinit();
        }
        by_part.ensureTotalCapacity(runs.len)?;
        let r: usize = 0;
        while (r < runs.len) : (r += 1) {
            const count = runs[r].numbers.items.len;
            let entries = std.array_list.Managed(TypeEntry).init(allocator);
            errdefer entries.deinit();
            entries.ensureTotalCapacity(count)?;
            let p: u32 = 0;
            while (@as(usize, p) < count) : (p += 1) {
                entries.appendAssumeCapacity(TypeEntry{ hash: 0, run: @as(u32, @intCast(r)), place: p });
            }
            by_part.appendAssumeCapacity(move entries);
        }
        return ListedTypes{ hashing: null, by_part: move by_part };
    }

    fn find(runs: []const TypeRun, entry: TypeEntry): ListedAt {
        let hashing: Hashing = undefined;
        if (h := _.hashing) {
            hashing = h;
        } else {
            return ListedAt{ part: @as(usize, entry.run), place: @as(usize, entry.place) };
        }
        const part = hashing.partOf(entry.hash);
        const listed = _.by_part.items[part].items;

        let lo: usize = 0;
        let hi: usize = listed.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (listed[mid].hash < entry.hash) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        const first = lo;
        const has_tie = (first + 1 < listed.len) && (listed[first + 1].hash == entry.hash);
        let place = first;
        if (has_tie) {
            const row = rowAt(runs, entry);
            let k = first;
            while (k < listed.len) : (k += 1) {
                if (std.mem.eql(u32, rowAt(runs, listed[k]), row)) {
                    place = k;
                    break;
                }
            }
        }
        std.debug.assert(std.mem.eql(u32, rowAt(runs, listed[place]), rowAt(runs, entry)));
        return ListedAt{ part: part, place: place };
    }

    ~init() {
        for (*p of _.by_part.items) p.deinit();
        _.by_part.deinit();
    }
}

fn lessThanRowSlice(_: void, a: []const u32, b: []const u32): bool {
    return compareRows(a, b) == .lt;
}

fn chooseSplitters(
    allocator: std.mem.Allocator,
    runs: []const TypeRun,
    listed: []const std.array_list.Managed(TypeEntry),
): (std.array_list.Managed([]const u32))! {
    let splitters = std.array_list.Managed([]const u32).init(allocator);
    errdefer splitters.deinit();

    let count: usize = 0;
    for (part of listed) count += part.items.len;
    const bucket_count = @min(count / MIN_BUCKET_LENGTH, MAX_BUCKET_COUNT);
    if (bucket_count >= 2) {
        const stride = count / (bucket_count * SAMPLES_PER_BUCKET);
        let samples = std.array_list.Managed([]const u32).init(allocator);
        defer samples.deinit();

        let global_idx: usize = 0;
        for (part of listed) {
            for (entry of part.items) {
                if (global_idx % stride == 0) {
                    samples.append(rowAt(runs, entry))?;
                }
                global_idx += 1;
            }
        }

        const empty_ctx: void = undefined;
        std.mem.sort([]const u32, samples.items, empty_ctx, lessThanRowSlice);

        let s_idx: usize = SAMPLES_PER_BUCKET;
        while (s_idx < samples.items.len) : (s_idx += SAMPLES_PER_BUCKET) {
            splitters.append(samples.items[s_idx])?;
        }
    }
    return move splitters;
}

pub struct ListedEntry {
    entry: TypeEntry,
    part: u32,
    place: u32,
}

fn groupByBucket(
    allocator: std.mem.Allocator,
    runs: []const TypeRun,
    splitters: []const []const u32,
    part: usize,
    listed: []const TypeEntry,
): (Grouped(ListedEntry))! {
    let buckets = std.array_list.Managed(u32).init(allocator);
    defer buckets.deinit();
    buckets.ensureTotalCapacity(listed.len)?;

    let items = std.array_list.Managed(ListedEntry).init(allocator);
    defer items.deinit();
    items.ensureTotalCapacity(listed.len)?;

    let place: usize = 0;
    while (place < listed.len) : (place += 1) {
        const entry = listed[place];
        buckets.appendAssumeCapacity(@as(u32, @intCast(countSplittersUpTo(splitters, rowAt(runs, entry)))));
        items.appendAssumeCapacity(ListedEntry{
            entry: entry,
            part: @as(u32, @intCast(part)),
            place: @as(u32, @intCast(place)),
        });
    }
    return Grouped(ListedEntry).new(allocator, items.items, buckets.items, splitters.len + 1);
}

pub struct RowRangeListed {
    start: usize,
    end: usize,
    item: ListedEntry,
}

fn countWordsAlikeInFront(words: []const u32, rows: []const RowRangeListed): usize {
    if (rows.len == 0) return 0;
    const first = words[rows[0].start..rows[0].end];
    let alike = first.len;
    let idx: usize = 1;
    while (idx < rows.len) : (idx += 1) {
        const row = words[rows[idx].start..rows[idx].end];
        const compared = @min(alike, row.len);
        let k: usize = 0;
        while (k < compared && first[k] == row[k]) : (k += 1) {}
        alike = k;
    }
    return alike;
}

struct RowSortCtx {
    words: []const u32,
}

fn lessThanRowRange(ctx: RowSortCtx, a: RowRangeListed, b: RowRangeListed): bool {
    const ra = ctx.words[a.start..a.end];
    const rb = ctx.words[b.start..b.end];
    const fw_ord = firstWords(ra).order(firstWords(rb));
    if (fw_ord != .eq) return fw_ord == .lt;
    return compareRows(ra, rb) == .lt;
}

pub struct NumberedTypes {
    listed: ListedTypes,
    ids: std.array_list.Managed(std.array_list.Managed(u32)),

    fn numberBucket(
        *_,
        allocator: std.mem.Allocator,
        runs: []const TypeRun,
        by_bucket: []const Grouped(ListedEntry),
        bucket: usize,
        first_id: u32,
    ): (std.array_list.Managed(TypeEntry))! {
        let listed = std.array_list.Managed(ListedEntry).init(allocator);
        defer listed.deinit();
        for (part of by_bucket) listed.appendSlice(part.inGroup(bucket))?;

        let words = std.array_list.Managed(u32).init(allocator);
        defer words.deinit();
        words.ensureTotalCapacity(listed.items.len * WORDS_IN_MOST_ROWS)?;

        let rows = std.array_list.Managed(RowRangeListed).init(allocator);
        defer rows.deinit();
        rows.ensureTotalCapacity(listed.items.len)?;

        for (ty of listed.items) {
            const start = words.items.len;
            words.appendSlice(rowAt(runs, ty.entry))?;
            rows.appendAssumeCapacity(RowRangeListed{
                start: start,
                end: words.items.len,
                item: ty,
            });
        }

        const words_alike = countWordsAlikeInFront(words.items, rows.items);
        for (*r of rows.items) r.start += words_alike;

        const sort_ctx = RowSortCtx{ words: words.items };
        std.mem.sort(RowRangeListed, rows.items, sort_ctx, lessThanRowRange);

        let out = std.array_list.Managed(TypeEntry).init(allocator);
        errdefer out.deinit();
        out.ensureTotalCapacity(rows.items.len)?;

        let offset: u32 = 0;
        for (r of rows.items) {
            _.ids.items[@as(usize, r.item.part)].items[@as(usize, r.item.place)] = first_id + offset;
            out.appendAssumeCapacity(r.item.entry);
            offset += 1;
        }
        return move out;
    }

    fn find(runs: []const TypeRun, entry: TypeEntry): TypeId {
        const at = _.listed.find(runs, entry);
        return TypeId.fromWord(_.ids.items[at.part].items[at.place]);
    }

    ~init() {
        _.listed.~init();
        for (*p of _.ids.items) p.deinit();
        _.ids.deinit();
    }
}

pub struct NumberedResult {
    numbered: NumberedTypes,
    in_order: std.array_list.Managed(std.array_list.Managed(TypeEntry)),

    ~init() {
        _.numbered.~init();
        for (*b of _.in_order.items) b.deinit();
        _.in_order.deinit();
    }
}

fn numberTypes(
    allocator: std.mem.Allocator,
    runs: []const TypeRun,
    move listed: ListedTypes,
    first_id: usize,
    in_parallel: InParallel,
): NumberedResult! {
    * = in_parallel;
    let splitters = chooseSplitters(allocator, runs, listed.by_part.items)?;
    defer splitters.deinit();

    let by_bucket = std.array_list.Managed(Grouped(ListedEntry)).init(allocator);
    defer {
        for (*g of by_bucket.items) g.~init();
        by_bucket.deinit();
    }
    by_bucket.ensureTotalCapacity(listed.by_part.items.len)?;
    let part: usize = 0;
    while (part < listed.by_part.items.len) : (part += 1) {
        by_bucket.appendAssumeCapacity(groupByBucket(allocator, runs, splitters.items, part, listed.by_part.items[part].items)?);
    }

    const bucket_count = splitters.items.len + 1;
    let bucket_first_ids = std.array_list.Managed(u32).init(allocator);
    defer bucket_first_ids.deinit();
    bucket_first_ids.ensureTotalCapacity(bucket_count)?;

    let next_id: usize = first_id;
    let b_idx: usize = 0;
    while (b_idx < bucket_count) : (b_idx += 1) {
        bucket_first_ids.appendAssumeCapacity(@as(u32, @intCast(next_id)));
        for (g of by_bucket.items) next_id += g.inGroup(b_idx).len;
    }

    let ids = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
    errdefer {
        for (*p of ids.items) p.deinit();
        ids.deinit();
    }
    ids.ensureTotalCapacity(listed.by_part.items.len)?;
    for (p of listed.by_part.items) {
        let slot = std.array_list.Managed(u32).init(allocator);
        errdefer slot.deinit();
        slot.resize(p.items.len)?;
        @memset(slot.items, 0);
        ids.appendAssumeCapacity(move slot);
    }

    let numbered = NumberedTypes{ listed: move listed, ids: move ids };
    errdefer numbered.~init();

    let in_order = std.array_list.Managed(std.array_list.Managed(TypeEntry)).init(allocator);
    errdefer {
        for (*e of in_order.items) e.deinit();
        in_order.deinit();
    }
    in_order.ensureTotalCapacity(bucket_count)?;
    b_idx = 0;
    while (b_idx < bucket_count) : (b_idx += 1) {
        in_order.appendAssumeCapacity(numbered.numberBucket(allocator, runs, by_bucket.items, b_idx, bucket_first_ids.items[b_idx])?);
    }

    return NumberedResult{ numbered: move numbered, in_order: move in_order };
}

pub fn TypeShare(comptime T: type): type {
    return struct {
        first_number: u32,
        items: []T,
    };
}

fn shareOut(
    comptime T: type,
    allocator: std.mem.Allocator,
    cuts: []const TypeCut,
    lists: []std.array_list.Managed(T),
): (std.array_list.Managed(TypeShare(T)))! {
    let shares = std.array_list.Managed(TypeShare(T)).init(allocator);
    errdefer shares.deinit();
    shares.ensureTotalCapacity(cuts.len)?;

    let cut_idx: usize = 0;
    let t_idx: usize = 0;
    while (t_idx < lists.len) : (t_idx += 1) {
        const tables_id: u32 = @intCast(t_idx);
        let free = lists[t_idx].items;
        let first_number: u32 = 0;
        while (cut_idx < cuts.len && cuts[cut_idx].tables == tables_id) {
            cut_idx += 1;
            const end_num: u32 = if (cut_idx < cuts.len && cuts[cut_idx].tables == tables_id)
                cuts[cut_idx].numbers[0]
            else
                first_number + @as(u32, @intCast(free.len));
            const split_len = @as(usize, end_num - first_number);
            shares.appendAssumeCapacity(TypeShare(T){
                first_number: first_number,
                items: free[0..split_len],
            });
            free = free[split_len..];
            first_number = end_num;
        }
    }
    std.debug.assert(shares.items.len == cuts.len);
    return move shares;
}

fn cutHeight(
    allocator: std.mem.Allocator,
    by_height: []const TypesByHeight,
    height: usize,
): (std.array_list.Managed(TypeCut))! {
    let cuts = std.array_list.Managed(TypeCut).init(allocator);
    errdefer cuts.deinit();
    let t_idx: usize = 0;
    while (t_idx < by_height.len) : (t_idx += 1) {
        const numbers = by_height[t_idx].atHeight(height);
        let pos: usize = 0;
        while (pos < numbers.len) {
            const end = @min(pos + TYPES_IN_A_RUN, numbers.len);
            cuts.append(TypeCut{
                tables: @as(u32, @intCast(t_idx)),
                numbers: numbers[pos..end],
            })?;
            pos = end;
        }
    }
    return move cuts;
}

fn listTypesOfTables(
    allocator: std.mem.Allocator,
    tables: []const LinkTables,
): (std.array_list.Managed(Types))! {
    let lists = std.array_list.Managed(Types).init(allocator);
    errdefer lists.deinit();
    lists.ensureTotalCapacity(tables.len)?;
    for (t of tables) {
        lists.appendAssumeCapacity(t.types.types().first(@as(usize, t.lengths.types)));
    }
    return move lists;
}

pub fn sortListsByHeight(
    allocator: std.mem.Allocator,
    lists: []const Types,
    in_parallel: InParallel,
): (std.array_list.Managed(TypesByHeight))! {
    * = in_parallel;
    let out = std.array_list.Managed(TypesByHeight).init(allocator);
    errdefer {
        for (*h of out.items) h.~init();
        out.deinit();
    }
    out.ensureTotalCapacity(lists.len)?;
    for (types of lists) {
        out.appendAssumeCapacity(TypesByHeight.new(allocator, types)?);
    }
    return move out;
}

pub fn sortTypesByHeight(
    allocator: std.mem.Allocator,
    tables: []const LinkTables,
    in_parallel: InParallel,
): (std.array_list.Managed(TypesByHeight))! {
    let lists = listTypesOfTables(allocator, tables)?;
    defer lists.deinit();
    return sortListsByHeight(allocator, lists.items, in_parallel);
}

pub struct NamesOfRecords {
    strings: []const std.array_list.Managed(StringId?),
    layouts: []const std.array_list.Managed(u32),
    functions: []const std.array_list.Managed(u32),
}

pub struct TableTypePlace {
    tables: u32,
    number: u32,
}

pub struct ChosenTypes {
    tables: u32,
    numbers: std.array_list.Managed(u32),

    ~init() {
        _.numbers.deinit();
    }
}

pub struct AlikeTypes {
    groups: std.array_list.Managed(std.array_list.Managed(u32)),
    chosen: std.array_list.Managed(ChosenTypes),
    places: std.array_list.Managed(std.array_list.Managed(TableTypePlace)),
    ids_of_well_known_types: std.array_list.Managed(std.array_list.Managed(TypeId?)),

    ~init() {
        for (*g of _.groups.items) g.deinit();
        _.groups.deinit();
        for (*c of _.chosen.items) c.~init();
        _.chosen.deinit();
        for (*p of _.places.items) p.deinit();
        _.places.deinit();
        for (*w of _.ids_of_well_known_types.items) w.deinit();
        _.ids_of_well_known_types.deinit();
    }
}

fn writeNamesAsIds(
    comptime I: type,
    allocator: std.mem.Allocator,
    names: []const u32,
): (std.array_list.Managed(I?))! {
    let out = std.array_list.Managed(I?).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(names.len)?;
    for (name of names) out.appendAssumeCapacity(I.fromWord(name));
    return move out;
}

pub fn findAlikeTypesInLists(
    allocator: std.mem.Allocator,
    lists: []const Types,
    by_height: []const TypesByHeight,
    names: NamesOfRecords,
    weaken_hash: *const fn (u64): u64,
    in_parallel: InParallel,
): AlikeTypes! {
    std.debug.assert(lists.len == by_height.len);
    let steps = StepClockStub.init(false);

    let names_as_ids = std.array_list.Managed(TableIds).init(allocator);
    defer {
        for (*t of names_as_ids.items) t.~init();
        names_as_ids.deinit();
    }
    names_as_ids.ensureTotalCapacity(lists.len)?;
    let t_idx: usize = 0;
    while (t_idx < lists.len) : (t_idx += 1) {
        let tid = TableIds.init(allocator);
        errdefer tid.~init();
        tid.layouts.deinit();
        tid.layouts = writeNamesAsIds(LayoutId, allocator, names.layouts[t_idx].items)?;
        tid.functions.deinit();
        tid.functions = writeNamesAsIds(FunctionId, allocator, names.functions[t_idx].items)?;
        names_as_ids.appendAssumeCapacity(move tid);
    }

    let cuts = cutHeight(allocator, by_height, 0)?;
    defer cuts.deinit();

    let count: usize = 0;
    for (cut of cuts.items) count += cut.numbers.len;
    const hashing = Hashing.new(weaken_hash, count);

    let runs = std.array_list.Managed(TypeRun).init(allocator);
    defer {
        for (*r of runs.items) r.~init();
        runs.deinit();
    }
    runs.ensureTotalCapacity(cuts.items.len)?;
    let r_idx: usize = 0;
    while (r_idx < cuts.items.len) : (r_idx += 1) {
        const cut = cuts.items[r_idx];
        const tbl = @as(usize, cut.tables);
        let map = names_as_ids.items[tbl].asMap();
        map.strings = names.strings[tbl].items;
        runs.appendAssumeCapacity(TypeRun.new(allocator, @as(u32, @intCast(r_idx)), cut, lists[tbl], &map, hashing)?);
    }
    steps.end("types that are alike: rows");

    let listed = ListedTypes.new(allocator, runs.items, hashing, in_parallel)?;
    defer listed.~init();
    steps.end("types that are alike: those that differ");

    let first_groups = std.array_list.Managed(u32).init(allocator);
    defer first_groups.deinit();
    first_groups.ensureTotalCapacity(listed.by_part.items.len)?;
    let group_count: usize = 0;
    for (part of listed.by_part.items) {
        first_groups.appendAssumeCapacity(@as(u32, @intCast(group_count)));
        group_count += part.items.len;
    }
    std.debug.assert(group_count < @as(usize, NO_GROUP));

    let groups = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
    errdefer {
        for (*g of groups.items) g.deinit();
        groups.deinit();
    }
    groups.ensureTotalCapacity(lists.len)?;
    for (types of lists) {
        let g = std.array_list.Managed(u32).init(allocator);
        errdefer g.deinit();
        g.resize(types.len())?;
        @memset(g.items, NO_GROUP);
        groups.appendAssumeCapacity(move g);
    }

    let shares = shareOut(u32, allocator, cuts.items, groups.items)?;
    defer shares.deinit();

    let chosen = std.array_list.Managed(ChosenTypes).init(allocator);
    errdefer {
        for (*c of chosen.items) c.~init();
        chosen.deinit();
    }

    let is_chosen = std.array_list.Managed(bool).init(allocator);
    defer is_chosen.deinit();

    r_idx = 0;
    while (r_idx < runs.items.len) : (r_idx += 1) {
        const run = &runs.items[r_idx];
        const share = shares.items[r_idx];
        is_chosen.clearRetainingCapacity();
        is_chosen.resize(run.numbers.items.len)?;
        @memset(is_chosen.items, false);

        for (entry of run.entries.items.items) {
            const at = listed.find(runs.items, entry);
            const number = run.numbers.items[@as(usize, entry.place)];
            share.items[@as(usize, number - share.first_number)] = first_groups.items[at.part] + @as(u32, @intCast(at.place));
            const of_group = listed.by_part.items[at.part].items[at.place];
            is_chosen.items[@as(usize, entry.place)] = (of_group.run == entry.run) && (of_group.place == entry.place);
        }

        let nums = std.array_list.Managed(u32).init(allocator);
        errdefer nums.deinit();
        let j: usize = 0;
        while (j < run.numbers.items.len) : (j += 1) {
            if (is_chosen.items[j]) nums.append(run.numbers.items[j])?;
        }
        if (nums.items.len > 0) {
            chosen.append(ChosenTypes{ tables: run.tables, numbers: move nums })?;
        } else {
            nums.deinit();
        }
    }

    let places = std.array_list.Managed(std.array_list.Managed(TableTypePlace)).init(allocator);
    errdefer {
        for (*p of places.items) p.deinit();
        places.deinit();
    }
    places.ensureTotalCapacity(listed.by_part.items.len)?;
    for (entries of listed.by_part.items) {
        let part_places = std.array_list.Managed(TableTypePlace).init(allocator);
        errdefer part_places.deinit();
        part_places.ensureTotalCapacity(entries.items.len)?;
        for (entry of entries.items) {
            const run = &runs.items[@as(usize, entry.run)];
            part_places.appendAssumeCapacity(TableTypePlace{
                tables: run.tables,
                number: run.numbers.items[@as(usize, entry.place)],
            });
        }
        places.appendAssumeCapacity(move part_places);
    }
    steps.end("types that are alike: groups");

    let ids_of_well_known = std.array_list.Managed(std.array_list.Managed(TypeId?)).init(allocator);
    errdefer {
        for (*w of ids_of_well_known.items) w.deinit();
        ids_of_well_known.deinit();
    }
    ids_of_well_known.ensureTotalCapacity(lists.len)?;
    for (types of lists) {
        let wk = std.array_list.Managed(TypeId?).init(allocator);
        errdefer wk.deinit();
        wk.ensureTotalCapacity(types.len())?;
        let n: usize = 0;
        while (n < types.len()) : (n += 1) {
            wk.appendAssumeCapacity(if (n < WELL_KNOWN_COUNT) TypeId.new(n) else null);
        }
        ids_of_well_known.appendAssumeCapacity(move wk);
    }

    return AlikeTypes{
        groups: move groups,
        chosen: move chosen,
        places: move places,
        ids_of_well_known_types: move ids_of_well_known,
    };
}

pub struct MergedTypes {
    count: usize,
    places: std.array_list.Managed(std.array_list.Managed(TableTypePlace)),

    ~init() {
        for (*p of _.places.items) p.deinit();
        _.places.deinit();
    }
}

pub struct MergeTypesOutput {
    merged: MergedTypes,
    program_ids: std.array_list.Managed(std.array_list.Managed(TypeId?)),

    ~init() {
        _.merged.~init();
        for (*p of _.program_ids.items) p.deinit();
        _.program_ids.deinit();
    }
}

pub fn mergeTypeLists(
    allocator: std.mem.Allocator,
    lists: []const Types,
    by_height: []const TypesByHeight,
    move alike: AlikeTypes,
    ids: []const TableIds,
    weaken_hash: *const fn (u64): u64,
    in_parallel: InParallel,
): MergeTypesOutput! {
    std.debug.assert(lists.len == ids.len);
    std.debug.assert(lists.len == by_height.len);
    let steps = StepClockStub.init(false);

    let height_count: usize = 0;
    for (bh of by_height) {
        const hc = bh.heightCount();
        if (hc > height_count) height_count = hc;
    }

    let type_count: usize = WELL_KNOWN_COUNT;
    let places_of_types = std.array_list.Managed(std.array_list.Managed(TableTypePlace)).init(allocator);
    errdefer {
        for (*p of places_of_types.items) p.deinit();
        places_of_types.deinit();
    }

    let groups = alike.groups;
    defer {
        for (*g of groups.items) g.deinit();
        groups.deinit();
    }
    let chosen = alike.chosen;
    defer {
        for (*c of chosen.items) c.~init();
        chosen.deinit();
    }
    let places_of_groups = alike.places;
    defer {
        for (*p of places_of_groups.items) p.deinit();
        places_of_groups.deinit();
    }
    let program_ids = alike.ids_of_well_known_types;
    errdefer {
        for (*p of program_ids.items) p.deinit();
        program_ids.deinit();
    }

    let height: usize = 0;
    while (height < height_count) : (height += 1) {
        let cuts = std.array_list.Managed(TypeCut).init(allocator);
        defer cuts.deinit();
        if (height == 0) {
            cuts.ensureTotalCapacity(chosen.items.len)?;
            for (c of chosen.items) {
                cuts.appendAssumeCapacity(TypeCut{ tables: c.tables, numbers: c.numbers.items });
            }
        } else {
            cuts.deinit();
            cuts = cutHeight(allocator, by_height, height)?;
        }

        let count: usize = 0;
        for (cut of cuts.items) count += cut.numbers.len;
        const hashing = Hashing.new(weaken_hash, count);
        const known_count = type_count;

        let runs = std.array_list.Managed(TypeRun).init(allocator);
        defer {
            for (*r of runs.items) r.~init();
            runs.deinit();
        }
        runs.ensureTotalCapacity(cuts.items.len)?;
        let r_idx: usize = 0;
        while (r_idx < cuts.items.len) : (r_idx += 1) {
            const cut = cuts.items[r_idx];
            const tbl = @as(usize, cut.tables);
            let map = ids[tbl].asMap();
            map.types = program_ids.items[tbl].items;
            runs.appendAssumeCapacity(TypeRun.new(allocator, @as(u32, @intCast(r_idx)), cut, lists[tbl], &map, hashing)?);
        }

        let listed = if (height == 0)
            ListedTypes.ofDifferentTypes(allocator, runs.items, in_parallel)?
        else
            ListedTypes.new(allocator, runs.items, hashing, in_parallel)?;

        let num_res = numberTypes(allocator, runs.items, move listed, known_count, in_parallel)?;
        defer num_res.~init();

        for (bucket_entries of num_res.in_order.items) {
            let part_places = std.array_list.Managed(TableTypePlace).init(allocator);
            errdefer part_places.deinit();
            part_places.ensureTotalCapacity(bucket_entries.items.len)?;
            for (entry of bucket_entries.items) {
                const run = &runs.items[@as(usize, entry.run)];
                part_places.appendAssumeCapacity(TableTypePlace{
                    tables: run.tables,
                    number: run.numbers.items[@as(usize, entry.place)],
                });
            }
            type_count += part_places.items.len;
            places_of_types.append(move part_places)?;
        }

        let shares = shareOut(TypeId?, allocator, cuts.items, program_ids.items)?;
        defer shares.deinit();
        r_idx = 0;
        while (r_idx < runs.items.len) : (r_idx += 1) {
            const run = &runs.items[r_idx];
            const share = shares.items[r_idx];
            for (entry of run.entries.items.items) {
                const number = run.numbers.items[@as(usize, entry.place)];
                const tid = num_res.numbered.find(runs.items, entry);
                share.items[@as(usize, number - share.first_number)] = tid;
            }
        }

        if (height == 0) {
            let ids_of_groups = std.array_list.Managed(TypeId?).init(allocator);
            defer ids_of_groups.deinit();
            for (part of places_of_groups.items) {
                for (pl of part.items) {
                    ids_of_groups.append(program_ids.items[@as(usize, pl.tables)].items[@as(usize, pl.number)])?;
                }
            }
            let t_idx: usize = 0;
            while (t_idx < program_ids.items.len) : (t_idx += 1) {
                const g_slice = groups.items[t_idx].items;
                let p_slice = program_ids.items[t_idx].items;
                for (number of by_height[t_idx].atHeight(0)) {
                    const grp = g_slice[@as(usize, number)];
                    if (grp != NO_GROUP) {
                        p_slice[@as(usize, number)] = ids_of_groups.items[@as(usize, grp)];
                    }
                }
            }
        }
        steps.end("merge types: height");
    }

    return MergeTypesOutput{
        merged: MergedTypes{ count: type_count, places: move places_of_types },
        program_ids: move program_ids,
    };
}

pub fn makeRecordsOfLists(
    allocator: std.mem.Allocator,
    lists: []const Types,
    merged: *const MergedTypes,
    ids: []const TableIds,
    program_type_ids: ([]const std.array_list.Managed(TypeId?))?,
    in_parallel: InParallel,
): (std.array_list.Managed(DistinctTypes))! {
    * = in_parallel;
    let steps = StepClockStub.init(false);

    let out = std.array_list.Managed(DistinctTypes).init(allocator);
    errdefer {
        for (*d of out.items) d.~init();
        out.deinit();
    }
    out.ensureTotalCapacity(1 + merged.places.items.len)?;

    let wk_table = TypeTable.new(allocator)?;
    defer wk_table.~init();
    let well_known = DistinctTypes.withCapacity(allocator, WELL_KNOWN_COUNT)?;
    errdefer well_known.~init();
    let wk_idx: usize = 0;
    while (wk_idx < wk_table.types().len()) : (wk_idx += 1) {
        let ty = wk_table.types().get(wk_idx).toType(allocator)?;
        defer ty.~init();
        well_known.push(&ty)?;
    }
    out.appendAssumeCapacity(move well_known);

    let total_places: usize = WELL_KNOWN_COUNT;
    for (part_places of merged.places.items) total_places += part_places.items.len;
    std.debug.assert(total_places == merged.count);

    for (part_places of merged.places.items) {
        let part = DistinctTypes.withCapacity(allocator, part_places.items.len)?;
        errdefer part.~init();
        let ty = Type.never(allocator);
        defer ty.~init();
        for (pl of part_places.items) {
            const tbl = @as(usize, pl.tables);
            lists[tbl].get(@as(usize, pl.number)).copyTo(&ty)?;
            let map = ids[tbl].asMap();
            if (ptids := program_type_ids) {
                map.types = ptids[tbl].items;
            }
            ty.remapIds(&map);
            part.push(&ty)?;
        }
        out.appendAssumeCapacity(move part);
    }
    steps.end("merge types: records");
    return move out;
}

pub fn findAlikeTypes(
    allocator: std.mem.Allocator,
    tables: []const LinkTables,
    by_height: []const TypesByHeight,
    names: NamesOfRecords,
    in_parallel: InParallel,
): AlikeTypes! {
    let lists = listTypesOfTables(allocator, tables)?;
    defer lists.deinit();
    return findAlikeTypesInLists(allocator, lists.items, by_height, names, keepHash, in_parallel);
}

pub fn mergeTypes(
    allocator: std.mem.Allocator,
    tables: []const LinkTables,
    by_height: []const TypesByHeight,
    move alike: AlikeTypes,
    ids: []const TableIds,
    in_parallel: InParallel,
): MergeTypesOutput! {
    let lists = listTypesOfTables(allocator, tables)?;
    defer lists.deinit();
    return mergeTypeLists(allocator, lists.items, by_height, move alike, ids, keepHash, in_parallel);
}

pub fn makeTypeRecords(
    allocator: std.mem.Allocator,
    tables: []const LinkTables,
    merged: *const MergedTypes,
    ids: []const TableIds,
    in_parallel: InParallel,
): (std.array_list.Managed(DistinctTypes))! {
    let lists = listTypesOfTables(allocator, tables)?;
    defer lists.deinit();
    return makeRecordsOfLists(allocator, lists.items, merged, ids, null, in_parallel);
}

// --- Self-test helpers mirroring merge_types.rs unit tests ---

fn nameRecords(
    comptime I: type,
    allocator: std.mem.Allocator,
    tables: usize,
    ids: []const I?,
): (std.array_list.Managed(u32))! {
    let out = std.array_list.Managed(u32).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(ids.len)?;
    let idx: usize = 0;
    while (idx < ids.len) : (idx += 1) {
        const word: u32 = if (id := ids[idx])
            id.toWord()
        else
            (@as(u32, 1) << 24) + (@as(u32, @intCast(tables)) << 12) + @as(u32, @intCast(idx));
        out.appendAssumeCapacity(word);
    }
    return move out;
}

pub struct OwnedNamesOfRecords {
    strings: std.array_list.Managed(std.array_list.Managed(StringId?)),
    layouts: std.array_list.Managed(std.array_list.Managed(u32)),
    functions: std.array_list.Managed(std.array_list.Managed(u32)),

    static fn ofIds(allocator: std.mem.Allocator, ids: []const TableIds): OwnedNamesOfRecords! {
        let strings = std.array_list.Managed(std.array_list.Managed(StringId?)).init(allocator);
        errdefer { for (*s of strings.items) s.deinit(); strings.deinit(); }
        let layouts = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
        errdefer { for (*l of layouts.items) l.deinit(); layouts.deinit(); }
        let functions = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
        errdefer { for (*f of functions.items) f.deinit(); functions.deinit(); }

        let t: usize = 0;
        while (t < ids.len) : (t += 1) {
            let s = std.array_list.Managed(StringId?).init(allocator);
            errdefer s.deinit();
            s.appendSlice(ids[t].strings.items)?;
            strings.append(move s)?;
            layouts.append(nameRecords(LayoutId, allocator, t, ids[t].layouts.items)?)?;
            functions.append(nameRecords(FunctionId, allocator, t, ids[t].functions.items)?)?;
        }
        return OwnedNamesOfRecords{ strings: move strings, layouts: move layouts, functions: move functions };
    }

    fn view(): NamesOfRecords {
        return NamesOfRecords{
            strings: _.strings.items,
            layouts: _.layouts.items,
            functions: _.functions.items,
        };
    }

    ~init() {
        for (*s of _.strings.items) s.deinit();
        _.strings.deinit();
        for (*l of _.layouts.items) l.deinit();
        _.layouts.deinit();
        for (*f of _.functions.items) f.deinit();
        _.functions.deinit();
    }
}

fn weakenConstant(_: u64): u64 {
    return 7;
}

fn weakenTop6Bits(hash: u64): u64 {
    return (hash >> 58) << 58;
}

pub fn runMergeTypesSelfTest(allocator: std.mem.Allocator)! {
    const one_part = Hashing.new(keepHash, MIN_PART_LENGTH);
    std.debug.assert(one_part.partCount() == 1);
    std.debug.assert(one_part.partOf(std.math.maxInt(u64)) == 0);

    const four_parts = Hashing.new(keepHash, MIN_PART_LENGTH * 7);
    std.debug.assert(four_parts.partCount() == 4);
    std.debug.assert(four_parts.partOf(0) == 0);
    std.debug.assert(four_parts.partOf(@as(u64, 1) << 62) == 1);
    std.debug.assert(four_parts.partOf(std.math.maxInt(u64)) == 3);

    const most_parts = Hashing.new(keepHash, std.math.maxInt(usize));
    std.debug.assert(most_parts.partCount() == (@as(usize, 1) << @as(u6, @intCast(MAX_PART_BITS))));
    std.debug.assert(most_parts.partOf(std.math.maxInt(u64)) == most_parts.partCount() - 1);

    const a: [3]u32 = [ 1, 2, 3 ];
    const b: [3]u32 = [ 1, 2, 4 ];
    const c: [2]u32 = [ 1, 2 ];
    std.debug.assert(compareRows(a[0..3], b[0..3]) == .lt);
    std.debug.assert(compareRows(c[0..2], a[0..3]) == .lt);
    const behind = compareRowsBehind(a[0..3], b[0..3], 1);
    std.debug.assert(behind.order == .lt && behind.words_alike == 2);

    const sp0: [2]u32 = [ 1, 1 ];
    const sp1: [2]u32 = [ 1, 5 ];
    const splitters: [2][]const u32 = [ sp0[0..2], sp1[0..2] ];
    std.debug.assert(countSplittersUpTo(splitters[0..2], a[0..3]) == 1);

    std.debug.assert(numberOfSigned(-1) < numberOfSigned(0));
    std.debug.assert(numberOfSigned(0) < numberOfSigned(1));
    std.debug.assert(weakenConstant(999) == 7);
    std.debug.assert(weakenTop6Bits(std.math.maxInt(u64)) == (std.math.maxInt(u64) >> 58) << 58);

    let empty_table = TypeTable.new(allocator)?;
    defer empty_table.~init();
    let by_h = TypesByHeight.new(allocator, empty_table.types())?;
    defer by_h.~init();
    std.debug.assert(by_h.heightCount() == 0);
}
