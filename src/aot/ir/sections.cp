// Source: bun-v1.5.0 src/aot/ir/sections.rs | Eco: standalone

import gen from "./generated.cp";

pub const ProgramList = gen.ProgramList;
pub type ListCounts = [ProgramList.COUNT]u64;

pub struct WireSpan {
    first: u32 = 0,
    count: u32 = 0,
}

pub struct SectionWriter {
    words: [ProgramList.COUNT]std.array_list.Managed(u32),
    counts: ListCounts,
    first_indices: ListCounts,
    blobs: std.array_list.Managed([]const u8),

    static fn new(allocator: std.mem.Allocator, first_indices: ListCounts): SectionWriter {
        let words: [ProgramList.COUNT]std.array_list.Managed(u32) = undefined;
        let i: usize = 0;
        while (i < ProgramList.COUNT) : (i += 1) {
            words[i] = std.array_list.Managed(u32).init(allocator);
        }
        let counts: ListCounts = undefined;
        let j: usize = 0;
        while (j < ProgramList.COUNT) : (j += 1) {
            counts[j] = 0;
        }
        return SectionWriter{
            words: words,
            counts: counts,
            first_indices: first_indices,
            blobs: std.array_list.Managed([]const u8).init(allocator),
        };
    }

    ~init() {
        let i: usize = 0;
        while (i < ProgramList.COUNT) : (i += 1) {
            _.words[i].deinit();
        }
        _.blobs.deinit();
    }

    fn reserve(*_, list: ProgramList, word_count: usize)! {
        _.words[@intFromEnum(list)].ensureUnusedCapacity(word_count)?;
    }

    fn nextIndex(list: ProgramList): u32 {
        const idx = @intFromEnum(list);
        std.debug.assert(_.first_indices[idx] + _.counts[idx] <= @as(u64, std.math.maxInt(u32)));
        return @intCast(_.first_indices[idx] + _.counts[idx]);
    }

    fn pushRecords(*_, list: ProgramList, words: []const u32, count: usize): WireSpan! {
        std.debug.assert(list != .Bytes);
        std.debug.assert(words.len * 4 == count * list.elementSize());
        const first = _.nextIndex(list);
        const idx = @intFromEnum(list);
        if (words.len == 1) {
            _.words[idx].append(words[0])?;
        } else if (words.len > 1) {
            _.words[idx].appendSlice(words)?;
        }
        _.counts[idx] += @as(u64, count);
        return WireSpan{ first: first, count: @intCast(count) };
    }

    fn pushBytes(*_, bytes: []const u8): WireSpan! {
        const first = _.nextIndex(.Bytes);
        _.blobs.append(bytes)?;
        const idx = @intFromEnum(ProgramList.Bytes);
        _.counts[idx] += @as(u64, bytes.len);
        return WireSpan{ first: first, count: @intCast(bytes.len) };
    }

    fn wordsOf(list: ProgramList): []const u32 {
        return _.words[@intFromEnum(list)].items;
    }

    fn countOf(list: ProgramList): u64 {
        return _.counts[@intFromEnum(list)];
    }

    fn blobsSlice(): []const []const u8 {
        return _.blobs.items;
    }
}
