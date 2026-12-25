// Source: bun-v1.5.0 src/aot/interface/compile.rs | Eco: standalone
import engine_mod from "./engine.cp";
import linked from "./linked.cp";
import report_mod from "./report.cp";
import statistics_mod from "./statistics.cp";

pub const EngineResult = engine_mod.EngineResult;
pub const SourceTexts = report_mod.SourceTexts;
pub const Stage = statistics_mod.Stage;
pub const Statistics = statistics_mod.Statistics;
pub const compile = linked.bun_aot_compile;

pub struct EntryPointPaths { resolved: string }
pub struct FolderPaths { resolved: string }
pub struct FollowedName { name: string }
pub struct ModuleList { count: usize }
pub struct BuiltinNameEntry { id: u32, name: std.array_list.Managed(u8) }
pub struct ImporterPair { target: std.array_list.Managed(u8), importer: std.array_list.Managed(u8) }

pub struct ProgramSummary {
    entry_points: std.array_list.Managed(EntryPointPaths),
    folders: std.array_list.Managed(FolderPaths),
    texts: SourceTexts,
    statistics: Statistics,
    modules: ModuleList?,
}

pub struct Compilation {
    engine: EngineResult,
    summary: ProgramSummary,
    starts_workers_from_unseen_code: bool,
    names_of_worker_files: std.array_list.Managed(EntryPointPaths),
    names_followed: std.array_list.Managed(FollowedName),
    names_plugin: bool,
    root_folders_spelled: std.array_list.Managed(u8),
    levels_above_root: usize,
    holds_source_paths: bool,
    program_files: std.array_list.Managed(EntryPointPaths),
    prefixed_forms: std.array_list.Managed(u8),
    names_added_to_builtins: std.array_list.Managed(BuiltinNameEntry),
    /// Files of the tested program that load what they are told, each with a file that imports it.
    importers: std.array_list.Managed(ImporterPair),
}

pub struct BuildFailed { stage: Stage, is_internal_error: bool, statistics: Statistics }
