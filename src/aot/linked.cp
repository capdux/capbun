// Source: bun-v1.5.0 src/aot/linked.rs | Eco: decouple

import iface_linked from "./interface/linked.cp";
import iface_compile from "./interface/compile.cp";
import iface_opaque from "./interface/opaque.cp";
import aot_opts from "../options_types/aot_options.cp";
import trim_model from "../trim/model.cp";
import diag_codes from "./diagnostic_codes.cp";
import engine_mod from "./engine.cp";
import stats_mod from "./statistics.cp";
import compile_mod from "./compile.cp";

pub const Opaque = iface_opaque.Opaque;
pub const LinkedTable = iface_linked.LinkedTable;
pub const ImageMutAndSymbols = iface_linked.ImageMutAndSymbols;
pub const AotOptions = aot_opts.AotOptions;
pub const ExplainSet = aot_opts.ExplainSet;
pub const UsedFeatures = trim_model.UsedFeatures;
pub const StatisticId = stats_mod.StatisticId;
pub const Statistics = stats_mod.Statistics;
pub const EngineResult = engine_mod.EngineResult;
pub const Code = diag_codes.Code;

pub struct ReportInputView {
    engine: *const EngineResult!,
    texts: *const void!,
    statistics: *const Statistics!,
    options: *const AotOptions!,
    used_features: UsedFeatures,
    decision: u8,
}

pub fn wrapStatistics(stats_ptr: *Statistics!): Opaque {
    return Opaque{ ptr: unsafe { stats_ptr as *! } };
}

pub fn wrapEngineResult(engine_ptr: *EngineResult!): Opaque {
    return Opaque{ ptr: unsafe { engine_ptr as *! } };
}

pub fn wrapCompilation(
    allocator: std.mem.Allocator,
    compilation: *compile_mod.Compilation,
): iface_compile.Compilation! {
    const starts_unseen = compilation.started_workers.code == .Unseen;
    let importers = std.array_list.Managed(iface_compile.ImporterPair).init(allocator);
    for (pair of compilation.importers.items) {
        let target = std.array_list.Managed(u8).init(allocator);
        target.appendSlice(pair.file.items)?;
        let importer = std.array_list.Managed(u8).init(allocator);
        importer.appendSlice(pair.importer.items)?;
        importers.append(iface_compile.ImporterPair{ target: move target, importer: move importer })?;
    }
    let added = std.array_list.Managed(iface_compile.BuiltinNameEntry).init(allocator);
    for (entry of compilation.names_added_to_builtins.items) {
        let name = std.array_list.Managed(u8).init(allocator);
        name.appendSlice(entry.name.items)?;
        added.append(iface_compile.BuiltinNameEntry{ id: entry.id, name: move name })?;
    }
    let root_spelled = std.array_list.Managed(u8).init(allocator);
    root_spelled.appendSlice(compilation.started_workers.root_folders_spelled.items)?;
    let prefixed = std.array_list.Managed(u8).init(allocator);
    prefixed.appendSlice(compilation.started_workers.prefixed_forms.items)?;
    return iface_compile.Compilation{
        engine: iface_compile.EngineResult{ raw: wrapEngineResult(unsafe { &compilation.engine }) },
        summary: iface_compile.ProgramSummary{
            entry_points: std.array_list.Managed(iface_compile.EntryPointPaths).init(allocator),
            folders: std.array_list.Managed(iface_compile.FolderPaths).init(allocator),
            texts: iface_compile.SourceTexts{ raw: Opaque{ ptr: null } },
            statistics: iface_compile.Statistics{ raw: wrapStatistics(unsafe { &compilation.summary.statistics }) },
            modules: null,
        },
        starts_workers_from_unseen_code: starts_unseen,
        names_of_worker_files: std.array_list.Managed(iface_compile.EntryPointPaths).init(allocator),
        names_followed: std.array_list.Managed(iface_compile.FollowedName).init(allocator),
        names_plugin: compilation.started_workers.names_plugin,
        root_folders_spelled: move root_spelled,
        levels_above_root: compilation.started_workers.levels_above_root,
        holds_source_paths: compilation.holds_source_paths,
        program_files: std.array_list.Managed(iface_compile.EntryPointPaths).init(allocator),
        prefixed_forms: move prefixed,
        names_added_to_builtins: move added,
        importers: move importers,
    };
}

pub fn wrapFailure(failure: *const compile_mod.BuildFailed): iface_compile.BuildFailed {
    return iface_compile.BuildFailed{
        stage: failure.stage,
        is_internal_error: failure.is_internal_error,
        statistics: iface_compile.Statistics{ raw: Opaque{ ptr: null } },
    };
}

fn linkedCompile(options: *const void!, provider: *const void!, log: *!): *!? { * = options; * = provider; * = log; return null; }
fn linkedLogDiagnostic(log: *const void!, code: u32, arguments: []const []const u8) { * = log; * = code; * = arguments; }
fn linkedParseJson(text: []const u8, arena_ptr: *const void!, atoms: *const void!): *!? { * = text; * = arena_ptr; * = atoms; return null; }
fn linkedCheckOptionWord(earlier_words: []const []const u8, word: []const u8): bool {
    return engine_mod.checkOptionWord(std.heap.page_allocator, earlier_words, word) == null;
}
fn linkedUsedFeatures(result: Opaque): UsedFeatures { * = result; return UsedFeatures{}; }
fn linkedImage(result: Opaque): ([]const u8)? {
    if (result.ptr == null) return null;
    const engine_ptr: *const EngineResult! = unsafe { result.ptr.? as *const EngineResult! };
    return unsafe { engine_ptr.image() };
}
fn linkedImageMutAndSymbols(result: *Opaque!): ImageMutAndSymbols {
    if (unsafe { result.ptr } == null) return ImageMutAndSymbols{ image: null, symbols: "" };
    const engine_ptr: *EngineResult! = unsafe { result.ptr.? as *EngineResult! };
    const pair = unsafe { engine_ptr.imageMutAndSymbols() };
    return ImageMutAndSymbols{ image: pair.image, symbols: pair.symbols };
}
fn linkedEntryModuleIds(result: Opaque): []const u32 {
    if (result.ptr == null) return [];
    const engine_ptr: *const EngineResult! = unsafe { result.ptr.? as *const EngineResult! };
    return unsafe { engine_ptr.entryModuleIdsRaw() };
}
fn linkedNewStatistics(): Opaque { return Opaque{ ptr: null }; }
fn linkedStatistic(statistics: Opaque, id: StatisticId): u64 {
    if (statistics.ptr == null) return 0;
    const stats_ptr: *const Statistics! = unsafe { statistics.ptr.? as *const Statistics! };
    return unsafe { stats_ptr.get(id) };
}
fn linkedLogTimeOutsideStages(name: string) { stats_mod.logTimeOutsideStages(name); }
fn linkedLogPartOutsideStages(name: string) { stats_mod.logPartOutsideStages(name); }
fn linkedNewReportLine(kind: ExplainSet, text: []const u8): Opaque { * = kind; * = text; return Opaque{ ptr: null }; }
fn linkedWriteSummary(input: *const void!, has_colors: bool, out: *std.array_list.Managed(u8)!) { * = input; * = has_colors; * = out; }
fn linkedWriteDeveloperOptions(options: *const AotOptions!, out: *std.array_list.Managed(u8)!) { * = options; * = out; }
fn linkedCollectReportEntries(input: *const void!, kinds: ExplainSet): std.array_list.Managed(Opaque) {
    * = input; * = kinds;
    return std.array_list.Managed(Opaque).init(std.heap.page_allocator);
}
fn linkedReportEntriesToMessages(texts: *const Opaque!, entries: []const Opaque): *!? { * = texts; * = entries; return null; }
fn linkedWriteObfuscationMap(engine: *const Opaque!, texts: *const Opaque!, file_name: []const u8, debug_id: ([]const u8)?): *!? {
    * = engine; * = texts; * = file_name; * = debug_id;
    return null;
}
fn linkedGlobalsThatAWindowReplaces(): std.array_list.Managed(u32) { return std.array_list.Managed(u32).init(std.heap.page_allocator); }
fn linkedListsLaidAnewBetweenTestFiles(): std.array_list.Managed(u32) { return std.array_list.Managed(u32).init(std.heap.page_allocator); }
fn linkedImportsVitest(path: []const u8, text: []const u8): bool { * = path; * = text; return false; }
fn linkedNameValuesOfUnlinkedFiles(files: *const void!): *!? { * = files; return null; }

pub fn registerLinkedFunctions(table: *LinkedTable) {
    table.compile_fn = &linkedCompile;
    table.log_diagnostic_fn = &linkedLogDiagnostic;
    table.parse_json_fn = &linkedParseJson;
    table.check_option_word_fn = &linkedCheckOptionWord;
    table.used_features_fn = &linkedUsedFeatures;
    table.image_fn = &linkedImage;
    table.image_mut_and_symbols_fn = &linkedImageMutAndSymbols;
    table.entry_module_ids_fn = &linkedEntryModuleIds;
    table.new_statistics_fn = &linkedNewStatistics;
    table.statistic_fn = &linkedStatistic;
    table.log_time_outside_stages_fn = &linkedLogTimeOutsideStages;
    table.log_part_outside_stages_fn = &linkedLogPartOutsideStages;
    table.new_report_line_fn = &linkedNewReportLine;
    table.write_summary_fn = &linkedWriteSummary;
    table.write_developer_options_fn = &linkedWriteDeveloperOptions;
    table.collect_report_entries_fn = &linkedCollectReportEntries;
    table.report_entries_to_messages_fn = &linkedReportEntriesToMessages;
    table.write_obfuscation_map_fn = &linkedWriteObfuscationMap;
    table.globals_that_a_window_replaces_fn = &linkedGlobalsThatAWindowReplaces;
    table.lists_laid_anew_between_test_files_fn = &linkedListsLaidAnewBetweenTestFiles;
    table.imports_vitest_fn = &linkedImportsVitest;
    table.name_values_of_unlinked_files_fn = &linkedNameValuesOfUnlinkedFiles;
}
