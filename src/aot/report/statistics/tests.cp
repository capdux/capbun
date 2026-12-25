// Source: bun-v1.5.0 src/aot/report/statistics/tests.rs | Eco: decouple

pub const StatisticStage = enum(u8) {
    none,
    read,
    emit,

    fn label(): []const u8 {
        return switch (_) {
            .none => "None",
            .read => "Read",
            .emit => "Emit",
        };
    }
};

pub const StatisticId = enum(u8) {
    none,
    source_lines,
    types_interned,
    functions_read,
    values_read,
    direct_calls,

    fn label(): []const u8 {
        return switch (_) {
            .none => "None",
            .source_lines => "SourceLines",
            .types_interned => "TypesInterned",
            .functions_read => "FunctionsRead",
            .values_read => "ValuesRead",
            .direct_calls => "DirectCalls",
        };
    }

    fn stage(): StatisticStage {
        return switch (_) {
            .none => .none,
            .types_interned, .functions_read, .values_read => .read,
            .source_lines, .direct_calls => .emit,
        };
    }
};

const ALL_STATS: [6]StatisticId = [
    .none,
    .source_lines,
    .types_interned,
    .functions_read,
    .values_read,
    .direct_calls,
];

pub struct ReportEntry {
    is_statistics: bool,
    has_position: bool,
    text: []const u8,
}

pub struct OwnedLine {
    buf: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator): OwnedLine {
        return OwnedLine{ buf: std.array_list.Managed(u8).init(allocator) };
    }

    ~init() {
        _.buf.deinit();
    }

    fn text(): []const u8 {
        return _.buf.items;
    }
}

fn statisticLine(buf: []u8, id: StatisticId, value: u64): ([]const u8)! {
    return std.fmt.bufPrint(buf, "{s} {d}", .{ id.label(), value });
}

fn stageLine(allocator: std.mem.Allocator, stage: StatisticStage): OwnedLine! {
    let line = OwnedLine.init(allocator);
    line.buf.appendSlice("stage ")?;
    line.buf.appendSlice(stage.label())?;
    line.buf.append(':')?;
    for (id of ALL_STATS) {
        if (id.stage() == stage) {
            line.buf.append(' ')?;
            line.buf.appendSlice(id.label())?;
        }
    }
    return line;
}

pub fn testNumberHasNoDigitGrouping()! {
    let buf: [128]u8 = undefined;
    const l1 = statisticLine(buf[0..], .source_lines, 1_234_567)?;
    std.testing.expectEqualStrings("SourceLines 1234567", l1)?;

    const l2 = statisticLine(buf[0..], .types_interned, std.math.maxInt(u64))?;
    std.testing.expectEqualStrings("TypesInterned 18446744073709551615", l2)?;
}

pub fn testZeroNoneOrderAndEntries()! {
    let buf: [128]u8 = undefined;
    let count: usize = 0;
    let saw_direct_zero = false;
    for (id of ALL_STATS) {
        if (id == .none) continue;
        const line = statisticLine(buf[0..], id, 0)?;
        std.testing.expect(!std.mem.startsWith(u8, line, "None "))?;
        std.testing.expect(std.mem.indexOfScalar(u8, line, '\n') == null)?;
        if (std.mem.eql(u8, line, "DirectCalls 0")) saw_direct_zero = true;
        count += 1;
    }
    std.testing.expect(saw_direct_zero)?;
    std.testing.expectEqual(@as(usize, ALL_STATS.len - 1), count)?;
}

pub fn testStageLineAndDeveloperOptions(allocator: std.mem.Allocator)! {
    const read_line = stageLine(allocator, .read)?;
    std.testing.expectEqualStrings("stage Read: TypesInterned FunctionsRead ValuesRead", read_line.text())?;

    const words: [2][]const u8 = ["check=Validate", "cpu=apple-m1"];
    const expected: [2][]const u8 = [
        "developer option --aot-check=Validate",
        "developer option --aot-cpu=apple-m1",
    ];
    let buf: [128]u8 = undefined;
    let i: usize = 0;
    while (i < words.len) : (i += 1) {
        const line = std.fmt.bufPrint(buf[0..], "developer option --aot-{s}", .{ words[i] })?;
        std.testing.expectEqualStrings(expected[i], line)?;
    }

    const report_line = statisticLine(buf[0..], .source_lines, 7)?;
    const entry = ReportEntry{ is_statistics: true, has_position: false, text: report_line };
    std.testing.expect(entry.is_statistics && !entry.has_position)?;
    std.testing.expectEqualStrings("SourceLines 7", entry.text)?;
}
