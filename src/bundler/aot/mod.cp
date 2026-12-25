// Source: bun-v1.5.0 src/bundler/aot/mod.rs | Eco: decouple
//! Coordinator for AOT compilation builds: options, settings files, services, and output assembly.

import ism from "../input_source_map.cp";
import db_log from "./database_log.cp";
import aot_paths from "./paths.cp";
import aot_output from "./output.cp";
import aot_components from "./components.cp";
import aot_css from "./css_modules.cp";
import aot_plugins from "./native_plugins.cp";
import aot_testing from "./testing.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;
pub type FileIdentity = aot_paths.FileIdentity;
pub type AotEntryPoint = aot_output.AotEntryPoint;
pub type EntryPointNames = aot_output.EntryPointNames;
pub type OutputFileEntry = aot_output.OutputFileEntry;
pub type CompilationResult = aot_output.CompilationResult;
pub type BuiltinAddedName = aot_output.BuiltinAddedName;
pub type ImporterEdge = aot_output.ImporterEdge;

pub const readDatabaseWithLog = db_log.readDatabaseWithLog;
pub const components = aot_components;
pub const css_modules = aot_css;
pub const native_plugins = aot_plugins;
pub const testing = aot_testing;

pub err AotBuildError { BuildFailed }

pub enum Stage: u8 { Parse = 0, Resolve = 1, Link = 2, Codegen = 3, Emit = 4 }

pub enum TargetImageForm: u8 { MachO = 0, Elf = 1, Pe = 2 }

pub struct ExecutableIdentity {
    bytes: [16]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 ],
}

pub struct Statistics {
    files_parsed: usize = 0,
    modules_compiled: usize = 0,
    elapsed_ns: u64 = 0,
}

pub struct PluginSetup {
    plugins_ptr: *!? = null,
    context_id: u64 = 0,
    completion_ptr: *!? = null,
}

pub struct AotOptionsView {
    runs_in_place: bool = false,
    loads_code_from_disk: bool = false,
    preserve_symlinks: bool = false,
    metafile: bool = false,
    file_with_defines: ([]const u8)? = null,
    user_defined_names: []const []const u8 = [],
}

pub struct AotBuildRequest {
    transpiler_ptr: *!? = null,
    working_directory: []const u8 = "",
    root_dir: []const u8 = "",
    entry_points: []const []const u8 = [],
    assets: []const []const u8 = [],
    inlined_env_files: []const []const u8 = [],
    options: AotOptionsView = AotOptionsView{},
    executable_identity: ExecutableIdentity = ExecutableIdentity{},
    image_form: TargetImageForm? = null,
    module_prefix: []const u8 = "",
    /// The absolute path of the executable that the build writes.
    outfile: ([]const u8)? = null,
    /// The real path of the file that the executable replaces, if any.
    replaced_file: ([]const u8)? = null,
    plugins: PluginSetup? = null,
    file_map_ptr: *!? = null,
    typescript_libs_count: usize = 0,
}

pub struct BuildPathPair {
    source_path: []const u8 = "",
    public_path: []const u8 = "",
}

pub struct PackageNameEntry {
    name: OwnedBytes = OwnedBytes.init(),
    public_path: OwnedBytes = OwnedBytes.init(),
    ~init() { _.name.~init(); _.public_path.~init(); }
}

pub struct FurtherPackageName {
    path: OwnedBytes = OwnedBytes.init(),
    required: OwnedBytes = OwnedBytes.init(),
    imported: OwnedBytes = OwnedBytes.init(),
    hides_other_paths: bool = false,
    ~init() { _.path.~init(); _.required.~init(); _.imported.~init(); }
}

pub struct PathAliasEntry {
    alias: OwnedBytes = OwnedBytes.init(),
    target: OwnedBytes = OwnedBytes.init(),
    ~init() { _.alias.~init(); _.target.~init(); }
}

pub struct SettingsFileEntry {
    path: OwnedBytes = OwnedBytes.init(),
    size: u64 = 0,
    ~init() { _.path.~init(); }
}

pub struct AotBuild {
    root_folders_spelled: OwnedBytes = OwnedBytes.init(),
    levels_above_root: usize = 0,
    holds_source_paths: bool = false,
    names_plugin: bool = false,
    names_added_to_builtins: OwnedList<BuiltinAddedName> = OwnedList<BuiltinAddedName>.init(),
    importers: OwnedList<ImporterEdge> = OwnedList<ImporterEdge>.init(),
    further_package_names: OwnedList<FurtherPackageName> = OwnedList<FurtherPackageName>.init(),
    refused_data: OwnedBytes = OwnedBytes.init(),
    is_source_replaced: bool = false,
    loaders_given_to_build: OwnedBytes = OwnedBytes.init(),
    output_files: OwnedList<OutputFileEntry> = OwnedList<OutputFileEntry>.init(),
    starts_workers_from_unseen_code: bool = false,
    entry_points: OwnedList<AotEntryPoint> = OwnedList<AotEntryPoint>.init(),
    root_directory: OwnedBytes = OwnedBytes.init(),
    working_directory: OwnedBytes = OwnedBytes.init(),
    preserves_symlinks: bool = false,
    package_names: OwnedList<PackageNameEntry> = OwnedList<PackageNameEntry>.init(),
    path_aliases: OwnedList<PathAliasEntry> = OwnedList<PathAliasEntry>.init(),
    settings_files: OwnedList<SettingsFileEntry> = OwnedList<SettingsFileEntry>.init(),
    statistics: Statistics = Statistics{},
    has_modules: bool = false,

    ~init() {
        _.root_folders_spelled.~init();
        _.names_added_to_builtins.~init();
        _.importers.~init();
        _.further_package_names.~init();
        _.refused_data.~init();
        _.loaders_given_to_build.~init();
        _.output_files.~init();
        _.entry_points.~init();
        _.root_directory.~init();
        _.working_directory.~init();
        _.package_names.~init();
        _.path_aliases.~init();
        _.settings_files.~init();
    }
}

pub struct AotBuildFailure {
    stage: Stage? = null,
    is_internal_error: bool = false,
    statistics: Statistics = Statistics{},
}

pub fn stripTrailingSep(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && (path[end - 1] == '/' || path[end - 1] == '\\')) : (end -= 1) {}
    return path[0..end];
}

pub fn isAtOrBelow(candidate: []const u8, base: []const u8): bool {
    const c = stripTrailingSep(candidate);
    const b = stripTrailingSep(base);
    if (!std.mem.startsWith(u8, c, b)) return false;
    return c.len == b.len || c[b.len] == '/' || c[b.len] == '\\';
}

fn containsSlice(items: []const []const u8, needle: []const u8): bool {
    for (it of items) {
        if (std.mem.eql(u8, it, needle)) return true;
    }
    return false;
}

/// Lists deduplicated `bunfig.toml` / `.env` files referenced by inlined defines with their sizes.
pub fn listSettingsFiles(
    working_directory: []const u8,
    inlined_env_files: []const []const u8,
    file_with_defines: ([]const u8)?,
    preserve_symlinks: bool,
): OwnedList<SettingsFileEntry> {
    let unique = OwnedList<[]const u8>.init();
    for (f of inlined_env_files) {
        if (!containsSlice(unique.slice(), f)) unique.append(f);
    }
    if (def_file := file_with_defines) {
        if (!containsSlice(unique.slice(), def_file)) unique.append(def_file);
    }
    const wd = stripTrailingSep(working_directory);
    let out = OwnedList<SettingsFileEntry>.init();
    for (file of unique.slice()) {
        let abs = aot_paths.absolutePath(wd, file);
        if (!preserve_symlinks) {
            if (real := std.fs.cwd().realpathAlloc(std.heap.c_allocator, abs.slice()) catch null) {
                defer unsafe { std.heap.c_allocator.free(real); }
                abs.~init();
                abs = OwnedBytes.fromSlice(real);
            }
        }
        const stat = std.fs.cwd().statFile(abs.slice()) catch continue;
        const rel_opt = aot_paths.relativePath(wd, wd, abs.slice());
        let name = OwnedBytes.init();
        if (r := rel_opt) { name = move r; } else { name = OwnedBytes.fromSlice(abs.slice()); }
        out.append(SettingsFileEntry{ path: move name, size: @intCast(stat.size) });
    }
    return move out;
}

fn sortFurtherPackageNames(items: []FurtherPackageName) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j = i;
        while (j > 0 && std.mem.order(u8, items[j - 1].path.slice(), items[j].path.slice()) == .gt) : (j -= 1) {
            const tmp_path = OwnedBytes.fromSlice(items[j - 1].path.slice());
            const tmp_req = OwnedBytes.fromSlice(items[j - 1].required.slice());
            const tmp_imp = OwnedBytes.fromSlice(items[j - 1].imported.slice());
            const tmp_hides = items[j - 1].hides_other_paths;
            items[j - 1].path.~init(); items[j - 1].path = move items[j].path;
            items[j - 1].required.~init(); items[j - 1].required = move items[j].required;
            items[j - 1].imported.~init(); items[j - 1].imported = move items[j].imported;
            items[j - 1].hides_other_paths = items[j].hides_other_paths;
            items[j].path = move tmp_path;
            items[j].required = move tmp_req;
            items[j].imported = move tmp_imp;
            items[j].hides_other_paths = tmp_hides;
        }
    }
}

pub const CompileFn = *const fn (*!?, AotBuildRequest, *CompilationResult, *OwnedList<OutputFileEntry>, *AotBuildFailure) bool;
pub const WakeFn = *const fn () void;

pub struct CompilationHooks {
    compile_ctx: *!? = null,
    compile_fn: CompileFn? = null,
    wake_threads_fn: WakeFn? = null,
}

fn computeAssetsRoot(is_root_written: bool, root_dir: []const u8, working_dir: []const u8): OwnedBytes {
    const is_root_widened = !is_root_written && isAtOrBelow(root_dir, working_dir);
    if (is_root_widened) return OwnedBytes.fromSlice(working_dir);
    return OwnedBytes.fromSlice(root_dir);
}

fn collectAssetsByAbsolutePath(working_dir: []const u8, assets: []const []const u8): OwnedList<OwnedBytes> {
    let out = OwnedList<OwnedBytes>.init();
    for (asset of assets) {
        const abs = aot_paths.absolutePath(working_dir, asset);
        out.append(OwnedBytes.fromSlice(stripTrailingSep(abs.slice())));
    }
    return move out;
}

fn isSourceReplaced(
    replaced_file: ([]const u8)?,
    entry_points: []const AotEntryPoint,
    embedded: []const OutputFileEntry,
): bool {
    if (replaced_file == null) return false;
    const replaced = replaced_file.?;
    for (ep of entry_points) {
        if (std.mem.eql(u8, ep.source_path.slice(), replaced)) return true;
    }
    for (file of embedded) {
        if (std.mem.eql(u8, file.src_path.slice(), replaced)) return true;
    }
    return false;
}

pub fn build(
    request: AotBuildRequest,
    hooks: CompilationHooks,
    out_failure: *AotBuildFailure,
): AotBuild!AotBuildError {
    if (request.entry_points.len == 0) {
        out_failure.stage = null;
        out_failure.is_internal_error = false;
        out_failure.statistics = Statistics{};
        return error.BuildFailed;
    }

    let settings_files = if (request.options.metafile)
        listSettingsFiles(
            request.working_directory,
            request.inlined_env_files,
            request.options.file_with_defines,
            request.options.preserve_symlinks,
        )
    else
        OwnedList<SettingsFileEntry>.init();

    const is_root_written = request.root_dir.len > 0;
    const wd = stripTrailingSep(request.working_directory);
    const effective_root = if (is_root_written) request.root_dir else wd;
    const assets_abs = collectAssetsByAbsolutePath(wd, request.assets);
    const assets_root = computeAssetsRoot(is_root_written, effective_root, wd);
    * = assets_abs;
    * = assets_root;

    let compilation = CompilationResult{};
    let embedded = OwnedList<OutputFileEntry>.init();
    let ok = true;
    if (compile_cb := hooks.compile_fn) {
        ok = compile_cb(hooks.compile_ctx, request, *compilation, *embedded, out_failure);
    } else {
        for (ep of request.entry_points) {
            let pub_path = OwnedBytes.fromSlice(request.module_prefix);
            pub_path.appendSlice(ep);
            compilation.entry_paths.append(aot_output.EntryPointPaths{
                public_path: move pub_path,
                source_path: OwnedBytes.fromSlice(ep),
            });
        }
    }
    if (wake := hooks.wake_threads_fn) { wake(); }
    if (!ok) return error.BuildFailed;

    const names = EntryPointNames{
        module_prefix: request.module_prefix,
        levels_above_root: compilation.levels_above_root,
        shown: request.entry_points,
        embedded: request.entry_points,
    };
    const replaced = isSourceReplaced(request.replaced_file, [], embedded.slice());
    let finished = aot_output.finishBuild(move compilation, names, move embedded);
    const final_replaced = replaced || isSourceReplaced(request.replaced_file, finished.entry_points.slice(), []);

    let further = OwnedList<FurtherPackageName>.init();
    sortFurtherPackageNames(further.sliceMut());

    return AotBuild{
        root_folders_spelled: move finished.root_folders_spelled,
        levels_above_root: finished.levels_above_root,
        holds_source_paths: finished.holds_source_paths,
        names_plugin: finished.names_plugin,
        names_added_to_builtins: move finished.names_added_to_builtins,
        importers: move finished.importers,
        further_package_names: move further,
        refused_data: OwnedBytes.init(),
        is_source_replaced: final_replaced,
        loaders_given_to_build: OwnedBytes.init(),
        output_files: move finished.output_files,
        starts_workers_from_unseen_code: finished.starts_workers_from_unseen_code,
        entry_points: move finished.entry_points,
        root_directory: OwnedBytes.fromSlice(effective_root),
        working_directory: OwnedBytes.fromSlice(wd),
        preserves_symlinks: request.options.preserve_symlinks,
        package_names: OwnedList<PackageNameEntry>.init(),
        path_aliases: OwnedList<PathAliasEntry>.init(),
        settings_files: move settings_files,
        statistics: Statistics{},
        has_modules: finished.has_modules,
    };
}
