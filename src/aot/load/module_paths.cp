// Source: bun-v1.5.0 src/aot/load/module_paths.rs | Eco: decouple

pub type FileId = u32; pub type HostLoader = u16; pub type Loader = u8;
pub type RuntimeModule = u16; pub type Platforms = u32;

pub const BY_NAME: HostLoader = 0;
pub const PLATFORM_WINDOWS: Platforms = 1 << 0;
pub const MAX_PATH_BYTES: usize = 4096;
const MAX_NORMALIZATION_GROWTH: usize = 2;

pub const LOADER_JS: Loader = 1;
pub const LOADER_JSX: Loader = 2;
pub const LOADER_TS: Loader = 3;
pub const LOADER_TSX: Loader = 4;
pub const LOADER_JSON: Loader = 5;
pub const LOADER_TOML: Loader = 6;
pub const LOADER_FILE: Loader = 7;
pub const LOADER_TEXT: Loader = 8;
pub const LOADER_YAML: Loader = 9;
pub const LOADER_JSONC: Loader = 10;
pub const LOADER_JSON5: Loader = 11;

pub const ENTRY_TEXT_NAMESPACE: []const u8 = "entry-text";
pub const FOLDER_ABOVE_ROOT: []const u8 = "_.._";

pub enum FileRole: u8 { Compiled, TypesOnly, Other }
pub enum CodeImportKind: u8 { Import, Require, EntryPoint }
pub enum HostLoaderKind: u8 { ByName, LoaderOther, None }
pub enum Stage: u8 { Load, Other }
pub enum DiagnosticCode: u8 { FolderNamedAsParentIsSpelled, Other }

pub union(enum) SourceKind {
    Program: void,
    Data: void,
    RuntimeModule: RuntimeModule,
    RuntimeFunctions: void,
    TypesOnly: void,
}

pub enum PathStyle: u8 {
    Posix,
    Windows,

    static fn of(platform: Platforms): PathStyle {
        return if ((platform & PLATFORM_WINDOWS) != 0) .Windows else .Posix;
    }

    static fn of_module_prefix(paths: *const PathOptions): PathStyle {
        return if (std.mem.startsWith(u8, paths.module_prefix, "B:/")) .Windows else .Posix;
    }
}

pub struct OwnedBytes {
    buf: std.array_list.Managed(u8),

    static fn copy_from(allocator: std.mem.Allocator, src: []const u8): OwnedBytes! {
        let b = std.array_list.Managed(u8).init(allocator);
        errdefer b.deinit();
        b.appendSlice(src)?;
        return OwnedBytes{ buf: b };
    }

    fn slice(): []const u8 { return _.buf.items; }
    ~init() { _.buf.deinit(); }
}

pub struct PluginModuleName { namespace: []const u8, path: []const u8 }
pub struct FileWithQuery { file: []const u8, query: []const u8 }
pub struct ModulePaths { public_path: []const u8, display_path: []const u8 }
pub struct FileModulePaths { file: FileId, paths: ModulePaths }
pub struct LoaderRule { ext: []const u8, loader: Loader }

pub struct PathOptions {
    module_prefix: []const u8,
    root_directory: []const u8,
    entry_point_names: []const []const u8,
    entry_point_file_names: []const []const u8,
}

pub struct ManifestModule {
    id: u32,
    path: ([]const u8)? = null,
    specifier: ([]const u8)? = null,
    held_in_part_whole: u32? = null,
}

pub struct Manifest {
    modules: []const ManifestModule = "",

    fn module(id: u32): ManifestModule? {
        for (m of _.modules) {
            if (m.id == id) return m;
        }
        return null;
    }

    fn module_held_in_part(id: u32): u32? {
        if (m := _.module(id)) return m.held_in_part_whole;
        return null;
    }
}

pub struct CompiledInfo { loader: HostLoader = BY_NAME }
pub struct ModuleInfo { path_text: []const u8 = "", role: FileRole = .Compiled }
pub struct ParsedSourceInfo {
    file_with_query: FileWithQuery? = null,
    query_paths: []const []const u8 = "",
}

pub struct FilesView {
    modules: []const ModuleInfo,
    compiled_infos: []const CompiledInfo?,
    sources: []const ParsedSourceInfo?,
    entry_points: []const FileId,

    fn is_compiled(file: FileId): bool {
        const idx: usize = file;
        return idx < _.compiled_infos.len && _.compiled_infos[idx] != null;
    }

    fn role(file: FileId): FileRole {
        const idx: usize = file;
        return if (idx < _.modules.len) _.modules[idx].role else .Other;
    }

    fn compiled(file: FileId): CompiledInfo? {
        const idx: usize = file;
        return if (idx < _.compiled_infos.len) _.compiled_infos[idx] else null;
    }

    fn parsed(file: FileId): ParsedSourceInfo? {
        const idx: usize = file;
        return if (idx < _.sources.len) _.sources[idx] else null;
    }
}

pub struct InternalError {
    stage: Stage,
    message: std.array_list.Managed(u8),
    ~init() { _.message.deinit(); }
}

pub struct Diagnostic {
    code: DiagnosticCode,
    arg0: []const u8,
    arg1: []const u8,
    arg2: []const u8,
}

pub struct PrimaryEntry {
    path: []const u8,
    file: FileId,
    loader: HostLoader,
}

pub struct EntryPointIndex {
    file: FileId,
    index: usize,
}

pub fn is_linkable(files: *const FilesView, file: FileId): bool {
    return files.is_compiled(file) || files.role(file) == .TypesOnly;
}

pub struct FileMaps {
    primary_files: std.array_list.Managed(PrimaryEntry),
    paths_with_multiple_forms: std.array_list.Managed([]const u8),
    entry_point_indexes: std.array_list.Managed(EntryPointIndex),
    entry_point_paths: std.array_list.Managed(OwnedBytes),
    paths_with_queries: std.array_list.Managed(OwnedBytes),

    static fn init(allocator: std.mem.Allocator): FileMaps {
        return FileMaps{
            primary_files: std.array_list.Managed(PrimaryEntry).init(allocator),
            paths_with_multiple_forms: std.array_list.Managed([]const u8).init(allocator),
            entry_point_indexes: std.array_list.Managed(EntryPointIndex).init(allocator),
            entry_point_paths: std.array_list.Managed(OwnedBytes).init(allocator),
            paths_with_queries: std.array_list.Managed(OwnedBytes).init(allocator),
        };
    }

    ~init() {
        _.primary_files.deinit();
        _.paths_with_multiple_forms.deinit();
        _.entry_point_indexes.deinit();
        for (*p of _.entry_point_paths.items) { p.~init(); }
        _.entry_point_paths.deinit();
        for (*p of _.paths_with_queries.items) { p.~init(); }
        _.paths_with_queries.deinit();
    }

    static fn collect(
        allocator: std.mem.Allocator,
        files: *const FilesView,
        move entry_point_paths: std.array_list.Managed(OwnedBytes),
    ): FileMaps! {
        let maps = FileMaps{
            primary_files: std.array_list.Managed(PrimaryEntry).init(allocator),
            paths_with_multiple_forms: std.array_list.Managed([]const u8).init(allocator),
            entry_point_indexes: std.array_list.Managed(EntryPointIndex).init(allocator),
            entry_point_paths: entry_point_paths,
            paths_with_queries: std.array_list.Managed(OwnedBytes).init(allocator),
        };
        errdefer maps.~init();

        let fi: usize = 0;
        while (fi < files.modules.len) : (fi += 1) {
            const file: FileId = @intCast(fi);
            if (is_linkable(files, file)) {
                const path = files.modules[fi].path_text;
                let loader: HostLoader = BY_NAME;
                if (c := files.compiled(file)) { loader = c.loader; }
                maps.add_linkable_file(path, file, loader)?;
            }
            if (source := files.parsed(file)) {
                if (fwq := source.file_with_query) {
                    let combined = std.array_list.Managed(u8).init(allocator);
                    errdefer combined.deinit();
                    combined.appendSlice(fwq.file)?;
                    combined.appendSlice(fwq.query)?;
                    maps.insert_query_path(OwnedBytes{ buf: combined })?;
                }
                for (qp of source.query_paths) {
                    maps.insert_query_path(OwnedBytes.copy_from(allocator, qp)?)?;
                }
            }
        }
        let ei: usize = 0;
        while (ei < files.entry_points.len) : (ei += 1) {
            const ep = files.entry_points[ei];
            if (maps.entry_point_index(ep) == null) {
                maps.entry_point_indexes.append(EntryPointIndex{ file: ep, index: ei })?;
            }
        }
        return maps;
    }

    fn insert_query_path(*_, move item: OwnedBytes)! {
        if (!_.contains_query_path(item.slice())) {
            _.paths_with_queries.append(item)?;
        }
    }

    fn contains_query_path(path: []const u8): bool {
        for (p of _.paths_with_queries.items) {
            if (std.mem.eql(u8, p.slice(), path)) return true;
        }
        return false;
    }

    fn add_linkable_file(*_, path: []const u8, file: FileId, loader: HostLoader)! {
        for (*entry of _.primary_files.items) {
            if (std.mem.eql(u8, entry.path, path)) {
                if (entry.file != file) {
                    if (!_.has_multiple_forms(path)) {
                        _.paths_with_multiple_forms.append(path)?;
                    }
                }
                if (loader < entry.loader) {
                    entry.file = file;
                    entry.loader = loader;
                }
                return;
            }
        }
        _.primary_files.append(PrimaryEntry{ path: path, file: file, loader: loader })?;
    }

    fn primary_file(path: []const u8): FileId? {
        for (entry of _.primary_files.items) {
            if (std.mem.eql(u8, entry.path, path)) return entry.file;
        }
        return null;
    }

    fn has_multiple_forms(path: []const u8): bool {
        for (p of _.paths_with_multiple_forms.items) {
            if (std.mem.eql(u8, p, path)) return true;
        }
        return false;
    }

    fn entry_point_index(file: FileId): usize? {
        for (entry of _.entry_point_indexes.items) {
            if (entry.file == file) return entry.index;
        }
        return null;
    }

    fn shadows_entry_point(file: FileId, public_path: []const u8): bool {
        if (_.entry_point_index(file) != null) return false;
        for (p of _.entry_point_paths.items) {
            if (std.mem.eql(u8, p.slice(), public_path)) return true;
        }
        return false;
    }

    fn is_second_form(file: FileId, canonical_path: []const u8): bool {
        if (pf := _.primary_file(canonical_path)) {
            return pf != file;
        }
        return true;
    }

    fn needs_suffix(file: FileId, canonical_path: []const u8, public_path: []const u8): bool {
        return _.is_second_form(file, canonical_path) || _.shadows_entry_point(file, public_path);
    }
}

pub fn collect_entry_point_paths(
    allocator: std.mem.Allocator,
    runs_in_place: bool,
    paths: *const PathOptions,
    levels_above_root: usize,
): std.array_list.Managed(OwnedBytes)! {
    let out = std.array_list.Managed(OwnedBytes).init(allocator);
    errdefer {
        for (*p of out.items) { p.~init(); }
        out.deinit();
    }
    if (runs_in_place) return out;
    for (name of paths.entry_point_names) {
        let computed = compute_module_path(allocator, paths, levels_above_root, name)?;
        let dup = false;
        for (existing of out.items) {
            if (std.mem.eql(u8, existing.slice(), computed.items)) { dup = true; break; }
        }
        if (dup) {
            computed.deinit();
        } else {
            out.append(OwnedBytes{ buf: computed })?;
        }
    }
    return out;
}

pub struct PathContext {
    runs_in_place: bool,
    paths: *const PathOptions,
    levels_above_root: usize,
    loaders: []const LoaderRule,
    manifest: *const Manifest,
    maps: *const FileMaps,
}

pub struct PathInput {
    file: FileId,
    kind: SourceKind,
    plugin_module: PluginModuleName? = null,
    file_name: []const u8,
    query: []const u8,
    canonical_path: []const u8,
    host_loader: HostLoader,
    is_linkable: bool,
    is_default_library: bool,
}

pub fn loader_by_name(file_name: []const u8): Loader {
    if (std.mem.endsWith(u8, file_name, ".tsx")) return LOADER_TSX;
    if (std.mem.endsWith(u8, file_name, ".ts") || std.mem.endsWith(u8, file_name, ".mts") || std.mem.endsWith(u8, file_name, ".cts")) return LOADER_TS;
    if (std.mem.endsWith(u8, file_name, ".jsx")) return LOADER_JSX;
    if (std.mem.endsWith(u8, file_name, ".js") || std.mem.endsWith(u8, file_name, ".mjs") || std.mem.endsWith(u8, file_name, ".cjs")) return LOADER_JS;
    if (std.mem.endsWith(u8, file_name, ".json")) return LOADER_JSON;
    if (std.mem.endsWith(u8, file_name, ".jsonc")) return LOADER_JSONC;
    if (std.mem.endsWith(u8, file_name, ".json5")) return LOADER_JSON5;
    if (std.mem.endsWith(u8, file_name, ".toml")) return LOADER_TOML;
    if (std.mem.endsWith(u8, file_name, ".yaml") || std.mem.endsWith(u8, file_name, ".yml")) return LOADER_YAML;
    if (std.mem.endsWith(u8, file_name, ".txt")) return LOADER_TEXT;
    return LOADER_FILE;
}

pub fn loader_name(loader: Loader): []const u8 {
    if (loader == LOADER_JS) return "js";
    if (loader == LOADER_JSX) return "jsx";
    if (loader == LOADER_TS) return "ts";
    if (loader == LOADER_TSX) return "tsx";
    if (loader == LOADER_JSON) return "json";
    if (loader == LOADER_TOML) return "toml";
    if (loader == LOADER_TEXT) return "text";
    if (loader == LOADER_YAML) return "yaml";
    if (loader == LOADER_JSONC) return "jsonc";
    if (loader == LOADER_JSON5) return "json5";
    return "file";
}

fn is_script_loader(loader: Loader): bool {
    return loader == LOADER_JS || loader == LOADER_JSX || loader == LOADER_TS || loader == LOADER_TSX;
}

pub fn requested_loader(host_loader: HostLoader, file_name: []const u8): Loader {
    if (host_loader == BY_NAME || host_loader >= 128) return loader_by_name(file_name);
    const raw: u8 = @intCast(host_loader & 0x7F);
    return if (raw > 0 && raw <= LOADER_JSON5) raw else loader_by_name(file_name);
}

fn loader_by_path(rules: []const LoaderRule, file_name: []const u8, kind: CodeImportKind): Loader {
    * = kind;
    for (rule of rules) {
        if (std.mem.endsWith(u8, file_name, rule.ext)) return rule.loader;
    }
    return loader_by_name(file_name);
}

fn to_host_loader(loader: Loader, file_name: []const u8): HostLoader {
    if (loader == loader_by_name(file_name)) return BY_NAME;
    return loader;
}

pub fn path_of_form_with_prefixes(
    allocator: std.mem.Allocator,
    base_path: []const u8,
    loader: Loader,
    prefix_count: usize,
): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(base_path)?;
    out.append('?')?;
    let i: usize = 0;
    while (i < prefix_count) : (i += 1) {
        out.appendSlice("type=")?;
    }
    out.appendSlice(loader_name(loader))?;
    return out;
}

pub fn compute_public_path(
    allocator: std.mem.Allocator,
    context: *const PathContext,
    input: *const PathInput,
): std.array_list.Managed(u8)! {
    const maps = context.maps;
    let path = std.array_list.Managed(u8).init(allocator);
    errdefer path.deinit();

    if (pm := input.plugin_module) {
        if (std.mem.eql(u8, pm.namespace, ENTRY_TEXT_NAMESPACE)) {
            path.appendSlice(pm.path)?;
            return path;
        }
        let pp = plugin_public_path(allocator, pm.namespace, pm.path)?;
        path.deinit();
        path = pp;
    } else {
        switch (input.kind) {
            .RuntimeModule mod_id => {
                const rt_opt = compute_path_of_runtime_module(allocator, context.manifest, mod_id)?;
                if (rt := rt_opt) {
                    path.deinit();
                    return rt;
                }
                path.appendSlice(input.file_name)?;
                return path;
            },
            .RuntimeFunctions => {
                path.appendSlice(input.file_name)?;
                return path;
            },
            .Program, .Data => {
                if (input.is_default_library) {
                    path.appendSlice(input.file_name)?;
                    return path;
                }
                let prog = compute_program_path(
                    allocator,
                    context.runs_in_place,
                    context.paths,
                    context.levels_above_root,
                    input.file_name,
                    maps.entry_point_index(input.file),
                )?;
                errdefer prog.deinit();
                prog.appendSlice(input.query)?;
                path.deinit();
                path = prog;
            },
            .TypesOnly => {
                if (input.is_default_library) {
                    path.appendSlice(input.file_name)?;
                    return path;
                }
                let prog = compute_program_path(
                    allocator,
                    context.runs_in_place,
                    context.paths,
                    0,
                    input.file_name,
                    null,
                )?;
                path.deinit();
                path = prog;
            },
        }
    }

    const needs_suffix = maps.needs_suffix(input.file, input.canonical_path, path.items)
        || is_data_that_only_an_attribute_asks_for(context, input);
    if (!input.is_linkable || !needs_suffix) return path;

    const loader = requested_loader(input.host_loader, input.file_name);
    let file_path = std.array_list.Managed(u8).init(allocator);
    defer file_path.deinit();
    file_path.appendSlice(input.file_name)?;
    file_path.appendSlice(input.query)?;

    let prefix_count: usize = 0;
    while (true) : (prefix_count += 1) {
        let probe = path_of_form_with_prefixes(allocator, file_path.items, loader, prefix_count)?;
        const collides = maps.contains_query_path(probe.items);
        probe.deinit();
        if (!collides) break;
    }
    let result = path_of_form_with_prefixes(allocator, path.items, loader, prefix_count)?;
    path.deinit();
    return result;
}

pub fn compute_name_of_third_party_file(
    allocator: std.mem.Allocator,
    manifest: *const Manifest,
    kind: SourceKind,
): (std.array_list.Managed(u8)?)! {
    let mod_id: RuntimeModule = 0;
    switch (kind) {
        .RuntimeModule m => { mod_id = m; },
        else => return null,
    }
    const m_opt = manifest.module(mod_id);
    if (m_opt == null) return null;
    const p_opt = m_opt.?.path;
    if (p_opt == null) return null;
    const file = p_opt.?;
    const prefix = "thirdparty/";
    if (!std.mem.startsWith(u8, file, prefix)) return null;
    const name = file[prefix.len..];
    let end: usize = name.len;
    if (dot := std.mem.lastIndexOfScalar(u8, name, '.')) { end = dot; }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(name[0..end])?;
    return out;
}

pub fn compute_name_of_module_held_in_part(
    allocator: std.mem.Allocator,
    manifest: *const Manifest,
    kind: SourceKind,
): (std.array_list.Managed(u8)?)! {
    let mod_id: RuntimeModule = 0;
    switch (kind) {
        .RuntimeModule m => { mod_id = m; },
        else => return null,
    }
    const whole_opt = manifest.module_held_in_part(mod_id);
    if (whole_opt == null) return null;
    return compute_path_of_runtime_module(allocator, manifest, whole_opt.?);
}

fn compute_path_of_runtime_module(
    allocator: std.mem.Allocator,
    manifest: *const Manifest,
    id: u32,
): (std.array_list.Managed(u8)?)! {
    const m_opt = manifest.module(id);
    if (m_opt == null) return null;
    const spec_opt = m_opt.?.specifier;
    if (spec_opt == null) return null;
    const specifier = spec_opt.?;
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    const internal_prefix = "internal/";
    if (std.mem.startsWith(u8, specifier, internal_prefix)) {
        out.appendSlice("internal:")?;
        out.appendSlice(specifier[internal_prefix.len..])?;
    } else {
        out.appendSlice(specifier)?;
    }
    return out;
}

fn is_data_that_only_an_attribute_asks_for(context: *const PathContext, input: *const PathInput): bool {
    let is_data = false;
    switch (input.kind) {
        .Data => { is_data = true; },
        .Program => { is_data = !is_script_loader(requested_loader(input.host_loader, input.file_name)); },
        else => {},
    }
    if (!is_data || input.plugin_module != null) return false;
    if (context.maps.entry_point_index(input.file) != null) return false;

    const kinds: [3]CodeImportKind = [.Import, .Require, .EntryPoint];
    const requested = requested_loader(input.host_loader, input.file_name);
    const is_only_form = !context.maps.has_multiple_forms(input.canonical_path);
    for (k of kinds) {
        const ldr = loader_by_path(context.loaders, input.file_name, k);
        if (to_host_loader(ldr, input.file_name) == input.host_loader
            || (!context.runs_in_place && is_only_form && ldr == requested))
        {
            return false;
        }
    }
    return true;
}

pub fn plugin_public_path(
    allocator: std.mem.Allocator,
    namespace: []const u8,
    path: []const u8,
): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (byte of namespace) {
        if (byte == ':') {
            out.appendSlice("%3a")?;
        } else if (byte == '%') {
            out.appendSlice("%25")?;
        } else {
            out.append(byte)?;
        }
    }
    out.append(':')?;
    out.appendSlice(path)?;
    return out;
}

pub fn compute_program_path(
    allocator: std.mem.Allocator,
    runs_in_place: bool,
    paths: *const PathOptions,
    levels_above_root: usize,
    native_path: []const u8,
    entry_point_index: usize?,
): std.array_list.Managed(u8)! {
    if (runs_in_place) {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice(native_path)?;
        return out;
    }
    if (index := entry_point_index) {
        if (index < paths.entry_point_names.len) {
            return compute_module_path(allocator, paths, levels_above_root, paths.entry_point_names[index]);
        }
    }
    const rel_opt = compute_relative_path(allocator, paths.root_directory, native_path)?;
    if (rel := rel_opt) {
        defer rel.deinit();
        return compute_module_path(allocator, paths, levels_above_root, rel.items);
    }
    return compute_module_path(allocator, paths, levels_above_root, native_path);
}

pub fn count_folders(directory: []const u8): usize {
    let count: usize = 0;
    let in_seg = false;
    for (b of directory) {
        const sep = b == '/' || b == '\\';
        if (sep) {
            in_seg = false;
        } else if (!in_seg) {
            in_seg = true;
            count += 1;
        }
    }
    return count;
}

pub fn count_levels_above(relative_path: []const u8): usize {
    let count: usize = 0;
    let pos: usize = 0;
    while (pos < relative_path.len) {
        const rest = relative_path[pos..];
        let seg_end: usize = rest.len;
        if (slash := std.mem.indexOfScalar(u8, rest, '/')) { seg_end = slash; }
        if (!std.mem.eql(u8, rest[0..seg_end], "..")) break;
        count += 1;
        pos += seg_end;
        if (pos < relative_path.len) { pos += 1; }
    }
    return count;
}

pub fn spell_mount_above_root(root: []const u8): []const u8 {
    const folder = if (std.mem.endsWith(u8, root, "/")) root[0..root.len - 1] else root;
    if (at := std.mem.lastIndexOfScalar(u8, folder, '/')) {
        return root[0..at + 1];
    }
    return root[0..0];
}

pub fn spell_folder_above_root(
    allocator: std.mem.Allocator,
    root: []const u8,
    levels_above_root: usize,
    level: usize,
): std.array_list.Managed(u8)! {
    const in_range = level >= 1 && level <= levels_above_root;
    const start = if (in_range) spell_mount_above_root(root) else root;
    const folders = if (in_range) levels_above_root + 1 - level else level;
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(start)?;
    let i: usize = 0;
    while (i < folders) : (i += 1) {
        out.appendSlice("_.._/")?;
    }
    return out;
}

pub fn with_separators_of_host(
    allocator: std.mem.Allocator,
    native_path: []const u8,
    style: PathStyle,
): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(native_path)?;
    if (style == .Windows) {
        for (*b of out.items) {
            if (b.* == '/') { b.* = '\\'; }
        }
    }
    return out;
}

fn is_absolute_path(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/') return true;
    return path.len >= 3 && path[1] == ':' && (path[2] == '/' || path[2] == '\\');
}

fn fits_path_buffer(path: []const u8): bool {
    return path.len + MAX_NORMALIZATION_GROWTH <= MAX_PATH_BYTES;
}

pub fn compute_display_path(
    allocator: std.mem.Allocator,
    project_root: []const u8,
    native_path: []const u8,
): std.array_list.Managed(u8)! {
    if (is_absolute_path(project_root) && is_absolute_path(native_path)) {
        const rel_opt = compute_relative_path(allocator, project_root, native_path)?;
        if (rel := rel_opt) return rel;
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(native_path)?;
    return out;
}

pub fn compute_relative_path(
    allocator: std.mem.Allocator,
    directory: []const u8,
    native_path: []const u8,
): (std.array_list.Managed(u8)?)! {
    if (!fits_path_buffer(directory) || !fits_path_buffer(native_path)) return null;
    let dir_segs = std.array_list.Managed([]const u8).init(allocator);
    defer dir_segs.deinit();
    let path_segs = std.array_list.Managed([]const u8).init(allocator);
    defer path_segs.deinit();
    split_non_empty(&dir_segs, directory)?;
    split_non_empty(&path_segs, native_path)?;

    let common: usize = 0;
    while (common < dir_segs.items.len && common < path_segs.items.len
        && std.mem.eql(u8, dir_segs.items[common], path_segs.items[common])) : (common += 1) {}

    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let up: usize = common;
    while (up < dir_segs.items.len) : (up += 1) {
        if (out.items.len > 0) { out.append('/')?; }
        out.appendSlice("..")?;
    }
    let down: usize = common;
    while (down < path_segs.items.len) : (down += 1) {
        if (out.items.len > 0) { out.append('/')?; }
        out.appendSlice(path_segs.items[down])?;
    }
    return out;
}

fn split_non_empty(out: *std.array_list.Managed([]const u8), path: []const u8)! {
    let i: usize = 0;
    while (i < path.len) {
        while (i < path.len && (path[i] == '/' || path[i] == '\\')) : (i += 1) {}
        const start = i;
        while (i < path.len && path[i] != '/' && path[i] != '\\') : (i += 1) {}
        if (i > start) {
            out.append(path[start..i])?;
        }
    }
}

pub struct PathAboveRoot {
    level: usize,
    below: []const u8,
}

pub fn read_path_above_root(
    root: []const u8,
    levels_above_root: usize,
    path: []const u8,
): PathAboveRoot? {
    const mount = spell_mount_above_root(root);
    if (!std.mem.startsWith(u8, path, mount)) return null;
    const above = path[mount.len..];
    let spelled: usize = 0;
    let pos: usize = 0;
    while (pos < above.len && spelled < levels_above_root + 1) {
        const rest = above[pos..];
        let seg_end: usize = rest.len;
        if (slash := std.mem.indexOfScalar(u8, rest, '/')) { seg_end = slash; }
        if (!std.mem.eql(u8, rest[0..seg_end], FOLDER_ABOVE_ROOT)) break;
        spelled += 1;
        pos += seg_end;
        if (pos < above.len) { pos += 1; }
    }
    if (spelled == 0 || levels_above_root == 0) return null;
    const skip = @min(above.len, 5 * spelled);
    return PathAboveRoot{
        level: levels_above_root + 1 - spelled,
        below: above[skip..],
    };
}

pub fn spell_with_other_levels(
    allocator: std.mem.Allocator,
    root: []const u8,
    path: []const u8,
    levels: usize,
    other_levels: usize,
): std.array_list.Managed(u8)! {
    if (parsed := read_path_above_root(root, levels, path)) {
        let out = spell_folder_above_root(allocator, root, other_levels, parsed.level)?;
        errdefer out.deinit();
        out.appendSlice(parsed.below)?;
        return out;
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(path)?;
    return out;
}

pub fn compute_module_path(
    allocator: std.mem.Allocator,
    paths: *const PathOptions,
    levels_above_root: usize,
    relative_path: []const u8,
): std.array_list.Managed(u8)! {
    const level = count_levels_above(relative_path);
    let path = spell_folder_above_root(allocator, paths.module_prefix, levels_above_root, level)?;
    defer path.deinit();
    const skip = @min(relative_path.len, 3 * level);
    append_sanitized_path(&path, relative_path[skip..])?;
    return with_separators_of_host(allocator, path.items, PathStyle.of_module_prefix(paths));
}

pub fn append_sanitized_path(output: *std.array_list.Managed(u8), relative_path: []const u8)! {
    let pos: usize = 0;
    let index: usize = 0;
    while (pos <= relative_path.len) : (index += 1) {
        if (index > 0) { output.append('/')?; }
        const rest = relative_path[pos..];
        let seg_end: usize = rest.len;
        let has_slash = false;
        if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
            seg_end = slash;
            has_slash = true;
        }
        const seg = rest[0..seg_end];
        if (std.mem.eql(u8, seg, "..")) {
            output.appendSlice("_.._")?;
        } else {
            output.appendSlice(seg)?;
        }
        if (!has_slash) break;
        pos += seg_end + 1;
    }
}

pub fn are_all_different(paths: []const []const u8): bool {
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        let j: usize = i + 1;
        while (j < paths.len) : (j += 1) {
            if (std.mem.eql(u8, paths[i], paths[j])) return false;
        }
    }
    return true;
}

pub struct DuplicatePair {
    first: ModulePaths,
    second: ModulePaths,
}

fn find_files_with_one_public_path(
    allocator: std.mem.Allocator,
    modules_in: []const FileModulePaths,
): (DuplicatePair?)! {
    let all_unique = true;
    let i: usize = 0;
    while (i < modules_in.len && all_unique) : (i += 1) {
        let j: usize = i + 1;
        while (j < modules_in.len) : (j += 1) {
            if (std.mem.eql(u8, modules_in[i].paths.public_path, modules_in[j].paths.public_path)) {
                all_unique = false;
                break;
            }
        }
    }
    if (all_unique) return null;

    let sorted = std.array_list.Managed(FileModulePaths).init(allocator);
    defer sorted.deinit();
    sorted.appendSlice(modules_in)?;

    let items = sorted.items;
    let si: usize = 1;
    while (si < items.len) : (si += 1) {
        const key = items[si];
        let sj: usize = si;
        while (sj > 0) {
            const prev = items[sj - 1];
            const ord = std.mem.order(u8, prev.paths.public_path, key.paths.public_path);
            const gt = ord == .gt || (ord == .eq && prev.file > key.file);
            if (!gt) break;
            items[sj] = prev;
            sj -= 1;
        }
        items[sj] = key;
    }

    let k: usize = 1;
    while (k < items.len) : (k += 1) {
        if (std.mem.eql(u8, items[k - 1].paths.public_path, items[k].paths.public_path)) {
            return DuplicatePair{ first: items[k - 1].paths, second: items[k].paths };
        }
    }
    return null;
}

fn lies_in_parent_spelled_folder(display_path: []const u8): bool {
    let pos: usize = 0;
    while (pos <= display_path.len) {
        const rest = display_path[pos..];
        let seg_end: usize = rest.len;
        let has_slash = false;
        if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
            seg_end = slash;
            has_slash = true;
        }
        if (std.mem.eql(u8, rest[0..seg_end], FOLDER_ABOVE_ROOT)) return true;
        if (!has_slash) break;
        pos += seg_end + 1;
    }
    return false;
}

pub fn find_folder_named_as_parent_is_spelled(
    allocator: std.mem.Allocator,
    modules: []const FileModulePaths,
): (Diagnostic?)! {
    const pair_opt = find_files_with_one_public_path(allocator, modules)?;
    if (pair := pair_opt) {
        if (lies_in_parent_spelled_folder(pair.first.display_path)
            || lies_in_parent_spelled_folder(pair.second.display_path))
        {
            return Diagnostic{
                code: .FolderNamedAsParentIsSpelled,
                arg0: pair.first.public_path,
                arg1: pair.first.display_path,
                arg2: pair.second.display_path,
            };
        }
    }
    return null;
}

pub fn check_unique_public_paths(
    allocator: std.mem.Allocator,
    modules: []const FileModulePaths,
): (InternalError?)! {
    const pair_opt = find_files_with_one_public_path(allocator, modules)?;
    if (pair := pair_opt) {
        let msg = std.array_list.Managed(u8).init(allocator);
        errdefer msg.deinit();
        msg.appendSlice("two modules have the path ")?;
        msg.appendSlice(pair.first.public_path)?;
        msg.appendSlice(": ")?;
        msg.appendSlice(pair.first.display_path)?;
        msg.appendSlice(", ")?;
        msg.appendSlice(pair.second.display_path)?;
        return InternalError{ stage: .Load, message: msg };
    }
    return null;
}

/// Verification helpers mirroring module_paths.rs unit test suite.
pub fn verify_windows_and_posix_separators(allocator: std.mem.Allocator): bool! {
    let win = with_separators_of_host(allocator, "C:/a/b.ts", .Windows)?;
    defer win.deinit();
    let posix = with_separators_of_host(allocator, "/a/b.ts", .Posix)?;
    defer posix.deinit();
    return std.mem.eql(u8, win.items, "C:\\a\\b.ts") && std.mem.eql(u8, posix.items, "/a/b.ts");
}

pub fn verify_sanitized_whole_segments(allocator: std.mem.Allocator): bool! {
    let out = std.array_list.Managed(u8).init(allocator);
    defer out.deinit();
    append_sanitized_path(&out, "../..a/b../../c")?;
    return std.mem.eql(u8, out.items, "_.._/..a/b../_.._/c");
}

pub fn verify_plugin_namespace_escaping(allocator: std.mem.Allocator): bool! {
    let p1 = plugin_public_path(allocator, "a:b", "c")?;
    defer p1.deinit();
    let p2 = plugin_public_path(allocator, "a%3ab", "c")?;
    defer p2.deinit();
    return std.mem.eql(u8, p1.items, "a%3ab:c") && std.mem.eql(u8, p2.items, "a%253ab:c");
}
