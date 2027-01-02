// Source: bun-v1.5.0 src/trim/removable_features/state.rs | Eco: decouple

import builtin from "builtin";
import lib from "./lib.cp";

const Feature = lib.Feature;
const Removal = lib.Removal;

@c pub struct RemovableFeatureState {
    magic: [8]u8,
    is_trimmed: u32,
    removed_range_count: u32,
    removed_ranges_offset: i64,
    removal: [Feature.INDEX_LIMIT]u8,

    static const MAGIC: [8]u8 = [ 'B', 'U', 'N', 'F', 'E', 'A', 'T', 0 ];

    fn hasValidMagic(): bool {
        const m: [8]u8 = _.magic;
        return std.mem.eql(u8, &m, &RemovableFeatureState.MAGIC);
    }

    fn hasRemovedRangeList(): bool {
        const valid_count = _.removed_range_count >= 1 && _.removed_range_count <= MAX_REMOVED_RANGES;
        const aligned_offset = @rem(_.removed_ranges_offset, REMOVED_RANGE_ALIGNMENT) == 0;
        return valid_count && aligned_offset;
    }
}

pub const MAGIC: [8]u8 = RemovableFeatureState.MAGIC;

pub const STATE_SECTION: []const u8 = if (builtin.os.tag == .macos || builtin.os.tag == .ios)
    "__TEXT,__bun_features"
else if (builtin.os.tag == .windows)
    ".bunfeat"
else
    ".bun_features";

@c pub struct RemovedRange {
    start: i64,
    size: u32,
    feature: u16,
    reserved: u16,
}

pub const MAX_REMOVED_RANGES: u32 = 32768;

const REMOVED_RANGE_ALIGNMENT: i64 = @alignOf(RemovedRange);

@assertLayout(RemovableFeatureState, 536, 8);
@assertLayout(RemovedRange, 16, 8);

comptime {
    if (@offsetOf(RemovableFeatureState, "removal") != 24) {
        @compileError("RemovableFeatureState.removal offset must be 24");
    }
}

const Bun__removableFeatureState: RemovableFeatureState = RemovableFeatureState{
    magic: RemovableFeatureState.MAGIC,
    is_trimmed: 0,
    removed_range_count: 0,
    removed_ranges_offset: 0,
    removal: std.mem.zeroes([Feature.INDEX_LIMIT]u8),
};

/// Where removed code was entered and where that call returns to, as offsets from the state. Zero: not known.
/// `Bun__abortForRemovedFeature` ends its sentence with them.
export let Bun__placeInRemovedCode: [2]std.atomic.Value(isize) = [
    std.atomic.Value(isize).init(0),
    std.atomic.Value(isize).init(0),
];

@c {
    fn Bun__abortForRemovedFeature(feature: u16): noreturn;
}

fn state(): *const RemovableFeatureState! {
    return unsafe { &Bun__removableFeatureState };
}

pub fn isRemovedIndex(index: u16): bool {
    const s = state();
    return unsafe { s.removal[@as(usize, index)] } != @intFromEnum(Removal.present);
}

pub fn isRemoved(feature: Feature): bool {
    return isRemovedIndex(feature.index());
}

fn removalFromByte(byte: u8): Removal {
    if (byte == @intFromEnum(Removal.present)) {
        return Removal.present;
    } else if (byte == @intFromEnum(Removal.requested)) {
        return Removal.requested;
    } else {
        return Removal.unused;
    }
}

pub fn removalOf(feature: Feature): Removal {
    const s = state();
    return removalFromByte(unsafe { s.removal[@as(usize, feature.index())] });
}

pub fn isTrimmed(): bool {
    const s = state();
    return unsafe { s.is_trimmed } != 0;
}

fn hasRemovedRangeList(s: RemovableFeatureState): bool {
    return s.hasRemovedRangeList();
}

pub fn removedFeatureAt(address: usize): Feature? {
    const s_ptr = state();
    const s = unsafe { s_ptr.* };
    if (!hasRemovedRangeList(s)) return null;

    const count: usize = @intCast(s.removed_range_count);
    const base: usize = unsafe { @intFromPtr(s_ptr) };
    const delta: isize = @intCast(s.removed_ranges_offset);
    const list_address: usize = base +% @as(usize, @bitCast(delta));
    const first: [*]const RemovedRange! = unsafe { @ptrFromInt(list_address) };
    // SAFETY: `apply` wrote `count` records there, in read-only memory of this image.
    const ranges = unsafe { first[0..count] };
    const offset: i64 = @as(i64, @bitCast(@as(u64, address))) -% @as(i64, @bitCast(@as(u64, base)));
    if (idx := findRemovedRange(ranges, offset)) {
        return Feature.fromIndex(idx);
    }
    return null;
}

pub fn findRemovedRange(ranges: []const RemovedRange, offset: i64): u16? {
    let lo: usize = 0;
    let hi: usize = ranges.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (ranges[mid].start <= offset) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo == 0) return null;
    const range = ranges[lo - 1];
    const dist: u64 = @as(u64, @bitCast(offset)) -% @as(u64, @bitCast(range.start));
    if (dist < @as(u64, range.size)) return range.feature;
    return null;
}

fn offsetFromBase(base: usize, address: usize): isize {
    return @bitCast(address -% base);
}

pub fn abortForRemovedFeatureEntered(feature: Feature, address: usize, return_address: usize?): noreturn {
    const base: usize = unsafe { @intFromPtr(state()) };
    Bun__placeInRemovedCode[0].store(offsetFromBase(base, address), .monotonic);
    const ret_offset: isize = if (ret := return_address) offsetFromBase(base, ret) else 0;
    Bun__placeInRemovedCode[1].store(ret_offset, .monotonic);
    abortForRemovedFeature(feature);
}

pub fn abortForRemovedFeature(feature: Feature): noreturn {
    unsafe { Bun__abortForRemovedFeature(feature.index()); }
}

fn makeRange(start: i64, size: u32, feature: u16): RemovedRange {
    return RemovedRange{
        start: start,
        size: size,
        feature: feature,
        reserved: 0,
    };
}

const TEST_RANGES: [4]RemovedRange = [
    makeRange(-64, 16, 1),
    makeRange(100, 10, 2),
    makeRange(110, 6, 3),
    makeRange(200, 1, 4),
];

fn stateWithList(trimmed: u32, count: u32, offset: i64): RemovableFeatureState {
    return RemovableFeatureState{
        magic: RemovableFeatureState.MAGIC,
        is_trimmed: trimmed,
        removed_range_count: count,
        removed_ranges_offset: offset,
        removal: std.mem.zeroes([Feature.INDEX_LIMIT]u8),
    };
}

fn localFunction() {}

pub fn testUnknownRemovalByteIsUnused() {
    std.debug.assert(removalFromByte(0) == Removal.present);
    std.debug.assert(removalFromByte(1) == Removal.unused);
    std.debug.assert(removalFromByte(2) == Removal.requested);
    std.debug.assert(removalFromByte(3) == Removal.unused);
    std.debug.assert(removalFromByte(255) == Removal.unused);
}

pub fn testAcceptsValidListHeader() {
    std.debug.assert(hasRemovedRangeList(stateWithList(1, 1, 536)));
    std.debug.assert(hasRemovedRangeList(stateWithList(1, MAX_REMOVED_RANGES, 536)));
    std.debug.assert(hasRemovedRangeList(stateWithList(1, 1, -8)));
}

pub fn testAcceptsListOfExecutableWithoutTools() {
    std.debug.assert(hasRemovedRangeList(stateWithList(0, 1, 536)));
}

pub fn testRejectsWholeExecutable() {
    std.debug.assert(!hasRemovedRangeList(stateWithList(0, 0, 0)));
}

pub fn testRejectsRangeCountOutsideLimit() {
    std.debug.assert(!hasRemovedRangeList(stateWithList(1, 0, 536)));
    std.debug.assert(!hasRemovedRangeList(stateWithList(1, MAX_REMOVED_RANGES + 1, 536)));
    std.debug.assert(!hasRemovedRangeList(stateWithList(1, std.math.maxInt(u32), 536)));
}

pub fn testRejectsMisalignedListOffset() {
    std.debug.assert(!hasRemovedRangeList(stateWithList(1, 1, 4)));
    std.debug.assert(!hasRemovedRangeList(stateWithList(1, 1, -4)));
    std.debug.assert(!hasRemovedRangeList(stateWithList(1, 1, 537)));
}

pub fn testBinaryIsUntrimmed() {
    const s = unsafe { state().* };
    std.debug.assert(std.mem.eql(u8, &s.magic, &RemovableFeatureState.MAGIC));
    std.debug.assert(!isTrimmed());
    for (feature of Feature.ALL) {
        std.debug.assert(!isRemoved(feature));
        std.debug.assert(removalOf(feature) == Removal.present);
    }
}

pub fn testUntrimmedLookupFindsNothing() {
    std.debug.assert(removedFeatureAt(0) == null);
    std.debug.assert(removedFeatureAt(std.math.maxInt(usize)) == null);
    const local_address: usize = unsafe { @intFromPtr(&localFunction) };
    std.debug.assert(removedFeatureAt(local_address) == null);
}

pub fn testFindsBoundaryBytes() {
    std.debug.assert(findRemovedRange(&TEST_RANGES, 100) == @as(u16?, 2));
    std.debug.assert(findRemovedRange(&TEST_RANGES, 109) == @as(u16?, 2));
    std.debug.assert(findRemovedRange(&TEST_RANGES, 200) == @as(u16?, 4));
}

pub fn testFindsAdjacentRanges() {
    std.debug.assert(findRemovedRange(&TEST_RANGES, 110) == @as(u16?, 3));
    std.debug.assert(findRemovedRange(&TEST_RANGES, 115) == @as(u16?, 3));
}

pub fn testFindsRangeBelowState() {
    std.debug.assert(findRemovedRange(&TEST_RANGES, -64) == @as(u16?, 1));
    std.debug.assert(findRemovedRange(&TEST_RANGES, -49) == @as(u16?, 1));
}

pub fn testMissesOnePastEnd() {
    std.debug.assert(findRemovedRange(&TEST_RANGES, -48) == null);
    std.debug.assert(findRemovedRange(&TEST_RANGES, 116) == null);
    std.debug.assert(findRemovedRange(&TEST_RANGES, 201) == null);
}

pub fn testMissesGap() {
    std.debug.assert(findRemovedRange(&TEST_RANGES, 0) == null);
    std.debug.assert(findRemovedRange(&TEST_RANGES, 99) == null);
    std.debug.assert(findRemovedRange(&TEST_RANGES, 150) == null);
}

pub fn testMissesBeforeFirst() {
    std.debug.assert(findRemovedRange(&TEST_RANGES, -65) == null);
    std.debug.assert(findRemovedRange(&TEST_RANGES, std.math.minInt(i64)) == null);
}

pub fn testMissesAfterLast() {
    std.debug.assert(findRemovedRange(&TEST_RANGES, 1000) == null);
    std.debug.assert(findRemovedRange(&TEST_RANGES, std.math.maxInt(i64)) == null);
}

pub fn testMissesEmptyList() {
    const empty_ranges: [0]RemovedRange = undefined;
    std.debug.assert(findRemovedRange(empty_ranges[0..0], 0) == null);
}

pub fn testMissesEmptyRange() {
    const empty_one: [1]RemovedRange = [ makeRange(8, 0, 1) ];
    std.debug.assert(findRemovedRange(&empty_one, 8) == null);
}

pub fn testDistanceDoesNotOverflow() {
    const lowest: [1]RemovedRange = [ makeRange(std.math.minInt(i64), 1, 1) ];
    std.debug.assert(findRemovedRange(&lowest, std.math.minInt(i64)) == @as(u16?, 1));
    std.debug.assert(findRemovedRange(&lowest, std.math.maxInt(i64)) == null);

    const largest: [1]RemovedRange = [ makeRange(0, std.math.maxInt(u32), 2) ];
    const end: i64 = @as(i64, std.math.maxInt(u32));
    std.debug.assert(findRemovedRange(&largest, end - 1) == @as(u16?, 2));
    std.debug.assert(findRemovedRange(&largest, end) == null);
}
