// Source: bun-v1.5.0 src/aot/interface/linked.rs | Eco: decouple
import opaque_mod from "./opaque.cp";
import gen from "./generated.cp";
import aot_opts from "../../options_types/aot_options.cp";
import trim_model from "../../trim/model.cp";

pub const Opaque = opaque_mod.Opaque;
pub const StatisticId = gen.StatisticId;
pub const AotOptions = aot_opts.AotOptions;
pub const ExplainSet = aot_opts.ExplainSet;
pub const UsedFeatures = trim_model.UsedFeatures;
pub struct ImageMutAndSymbols { image: ([]u8)?, symbols: []const u8 }

pub struct LinkedTable {
    compile_fn: (*const fn (*const void!, *const void!, *!): *!?)? = null,
    log_diagnostic_fn: (*const fn (*const void!, u32, []const []const u8))? = null,
    parse_json_fn: (*const fn ([]const u8, *const void!, *const void!): *!?)? = null,
    check_option_word_fn: (*const fn ([]const []const u8, []const u8): bool)? = null,
    used_features_fn: (*const fn (Opaque): UsedFeatures)? = null,
    image_fn: (*const fn (Opaque): ([]const u8)?)? = null,
    image_mut_and_symbols_fn: (*const fn (*Opaque!): ImageMutAndSymbols)? = null,
    entry_module_ids_fn: (*const fn (Opaque): []const u32)? = null,
    new_statistics_fn: (*const fn (): Opaque)? = null,
    statistic_fn: (*const fn (Opaque, StatisticId): u64)? = null,
    log_time_outside_stages_fn: (*const fn (string))? = null,
    log_part_outside_stages_fn: (*const fn (string))? = null,
    new_report_line_fn: (*const fn (ExplainSet, []const u8): Opaque)? = null,
    write_summary_fn: (*const fn (*const void!, bool, *std.array_list.Managed(u8)!))? = null,
    write_developer_options_fn: (*const fn (*const AotOptions!, *std.array_list.Managed(u8)!))? = null,
    collect_report_entries_fn: (*const fn (*const void!, ExplainSet): std.array_list.Managed(Opaque))? = null,
    report_entries_to_messages_fn: (*const fn (*const Opaque!, []const Opaque): *!?)? = null,
    write_obfuscation_map_fn: (*const fn (*const Opaque!, *const Opaque!, []const u8, ([]const u8)?): *!?)? = null,
    globals_that_a_window_replaces_fn: (*const fn (): std.array_list.Managed(u32))? = null,
    lists_laid_anew_between_test_files_fn: (*const fn (): std.array_list.Managed(u32))? = null,
    imports_vitest_fn: (*const fn ([]const u8, []const u8): bool)? = null,
    name_values_of_unlinked_files_fn: (*const fn (*const void!): *!?)? = null,
}
pub let table: LinkedTable = LinkedTable{};

pub fn bun_aot_compile(options: *const void!, provider: *const void!, log: *!): *!? { return table.compile_fn.?(options, provider, log); }
pub fn bun_aot_log_diagnostic(log: *const void!, code: u32, arguments: []const []const u8) { table.log_diagnostic_fn.?(log, code, arguments); }
pub fn bun_aot_parse_json(text: []const u8, arena_ptr: *const void!, atoms: *const void!): *!? { return table.parse_json_fn.?(text, arena_ptr, atoms); }
pub fn bun_aot_check_option_word(earlier_words: []const []const u8, word: []const u8): bool { return table.check_option_word_fn.?(earlier_words, word); }
pub fn bun_aot_used_features(result: Opaque): UsedFeatures { return table.used_features_fn.?(result); }
pub fn bun_aot_image(result: Opaque): ([]const u8)? { return table.image_fn.?(result); }
pub fn bun_aot_image_mut_and_symbols(result: *Opaque!): ImageMutAndSymbols { return table.image_mut_and_symbols_fn.?(result); }
pub fn bun_aot_entry_module_ids(result: Opaque): []const u32 { return table.entry_module_ids_fn.?(result); }
pub fn bun_aot_new_statistics(): Opaque { return table.new_statistics_fn.?(); }
pub fn bun_aot_statistic(statistics: Opaque, id: StatisticId): u64 { return table.statistic_fn.?(statistics, id); }
pub fn bun_aot_log_time_outside_stages(name: string) { table.log_time_outside_stages_fn.?(name); }
pub fn bun_aot_log_part_outside_stages(name: string) { table.log_part_outside_stages_fn.?(name); }
pub fn bun_aot_new_report_line(kind: ExplainSet, text: []const u8): Opaque { return table.new_report_line_fn.?(kind, text); }
pub fn bun_aot_write_summary(input: *const void!, has_colors: bool, out: *std.array_list.Managed(u8)!) { table.write_summary_fn.?(input, has_colors, out); }
pub fn bun_aot_write_developer_options(options: *const AotOptions!, out: *std.array_list.Managed(u8)!) { table.write_developer_options_fn.?(options, out); }
pub fn bun_aot_collect_report_entries(input: *const void!, kinds: ExplainSet): std.array_list.Managed(Opaque) { return table.collect_report_entries_fn.?(input, kinds); }
pub fn bun_aot_report_entries_to_messages(texts: *const Opaque!, entries: []const Opaque): *!? { return table.report_entries_to_messages_fn.?(texts, entries); }
pub fn bun_aot_write_obfuscation_map(engine: *const Opaque!, texts: *const Opaque!, file_name: []const u8, debug_id: ([]const u8)?): *!? { return table.write_obfuscation_map_fn.?(engine, texts, file_name, debug_id); }
pub fn bun_aot_globals_that_a_window_replaces(): std.array_list.Managed(u32) { return table.globals_that_a_window_replaces_fn.?(); }
pub fn bun_aot_lists_laid_anew_between_test_files(): std.array_list.Managed(u32) { return table.lists_laid_anew_between_test_files_fn.?(); }
pub fn bun_aot_imports_vitest(path: []const u8, text: []const u8): bool { return table.imports_vitest_fn.?(path, text); }
pub fn bun_aot_name_values_of_unlinked_files(files: *const void!): *!? { return table.name_values_of_unlinked_files_fn.?(files); }
