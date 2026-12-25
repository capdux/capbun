// Source: bun-v1.5.0 src/aot/link/merge_property_keys.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_pkeys from "../ir/property_keys.cp";
import tables_mod from "./tables.cp";

pub const LayoutId = ir_ids.LayoutId;
pub const ModuleId = ir_ids.ModuleId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const InParallel = ir_parallel.InParallel;
pub const PropertyKey = ir_pkeys.PropertyKey;
pub const PropertyKeyTable = ir_pkeys.PropertyKeyTable;
pub const LinkTables = tables_mod.LinkTables;

const PART_COUNT: usize = 64;
const SAMPLES_PER_PART: usize = 8;
const MIN_PART_LENGTH: usize = 1 << 12;

pub struct PropertyKeyTableIds {
    strings: []const StringId?,
    layouts: []const LayoutId?,
    modules: []const ModuleId?,
}

pub struct MergedPropertyKeys {
    table: PropertyKeyTable,
    program_ids: std.array_list.Managed(std.array_list.Managed(PropertyKeyId?)),

    ~init() {
        for (*row of _.program_ids.items) row.deinit();
        _.program_ids.deinit();
    }
}

fn findProgramId(comptime I: type, id_opt: I?, program_ids: []const I?): (I?)? {
    if (id := id_opt) {
        if (mapped := program_ids[id.index()]) return mapped;
        return null;
    }
    return @as(I?, null);
}

fn remapKey(key: PropertyKey, ids: PropertyKeyTableIds): PropertyKey? {
    const mapped_text = findProgramId(StringId, key.text, ids.strings) ?? return null;
    const mapped_owner = findProgramId(LayoutId, key.owner, ids.layouts) ?? return null;
    const mapped_module = findProgramId(ModuleId, key.module, ids.modules) ?? return null;
    return PropertyKey{
        kind: key.kind,
        text: mapped_text,
        owner: mapped_owner,
        symbol: key.symbol,
        module: mapped_module,
        call_number: key.call_number,
    };
}

fn comparePropertyKey(a: PropertyKey, b: PropertyKey): std.math.Order {
    const ok = std.math.order(@intFromEnum(a.kind), @intFromEnum(b.kind));
    if (ok != .eq) return ok;
    const at: u64 = if (v := a.text) @as(u64, v.toWord()) + 1 else 0;
    const bt: u64 = if (v := b.text) @as(u64, v.toWord()) + 1 else 0;
    if (at != bt) return std.math.order(at, bt);
    const ao: u64 = if (v := a.owner) @as(u64, v.toWord()) + 1 else 0;
    const bo: u64 = if (v := b.owner) @as(u64, v.toWord()) + 1 else 0;
    if (ao != bo) return std.math.order(ao, bo);
    const asy: u64 = if (v := a.symbol) @as(u64, @intFromEnum(v)) + 1 else 0;
    const bsy: u64 = if (v := b.symbol) @as(u64, @intFromEnum(v)) + 1 else 0;
    if (asy != bsy) return std.math.order(asy, bsy);
    const am: u64 = if (v := a.module) @as(u64, v.toWord()) + 1 else 0;
    const bm: u64 = if (v := b.module) @as(u64, v.toWord()) + 1 else 0;
    if (am != bm) return std.math.order(am, bm);
    const ac: u64 = if (v := a.call_number) @as(u64, v) + 1 else 0;
    const bc: u64 = if (v := b.call_number) @as(u64, v) + 1 else 0;
    return std.math.order(ac, bc);
}

fn keyLessThan(_: void, a: PropertyKey, b: PropertyKey): bool { return comparePropertyKey(a, b) == .lt; }

fn sortDistinctKeys(keys: *std.array_list.Managed(PropertyKey)) {
    const empty_ctx: void = undefined;
    std.mem.sort(PropertyKey, keys.items, empty_ctx, keyLessThan);
    let w: usize = 0;
    let r: usize = 0;
    while (r < keys.items.len) : (r += 1) {
        if (w == 0 || comparePropertyKey(keys.items[w - 1], keys.items[r]) != .eq) {
            keys.items[w] = keys.items[r];
            w += 1;
        }
    }
    keys.items.len = w;
}

fn partitionPointBelow(slice: []const PropertyKey, bound: PropertyKey): usize {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (comparePropertyKey(slice[mid], bound) == .lt) lo = mid + 1 else hi = mid;
    }
    return lo;
}

fn binarySearchKey(slice: []const PropertyKey, target: PropertyKey): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ord = comparePropertyKey(slice[mid], target);
        if (ord == .lt) { lo = mid + 1; } else if (ord == .gt) { hi = mid; } else return mid;
    }
    return null;
}

fn chooseSplitters(
    allocator: std.mem.Allocator,
    runs: []const std.array_list.Managed(PropertyKey),
): (std.array_list.Managed(PropertyKey))! {
    let count: usize = 0;
    for (run of runs) count += run.items.len;
    if (count < PART_COUNT * MIN_PART_LENGTH) {
        return std.array_list.Managed(PropertyKey).init(allocator);
    }
    const stride = count / (PART_COUNT * SAMPLES_PER_PART);
    let samples = std.array_list.Managed(PropertyKey).init(allocator);
    defer samples.deinit();
    let seen: usize = 0;
    for (run of runs) {
        for (key of run.items) {
            if (seen % stride == 0) samples.append(key)?;
            seen += 1;
        }
    }
    sortDistinctKeys(&samples);
    let out = std.array_list.Managed(PropertyKey).init(allocator);
    errdefer out.deinit();
    let idx: usize = SAMPLES_PER_PART;
    while (idx < samples.items.len) : (idx += SAMPLES_PER_PART) {
        out.append(samples.items[idx])?;
    }
    return move out;
}

struct PartMergeSlot {
    part: usize,
    keys: std.array_list.Managed(PropertyKey),
    failed: bool = false,
}

struct PartMergeCtx {
    runs: []const std.array_list.Managed(PropertyKey),
    splitters: []const PropertyKey,
}

fn mergeOnePart(ctx: PartMergeCtx, slot: *PartMergeSlot) {
    const part = slot.part;
    const lo_bound: PropertyKey? = if (part > 0) ctx.splitters[part - 1] else null;
    const hi_bound: PropertyKey? = if (part < ctx.splitters.len) ctx.splitters[part] else null;
    for (run of ctx.runs) {
        const start = if (f := lo_bound) partitionPointBelow(run.items, f) else 0;
        const end = if (t := hi_bound) partitionPointBelow(run.items, t) else run.items.len;
        if (end > start) {
            slot.keys.appendSlice(run.items[start..end]) catch { slot.failed = true; return; };
        }
    }
    sortDistinctKeys(&slot.keys);
}

fn uniteRuns(
    allocator: std.mem.Allocator,
    runs: []const std.array_list.Managed(PropertyKey),
    in_parallel: InParallel,
): (std.array_list.Managed(PropertyKey))! {
    let splitters = chooseSplitters(allocator, runs)?;
    defer splitters.deinit();

    const part_count = splitters.items.len + 1;
    let slots = std.array_list.Managed(PartMergeSlot).init(allocator);
    defer {
        for (*s of slots.items) s.keys.deinit();
        slots.deinit();
    }
    slots.ensureTotalCapacity(part_count)?;
    let p: usize = 0;
    while (p < part_count) : (p += 1) {
        slots.appendAssumeCapacity(PartMergeSlot{
            part: p,
            keys: std.array_list.Managed(PropertyKey).init(allocator),
        });
    }
    ir_parallel.forEachMut(PartMergeSlot, slots.items, in_parallel, PartMergeCtx{ runs: runs, splitters: splitters.items }, mergeOnePart);

    let total: usize = 0;
    for (s of slots.items) {
        if (s.failed) return error.OutOfMemory;
        total += s.keys.items.len;
    }
    let united = std.array_list.Managed(PropertyKey).init(allocator);
    errdefer united.deinit();
    united.ensureTotalCapacity(total)?;
    for (s of slots.items) united.appendSliceAssumeCapacity(s.keys.items);
    return move united;
}

struct BuildRunSlot { table_index: usize, run: std.array_list.Managed(PropertyKey), failed: bool = false }
struct BuildRunCtx { lists: []const []const PropertyKey, ids: []const PropertyKeyTableIds }

fn buildOneRun(ctx: BuildRunCtx, slot: *BuildRunSlot) {
    const list = ctx.lists[slot.table_index];
    const ids = ctx.ids[slot.table_index];
    for (key of list) {
        if (remapped := remapKey(key, ids)) {
            slot.run.append(remapped) catch { slot.failed = true; return; };
        }
    }
    sortDistinctKeys(&slot.run);
}

struct MapIdsSlot { table_index: usize, mapped: std.array_list.Managed(PropertyKeyId?), failed: bool = false }
struct MapIdsCtx { lists: []const []const PropertyKey, ids: []const PropertyKeyTableIds, program_keys: []const PropertyKey }

fn mapOneTableIds(ctx: MapIdsCtx, slot: *MapIdsSlot) {
    const list = ctx.lists[slot.table_index];
    const ids = ctx.ids[slot.table_index];
    slot.mapped.ensureTotalCapacity(list.len) catch { slot.failed = true; return; };
    for (key of list) {
        if (remapped := remapKey(key, ids)) {
            const rank = binarySearchKey(ctx.program_keys, remapped) ?? @panic("every key that the program can hold was sorted");
            slot.mapped.appendAssumeCapacity(PropertyKeyId.new(rank));
        } else {
            slot.mapped.appendAssumeCapacity(null);
        }
    }
}

pub fn mergeKeyLists(
    allocator: std.mem.Allocator,
    lists: []const []const PropertyKey,
    ids: []const PropertyKeyTableIds,
    in_parallel: InParallel,
): MergedPropertyKeys! {
    std.debug.assert(lists.len == ids.len);
    let run_slots = std.array_list.Managed(BuildRunSlot).init(allocator);
    defer {
        for (*s of run_slots.items) s.run.deinit();
        run_slots.deinit();
    }
    run_slots.ensureTotalCapacity(lists.len)?;
    let i: usize = 0;
    while (i < lists.len) : (i += 1) {
        run_slots.appendAssumeCapacity(BuildRunSlot{ table_index: i, run: std.array_list.Managed(PropertyKey).init(allocator) });
    }
    ir_parallel.forEachMut(BuildRunSlot, run_slots.items, in_parallel, BuildRunCtx{ lists: lists, ids: ids }, buildOneRun);

    let runs = std.array_list.Managed(std.array_list.Managed(PropertyKey)).init(allocator);
    defer runs.deinit();
    runs.ensureTotalCapacity(lists.len)?;
    for (s of run_slots.items) {
        if (s.failed) return error.OutOfMemory;
        runs.appendAssumeCapacity(s.run);
    }
    let program_keys = uniteRuns(allocator, runs.items, in_parallel)?;
    defer program_keys.deinit();

    let id_slots = std.array_list.Managed(MapIdsSlot).init(allocator);
    defer id_slots.deinit();
    id_slots.ensureTotalCapacity(lists.len)?;
    let j: usize = 0;
    while (j < lists.len) : (j += 1) {
        id_slots.appendAssumeCapacity(MapIdsSlot{ table_index: j, mapped: std.array_list.Managed(PropertyKeyId?).init(allocator) });
    }
    ir_parallel.forEachMut(MapIdsSlot, id_slots.items, in_parallel, MapIdsCtx{ lists: lists, ids: ids, program_keys: program_keys.items }, mapOneTableIds);

    let program_ids = std.array_list.Managed(std.array_list.Managed(PropertyKeyId?)).init(allocator);
    errdefer {
        for (*row of program_ids.items) row.deinit();
        program_ids.deinit();
    }
    program_ids.ensureTotalCapacity(lists.len)?;
    for (*slot of id_slots.items) {
        if (slot.failed) return error.OutOfMemory;
        program_ids.appendAssumeCapacity(move slot.mapped);
    }

    let table = PropertyKeyTable.init(allocator);
    for (k of program_keys.items) * = table.intern(k)?;
    return MergedPropertyKeys{ table: move table, program_ids: move program_ids };
}

pub fn mergePropertyKeys(
    allocator: std.mem.Allocator,
    tables: []const LinkTables,
    ids: []const PropertyKeyTableIds,
    in_parallel: InParallel,
): MergedPropertyKeys! {
    let lists = std.array_list.Managed([]const PropertyKey).init(allocator);
    defer lists.deinit();
    lists.ensureTotalCapacity(tables.len)?;
    for (t of tables) {
        const len = @as(usize, t.lengths.property_keys);
        lists.appendAssumeCapacity(t.property_keys.asSlice()[0..len]);
    }
    return mergeKeyLists(allocator, lists.items, ids, in_parallel);
}
