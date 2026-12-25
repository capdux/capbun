// Source: bun-v1.5.0 src/aot/interface/report.rs | Eco: standalone

import aot_opts from "../../options_types/aot_options.cp";
import trim_model from "../../trim/model.cp";
import opaque_mod from "./opaque.cp";
import engine_mod from "./engine.cp";
import statistics_mod from "./statistics.cp";
import linked from "./linked.cp";

pub const AotOptions = aot_opts.AotOptions;
pub const ExplainSet = aot_opts.ExplainSet;
pub const Decision = trim_model.Decision;
pub const UsedFeatures = trim_model.UsedFeatures;
pub const Opaque = opaque_mod.Opaque;
pub const EngineResult = engine_mod.EngineResult;
pub const Statistics = statistics_mod.Statistics;

pub const collect_entries = linked.bun_aot_collect_report_entries;
pub const to_messages = linked.bun_aot_report_entries_to_messages;
pub const write_developer_options = linked.bun_aot_write_developer_options;
pub const write_summary = linked.bun_aot_write_summary;

pub struct SourceTexts {
    inner: Opaque,
}

pub struct SourceChanged {
    path: std.array_list.Managed(u8),

    ~init() {
        _.path.deinit();
    }
}

pub struct ReportEntry {
    inner: Opaque,

    static fn line(kind: ExplainSet, text: []const u8): ReportEntry {
        return ReportEntry{ inner: linked.bun_aot_new_report_line(kind, text) };
    }
}

pub struct ReportInput {
    engine: *const EngineResult!,
    texts: *const SourceTexts!,
    statistics: *const Statistics!,
    options: *const AotOptions!,
    used_features: *const UsedFeatures!,
    decision: (*const Decision!)?,
}

pub struct obfuscation_map {
    static const write = linked.bun_aot_write_obfuscation_map;
}
