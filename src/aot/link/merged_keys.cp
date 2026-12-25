// Source: bun-v1.5.0 src/aot/link/merged_keys.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_types from "../ir/types.cp";
import pkeys from "./program_keys.cp";
import state from "./state.cp";

pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const VariableId = ir_ids.VariableId;
pub const InParallel = ir_parallel.InParallel;
pub const TypeTable = ir_types.TypeTable;

pub const AtomInterner = pkeys.AtomInterner;
pub const ProgramFunctionKey = pkeys.ProgramFunctionKey;
pub const ProgramLayoutKey = pkeys.ProgramLayoutKey;
pub const ProgramVariableKey = pkeys.ProgramVariableKey;
pub const ModuleTable = state.ModuleTable;

const RUN_LENGTH: usize = 1 << 12;
const SAMPLE_DISTANCE: usize = RUN_LENGTH / 16;
const MAX_PART_COUNT: usize = 128;

pub fn Ranked(comptime K: type): type {
    return struct {
        rank: u128,
        key: K,

        static fn new(key: K): @This() {
            return @This(){
                rank: key.rank(),
                key: key,
            };
        }

        fn compare(other: @This(), atoms: *const AtomInterner): std.math.Order {
            const by_rank = std.math.order(_.rank, other.rank);
            if (by_rank == .eq && !_.key.eql(other.key)) {
                return _.key.compare(other.key, atoms);
            }
            return by_rank;
        }
    };
}

pub fn IndexList(): type {
    return std.array_list.Managed(u32);
}

pub fn MergedKeys(comptime K: type): type {
    return struct {
        keys: std.array_list.Managed(K),
        local_to_merged: std.array_list.Managed(std.array_list.Managed(u32)),
        atoms: *const AtomInterner,

        static fn initEmpty(allocator: std.mem.Allocator, atoms: *const AtomInterner): @This() {
            return @This(){
                keys: std.array_list.Managed(K).init(allocator),
                local_to_merged: std.array_list.Managed(std.array_list.Managed(u32)).init(allocator),
                atoms: atoms,
            };
        }

        fn find(key: K): u32? {
            const target = Ranked(K).new(key);
            const items = _.keys.items;
            let lo: usize = 0;
            let hi: usize = items.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const ord = Ranked(K).new(items[mid]).compare(target, _.atoms);
                if (ord == .lt) {
                    lo = mid + 1;
                } else if (ord == .gt) {
                    hi = mid;
                } else {
                    return @intCast(mid);
                }
            }
            return null;
        }

        ~init() {
            for (*list of _.local_to_merged.items) {
                list.deinit();
            }
            _.local_to_merged.deinit();
            _.keys.deinit();
        }
    };
}

struct KeyRange {
    start: usize,
    end: usize,
}

fn partitionPointUsize(slice: []const usize, target: usize): usize {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] <= target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

fn gatherKeys(
    comptime K: type,
    allocator: std.mem.Allocator,
    lists: []const []const K,
    starts: []const usize,
    range: KeyRange,
): (std.array_list.Managed(Ranked(K)))! {
    let keys = std.array_list.Managed(Ranked(K)).init(allocator);
    errdefer keys.deinit();
    keys.ensureTotalCapacity(range.end - range.start)?;
    const first = partitionPointUsize(starts, range.start) - 1;
    let idx = first;
    while (idx < lists.len) : (idx += 1) {
        const start = starts[idx];
        if (start >= range.end) break;
        const list = lists[idx];
        const from_idx: usize = if (range.start > start) range.start - start else 0;
        const to_idx = @min(list.len, range.end - start);
        let j = from_idx;
        while (j < to_idx) : (j += 1) {
            keys.appendAssumeCapacity(Ranked(K).new(list[j]));
        }
    }
    return move keys;
}

fn sortRankedSlice(
    comptime K: type,
    items: []Ranked(K),
    atoms: *const AtomInterner,
) {
    const Ctx = struct {
        atoms: *const AtomInterner,

        fn lessThan(c: @This(), a: Ranked(K), b: Ranked(K)): bool {
            return a.compare(b, c.atoms) == .lt;
        }
    };
    std.mem.sort(Ranked(K), items, Ctx{ atoms: atoms }, Ctx.lessThan);
}

fn dedupRankedList(
    comptime K: type,
    list: *std.array_list.Managed(Ranked(K)),
    atoms: *const AtomInterner,
) {
    if (list.items.len <= 1) return;
    let write: usize = 1;
    let read: usize = 1;
    while (read < list.items.len) : (read += 1) {
        if (list.items[write - 1].compare(list.items[read], atoms) != .eq) {
            list.items[write] = list.items[read];
            write += 1;
        }
    }
    list.items.len = write;
}

fn chooseSplitters(
    comptime K: type,
    allocator: std.mem.Allocator,
    runs: []const std.array_list.Managed(Ranked(K)),
    atoms: *const AtomInterner,
): (std.array_list.Managed(Ranked(K)))! {
    let samples = std.array_list.Managed(Ranked(K)).init(allocator);
    defer samples.deinit();
    for (run of runs) {
        let idx: usize = 0;
        while (idx < run.items.len) : (idx += SAMPLE_DISTANCE) {
            samples.append(run.items[idx])?;
        }
    }
    sortRankedSlice(K, samples.items, atoms);
    const part_count = @min(runs.len, MAX_PART_COUNT);
    if (part_count <= 1 || samples.items.len == 0) {
        return std.array_list.Managed(Ranked(K)).init(allocator);
    }
    let splitters = std.array_list.Managed(Ranked(K)).init(allocator);
    errdefer splitters.deinit();
    splitters.ensureTotalCapacity(part_count - 1)?;
    let part: usize = 1;
    while (part < part_count) : (part += 1) {
        const place = (part * samples.items.len) / part_count;
        splitters.appendAssumeCapacity(samples.items[place]);
    }
    return move splitters;
}

fn countBelowRanked(
    comptime K: type,
    run: []const Ranked(K),
    bound: Ranked(K),
    atoms: *const AtomInterner,
): usize {
    let lo: usize = 0;
    let hi: usize = run.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (run[mid].compare(bound, atoms) == .lt) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

fn cutRun(
    comptime K: type,
    run: []const Ranked(K),
    from_opt: Ranked(K)?,
    to_opt: Ranked(K)?,
    atoms: *const AtomInterner,
): []const Ranked(K) {
    const lo = if (b := from_opt) countBelowRanked(K, run, b, atoms) else 0;
    const hi = if (b := to_opt) countBelowRanked(K, run, b, atoms) else run.len;
    if (lo >= hi) return run[0..0];
    return run[lo..hi];
}

fn mergeTwoRuns(
    comptime K: type,
    allocator: std.mem.Allocator,
    first: []const Ranked(K),
    second: []const Ranked(K),
    atoms: *const AtomInterner,
): (std.array_list.Managed(Ranked(K)))! {
    let merged = std.array_list.Managed(Ranked(K)).init(allocator);
    errdefer merged.deinit();
    merged.ensureTotalCapacity(first.len + second.len)?;
    let i: usize = 0;
    let j: usize = 0;
    while (i < first.len && j < second.len) {
        const ord = first[i].compare(second[j], atoms);
        if (ord == .gt) {
            merged.appendAssumeCapacity(second[j]);
            j += 1;
        } else if (ord == .lt) {
            merged.appendAssumeCapacity(first[i]);
            i += 1;
        } else {
            merged.appendAssumeCapacity(first[i]);
            i += 1;
            j += 1;
        }
    }
    if (i < first.len) merged.appendSliceAssumeCapacity(first[i..]);
    if (j < second.len) merged.appendSliceAssumeCapacity(second[j..]);
    return move merged;
}

fn mergeRuns(
    comptime K: type,
    allocator: std.mem.Allocator,
    runs: []const []const Ranked(K),
    atoms: *const AtomInterner,
): (std.array_list.Managed(Ranked(K)))! {
    if (runs.len == 0) {
        return std.array_list.Managed(Ranked(K)).init(allocator);
    }
    if (runs.len == 1) {
        let copy = std.array_list.Managed(Ranked(K)).init(allocator);
        errdefer copy.deinit();
        copy.appendSlice(runs[0])?;
        return move copy;
    }
    if (runs.len == 2) {
        return mergeTwoRuns(K, allocator, runs[0], runs[1], atoms);
    }
    const mid = runs.len / 2;
    let left = mergeRuns(K, allocator, runs[0..mid], atoms)?;
    defer left.deinit();
    let right = mergeRuns(K, allocator, runs[mid..], atoms)?;
    defer right.deinit();
    return mergeTwoRuns(K, allocator, left.items, right.items, atoms);
}

struct PartPlace {
    part: usize,
    place: usize,
}

fn findPlace(
    comptime K: type,
    splitters: []const Ranked(K),
    parts: []const std.array_list.Managed(Ranked(K)),
    key: Ranked(K),
    atoms: *const AtomInterner,
): PartPlace? {
    let lo: usize = 0;
    let hi: usize = splitters.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (splitters[mid].compare(key, atoms) != .gt) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    const part = lo;
    const slice = parts[part].items;
    let plo: usize = 0;
    let phi: usize = slice.len;
    while (plo < phi) {
        const pmid = plo + (phi - plo) / 2;
        const ord = slice[pmid].compare(key, atoms);
        if (ord == .lt) {
            plo = pmid + 1;
        } else if (ord == .gt) {
            phi = pmid;
        } else {
            return PartPlace{ part: part, place: pmid };
        }
    }
    return null;
}

pub fn mergeKeys(
    comptime K: type,
    allocator: std.mem.Allocator,
    lists: []const []const K,
    atoms: *const AtomInterner,
    in_parallel: InParallel,
): (MergedKeys(K))! {
    let starts = std.array_list.Managed(usize).init(allocator);
    defer starts.deinit();
    starts.ensureTotalCapacity(lists.len)?;
    let key_count: usize = 0;
    for (list of lists) {
        starts.appendAssumeCapacity(key_count);
        key_count += list.len;
    }

    let runs = std.array_list.Managed(std.array_list.Managed(Ranked(K))).init(allocator);
    defer {
        for (*r of runs.items) r.deinit();
        runs.deinit();
    }
    let start_pos: usize = 0;
    while (start_pos < key_count) : (start_pos += RUN_LENGTH) {
        const range = KeyRange{ start: start_pos, end: @min(key_count, start_pos + RUN_LENGTH) };
        let run = gatherKeys(K, allocator, lists, starts.items, range)?;
        sortRankedSlice(K, run.items, atoms);
        dedupRankedList(K, &run, atoms);
        runs.append(move run)?;
    }

    let splitters = std.array_list.Managed(Ranked(K)).init(allocator);
    defer splitters.deinit();
    let parts = std.array_list.Managed(std.array_list.Managed(Ranked(K))).init(allocator);
    defer {
        for (*p of parts.items) p.deinit();
        parts.deinit();
    }

    if (runs.items.len < 2) {
        for (*r of runs.items) {
            let moved = std.array_list.Managed(Ranked(K)).init(allocator);
            errdefer moved.deinit();
            moved.appendSlice(r.items)?;
            parts.append(move moved)?;
        }
    } else {
        let chosen = chooseSplitters(K, allocator, runs.items, atoms)?;
        defer chosen.deinit();
        splitters.appendSlice(chosen.items)?;

        let part_idx: usize = 0;
        const part_total = splitters.items.len + 1;
        while (part_idx < part_total) : (part_idx += 1) {
            const from_opt: Ranked(K)? = if (part_idx > 0) splitters.items[part_idx - 1] else null;
            const to_opt: Ranked(K)? = if (part_idx < splitters.items.len) splitters.items[part_idx] else null;
            let pieces = std.array_list.Managed([]const Ranked(K)).init(allocator);
            defer pieces.deinit();
            for (r_item of runs.items) {
                const piece = cutRun(K, r_item.items, from_opt, to_opt, atoms);
                if (piece.len > 0) pieces.append(piece)?;
            }
            let merged_part = mergeRuns(K, allocator, pieces.items, atoms)?;
            parts.append(move merged_part)?;
        }
    }

    let total_distinct: usize = 0;
    for (p of parts.items) total_distinct += p.items.len;

    let part_starts = std.array_list.Managed(usize).init(allocator);
    defer part_starts.deinit();
    part_starts.ensureTotalCapacity(parts.items.len)?;

    let out = MergedKeys(K).initEmpty(allocator, atoms);
    errdefer drop(out);
    out.keys.ensureTotalCapacity(total_distinct)?;
    for (p of parts.items) {
        part_starts.appendAssumeCapacity(out.keys.items.len);
        for (ranked of p.items) {
            out.keys.appendAssumeCapacity(ranked.key);
        }
    }
    std.debug.assert(out.keys.items.len <= std.math.maxInt(u32));

    out.local_to_merged.ensureTotalCapacity(lists.len)?;
    for (list of lists) {
        let idx_list = std.array_list.Managed(u32).init(allocator);
        errdefer idx_list.deinit();
        idx_list.resize(list.len)?;
        @memset(idx_list.items, 0);
        out.local_to_merged.appendAssumeCapacity(move idx_list);
    }

    const MapPiece = struct {
        keys: []const K,
        indexes: []u32,
    };
    let map_pieces = std.array_list.Managed(MapPiece).init(allocator);
    defer map_pieces.deinit();
    let li: usize = 0;
    while (li < lists.len) : (li += 1) {
        const list = lists[li];
        const indexes = out.local_to_merged.items[li].items;
        let offset: usize = 0;
        while (offset < list.len) : (offset += RUN_LENGTH) {
            const end = @min(offset + RUN_LENGTH, list.len);
            map_pieces.append(MapPiece{
                keys: list[offset..end],
                indexes: indexes[offset..end],
            })?;
        }
    }

    const MapCtx = struct {
        splitters: []const Ranked(K),
        parts: []const std.array_list.Managed(Ranked(K)),
        part_starts: []const usize,
        atoms: *const AtomInterner,

        fn work(c: @This(), piece: *MapPiece) {
            let k_idx: usize = 0;
            while (k_idx < piece.keys.len) : (k_idx += 1) {
                const found = findPlace(K, c.splitters, c.parts, Ranked(K).new(piece.keys[k_idx]), c.atoms) ?? @panic("the keys of every list were merged");
                piece.indexes[k_idx] = @intCast(c.part_starts[found.part] + found.place);
            }
        }
    };
    ir_parallel.forEachMut(
        MapPiece,
        map_pieces.items,
        in_parallel,
        MapCtx{
            splitters: splitters.items,
            parts: parts.items,
            part_starts: part_starts.items,
            atoms: atoms,
        },
        MapCtx.work,
    );

    return move out;
}

pub struct MergedUnitStub {
    tables: u32,
}

pub struct MergedTableStub {
    types: *const TypeTable,
}

pub struct Merged {
    units: []const MergedUnitStub,
    tables: []const MergedTableStub,
    modules: *const ModuleTable,
    functions: *const MergedKeys(ProgramFunctionKey),
    layouts: *const MergedKeys(ProgramLayoutKey),
    variables: *const MergedKeys(ProgramVariableKey),
    in_parallel: InParallel,

    fn function(unit: *const MergedUnitStub, id: FunctionId): u32 {
        return _.functions.local_to_merged.items[@as(usize, unit.tables)].items[id.index()];
    }

    fn layout(unit: *const MergedUnitStub, id: LayoutId): u32 {
        return _.layouts.local_to_merged.items[@as(usize, unit.tables)].items[id.index()];
    }

    fn variable(unit: *const MergedUnitStub, id: VariableId): u32 {
        return _.variables.local_to_merged.items[@as(usize, unit.tables)].items[id.index()];
    }

    fn typesOf(unit: *const MergedUnitStub): *const TypeTable {
        return _.tables[@as(usize, unit.tables)].types;
    }
}

struct TestNumberKey {
    value: u64,

    fn rank(): u128 {
        return @as(u128, _.value / 8);
    }

    fn eql(other: TestNumberKey): bool {
        return _.value == other.value;
    }

    fn compare(other: TestNumberKey, atoms: *const AtomInterner): std.math.Order {
        * = atoms;
        return std.math.order(_.value, other.value);
    }
}

fn dummyAtomBytes(ctx: *!?, atom: pkeys.Atom): []const u8 {
    * = ctx;
    * = atom;
    return "";
}

pub fn runMergedKeysSelfTest(allocator: std.mem.Allocator)! {
    const atoms = AtomInterner{ ctx: null, bytes_fn: dummyAtomBytes };
    const list_a: [3]TestNumberKey = [
        TestNumberKey{ value: 9 },
        TestNumberKey{ value: 4 },
        TestNumberKey{ value: 1 },
    ];
    const list_b: [2]TestNumberKey = [
        TestNumberKey{ value: 4 },
        TestNumberKey{ value: 7 },
    ];
    const empty_list: [0]TestNumberKey = undefined;
    const lists: [3][]const TestNumberKey = [ empty_list[0..0], list_a[0..], list_b[0..] ];

    let merged = mergeKeys(TestNumberKey, allocator, lists[0..], &atoms, InParallel.serial())?;
    std.debug.assert(merged.keys.items.len == 4);
    std.debug.assert(merged.keys.items[0].value == 1);
    std.debug.assert(merged.keys.items[1].value == 4);
    std.debug.assert(merged.keys.items[2].value == 7);
    std.debug.assert(merged.keys.items[3].value == 9);
    std.debug.assert(merged.local_to_merged.items[0].items.len == 0);
    std.debug.assert(merged.local_to_merged.items[1].items[0] == 3);
    std.debug.assert(merged.local_to_merged.items[1].items[1] == 1);
    std.debug.assert(merged.local_to_merged.items[1].items[2] == 0);
    std.debug.assert(merged.find(TestNumberKey{ value: 7 }) == @as(u32?, 2));
    std.debug.assert(merged.find(TestNumberKey{ value: 5 }) == null);
}
