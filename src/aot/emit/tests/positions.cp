// Source: bun-v1.5.0 src/aot/emit/tests/positions.rs | Eco: standalone

import positions_mod from "../positions.cp";

pub const ColumnAdjustment = positions_mod.ColumnAdjustment;
pub const SourcePositions = positions_mod.SourcePositions;

fn findLineStarts(allocator: std.mem.Allocator, text: []const u8): std.array_list.Managed(u32)! {
    let starts = std.array_list.Managed(u32).init(allocator);
    errdefer starts.deinit();
    starts.append(0)?;
    for (i of 0..text.len) {
        if (text[i] == '\n') {
            starts.append(@as(u32, @intCast(i + 1)))?;
        }
    }
    return starts;
}

fn adjustment(offset: u32, line: u32, column: u32): ColumnAdjustment {
    return ColumnAdjustment{ offset: offset, line: line, column: column };
}

fn expectAdjustments(allocator: std.mem.Allocator, text: []const u8, expected: []const ColumnAdjustment)! {
    const starts = findLineStarts(allocator, text)?;
    const pos = positions_mod.sourcePositions(allocator, text, move starts)?;
    std.testing.expectEqual(expected.len, pos.column_adjustments.items.len)?;
    for (i of 0..expected.len) {
        std.testing.expectEqual(expected[i].offset, pos.column_adjustments.items[i].offset)?;
        std.testing.expectEqual(expected[i].line, pos.column_adjustments.items[i].line)?;
        std.testing.expectEqual(expected[i].column, pos.column_adjustments.items[i].column)?;
    }
}

pub fn testLineStartsAreKept(allocator: std.mem.Allocator)! {
    let starts = std.array_list.Managed(u32).init(allocator);
    errdefer starts.deinit();
    const raw: [3]u32 = [ 0, 2, 5 ];
    starts.appendSlice(raw[0..])?;
    const pos = positions_mod.sourcePositions(allocator, "a\nbc\n", move starts)?;
    std.testing.expectEqualSlices(u32, raw[0..], pos.line_starts.items)?;
}

pub fn testOtherSpansAreEmpty(allocator: std.mem.Allocator)! {
    const text = "a\u{e9}\n";
    const starts = findLineStarts(allocator, text)?;
    const pos = positions_mod.sourcePositions(allocator, text, move starts)?;
    const exp_starts: [2]u32 = [ 0, 4 ];
    std.testing.expectEqualSlices(u32, exp_starts[0..], pos.line_starts.items)?;
    std.testing.expectEqual(@as(usize, 1), pos.column_adjustments.items.len)?;
    std.testing.expectEqual(@as(u32, 3), pos.column_adjustments.items[0].offset)?;
    std.testing.expectEqual(@as(usize, 0), pos.quoted_sources.items.len)?;
    std.testing.expectEqual(@as(usize, 0), pos.quoted_source_text.items.len)?;
}

pub fn testAsciiAndEachLengthAndLines(allocator: std.mem.Allocator)! {
    const empty: [0]ColumnAdjustment = [];
    expectAdjustments(allocator, "", empty[0..0])?;
    expectAdjustments(allocator, "let a = 1;\nlet b = 2;\n", empty[0..0])?;
    const e1: [1]ColumnAdjustment = [ adjustment(2, 0, 1) ];
    expectAdjustments(allocator, "\u{e9}", e1[0..])?;
    const e2: [1]ColumnAdjustment = [ adjustment(3, 0, 1) ];
    expectAdjustments(allocator, "\u{20AC}", e2[0..])?;
    const e3: [1]ColumnAdjustment = [ adjustment(4, 0, 2) ];
    expectAdjustments(allocator, "\u{1F600}", e3[0..])?;
    const e_lines: [2]ColumnAdjustment = [ adjustment(2, 0, 1), adjustment(7, 3, 1) ];
    expectAdjustments(allocator, "\u{e9}\n\n\n\u{e9}", e_lines[0..])?;
    const e_skip: [2]ColumnAdjustment = [ adjustment(3, 0, 2), adjustment(13, 2, 1) ];
    expectAdjustments(allocator, "a\u{e9}\nplain\n\u{20AC}", e_skip[0..])?;
    const e_adj: [4]ColumnAdjustment = [
        adjustment(3, 0, 2),
        adjustment(6, 0, 3),
        adjustment(10, 0, 5),
        adjustment(12, 0, 6),
    ];
    expectAdjustments(allocator, "a\u{e9}\u{20AC}\u{1F600}\u{e9}b", e_adj[0..])?;
}

fn utf16Len(slice: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < slice.len) {
        const b = slice[i];
        if (b < 0x80) { i += 1; count += 1; }
        else if (b < 0xE0) { i += 2; count += 1; }
        else if (b < 0xF0) { i += 3; count += 1; }
        else { i += 4; count += 2; }
    }
    return count;
}

pub fn testColumnFormula(allocator: std.mem.Allocator)! {
    const text = "a\u{e9}b\n\u{20AC}\u{1F600}x\nplain\n\u{e9}\u{e9}";
    const starts = findLineStarts(allocator, text)?;
    const pos = positions_mod.sourcePositions(allocator, text, move starts)?;
    const adjs = pos.column_adjustments.items;
    let prev_off: u32 = 0;
    for (i of 0..adjs.len) {
        if (i > 0) std.testing.expect(prev_off < adjs[i].offset)?;
        prev_off = adjs[i].offset;
    }
    let idx: usize = 0;
    while (idx <= text.len) : (idx += 1) {
        if (idx < text.len && (text[idx] & 0xC0) == 0x80) continue;
        let line: usize = 0;
        while (line + 1 < pos.line_starts.items.len && @as(usize, pos.line_starts.items[line + 1]) <= idx) {
            line += 1;
        }
        const line_start = @as(usize, pos.line_starts.items[line]);
        let col = idx - line_start;
        let j: usize = 0;
        while (j < adjs.len && @as(usize, adjs[j].offset) <= idx) : (j += 1) {
            if (@as(usize, adjs[j].offset) > line_start) {
                col = @as(usize, adjs[j].column) + idx - @as(usize, adjs[j].offset);
            }
        }
        std.testing.expectEqual(utf16Len(text[line_start..idx]), col)?;
    }
}
