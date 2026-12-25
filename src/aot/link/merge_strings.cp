// Source: bun-v1.5.0 src/aot/link/merge_strings.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_strings from "../ir/strings.cp";
import tables_mod from "./tables.cp";

pub const StringId = ir_ids.StringId;
pub const InParallel = ir_parallel.InParallel;
pub const StringTable = ir_strings.StringTable;
pub const LinkTables = tables_mod.LinkTables;

const PART_BITS: u6 = 8;
const PART_COUNT: usize = @as(usize, 1) << PART_BITS;
const STRINGS_IN_A_TASK: usize = 1 << 14;

pub struct StringEntry {
    hash: u64 = 0,
    tables: u32 = 0,
    id: StringId = StringId.new(0),
}

fn partOf(hash: u64): usize {
    return @as(usize, @intCast(hash >> (64 - @as(u6, PART_BITS))));
}

pub struct StringSlice {
    tables: u32,
    start: u32,
    end: u32,

    fn len(): usize {
        return @as(usize, _.end - _.start);
    }
}

fn cutIntoSlices(
    allocator: std.mem.Allocator,
    tables: []const LinkTables,
): (std.array_list.Managed(StringSlice))! {
    let slices = std.array_list.Managed(StringSlice).init(allocator);
    errdefer slices.deinit();
    let number: u32 = 0;
    while (@as(usize, number) < tables.len) : (number += 1) {
        const length = tables[@as(usize, number)].lengths.strings;
        let start: u32 = 0;
        while (start < length) {
            const step = @as(u32, @intCast(STRINGS_IN_A_TASK));
            const next_end = start +| step;
            const end = @min(length, next_end);
            slices.append(StringSlice{ tables: number, start: start, end: end })?;
            start = end;
        }
    }
    return move slices;
}

pub struct StringSources {
    tables: []const LinkTables,
    hash_of: *const fn (*const StringTable, StringId): u64,

    fn bytes(entry: StringEntry): []const u8 {
        return _.tables[@as(usize, entry.tables)].strings.get(entry.id);
    }

    fn compare(a: StringEntry, b: StringEntry): std.math.Order {
        const by_hash = std.math.order(a.hash, b.hash);
        if (by_hash != .eq) return by_hash;
        return std.mem.order(u8, _.bytes(a), _.bytes(b));
    }

    fn entryAt(slice: StringSlice, offset: u32): StringEntry {
        const id = StringId.fromWord(slice.start + offset);
        const strings = &_.tables[@as(usize, slice.tables)].strings;
        return StringEntry{
            hash: _.hash_of(strings, id),
            tables: slice.tables,
            id: id,
        };
    }
}

struct EntriesByPart {
    entries: std.array_list.Managed(StringEntry),
    starts: [PART_COUNT + 1]u32,

    static fn build(
        allocator: std.mem.Allocator,
        sources: StringSources,
        slice: StringSlice,
    ): EntriesByPart! {
        let starts: [PART_COUNT + 1]u32 = undefined;
        @memset(&starts, 0);
        let off: u32 = 0;
        const count_u32 = slice.end - slice.start;
        while (off < count_u32) : (off += 1) {
            const entry = sources.entryAt(slice, off);
            starts[partOf(entry.hash) + 1] += 1;
        }
        let acc: u32 = 0;
        for (*s of starts) {
            acc += s.*;
            s.* = acc;
        }
        let next_places: [PART_COUNT + 1]u32 = starts;
        let entries = std.array_list.Managed(StringEntry).init(allocator);
        errdefer entries.deinit();
        entries.resize(slice.len())?;

        off = 0;
        while (off < count_u32) : (off += 1) {
            const entry = sources.entryAt(slice, off);
            const bucket = partOf(entry.hash);
            const place = next_places[bucket];
            entries.items[@as(usize, place)] = entry;
            next_places[bucket] = place + 1;
        }
        return EntriesByPart{ entries: move entries, starts: starts };
    }

    fn inPart(part: usize): []const StringEntry {
        const lo = @as(usize, _.starts[part]);
        const hi = @as(usize, _.starts[part + 1]);
        return _.entries.items[lo..hi];
    }

    ~init() {
        _.entries.deinit();
    }
}

fn entryHashLessThan(_: void, a: StringEntry, b: StringEntry): bool {
    return a.hash < b.hash;
}

struct EntryBytesSortCtx {
    sources: StringSources,
}

fn entryBytesLessThan(ctx: EntryBytesSortCtx, a: StringEntry, b: StringEntry): bool {
    return std.mem.order(u8, ctx.sources.bytes(a), ctx.sources.bytes(b)) == .lt;
}

fn listStringsOfPart(
    allocator: std.mem.Allocator,
    sources: StringSources,
    slices: []const EntriesByPart,
    part: usize,
): (std.array_list.Managed(StringEntry))! {
    let total: usize = 0;
    for (s of slices) total += s.inPart(part).len;

    let entries = std.array_list.Managed(StringEntry).init(allocator);
    defer entries.deinit();
    entries.ensureTotalCapacity(total)?;
    for (s of slices) {
        entries.appendSliceAssumeCapacity(s.inPart(part));
    }
    const empty_ctx: void = undefined;
    std.mem.sort(StringEntry, entries.items, empty_ctx, entryHashLessThan);

    let strings = std.array_list.Managed(StringEntry).init(allocator);
    errdefer strings.deinit();

    let i: usize = 0;
    while (i < entries.items.len) {
        let end = i + 1;
        while (end < entries.items.len && entries.items[end].hash == entries.items[i].hash) : (end += 1) {}
        const tied = entries.items[i..end];
        const first_bytes = sources.bytes(tied[0]);
        let all_equal = true;
        let k: usize = 1;
        while (k < tied.len) : (k += 1) {
            if (!std.mem.eql(u8, sources.bytes(tied[k]), first_bytes)) {
                all_equal = false;
                break;
            }
        }
        if (all_equal) {
            strings.append(tied[0])?;
        } else {
            std.mem.sort(StringEntry, tied, EntryBytesSortCtx{ sources: sources }, entryBytesLessThan);
            let r: usize = 0;
            while (r < tied.len) {
                strings.append(tied[r])?;
                const cur_bytes = sources.bytes(tied[r]);
                let next_r = r + 1;
                while (next_r < tied.len && std.mem.eql(u8, sources.bytes(tied[next_r]), cur_bytes)) : (next_r += 1) {}
                r = next_r;
            }
        }
        i = end;
    }
    return move strings;
}

struct SlicePartSlot {
    slice: StringSlice,
    out: EntriesByPart? = null,
    failed: bool = false,
}

struct SlicePartCtx {
    allocator: std.mem.Allocator,
    sources: StringSources,
}

fn buildSlicePart(ctx: SlicePartCtx, slot: *SlicePartSlot) {
    if (built := EntriesByPart.build(ctx.allocator, ctx.sources, slot.slice) catch null) {
        slot.out = move built;
    } else {
        slot.failed = true;
    }
}

struct PartListSlot {
    part: usize,
    out: std.array_list.Managed(StringEntry),
    failed: bool = false,
}

struct PartListCtx {
    allocator: std.mem.Allocator,
    sources: StringSources,
    by_part: []const EntriesByPart,
}

fn buildPartList(ctx: PartListCtx, slot: *PartListSlot) {
    if (built := listStringsOfPart(ctx.allocator, ctx.sources, ctx.by_part, slot.part) catch null) {
        slot.out = move built;
    } else {
        slot.failed = true;
    }
}

struct FillIdsTask {
    slice: StringSlice,
    program_ids: []StringId?,
}

struct FillIdsCtx {
    program_strings: *const ProgramStrings,
}

fn fillSliceIds(ctx: FillIdsCtx, work: *FillIdsTask) {
    const slice = work.slice;
    std.debug.assert(slice.len() == work.program_ids.len);
    let off: u32 = 0;
    const count = slice.end - slice.start;
    while (off < count) : (off += 1) {
        const entry = ctx.program_strings.sources.entryAt(slice, off);
        work.program_ids[@as(usize, off)] = ctx.program_strings.find(entry);
    }
}

pub struct MergedStringsResult {
    table: StringTable,
    program_ids: std.array_list.Managed(std.array_list.Managed(StringId?)),

    ~init() {
        for (*row of _.program_ids.items) row.deinit();
        _.program_ids.deinit();
    }
}

pub struct ProgramStrings {
    allocator: std.mem.Allocator,
    sources: StringSources,
    slices: std.array_list.Managed(StringSlice),
    entries: std.array_list.Managed(StringEntry),
    part_starts: [PART_COUNT + 1]usize,

    static fn new(
        allocator: std.mem.Allocator,
        sources: StringSources,
        in_parallel: InParallel,
    ): ProgramStrings! {
        let slices = cutIntoSlices(allocator, sources.tables)?;
        errdefer slices.deinit();

        let slice_slots = std.array_list.Managed(SlicePartSlot).init(allocator);
        defer {
            for (*s of slice_slots.items) {
                if (*p := s.out) p.~init();
            }
            slice_slots.deinit();
        }
        slice_slots.ensureTotalCapacity(slices.items.len)?;
        for (sl of slices.items) {
            slice_slots.appendAssumeCapacity(SlicePartSlot{ slice: sl });
        }
        ir_parallel.forEachMut(
            SlicePartSlot,
            slice_slots.items,
            in_parallel,
            SlicePartCtx{ allocator: allocator, sources: sources },
            buildSlicePart,
        );

        let by_part = std.array_list.Managed(EntriesByPart).init(allocator);
        defer by_part.deinit();
        by_part.ensureTotalCapacity(slice_slots.items.len)?;
        for (s of slice_slots.items) {
            if (s.failed) return error.OutOfMemory;
            by_part.appendAssumeCapacity(s.out.?);
        }

        let part_slots = std.array_list.Managed(PartListSlot).init(allocator);
        defer {
            for (*ps of part_slots.items) ps.out.deinit();
            part_slots.deinit();
        }
        part_slots.ensureTotalCapacity(PART_COUNT)?;
        let p: usize = 0;
        while (p < PART_COUNT) : (p += 1) {
            part_slots.appendAssumeCapacity(PartListSlot{
                part: p,
                out: std.array_list.Managed(StringEntry).init(allocator),
            });
        }
        ir_parallel.forEachMut(
            PartListSlot,
            part_slots.items,
            in_parallel,
            PartListCtx{ allocator: allocator, sources: sources, by_part: by_part.items },
            buildPartList,
        );

        let part_starts: [PART_COUNT + 1]usize = undefined;
        part_starts[0] = 0;
        let k: usize = 0;
        while (k < PART_COUNT) : (k += 1) {
            if (part_slots.items[k].failed) return error.OutOfMemory;
            part_starts[k + 1] = part_starts[k] + part_slots.items[k].out.items.len;
        }

        let entries = std.array_list.Managed(StringEntry).init(allocator);
        errdefer entries.deinit();
        entries.ensureTotalCapacity(part_starts[PART_COUNT])?;
        for (ps of part_slots.items) {
            entries.appendSliceAssumeCapacity(ps.out.items);
        }
        return ProgramStrings{
            allocator: allocator,
            sources: sources,
            slices: move slices,
            entries: move entries,
            part_starts: part_starts,
        };
    }

    fn find(entry: StringEntry): StringId {
        const part = partOf(entry.hash);
        const start = _.part_starts[part];
        const in_part = _.entries.items[start.._.part_starts[part + 1]];

        let lo: usize = 0;
        let hi: usize = in_part.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (in_part[mid].hash < entry.hash) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        const first = lo;
        const next_same = (first + 1 < in_part.len) && (in_part[first + 1].hash == entry.hash);
        let place: usize? = null;
        if (next_same) {
            let b_lo: usize = 0;
            let b_hi: usize = in_part.len;
            while (b_lo < b_hi) {
                const mid = b_lo + (b_hi - b_lo) / 2;
                const ord = _.sources.compare(in_part[mid], entry);
                if (ord == .lt) {
                    b_lo = mid + 1;
                } else if (ord == .gt) {
                    b_hi = mid;
                } else {
                    place = mid;
                    break;
                }
            }
        } else if (first < in_part.len && in_part[first].hash == entry.hash) {
            place = first;
        }
        const resolved = place ?? @panic("every string below the length of its tables is merged");
        return StringId.new(start + resolved);
    }

    fn makeTable(allocator: std.mem.Allocator, in_parallel: InParallel): StringTable! {
        * = in_parallel;
        let table = StringTable.init(allocator);
        for (entry of _.entries.items) {
            const text = _.sources.bytes(entry);
            * = table.intern(text)?;
        }
        return move table;
    }

    fn listIds(
        allocator: std.mem.Allocator,
        in_parallel: InParallel,
    ): (std.array_list.Managed(std.array_list.Managed(StringId?)))! {
        let program_ids = std.array_list.Managed(std.array_list.Managed(StringId?)).init(allocator);
        errdefer {
            for (*row of program_ids.items) row.deinit();
            program_ids.deinit();
        }
        program_ids.ensureTotalCapacity(_.sources.tables.len)?;
        for (set of _.sources.tables) {
            let row = std.array_list.Managed(StringId?).init(allocator);
            errdefer row.deinit();
            row.resize(@as(usize, set.lengths.strings))?;
            @memset(row.items, null);
            program_ids.appendAssumeCapacity(move row);
        }

        let work_items = std.array_list.Managed(FillIdsTask).init(allocator);
        defer work_items.deinit();
        work_items.ensureTotalCapacity(_.slices.items.len)?;
        for (slice of _.slices.items) {
            const row = program_ids.items[@as(usize, slice.tables)].items;
            work_items.appendAssumeCapacity(FillIdsTask{
                slice: slice,
                program_ids: row[@as(usize, slice.start)..@as(usize, slice.end)],
            });
        }
        ir_parallel.forEachMut(
            FillIdsTask,
            work_items.items,
            in_parallel,
            FillIdsCtx{ program_strings: _ },
            fillSliceIds,
        );
        return move program_ids;
    }

    ~init() {
        _.slices.deinit();
        _.entries.deinit();
    }
}

fn defaultStringHash(table: *const StringTable, id: StringId): u64 {
    return table.hash(id);
}

pub fn orderStrings(
    allocator: std.mem.Allocator,
    tables: []const LinkTables,
    in_parallel: InParallel,
): ProgramStrings! {
    const sources = StringSources{
        tables: tables,
        hash_of: defaultStringHash,
    };
    return ProgramStrings.new(allocator, sources, in_parallel);
}

pub fn mergeStringsOf(
    allocator: std.mem.Allocator,
    sources: StringSources,
    in_parallel: InParallel,
): MergedStringsResult! {
    let ordered = ProgramStrings.new(allocator, sources, in_parallel)?;
    let table = ordered.makeTable(allocator, in_parallel)?;
    let ids = ordered.listIds(allocator, in_parallel)?;
    return MergedStringsResult{
        table: move table,
        program_ids: move ids,
    };
}

pub fn mergeStrings(
    allocator: std.mem.Allocator,
    tables: []const LinkTables,
    in_parallel: InParallel,
): MergedStringsResult! {
    const sources = StringSources{
        tables: tables,
        hash_of: defaultStringHash,
    };
    return mergeStringsOf(allocator, sources, in_parallel);
}
