// Source: bun-v1.5.0 src/aot/emit/positions.rs | Eco: standalone

pub struct ColumnAdjustment {
    offset: u32,
    line: u32,
    column: u32,
}

pub struct SourcePositions {
    line_starts: std.array_list.Managed(u32),
    column_adjustments: std.array_list.Managed(ColumnAdjustment),
    quoted_sources: std.array_list.Managed(u32),
    quoted_source_text: std.array_list.Managed(u8),

    ~init() {
        _.line_starts.deinit();
        _.column_adjustments.deinit();
        _.quoted_sources.deinit();
        _.quoted_source_text.deinit();
    }
}

fn firstNonAscii(slice: []const u8): u32? {
    for (i of 0..slice.len) {
        if (slice[i] >= 0x80) return @as(u32, @intCast(i));
    }
    return null;
}

fn partitionPointLe(slice: []const u32, target: u32): usize {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] <= target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}

pub fn sourcePositions(
    allocator: std.mem.Allocator,
    source: []const u8,
    move line_starts: std.array_list.Managed(u32),
): SourcePositions! {
    const column_adjustments = computeColumnAdjustments(allocator, source, line_starts.items)?;
    return SourcePositions{
        line_starts: move line_starts,
        column_adjustments: move column_adjustments,
        quoted_sources: std.array_list.Managed(u32).init(allocator),
        quoted_source_text: std.array_list.Managed(u8).init(allocator),
    };
}

fn computeColumnAdjustments(
    allocator: std.mem.Allocator,
    source: []const u8,
    line_starts: []const u32,
): std.array_list.Managed(ColumnAdjustment)! {
    let adjustments = std.array_list.Managed(ColumnAdjustment).init(allocator);
    let line: usize = 0;
    while (line < line_starts.len) {
        const unseen = line_starts[line];
        const skipped = firstNonAscii(source[@as(usize, unseen)..]) ?? break;
        const found = unseen + skipped;
        line += partitionPointLe(line_starts[line..], found) - 1;
        const start = line_starts[line];
        const end = if (line + 1 < line_starts.len) @as(usize, line_starts[line + 1]) else source.len;
        const line_text = source[@as(usize, start)..end];
        let at: usize = @as(usize, found - start);
        let line_excess_bytes: u32 = 0;
        while (at < line_text.len) {
            const b = line_text[at];
            let length: usize = 0;
            let excess_bytes: u32 = 0;
            if (b <= 0xBF) { at += 1; continue; }
            else if (b <= 0xDF) { length = 2; excess_bytes = 1; }
            else if (b <= 0xEF) { length = 3; excess_bytes = 2; }
            else { length = 4; excess_bytes = 2; }
            at = @min(at + length, line_text.len);
            line_excess_bytes += excess_bytes;
            const at_u32 = @as(u32, @intCast(at));
            adjustments.append(ColumnAdjustment{
                offset: start + at_u32,
                line: @as(u32, @intCast(line)),
                column: at_u32 -| line_excess_bytes,
            })?;
        }
        line += 1;
    }
    return move adjustments;
}
