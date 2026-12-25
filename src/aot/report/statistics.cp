// Source: bun-v1.5.0 src/aot/report/statistics.rs | Eco: decouple

import aot_opts from "../../options_types/aot_options.cp";

pub const ExplainSet = aot_opts.ExplainSet;

pub struct ReportLine {
    kind: ExplainSet,
    text: std.array_list.Managed(u8),
    static fn init(kind: ExplainSet, move text: std.array_list.Managed(u8)): ReportLine {
        return ReportLine{ kind: kind, text: move text };
    }
    ~init() { _.text.deinit(); }
}

pub fn statisticLine(allocator: std.mem.Allocator, stat_name: []const u8, value: u64): std.array_list.Managed(u8)! {
    let line = std.array_list.Managed(u8).init(allocator);
    errdefer line.deinit();
    let buf: [24]u8 = undefined;
    line.appendSlice(stat_name)?;
    line.append(' ')?;
    line.appendSlice(std.fmt.bufPrint(&buf, "{d}", .{value}) catch unreachable)?;
    return move line;
}

pub fn collectLines(allocator: std.mem.Allocator, stat_names: []const []const u8, stat_values: []const u64, out: *std.array_list.Managed(ReportLine))! {
    const kind = ExplainSet.fromBits(ExplainSet.STATISTICS);
    let i: usize = 0;
    while (i < stat_names.len && i < stat_values.len) : (i += 1) {
        if (stat_names[i].len == 0) continue;
        let line = statisticLine(allocator, stat_names[i], stat_values[i])?;
        out.append(ReportLine.init(kind, move line))?;
    }
}

pub fn stageLine(allocator: std.mem.Allocator, stage_name: []const u8, stage_id: u16, stat_names: []const []const u8, stat_stages: []const u16): std.array_list.Managed(u8)! {
    let line = std.array_list.Managed(u8).init(allocator);
    errdefer line.deinit();
    line.appendSlice("stage ")?;
    line.appendSlice(stage_name)?;
    line.append(':')?;
    let i: usize = 0;
    while (i < stat_names.len && i < stat_stages.len) : (i += 1) {
        if (stat_stages[i] == stage_id) { line.append(' ')?; line.appendSlice(stat_names[i])?; }
    }
    return move line;
}

pub fn collectStages(allocator: std.mem.Allocator, stage_names: []const []const u8, stat_names: []const []const u8, stat_stages: []const u16, out: *std.array_list.Managed(ReportLine))! {
    const kind = ExplainSet.fromBits(ExplainSet.STATISTICS);
    let i: usize = 0;
    while (i < stage_names.len) : (i += 1) {
        if (stage_names[i].len == 0) continue;
        let line = stageLine(allocator, stage_names[i], @as(u16, @intCast(i)), stat_names, stat_stages)?;
        out.append(ReportLine.init(kind, move line))?;
    }
}

pub fn collectDeveloperOptions(allocator: std.mem.Allocator, option_words: []const []const u8, out: *std.array_list.Managed(ReportLine))! {
    const kind = ExplainSet.fromBits(ExplainSet.STATISTICS);
    for (word of option_words) {
        let line = std.array_list.Managed(u8).init(allocator);
        errdefer line.deinit();
        line.appendSlice("developer option --aot-")?;
        line.appendSlice(word)?;
        out.append(ReportLine.init(kind, move line))?;
    }
}
