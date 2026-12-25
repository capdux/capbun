// Source: bun-v1.5.0 src/aot/ir/tests/sections.rs | Eco: decouple

pub const ProgramList = enum(u8) {
    words,
    strings,
    bytes,
    code,
};

pub const LIST_COUNT: usize = 4;
const FIRST_STRING: u64 = 7;
const FIRST_BYTE: u64 = 100;
const WORDS_PER_STRING: usize = 2;

pub struct WireSpan {
    first: u32,
    count: u32,
}

pub struct SectionWriter {
    first_indices: [LIST_COUNT]u64,
    counts: [LIST_COUNT]u64,
    words_buf: std.array_list.Managed(u32),
    strings_buf: std.array_list.Managed(u32),
    blobs_buf: std.array_list.Managed([]const u8),

    static fn init(allocator: std.mem.Allocator): SectionWriter {
        let first: [LIST_COUNT]u64 = [0, FIRST_STRING, FIRST_BYTE, 0];
        let zero: [LIST_COUNT]u64 = [0, 0, 0, 0];
        return SectionWriter{
            first_indices: first,
            counts: zero,
            words_buf: std.array_list.Managed(u32).init(allocator),
            strings_buf: std.array_list.Managed(u32).init(allocator),
            blobs_buf: std.array_list.Managed([]const u8).init(allocator),
        };
    }

    ~init() {
        _.words_buf.deinit();
        _.strings_buf.deinit();
        _.blobs_buf.deinit();
    }

    fn nextIndex(list: ProgramList): u32 {
        const idx = @intFromEnum(list);
        return @as(u32, @intCast(_.first_indices[idx] + _.counts[idx]));
    }

    fn countOf(list: ProgramList): u64 {
        return _.counts[@intFromEnum(list)];
    }

    fn pushRecords(*_, list: ProgramList, words: []const u32, count: u32): WireSpan! {
        if (list == .bytes) return error.InvalidBytesPush;
        const expected_words: usize = if (list == .strings) @as(usize, count) * WORDS_PER_STRING else @as(usize, count);
        if (words.len != expected_words) return error.WordCountMismatch;
        const first = _.nextIndex(list);
        if (list == .words) {
            _.words_buf.appendSlice(words)?;
        } else if (list == .strings) {
            _.strings_buf.appendSlice(words)?;
        }
        _.counts[@intFromEnum(list)] += @as(u64, count);
        return WireSpan{ first: first, count: count };
    }

    fn pushBytes(*_, slice: []const u8): WireSpan! {
        const first = _.nextIndex(.bytes);
        _.blobs_buf.append(slice)?;
        _.counts[@intFromEnum(ProgramList.bytes)] += @as(u64, slice.len);
        return WireSpan{ first: first, count: @as(u32, @intCast(slice.len)) };
    }

    fn reserve(*_, list: ProgramList, count: usize)! {
        * = list;
        * = count;
    }
}

pub fn testNextIndexAndPushRecords(allocator: std.mem.Allocator)! {
    let writer = SectionWriter.init(allocator);
    std.testing.expectEqual(@as(u32, 7), writer.nextIndex(.strings))?;
    std.testing.expectEqual(@as(u32, 100), writer.nextIndex(.bytes))?;
    std.testing.expectEqual(@as(u32, 0), writer.nextIndex(.words))?;
    std.testing.expectEqual(@as(usize, 0), writer.blobs_buf.items.len)?;

    const rec2: [4]u32 = [0, 1, 2, 3];
    const first = writer.pushRecords(.strings, rec2[0..], 2)?;
    std.testing.expectEqual(@as(u32, 7), first.first)?;
    std.testing.expectEqual(@as(u32, 2), first.count)?;
    std.testing.expectEqual(@as(u32, 9), writer.nextIndex(.strings))?;
    std.testing.expectEqual(@as(u64, 2), writer.countOf(.strings))?;

    const rec1: [2]u32 = [0, 1];
    const second = writer.pushRecords(.strings, rec1[0..], 1)?;
    std.testing.expectEqual(@as(u32, 9), second.first)?;
    std.testing.expectEqual(@as(u32, 1), second.count)?;
    std.testing.expectEqual(@as(u64, 3), writer.countOf(.strings))?;
}

pub fn testEmptySpanIsolationAndBytes(allocator: std.mem.Allocator)! {
    let writer = SectionWriter.init(allocator);
    const empty_u32: [0]u32 = [];
    const span = writer.pushRecords(.strings, empty_u32[0..], 0)?;
    std.testing.expectEqual(@as(u32, 7), span.first)?;
    std.testing.expectEqual(@as(u32, 0), span.count)?;

    const w3: [3]u32 = [11, 12, 13];
    const w1: [1]u32 = [14];
    * = writer.pushRecords(.words, w3[0..], 3)?;
    * = writer.pushRecords(.words, w1[0..], 1)?;
    std.testing.expectEqual(@as(u32, 4), writer.nextIndex(.words))?;
    std.testing.expectEqual(@as(u64, 0), writer.countOf(.code))?;

    const s1 = writer.pushBytes("first")?;
    const s2 = writer.pushBytes("")?;
    const s3 = writer.pushBytes("second text")?;
    std.testing.expectEqual(@as(u32, 100), s1.first)?;
    std.testing.expectEqual(@as(u32, 5), s1.count)?;
    std.testing.expectEqual(@as(u32, 105), s2.first)?;
    std.testing.expectEqual(@as(u32, 0), s2.count)?;
    std.testing.expectEqual(@as(u32, 105), s3.first)?;
    std.testing.expectEqual(@as(u32, 11), s3.count)?;
    std.testing.expectEqual(@as(u64, 16), writer.countOf(.bytes))?;
    std.testing.expectEqual(@as(usize, 3), writer.blobs_buf.items.len)?;
    writer.reserve(.code, 64)?;
    std.testing.expectEqual(@as(u64, 0), writer.countOf(.code))?;
}

pub fn testDebugValidationErrors(allocator: std.mem.Allocator)! {
    let writer = SectionWriter.init(allocator);
    const short_rec: [1]u32 = [1];
    std.testing.expectError(error.WordCountMismatch, writer.pushRecords(.strings, short_rec[0..], 1))?;
    const one_rec: [2]u32 = [0, 1];
    std.testing.expectError(error.WordCountMismatch, writer.pushRecords(.strings, one_rec[0..], 2))?;
    const empty_u32: [0]u32 = [];
    std.testing.expectError(error.InvalidBytesPush, writer.pushRecords(.bytes, empty_u32[0..], 0))?;
}
