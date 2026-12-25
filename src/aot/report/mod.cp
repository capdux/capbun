// Source: bun-v1.5.0 src/aot/report/mod.rs | Eco: decouple

import aot_opts from "../../options_types/aot_options.cp";
import interface_report from "../interface/report.cp";

pub import build_rows from "./build_rows.cp";
pub import obfuscation_map from "./obfuscation_map.cp";
pub import blocks from "./blocks.cp";
pub import code_forms from "./code_forms.cp";
pub import file_counts from "./file_counts.cp";
pub import format from "./format.cp";
pub import guards from "./guards.cp";
pub import message from "./message.cp";
pub import model from "./model.cp";
pub import positions from "./positions.cp";
pub import statistics from "./statistics.cp";
pub import summary from "./summary.cp";

pub const AotOptions = aot_opts.AotOptions;
pub const ExplainSet = aot_opts.ExplainSet;
pub const ReportInput = interface_report.ReportInput;
pub const ReportEntry = interface_report.ReportEntry;
pub const SourceTexts = interface_report.SourceTexts;
pub const SourceChanged = interface_report.SourceChanged;
pub const ReportMessage = message.ReportMessage;
pub const isJsonReport = message.isJsonReport;
pub const isMessageReport = message.isMessageReport;
pub const writeLines = message.writeLines;
pub const writeMessages = message.writeMessages;
pub const writeSummary = summary.writeSummary;
pub const writeDeveloperOptions = summary.writeDeveloperOptions;
pub const countFiles = file_counts.countFiles;

pub struct ReportSet {
    bits_val: u16 = 0,

    static const FLOW: u16 = 1 << 0;
    static const ACCESS_COUNTS: u16 = 1 << 1;
    static const USES: u16 = 1 << 2;
    static const ALLOCATIONS: u16 = 1 << 3;

    static fn default(): ReportSet {
        return ReportSet{ bits_val: 0 };
    }

    static fn fromBits(b: u16): ReportSet {
        return ReportSet{ bits_val: b };
    }

    fn bits(): u16 {
        return _.bits_val;
    }

    fn insert(*_, other_bits: u16) {
        _.bits_val |= other_bits;
    }

    fn contains(other_bits: u16): bool {
        return (_.bits_val & other_bits) == other_bits;
    }

    fn eql(other: ReportSet): bool {
        return _.bits_val == other.bits_val;
    }
}

pub const CollectorFn = *const fn (ReportInput, *std.array_list.Managed(ReportEntry));

pub struct CollectorSlot {
    kind: u16,
    collect_fn: CollectorFn,
}

pub const REPORT_KIND_ORDER: [8]u16 = [
    ExplainSet.TEXT,
    ExplainSet.JSON,
    ExplainSet.CHECKS,
    ExplainSet.CHECKS_JSON,
    ExplainSet.RUNTIME_USE,
    ExplainSet.ALLOCATIONS,
    ExplainSet.FORMS,
    ExplainSet.STATISTICS,
];

pub fn collectEntries(
    allocator: std.mem.Allocator,
    input: ReportInput,
    kinds: ExplainSet,
    collectors: []const CollectorSlot,
): std.array_list.Managed(ReportEntry)! {
    let entries = std.array_list.Managed(ReportEntry).init(allocator);
    errdefer entries.deinit();
    for (slot of collectors) {
        if (kinds.contains(ExplainSet.fromBits(slot.kind))) {
            slot.collect_fn(input, *entries);
        }
    }
    return move entries;
}

pub fn engineReportsFor(explain: ExplainSet): ReportSet {
    let reports = ReportSet.default();
    if (explain.intersects(ExplainSet.fromBits(ExplainSet.TEXT | ExplainSet.JSON))) {
        reports.insert(ReportSet.FLOW | ReportSet.ACCESS_COUNTS);
    }
    if (explain.intersects(ExplainSet.fromBits(ExplainSet.CHECKS | ExplainSet.CHECKS_JSON | ExplainSet.FORMS))) {
        reports.insert(ReportSet.FLOW);
    }
    if (explain.contains(ExplainSet.fromBits(ExplainSet.STATISTICS))) {
        reports.insert(ReportSet.ACCESS_COUNTS);
    }
    if (explain.contains(ExplainSet.fromBits(ExplainSet.RUNTIME_USE))) {
        reports.insert(ReportSet.USES);
    }
    if (explain.contains(ExplainSet.fromBits(ExplainSet.ALLOCATIONS))) {
        reports.insert(ReportSet.ALLOCATIONS);
    }
    return reports;
}

pub fn testEngineReportsFor() {
    const empty_res = engineReportsFor(ExplainSet.empty());
    std.debug.assert(empty_res.bits() == 0);
    const all_res = engineReportsFor(ExplainSet.all());
    std.debug.assert(all_res.contains(ReportSet.FLOW));
    std.debug.assert(all_res.contains(ReportSet.ACCESS_COUNTS));
    std.debug.assert(all_res.contains(ReportSet.USES));
    std.debug.assert(all_res.contains(ReportSet.ALLOCATIONS));
    const stats_only = engineReportsFor(ExplainSet.fromBits(ExplainSet.STATISTICS));
    std.debug.assert(stats_only.bits() == ReportSet.ACCESS_COUNTS);
    const forms_only = engineReportsFor(ExplainSet.fromBits(ExplainSet.FORMS));
    std.debug.assert(forms_only.bits() == ReportSet.FLOW);
    const rt_only = engineReportsFor(ExplainSet.fromBits(ExplainSet.RUNTIME_USE));
    std.debug.assert(rt_only.bits() == ReportSet.USES);
    const alloc_only = engineReportsFor(ExplainSet.fromBits(ExplainSet.ALLOCATIONS));
    std.debug.assert(alloc_only.bits() == ReportSet.ALLOCATIONS);
}
