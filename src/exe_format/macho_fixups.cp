// Source: bun-v1.5.0 src/exe_format/macho_fixups.rs | Eco: standalone
//! Mach-O `LC_DYLD_CHAINED_FIXUPS` parser and rebuilder when executable segments are split or trimmed.

import bun from "bun";
import * as cut_model from "./cut_model.cp";
import * as macho_types from "./macho_types.cp";

const AddressRange = cut_model.AddressRange;
const OwnedList = cut_model.OwnedList;
const DYLD_CHAINED_PTR_START_MULTI = macho_types.DYLD_CHAINED_PTR_START_MULTI;
const DYLD_CHAINED_PTR_START_NONE = macho_types.DYLD_CHAINED_PTR_START_NONE;
const FixupsHeader = macho_types.dyld_chained_fixups_header;
const SegmentStartsRec = macho_types.dyld_chained_starts_in_segment;

const STARTS_IN_IMAGE_OFFSET: usize = 32;
const SEG_INFO_TABLE_OFFSET: usize = STARTS_IN_IMAGE_OFFSET + @sizeOf(u32);
const PAGE_STARTS_OFFSET: usize = @offsetOf(SegmentStartsRec, "first_page_start");
const PAGE_START_SIZE: usize = @sizeOf(u16);

pub err FixupErr {
    UnsupportedFixups,
    MalformedHeaders,
    CutNotAligned,
}

pub err FixupTestErr {
    AssertionFailed,
}

pub struct SegmentPiece {
    old_index: usize,
    addresses: AddressRange,
}

/// Owned RAII byte buffer isolating heap allocation and deallocation in `unsafe {}` and `~init()`.
pub struct FixupByteBuf {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): FixupByteBuf {
        return FixupByteBuf{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    static fn initCapacity(cap: usize): FixupByteBuf {
        let buf = FixupByteBuf.init();
        if (cap > 0) buf.reserve(cap);
        return buf;
    }

    fn len(): usize { return _.len_val; }

    fn slice(): []const u8 {
        if (_.len_val == 0) {
            let empty: [0]u8 = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn sliceMut(*_): []u8 {
        if (_.len_val == 0) {
            let empty: [0]u8 = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val;
        while (new_cap < needed) {
            new_cap = @max(new_cap * 2, needed);
        }
        unsafe {
            const mem = if (_.cap_val == 0)
                bun.handleOom(bun.default_allocator.alloc(u8, new_cap))
            else
                bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }

    fn resize(*_, new_len: usize, fill_byte: u8) {
        if (new_len > _.len_val) {
            _.reserve(new_len);
            unsafe {
                @memset(_.ptr[_.len_val..new_len], fill_byte);
            }
        }
        _.len_val = new_len;
    }

    fn extendFromSlice(*_, src: []const u8) {
        if (src.len == 0) return;
        _.reserve(_.len_val + src.len);
        unsafe {
            @memcpy(_.ptr[_.len_val.._.len_val + src.len], src);
        }
        _.len_val += src.len;
    }

    fn insertSlice(*_, at: usize, src: []const u8) {
        if (src.len == 0) return;
        const old_len = _.len_val;
        _.reserve(old_len + src.len);
        unsafe {
            let i: usize = old_len;
            while (i > at) {
                i -= 1;
                _.ptr[i + src.len] = _.ptr[i];
            }
            @memcpy(_.ptr[at..at + src.len], src);
        }
        _.len_val = old_len + src.len;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                bun.default_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

struct SegmentStarts {
    record: SegmentStartsRec,
    page_starts: []const u8,
}

struct OldFixups {
    header: FixupsHeader,
    segments: OwnedList<SegmentStarts?>,
    imports: []const u8,
    symbols: []const u8,
}

/// Rebuilds a Mach-O `LC_DYLD_CHAINED_FIXUPS` blob for a set of split/trimmed segment pieces.
pub fn rebuildChainedFixups(
    old: []const u8,
    image_base: u64,
    old_segments: []const AddressRange,
    pieces: []const SegmentPiece,
): FixupByteBuf!FixupErr {
    const fixups = readFixups(old, image_base, old_segments)?;
    checkPieces(old_segments, pieces)?;

    const records_offset = alignTo8(SEG_INFO_TABLE_OFFSET + @sizeOf(u32) * pieces.len);
    const record_overhead = @sizeOf(SegmentStartsRec) + 8;
    let out = FixupByteBuf.initCapacity(records_offset + record_overhead * pieces.len + old.len);
    out.resize(records_offset, 0);
    const pieces_len_u32 = toU32(pieces.len)?;
    writePodAt(u32, out.sliceMut(), STARTS_IN_IMAGE_OFFSET, pieces_len_u32);

    const seg_starts_slice = fixups.segments.slice();
    let index: usize = 0;
    while (index < pieces.len) : (index += 1) {
        const piece = pieces[index];
        if (piece.old_index >= seg_starts_slice.len) continue;
        const opt_starts = seg_starts_slice[piece.old_index];
        if (opt_starts == null) continue;
        const starts = opt_starts.?;
        const segment = old_segments[piece.old_index];
        const page_starts = findPiecePageStarts(starts, segment, piece.addresses)?;
        if (page_starts.len == 0) continue;

        const seg_info_offset = toU32(out.len() - STARTS_IN_IMAGE_OFFSET)?;
        const table_entry = SEG_INFO_TABLE_OFFSET + @sizeOf(u32) * index;
        writePodAt(u32, out.sliceMut(), table_entry, seg_info_offset);
        const segment_offset = piece.addresses.start - image_base;
        appendRecord(*out, starts.record, segment_offset, page_starts);
    }

    const imports_offset = alignTo8(out.len());
    out.resize(imports_offset, 0);
    out.extendFromSlice(fixups.imports);
    const symbols_offset = out.len();
    out.extendFromSlice(fixups.symbols);
    out.resize(alignTo8(out.len()), 0);

    let header = fixups.header;
    header.starts_offset = toU32(STARTS_IN_IMAGE_OFFSET)?;
    header.imports_offset = toU32(imports_offset)?;
    header.symbols_offset = toU32(symbols_offset)?;
    writePodAt(FixupsHeader, out.sliceMut(), 0, header);
    return out;
}

fn readFixups(
    old: []const u8,
    image_base: u64,
    old_segments: []const AddressRange,
): OldFixups!FixupErr {
    const header_size = @sizeOf(FixupsHeader);
    if (old.len < header_size) {
        return error.UnsupportedFixups;
    }
    const header = readPodAt(FixupsHeader, old, 0) ?? return error.UnsupportedFixups;
    const starts_offset: usize = @intCast(header.starts_offset);
    const imports_offset: usize = @intCast(header.imports_offset);
    const symbols_offset: usize = @intCast(header.symbols_offset);
    if (header.fixups_version != 0 ||
        starts_offset < header_size ||
        (starts_offset % @sizeOf(u32)) != 0 ||
        !fitsWithin(starts_offset, @sizeOf(u32), imports_offset) ||
        imports_offset > symbols_offset ||
        symbols_offset > old.len)
    {
        return error.UnsupportedFixups;
    }

    const starts_area = old[0..imports_offset];
    const seg_count_u32 = readPodAt(u32, starts_area, starts_offset) ?? return error.UnsupportedFixups;
    const seg_count: usize = @intCast(seg_count_u32);
    const table_offset = starts_offset + @sizeOf(u32);
    const table_mul = @mulWithOverflow(@sizeOf(u32), seg_count);
    if (table_mul[1] != 0) return error.UnsupportedFixups;
    const table_size = table_mul[0];
    if (seg_count > old_segments.len || !fitsWithin(table_offset, table_size, imports_offset)) {
        return error.UnsupportedFixups;
    }

    let segments = OwnedList<SegmentStarts?>.init();
    let i: usize = 0;
    while (i < seg_count) : (i += 1) {
        const entry_off = table_offset + i * @sizeOf(u32);
        const seg_info_u32 = readPodAt(u32, starts_area, entry_off) ?? return error.UnsupportedFixups;
        const seg_info_offset: usize = @intCast(seg_info_u32);
        if (seg_info_offset == 0) {
            segments.append(null);
            continue;
        }
        const at_add = @addWithOverflow(starts_offset, seg_info_offset);
        if (at_add[1] != 0) return error.UnsupportedFixups;
        const starts = readSegmentStarts(starts_area, at_add[0], old_segments[i], image_base)?;
        segments.append(starts);
    }

    return OldFixups{
        header: header,
        segments: move segments,
        imports: old[imports_offset..symbols_offset],
        symbols: old[symbols_offset..],
    };
}

fn readSegmentStarts(
    starts_area: []const u8,
    at: usize,
    segment: AddressRange,
    image_base: u64,
): SegmentStarts!FixupErr {
    const record_size = @sizeOf(SegmentStartsRec);
    if (!fitsWithin(at, record_size, starts_area.len)) {
        return error.UnsupportedFixups;
    }
    const record = readPodAt(SegmentStartsRec, starts_area, at) ?? return error.UnsupportedFixups;
    const page_starts_at = at + PAGE_STARTS_OFFSET;
    const page_count_usize: usize = @intCast(record.page_count);
    const page_starts_size = PAGE_START_SIZE * page_count_usize;
    const page_size_u64: u64 = @intCast(record.page_size);
    const valid_page_size = record.page_size == 0x1000 || record.page_size == 0x4000;
    if (record.page_count == 0 ||
        !fitsWithin(page_starts_at, page_starts_size, starts_area.len) ||
        !valid_page_size ||
        (segment.start % page_size_u64) != 0 ||
        segment.start < image_base ||
        (segment.start - image_base) != record.segment_offset ||
        @as(u64, record.page_count) > divCeilU64(segment.len(), page_size_u64))
    {
        return error.UnsupportedFixups;
    }

    const page_starts = starts_area[page_starts_at..page_starts_at + page_starts_size];
    let p: usize = 0;
    while (p < page_count_usize) : (p += 1) {
        const start_val = readPodAt(u16, page_starts, p * PAGE_START_SIZE) ?? return error.UnsupportedFixups;
        if (!isValidPageStart(start_val, record.page_size)) {
            return error.UnsupportedFixups;
        }
    }
    return SegmentStarts{
        record: record,
        page_starts: page_starts,
    };
}

fn isValidPageStart(start: u16, page_size: u16): bool {
    return start == DYLD_CHAINED_PTR_START_NONE ||
        ((start & DYLD_CHAINED_PTR_START_MULTI) == 0 && start < page_size);
}

fn checkPieces(
    old_segments: []const AddressRange,
    pieces: []const SegmentPiece,
): void!FixupErr {
    let next_free = OwnedList<u64>.init();
    for (segment of old_segments) {
        next_free.append(segment.start);
    }
    let nf_slice: []u64 = if (next_free.len() == 0) blk: {
        let empty: [0]u64 = undefined;
        break :blk empty[0..0];
    } else unsafe { next_free.ptr[0..next_free.len_val] };

    for (piece of pieces) {
        if (piece.old_index >= old_segments.len) {
            return error.MalformedHeaders;
        }
        const addresses = piece.addresses;
        const segment = old_segments[piece.old_index];
        if (addresses.start > addresses.end ||
            !segment.contains(addresses) ||
            addresses.start < nf_slice[piece.old_index])
        {
            return error.MalformedHeaders;
        }
        nf_slice[piece.old_index] = addresses.end;
    }
}

fn findPiecePageStarts(
    starts: SegmentStarts,
    segment: AddressRange,
    piece: AddressRange,
): ([]const u8)!FixupErr {
    const page_size: u64 = @intCast(starts.record.page_size);
    const piece_offset = piece.start - segment.start;
    if ((piece_offset % page_size) != 0) {
        return error.CutNotAligned;
    }
    const first = piece_offset / page_size;
    const end_page = divCeilU64(piece.end - segment.start, page_size);
    const last = @min(end_page, @as(u64, starts.record.page_count));
    if (first >= last) {
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }

    const covered_start: usize = PAGE_START_SIZE * @as(usize, @intCast(first));
    const covered_end: usize = PAGE_START_SIZE * @as(usize, @intCast(last));
    const covered = starts.page_starts[covered_start..covered_end];
    const covered_pages = covered.len / PAGE_START_SIZE;
    let used_pages: usize = 0;
    let idx: usize = covered_pages;
    while (idx > 0) {
        idx -= 1;
        const val = readPodAt(u16, covered, idx * PAGE_START_SIZE) ?? DYLD_CHAINED_PTR_START_NONE;
        if (val != DYLD_CHAINED_PTR_START_NONE) {
            used_pages = idx + 1;
            break;
        }
    }
    return covered[0..PAGE_START_SIZE * used_pages];
}

fn appendRecord(
    out: *FixupByteBuf,
    old_record: SegmentStartsRec,
    segment_offset: u64,
    page_starts: []const u8,
) {
    const at = out.len();
    const used_size = PAGE_STARTS_OFFSET + page_starts.len;
    const size = alignTo8(used_size);
    out.resize(at + size, 0);
    let record = old_record;
    record.size = @intCast(size);
    record.segment_offset = segment_offset;
    record.page_count = @intCast(page_starts.len / PAGE_START_SIZE);
    const dst = out.sliceMut();
    writePodAt(SegmentStartsRec, dst, at, record);
    @memcpy(dst[at + PAGE_STARTS_OFFSET..at + used_size], page_starts);
}

fn fitsWithin(start: usize, size: usize, limit: usize): bool {
    const sum = @addWithOverflow(start, size);
    return sum[1] == 0 && sum[0] <= limit;
}

fn alignTo8(value: usize): usize {
    return (value + 7) & ~@as(usize, 7);
}

fn divCeilU64(a: u64, b: u64): u64 {
    if (a == 0) return 0;
    return ((a - 1) / b) + 1;
}

fn toU32(value: usize): u32!FixupErr {
    if (value > std.math.maxInt(u32)) return error.UnsupportedFixups;
    return @intCast(value);
}

fn readPodAt(comptime T: type, data: []const u8, offset: usize): T? {
    const size = @sizeOf(T);
    if (offset > data.len || data.len - offset < size) return null;
    let out: T = undefined;
    @memcpy(std.mem.asBytes(&out), data[offset..offset + size]);
    return out;
}

fn writePodAt(comptime T: type, dst: []u8, offset: usize, value: T) {
    const size = @sizeOf(T);
    if (offset > dst.len || dst.len - offset < size) return;
    @memcpy(dst[offset..offset + size], std.mem.asBytes(&value));
}

// ── Self-test suite mirroring `macho_fixups.rs #[cfg(test)] mod tests` ───

const TEST_NONE: u16 = DYLD_CHAINED_PTR_START_NONE;
const TEST_IMAGE_BASE: u64 = 0x1_0000_0000;
const TEST_SEGMENT_SPAN: u64 = 0x4_0000;
const TEST_PAGE: u64 = 0x4000;
const TEST_OLD_STARTS_OFFSET: usize = 28;
const TEST_POINTER_FORMAT: u16 = 6;
const TEST_IMPORTS: [12]u8 = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12];
const TEST_SYMBOLS: []const u8 = "\x00_first\x00_second\x00";

struct TestSegmentSpec {
    has_fixups: bool = false,
    page_size: u16 = 0x4000,
    page_starts: []const u16 = "",
}

fn testEmptyU16(): []const u16 {
    let empty: [0]u16 = undefined;
    return empty[0..0];
}

fn testNoneSpec(): TestSegmentSpec {
    return TestSegmentSpec{ has_fixups: false, page_size: 0, page_starts: testEmptyU16() };
}

fn testSomeSpec(page_size: u16, page_starts: []const u16): TestSegmentSpec {
    return TestSegmentSpec{ has_fixups: true, page_size: page_size, page_starts: page_starts };
}

fn testBuildBlob(segments: []const TestSegmentSpec, imports: []const u8, symbols: []const u8): FixupByteBuf {
    const table = TEST_OLD_STARTS_OFFSET + 4;
    let bytes = FixupByteBuf.initCapacity(table + 4 * segments.len + 64);
    bytes.resize(table + 4 * segments.len, 0);
    writePodAt(u32, bytes.sliceMut(), TEST_OLD_STARTS_OFFSET, @intCast(segments.len));

    let index: usize = 0;
    while (index < segments.len) : (index += 1) {
        const spec = segments[index];
        if (!spec.has_fixups) continue;
        bytes.resize(alignTo8(bytes.len()), 0);
        const at = bytes.len();
        const seg_info_offset: u32 = @intCast(at - TEST_OLD_STARTS_OFFSET);
        writePodAt(u32, bytes.sliceMut(), table + 4 * index, seg_info_offset);
        const size = alignTo8(PAGE_STARTS_OFFSET + 2 * spec.page_starts.len);
        bytes.resize(at + size, 0);
        const record = SegmentStartsRec{
            size: @intCast(size),
            page_size: spec.page_size,
            pointer_format: TEST_POINTER_FORMAT,
            segment_offset: @as(u64, @intCast(index)) * TEST_SEGMENT_SPAN,
            max_valid_pointer: 0,
            page_count: @intCast(spec.page_starts.len),
            first_page_start: 0,
        };
        writePodAt(SegmentStartsRec, bytes.sliceMut(), at, record);
        let page: usize = 0;
        while (page < spec.page_starts.len) : (page += 1) {
            writePodAt(u16, bytes.sliceMut(), at + PAGE_STARTS_OFFSET + 2 * page, spec.page_starts[page]);
        }
    }

    bytes.resize(alignTo8(bytes.len()), 0);
    const imports_offset = bytes.len();
    bytes.extendFromSlice(imports);
    const symbols_offset = bytes.len();
    bytes.extendFromSlice(symbols);
    const header = FixupsHeader{
        fixups_version: 0,
        starts_offset: @intCast(TEST_OLD_STARTS_OFFSET),
        imports_offset: @intCast(imports_offset),
        symbols_offset: @intCast(symbols_offset),
        imports_count: 3,
        imports_format: 1,
        symbols_format: 0,
    };
    writePodAt(FixupsHeader, bytes.sliceMut(), 0, header);
    return bytes;
}

fn testHeaderOf(blob: []const u8): FixupsHeader {
    return readPodAt(FixupsHeader, blob, 0).?;
}

fn testSegInfoOffsetOf(blob: []const u8, index: usize): usize {
    const starts: usize = @intCast(testHeaderOf(blob).starts_offset);
    return @intCast(readPodAt(u32, blob, starts + 4 + 4 * index).?);
}

fn testRecordOffset(blob: []const u8, index: usize): usize {
    return @as(usize, @intCast(testHeaderOf(blob).starts_offset)) + testSegInfoOffsetOf(blob, index);
}

fn testSegments(count: usize): OwnedList<AddressRange> {
    let out = OwnedList<AddressRange>.init();
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const idx_u64: u64 = @intCast(i);
        out.append(AddressRange{
            start: TEST_IMAGE_BASE + idx_u64 * TEST_SEGMENT_SPAN,
            end: TEST_IMAGE_BASE + (idx_u64 + 1) * TEST_SEGMENT_SPAN,
        });
    }
    return out;
}

fn testWholePieces(segments: []const AddressRange): OwnedList<SegmentPiece> {
    let out = OwnedList<SegmentPiece>.init();
    let i: usize = 0;
    while (i < segments.len) : (i += 1) {
        out.append(SegmentPiece{ old_index: i, addresses: segments[i] });
    }
    return out;
}

fn testPiece(old_index: usize, start_offset: u64, end_offset: u64): SegmentPiece {
    const seg_start = TEST_IMAGE_BASE + @as(u64, @intCast(old_index)) * TEST_SEGMENT_SPAN;
    return SegmentPiece{
        old_index: old_index,
        addresses: AddressRange{ start: seg_start + start_offset, end: seg_start + end_offset },
    };
}

fn testRebuild(old: []const u8, count: usize, pieces: []const SegmentPiece): FixupByteBuf!FixupErr {
    const segs = testSegments(count);
    return rebuildChainedFixups(old, TEST_IMAGE_BASE, segs.slice(), pieces);
}

fn testRebuildWhole(old: []const u8, count: usize): FixupByteBuf!FixupErr {
    const segs = testSegments(count);
    const pcs = testWholePieces(segs.slice());
    return rebuildChainedFixups(old, TEST_IMAGE_BASE, segs.slice(), pcs.slice());
}

fn testOneSegmentBlob(page_size: u16, page_starts: []const u16): FixupByteBuf {
    const specs: [1]TestSegmentSpec = [testSomeSpec(page_size, page_starts)];
    return testBuildBlob(specs[0..1], TEST_IMPORTS[0..12], TEST_SYMBOLS);
}

fn testCheck(cond: bool): void!FixupTestErr {
    if (!cond) return error.AssertionFailed;
}

fn testExpectErr(res: FixupByteBuf!FixupErr, expected: FixupErr): void!FixupTestErr {
    const val = res catch e => {
        if (e != expected) return error.AssertionFailed;
        return;
    };
    * = val;
    return error.AssertionFailed;
}

pub fn runFixupSelfTests(): void!FixupTestErr {
    // 1. identity
    const ps1: [8]u16 = [0, TEST_NONE, 8, 16, TEST_NONE, 24, 0, 32];
    const specs1: [4]TestSegmentSpec = [
        testNoneSpec(),
        testNoneSpec(),
        testSomeSpec(0x4000, ps1[0..8]),
        testNoneSpec(),
    ];
    const old1 = testBuildBlob(specs1[0..4], TEST_IMPORTS[0..12], TEST_SYMBOLS);
    const new1 = testRebuildWhole(old1.slice(), 4) catch return error.AssertionFailed;
    testCheck((new1.len() % 8) == 0)?;
    const hdr1 = testHeaderOf(new1.slice());
    testCheck(hdr1.starts_offset == 32 && hdr1.fixups_version == 0 && hdr1.imports_count == 3)?;
    const rec1 = readPodAt(SegmentStartsRec, new1.slice(), testRecordOffset(new1.slice(), 2)).?;
    testCheck(rec1.size == 40 && rec1.page_size == 0x4000 && rec1.pointer_format == TEST_POINTER_FORMAT)?;

    // 2. split_takes_page_starts_of_each_piece
    const ps2: [8]u16 = [0, TEST_NONE, 8, 16, TEST_NONE, 24, TEST_NONE, TEST_NONE];
    const specs2: [4]TestSegmentSpec = [
        testNoneSpec(),
        testNoneSpec(),
        testSomeSpec(0x4000, ps2[0..8]),
        testNoneSpec(),
    ];
    const old2 = testBuildBlob(specs2[0..4], TEST_IMPORTS[0..12], TEST_SYMBOLS);
    const pieces2: [5]SegmentPiece = [
        testPiece(0, 0, TEST_SEGMENT_SPAN),
        testPiece(1, 0, TEST_SEGMENT_SPAN),
        testPiece(2, 0, 2 * TEST_PAGE),
        testPiece(2, 4 * TEST_PAGE, 8 * TEST_PAGE),
        testPiece(3, 0, TEST_SEGMENT_SPAN),
    ];
    const new2 = testRebuild(old2.slice(), 4, pieces2[0..5]) catch return error.AssertionFailed;
    testCheck(testSegInfoOffsetOf(new2.slice(), 0) == 0 && testSegInfoOffsetOf(new2.slice(), 1) == 0)?;
    testCheck(testSegInfoOffsetOf(new2.slice(), 2) != 0 && testSegInfoOffsetOf(new2.slice(), 3) != 0)?;
    testCheck(testSegInfoOffsetOf(new2.slice(), 4) == 0)?;

    // 3. piece_without_page_starts_has_no_record
    const ps3: [4]u16 = [8, TEST_NONE, TEST_NONE, 16];
    const old3 = testOneSegmentBlob(0x4000, ps3[0..4]);
    const pieces3: [3]SegmentPiece = [
        testPiece(0, 0, TEST_PAGE),
        testPiece(0, 2 * TEST_PAGE, 3 * TEST_PAGE),
        testPiece(0, 6 * TEST_PAGE, 8 * TEST_PAGE),
    ];
    const new3 = testRebuild(old3.slice(), 1, pieces3[0..3]) catch return error.AssertionFailed;
    testCheck(testSegInfoOffsetOf(new3.slice(), 0) != 0)?;
    testCheck(testSegInfoOffsetOf(new3.slice(), 1) == 0 && testSegInfoOffsetOf(new3.slice(), 2) == 0)?;

    // 4. rejects_short_blob & rejects_bad_page_size
    const ps_single: [1]u16 = [0];
    const old_single = testOneSegmentBlob(0x4000, ps_single[0..1]);
    testExpectErr(testRebuildWhole(old_single.slice()[0..27], 1), error.UnsupportedFixups)?;
    const old_bad_page = testOneSegmentBlob(0x2000, ps_single[0..1]);
    testExpectErr(testRebuildWhole(old_bad_page.slice(), 1), error.UnsupportedFixups)?;

    // 5. rejects_unaligned_starts_offset
    let old_unaligned = testOneSegmentBlob(0x4000, ps_single[0..1]);
    const zeros2: [2]u8 = [0, 0];
    old_unaligned.insertSlice(TEST_OLD_STARTS_OFFSET, zeros2[0..2]);
    let uh = testHeaderOf(old_unaligned.slice());
    uh.starts_offset += 2;
    uh.imports_offset += 2;
    uh.symbols_offset += 2;
    writePodAt(FixupsHeader, old_unaligned.sliceMut(), 0, uh);
    testExpectErr(testRebuildWhole(old_unaligned.slice(), 1), error.UnsupportedFixups)?;

    // 6. rejects_bad_page_starts & rejects_unaligned_piece & rejects_malformed_pieces
    const ps_multi: [1]u16 = [DYLD_CHAINED_PTR_START_MULTI | 8];
    const old_multi = testOneSegmentBlob(0x4000, ps_multi[0..1]);
    testExpectErr(testRebuildWhole(old_multi.slice(), 1), error.UnsupportedFixups)?;

    const ps_two: [2]u16 = [0, 8];
    const old_two = testOneSegmentBlob(0x4000, ps_two[0..2]);
    const unaligned_p: [1]SegmentPiece = [testPiece(0, 0x800, 2 * TEST_PAGE)];
    testExpectErr(testRebuild(old_two.slice(), 1, unaligned_p[0..1]), error.CutNotAligned)?;
    const outside_p: [1]SegmentPiece = [testPiece(0, 0, TEST_SEGMENT_SPAN + TEST_PAGE)];
    testExpectErr(testRebuild(old_two.slice(), 1, outside_p[0..1]), error.MalformedHeaders)?;
    const overlap_p: [2]SegmentPiece = [testPiece(0, 0, 2 * TEST_PAGE), testPiece(0, TEST_PAGE, 3 * TEST_PAGE)];
    testExpectErr(testRebuild(old_two.slice(), 1, overlap_p[0..2]), error.MalformedHeaders)?;
    const unknown_p: [1]SegmentPiece = [testPiece(1, 0, TEST_PAGE)];
    testExpectErr(testRebuild(old_two.slice(), 1, unknown_p[0..1]), error.MalformedHeaders)?;
    const inverted_p: [1]SegmentPiece = [testPiece(0, TEST_PAGE, 0)];
    testExpectErr(testRebuild(old_two.slice(), 1, inverted_p[0..1]), error.MalformedHeaders)?;
}
