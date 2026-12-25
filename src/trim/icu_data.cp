// Source: bun-v1.5.0 src/trim/icu_data.rs | Eco: decouple
//! ICU common data package (`CmnD\x01`) surgical item removal:
//! replaces removed item bodies with 16-byte `BUNICUREMOVED` tombstones,
//! repoints TOC data offsets, and returns freed dead byte ranges.

import removable from "./removable_features/mod.cp";
import trim_error from "./error.cp";
import model from "./model.cp";

const Feature = removable.Feature;
const TrimInternalError = trim_error.TrimInternalError;
const IcuRemovalReason = model.IcuRemovalReason;
const OwnedVec = model.OwnedVec;
const RemovedIcuItems = model.RemovedIcuItems;
const U32Range = model.U32Range;

/// What is left of a removed item, of `TOMBSTONE_SIZE` bytes: `src/jsc/bindings/bun_icu_decompress.cpp` reads it.
const TOMBSTONE_MAGIC: [13]u8 = [ 'B', 'U', 'N', 'I', 'C', 'U', 'R', 'E', 'M', 'O', 'V', 'E', 'D' ];
/// The next byte, if the index of a feature follows.
const NAMES_FEATURE: u8 = 1;
const TOMBSTONE_SIZE: u32 = 16;

const MINIMUM_PACKAGE_SIZE: usize = 32;
const MINIMUM_HEADER_SIZE: usize = 20;
const COUNT_SIZE: usize = 4;
const ENTRY_SIZE: usize = 8;
const DATA_OFFSET_FIELD: usize = 4;

struct TableOfContents {
    start: usize,
    count: u32,

    fn entryPosition(index: u32): usize {
        return _.start + COUNT_SIZE + ENTRY_SIZE * @as(usize, index);
    }

    fn nameOffset(package: []const u8, index: u32): u32? {
        if (index >= _.count) return null;
        return u32At(package, _.entryPosition(index));
    }

    fn dataOffset(package: []const u8, index: u32): u32? {
        if (index >= _.count) return null;
        return u32At(package, _.entryPosition(index) + DATA_OFFSET_FIELD);
    }

    fn itemStart(package: []const u8, index: u32): u32? {
        if (index == _.count) {
            if (package.len > std.math.maxInt(u32)) return null;
            return @intCast(package.len);
        }
        const off = _.dataOffset(package, index) ?? return null;
        return @as(u32, @intCast(_.start)) + off;
    }

    fn checkEntries(package: []const u8): bool {
        const rem = package.len - _.start;
        if (rem > std.math.maxInt(u32)) return false;
        const limit: u32 = @intCast(rem);
        const entries_span = _.entryPosition(_.count) - _.start;
        if (entries_span > std.math.maxInt(u32)) return false;
        const entries_size: u32 = @intCast(entries_span);
        let previous_data_offset = entries_size;

        let index: u32 = 0;
        while (index < _.count) : (index += 1) {
            const data_offset = _.dataOffset(package, index) ?? return false;
            const name_offset = _.nameOffset(package, index) ?? return false;
            if (data_offset < previous_data_offset || name_offset < entries_size || name_offset >= limit) {
                return false;
            }
            const name_pos = _.start + @as(usize, name_offset);
            if (name_pos >= package.len) return false;
            if (std.mem.indexOfScalar(u8, package[name_pos..], 0) == null) {
                return false;
            }
            previous_data_offset = data_offset;
        }
        return previous_data_offset <= limit;
    }

    fn findOwnedExtent(package: []const u8, span: U32Range): U32Range? {
        let preceding_start: u32? = null;
        if (span.start > 0) {
            preceding_start = _.itemStart(package, span.start - 1);
        }
        let first_owned = span.end;
        let idx = span.start;
        while (idx < span.end) : (idx += 1) {
            const cur_start = _.itemStart(package, idx);
            let same_as_prev = false;
            if (p := preceding_start) {
                if (c := cur_start) {
                    if (c == p) same_as_prev = true;
                }
            }
            if (!same_as_prev) {
                first_owned = idx;
                break;
            }
        }
        const s = _.itemStart(package, first_owned) ?? return null;
        const e = _.itemStart(package, span.end) ?? return null;
        return U32Range{ start: s, end: e };
    }

    /// The tombstones of adjacent runs lie one behind the other, in the order of the runs,
    /// so that the rest of their data is one contiguous dead range.
    fn findTombstones(package: []const u8, removed_items: []const RemovedIcuItems): TombstonePlan? {
        let tombstones = OwnedVec<Tombstone>.init();
        let dead_ranges = OwnedVec<U32Range>.init();

        let chunk_start: usize = 0;
        while (chunk_start < removed_items.len) {
            let chunk_end = chunk_start + 1;
            while (chunk_end < removed_items.len
                && removed_items[chunk_end - 1].items.end == removed_items[chunk_end].items.start)
            {
                chunk_end += 1;
            }

            const chunk = removed_items[chunk_start..chunk_end];
            const first = chunk[0];
            const last = chunk[chunk.len - 1];
            const span = U32Range{ start: first.items.start, end: last.items.end };
            const extent = _.findOwnedExtent(package, span) ?? return null;
            const room = (extent.end - extent.start) / TOMBSTONE_SIZE;

            if (room > 0) {
                const use_all = @as(usize, room) >= chunk.len;
                const run_count: usize = if (use_all) chunk.len else 1;
                const entries_of_first = if (use_all) first.items else span;
                let start = extent.start;
                let ri: usize = 0;
                while (ri < run_count) : (ri += 1) {
                    const run = chunk[ri];
                    tombstones.push(Tombstone{
                        entries: if (ri == 0) entries_of_first else run.items,
                        start: start,
                        reason: run.reason,
                    });
                    start += TOMBSTONE_SIZE;
                }
                if (start < extent.end) {
                    dead_ranges.push(U32Range{ start: start, end: extent.end });
                }
            }

            chunk_start = chunk_end;
        }
        return TombstonePlan{ tombstones: move tombstones, dead_ranges: move dead_ranges };
    }
}

struct Tombstone {
    entries: U32Range,
    start: u32,
    reason: IcuRemovalReason,
}

struct TombstonePlan {
    tombstones: OwnedVec<Tombstone>,
    dead_ranges: OwnedVec<U32Range>,
    ~init() { _.tombstones.~init(); _.dead_ranges.~init(); }
}

struct PlannedRemoval {
    table: TableOfContents,
    tombstones: OwnedVec<Tombstone>,
    dead_ranges: OwnedVec<U32Range>,
    ~init() { _.tombstones.~init(); _.dead_ranges.~init(); }
}

pub union(enum) DeadRangesResult {
    Ok: OwnedVec<U32Range>,
    Err: TrimInternalError,

    ~init() {
        switch (_) {
            .Ok => |*ranges| { ranges.~init(); },
            .Err => {},
        }
    }
}

/// What `removeItems` would return. Changes nothing.
pub fn findDeadRanges(package: []const u8, removed_items: []const RemovedIcuItems): DeadRangesResult {
    let removal = planRemoval(package, removed_items) ?? {
        return DeadRangesResult{ Err: .MalformedIcuData };
    };
    const { move dead_ranges } = move removal;
    return DeadRangesResult{ Ok: move dead_ranges };
}

/// The table of contents keeps the removed items, so that whoever opens one learns that it was removed.
/// Returns the byte ranges of `package` that nothing refers to any more: ascending, disjoint offsets.
pub fn removeItems(package: []u8, removed_items: []const RemovedIcuItems): DeadRangesResult {
    let removal = planRemoval(package, removed_items) ?? {
        return DeadRangesResult{ Err: .MalformedIcuData };
    };
    writeTombstones(package, removal.table, removal.tombstones.asSlice());
    const { move dead_ranges } = move removal;
    return DeadRangesResult{ Ok: move dead_ranges };
}

fn planRemoval(package: []const u8, removed_items: []const RemovedIcuItems): PlannedRemoval? {
    const table = readTableOfContents(package) ?? return null;
    if (!checkRuns(removed_items, table.count)) return null;
    let plan = table.findTombstones(package, removed_items) ?? return null;
    const { move tombstones, move dead_ranges } = move plan;
    return PlannedRemoval{
        table: table,
        tombstones: move tombstones,
        dead_ranges: move dead_ranges,
    };
}

fn readTableOfContents(package: []const u8): TableOfContents? {
    if (package.len < MINIMUM_PACKAGE_SIZE || package.len > std.math.maxInt(u32) || !hasCommonDataHeader(package)) {
        return null;
    }
    const start: usize = @as(usize, std.mem.readInt(u16, package[0..2], .little));
    if (start < MINIMUM_HEADER_SIZE) return null;
    const count = u32At(package, start) ?? return null;
    const entries_end = @as(u64, start) + @as(u64, COUNT_SIZE) + @as(u64, ENTRY_SIZE) * @as(u64, count);
    if (entries_end > @as(u64, package.len)) return null;
    const table = TableOfContents{ start: start, count: count };
    if (!table.checkEntries(package)) return null;
    return table;
}

fn hasCommonDataHeader(package: []const u8): bool {
    if (package.len < 17) return false;
    return package[2] == 0xda && package[3] == 0x27
        && package[8] == 0 && package[9] == 0
        && std.mem.eql(u8, package[12..17], "CmnD\x01");
}

fn checkRuns(runs: []const RemovedIcuItems, count: u32): bool {
    let previous_end: u32 = 0;
    for (run of runs) {
        if (run.items.isEmpty() || run.items.start < previous_end) return false;
        previous_end = run.items.end;
    }
    return previous_end <= count;
}

pub fn encodeTombstone(reason: IcuRemovalReason): [16]u8 {
    let tombstone: [16]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 ];
    @memcpy(tombstone[0..13], &TOMBSTONE_MAGIC);
    switch (reason) {
        .UnusedFeature feat => {
            tombstone[13] = NAMES_FEATURE;
            const le = std.mem.toBytes(std.mem.nativeToLittle(u16, feat.index()));
            tombstone[14] = le[0];
            tombstone[15] = le[1];
        },
        .UnwantedLanguage => {},
    }
    return tombstone;
}

fn u32At(bytes: []const u8, at: usize): u32? {
    if (at > bytes.len || bytes.len - at < 4) return null;
    return std.mem.readInt(u32, bytes[at..at + 4][0..4], .little);
}

fn writeTombstones(package: []u8, table: TableOfContents, tombstones: []const Tombstone) {
    for (ts of tombstones) {
        const bytes = encodeTombstone(ts.reason);
        const start: usize = @as(usize, ts.start);
        @memcpy(package[start..start + bytes.len], &bytes);
        const data_offset_le = std.mem.toBytes(std.mem.nativeToLittle(u32, ts.start - @as(u32, @intCast(table.start))));
        let index = ts.entries.start;
        while (index < ts.entries.end) : (index += 1) {
            const field = table.entryPosition(index) + DATA_OFFSET_FIELD;
            @memcpy(package[field..field + 4], &data_offset_le);
        }
    }
}

// --- Test & self-check helpers mirroring `icu_data.rs::tests` ---

const TEST_HEADER_SIZE: usize = 32;

struct TestItemSpec {
    name: []const u8,
    size: usize,
}

const FIVE_ITEMS: [5]TestItemSpec = [
    TestItemSpec{ name: "coll/a", size: 40 },
    TestItemSpec{ name: "coll/b", size: 24 },
    TestItemSpec{ name: "curr/c", size: 33 },
    TestItemSpec{ name: "lang/d", size: 16 },
    TestItemSpec{ name: "zone/e", size: 50 },
];

fn putU32(bytes: []u8, at: usize, value: u32) {
    const le = std.mem.toBytes(std.mem.nativeToLittle(u32, value));
    @memcpy(bytes[at..at + 4], &le);
}

fn pushSliceU8(out: *OwnedVec<u8>, bytes: []const u8) {
    for (b of bytes) { out.push(b); }
}

fn pushRepeatU8(out: *OwnedVec<u8>, count: usize, byte: u8) {
    let i: usize = 0;
    while (i < count) : (i += 1) { out.push(byte); }
}

pub fn packageOf(items: []const TestItemSpec, header_size: usize): OwnedVec<u8> {
    let pkg = OwnedVec<u8>.init();
    pushRepeatU8(*pkg, header_size, 0);
    let hdr = pkg.asMutSlice();
    const hs_le = std.mem.toBytes(std.mem.nativeToLittle(u16, @intCast(header_size)));
    hdr[0] = hs_le[0];
    hdr[1] = hs_le[1];
    hdr[2] = 0xda;
    hdr[3] = 0x27;
    @memcpy(hdr[12..17], "CmnD\x01");

    const entries_len = COUNT_SIZE + items.len * ENTRY_SIZE;
    let entries = OwnedVec<u8>.init();
    pushRepeatU8(*entries, entries_len, 0);
    putU32(entries.asMutSlice(), 0, @intCast(items.len));

    let at = entries_len;
    let names = OwnedVec<u8>.init();
    let idx: usize = 0;
    while (idx < items.len) : (idx += 1) {
        putU32(entries.asMutSlice(), COUNT_SIZE + idx * ENTRY_SIZE, @intCast(at));
        pushSliceU8(*names, items[idx].name);
        names.push(0);
        at += items[idx].name.len + 1;
    }

    let bodies = OwnedVec<u8>.init();
    idx = 0;
    while (idx < items.len) : (idx += 1) {
        const padding = (16 - (at % 16)) % 16;
        putU32(entries.asMutSlice(), COUNT_SIZE + idx * ENTRY_SIZE + DATA_OFFSET_FIELD, @intCast(at + padding));
        pushRepeatU8(*bodies, padding + items[idx].size, 0xaa);
        at += padding + items[idx].size;
    }

    pushSliceU8(*pkg, entries.asSlice());
    pushSliceU8(*pkg, names.asSlice());
    pushSliceU8(*pkg, bodies.asSlice());
    return move pkg;
}

fn compareAfterPrefix(package: []const u8, left: []const u8, right_at: usize, prefix_len: *usize): i32 {
    while (true) {
        const p = prefix_len.*;
        const lb: i32 = if (p < left.len) @as(i32, left[p]) else 0;
        const rb: i32 = @as(i32, package[right_at + p]);
        const cmp = lb - rb;
        if (cmp != 0 || lb == 0) return cmp;
        prefix_len.* = p + 1;
    }
}

fn lookupItem(package: []const u8, item_name: []const u8): usize? {
    const table = readTableOfContents(package) ?? return null;
    if (table.count == 0) return null;
    let start: u32 = 0;
    let limit = table.count;
    let start_prefix: usize = 0;
    let limit_prefix: usize = 0;

    const first_off = table.nameOffset(package, start) ?? return null;
    if (compareAfterPrefix(package, item_name, table.start + @as(usize, first_off), *start_prefix) == 0) {
        const s = table.itemStart(package, start) ?? return null;
        return @as(usize, s);
    }
    start += 1;
    limit -= 1;
    const last_off = table.nameOffset(package, limit) ?? return null;
    if (compareAfterPrefix(package, item_name, table.start + @as(usize, last_off), *limit_prefix) == 0) {
        const s = table.itemStart(package, limit) ?? return null;
        return @as(usize, s);
    }
    while (start < limit) {
        const mid = (start + limit) / 2;
        let prefix = if (start_prefix < limit_prefix) start_prefix else limit_prefix;
        const mid_off = table.nameOffset(package, mid) ?? return null;
        const cmp = compareAfterPrefix(package, item_name, table.start + @as(usize, mid_off), *prefix);
        if (cmp < 0) {
            limit = mid;
            limit_prefix = prefix;
        } else if (cmp == 0) {
            const s = table.itemStart(package, mid) ?? return null;
            return @as(usize, s);
        } else {
            start = mid + 1;
            start_prefix = prefix;
        }
    }
    return null;
}

fn itemStarts(package: []const u8): OwnedVec<u32> {
    let out = OwnedVec<u32>.init();
    if (table := readTableOfContents(package)) {
        let i: u32 = 0;
        while (i <= table.count) : (i += 1) {
            if (s := table.itemStart(package, i)) out.push(s);
        }
    }
    return move out;
}

fn checkDeadRangesMatch(res: DeadRangesResult, expected: []const U32Range): bool {
    switch (res) {
        .Ok ranges => {
            const s = ranges.asSlice();
            if (s.len != expected.len) return false;
            let i: usize = 0;
            while (i < expected.len) : (i += 1) {
                if (!s[i].eql(expected[i])) return false;
            }
            return true;
        },
        .Err => return false,
    }
}

/// Self-check mirroring `icu_data.rs::tests`: tombstone encoding, shared offsets,
/// adjacent & separate runs, small spans, shared-data preservation, and malformed rejection.
pub fn verifyIcuDataSelfCheck(): bool {
    // 1. Tombstone encoding
    const ts_unwanted = encodeTombstone(.UnwantedLanguage);
    if (!std.mem.eql(u8, &ts_unwanted, "BUNICUREMOVED\x00\x00\x00")) return false;
    const ts_jit = encodeTombstone(IcuRemovalReason{ UnusedFeature: .Jit });
    if (ts_jit[13] != NAMES_FEATURE) return false;

    // 2. Removed items share one offset and produce one dead range
    let pkg = packageOf(&FIVE_ITEMS, TEST_HEADER_SIZE);
    const starts = itemStarts(pkg.asSlice());
    const starts_s = starts.asSlice();
    if (starts_s.len != 6) return false;

    const r1: [1]RemovedIcuItems = [
        RemovedIcuItems{ items: U32Range{ start: 1, end: 3 }, reason: IcuRemovalReason{ UnusedFeature: .Jit } },
    ];
    const dead1 = removeItems(pkg.asMutSlice(), &r1);
    const exp1: [1]U32Range = [ U32Range{ start: starts_s[1] + TOMBSTONE_SIZE, end: starts_s[3] } ];
    if (!checkDeadRangesMatch(dead1, &exp1)) return false;
    if (lookupItem(pkg.asSlice(), "coll/b") != @as(usize, starts_s[1])) return false;
    if (lookupItem(pkg.asSlice(), "curr/c") != @as(usize, starts_s[1])) return false;

    // 3. Adjacent runs share one dead range and each gets a tombstone
    let pkg_adj = packageOf(&FIVE_ITEMS, TEST_HEADER_SIZE);
    const r_adj: [3]RemovedIcuItems = [
        RemovedIcuItems{ items: U32Range{ start: 0, end: 2 }, reason: IcuRemovalReason{ UnusedFeature: .Jit } },
        RemovedIcuItems{ items: U32Range{ start: 2, end: 3 }, reason: .UnwantedLanguage },
        RemovedIcuItems{ items: U32Range{ start: 3, end: 4 }, reason: IcuRemovalReason{ UnusedFeature: .Sql } },
    ];
    const dead_adj = removeItems(pkg_adj.asMutSlice(), &r_adj);
    const exp_adj: [1]U32Range = [ U32Range{ start: starts_s[0] + 3 * TOMBSTONE_SIZE, end: starts_s[4] } ];
    if (!checkDeadRangesMatch(dead_adj, &exp_adj)) return false;

    // 4. Separate runs produce separate dead ranges
    let pkg_sep = packageOf(&FIVE_ITEMS, TEST_HEADER_SIZE);
    const r_sep: [3]RemovedIcuItems = [
        RemovedIcuItems{ items: U32Range{ start: 0, end: 1 }, reason: .UnwantedLanguage },
        RemovedIcuItems{ items: U32Range{ start: 2, end: 3 }, reason: .UnwantedLanguage },
        RemovedIcuItems{ items: U32Range{ start: 4, end: 5 }, reason: .UnwantedLanguage },
    ];
    const dead_sep = removeItems(pkg_sep.asMutSlice(), &r_sep);
    const exp_sep: [3]U32Range = [
        U32Range{ start: starts_s[0] + TOMBSTONE_SIZE, end: starts_s[1] },
        U32Range{ start: starts_s[2] + TOMBSTONE_SIZE, end: starts_s[3] },
        U32Range{ start: starts_s[4] + TOMBSTONE_SIZE, end: @intCast(pkg_sep.len()) },
    ];
    if (!checkDeadRangesMatch(dead_sep, &exp_sep)) return false;

    // 5. Span shorter than tombstone is untouched
    const short_items: [2]TestItemSpec = [
        TestItemSpec{ name: "a", size: 16 },
        TestItemSpec{ name: "b", size: 15 },
    ];
    let pkg_short = packageOf(&short_items, TEST_HEADER_SIZE);
    const r_short: [1]RemovedIcuItems = [
        RemovedIcuItems{ items: U32Range{ start: 1, end: 2 }, reason: .UnwantedLanguage },
    ];
    const dead_short = removeItems(pkg_short.asMutSlice(), &r_short);
    const exp_empty: [0]U32Range = undefined;
    if (!checkDeadRangesMatch(dead_short, exp_empty[0..0])) return false;

    // 6. Malformed header & out-of-bounds run rejection
    let bad_hdr: [31]u8 = undefined;
    @memset(&bad_hdr, 0);
    const bad_res = removeItems(&bad_hdr, &r_short);
    switch (bad_res) {
        .Err => {},
        .Ok => return false,
    }
    const oob_run: [1]RemovedIcuItems = [
        RemovedIcuItems{ items: U32Range{ start: 4, end: 6 }, reason: .UnwantedLanguage },
    ];
    const oob_res = findDeadRanges(pkg.asSlice(), &oob_run);
    switch (oob_res) {
        .Err => {},
        .Ok => return false,
    }
    return true;
}
